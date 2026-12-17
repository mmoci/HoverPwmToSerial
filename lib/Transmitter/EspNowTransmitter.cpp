#include <WiFi.h>
#include <algorithm>
#include <cstring>
#include <numeric>
#include "EspNowTransmitter.h"
#include "EspNowProtocol.h"
#include "Logger.h"

static constexpr const char* TAG {"EspNowTransmitter"};

EspNowTransmitter::EspNowTransmitter(Config config)
    : m_config{config}, m_joystick{config.joystickPins}
{}

void EspNowTransmitter::init()
{
    LOG_INFO(TAG, "Initializing ESP NOW Transmitter");

    m_mutex = portMUX_INITIALIZER_UNLOCKED;
    m_isInitialized = true;

    if(s_instance != nullptr)
    {
        LOG_ERROR(TAG, "EspNowTransmitter instance already exists!");
        m_isInitialized = false;
        return;
    }

    m_messageCnt = 0;
    m_lastUpdate_ms = 0;
    m_sendStatusBuffer.clear();
    
    WiFi.mode(WIFI_STA);

    int nrOfAttempts{};
    while(nrOfAttempts < EspNowProtocol::ESPNOW_INIT_MAX_ATTEMPTS)
    {
        if(esp_now_init() == ESP_OK)
        {
            LOG_INFO(TAG, "ESP NOW initialized successfully");
            break;
        }
        ++nrOfAttempts;
        delay(250);
    }

    if(nrOfAttempts == EspNowProtocol::ESPNOW_INIT_MAX_ATTEMPTS)
    {
        LOG_ERROR(TAG, "Failed to initialize ESP NOW!");
        m_isInitialized = false;
        return;
    }

    esp_now_register_send_cb(onEspNowSend);
    if(!registerPeers(m_config.receiverMacs, 0, false))
    {
        LOG_ERROR(TAG, "Failed to register ESP NOW peers!");
        m_isInitialized = false;
        return;
    }
    LOG_INFO(TAG, "ESP NOW peers registered");

    s_instance = this;

    m_joystick.init();
    calibrateJoystickNeutral();
}

void EspNowTransmitter::update()
{
    if(!m_isInitialized)
        return;

    if(millis() - m_lastUpdate_ms < SEND_PERIOD_MS)
        return;

    m_joystick.update();
    Command command {convertToCommand(m_joystick.getPosition())};
    EspNowPacket message {createEspNowMessage(command)};

    sendEspNowMessageAllPeers(message);
    printSendStatus();
    m_lastUpdate_ms = millis();
}

void EspNowTransmitter::onEspNowSend(const uint8_t *mac_addr, esp_now_send_status_t status)
{
    if(s_instance == nullptr)
    {
        LOG_ERROR(TAG, "EspNowTransmitter instance is not initialized!");
        return;
    }

    s_instance->handleEspNowSendStatus(mac_addr, status);
}

void EspNowTransmitter::handleEspNowSendStatus(const uint8_t *mac_addr, esp_now_send_status_t status)
{
    if(!mac_addr)
    {
        LOG_ERROR(TAG, "MAC address is null!");
        return;
    }

    SendStatus sendStatus{};
    std::memcpy(sendStatus.mac_addr, mac_addr, ESP_NOW_ETH_ALEN);
    sendStatus.status = status;

    portENTER_CRITICAL(&m_mutex);
    m_sendStatusBuffer.push(sendStatus);
    portEXIT_CRITICAL(&m_mutex);
}

Command EspNowTransmitter::convertToCommand(const std::pair<int, int>& joystickValues)
{
    Command command{};
    
    if(joystickValues.first >= m_joystickXAxisCalib.center)
        command.speed = map(joystickValues.first, m_joystickXAxisCalib.center, m_joystickXAxisCalib.max, 0, EspNowProtocol::COMMAND_MAX);
    else if(joystickValues.first < m_joystickXAxisCalib.center)
        command.speed = map(joystickValues.first, m_joystickXAxisCalib.min, m_joystickXAxisCalib.center, EspNowProtocol::COMMAND_MIN, 0);

    if(joystickValues.second >= m_joystickYAxisCalib.center)
        command.steer = map(joystickValues.second, m_joystickYAxisCalib.center, m_joystickYAxisCalib.max, 0, EspNowProtocol::COMMAND_MAX);
    else if(joystickValues.second < m_joystickYAxisCalib.center)
        command.steer = map(joystickValues.second, m_joystickYAxisCalib.min, m_joystickYAxisCalib.center, EspNowProtocol::COMMAND_MIN, 0);

    if(m_joystickXAxisCalib.inverted)
        command.speed = -command.speed;
    if(m_joystickYAxisCalib.inverted)
        command.steer = -command.steer;

    command.speed = std::clamp(command.speed, EspNowProtocol::COMMAND_MIN, EspNowProtocol::COMMAND_MAX);
    command.steer = std::clamp(command.steer, EspNowProtocol::COMMAND_MIN, EspNowProtocol::COMMAND_MAX);

    if(std::abs(command.speed) < EspNowProtocol::DEAD_BAND)
        command.speed = 0;
    if(std::abs(command.steer) < EspNowProtocol::DEAD_BAND)
        command.steer = 0;

    return command;
}

EspNowPacket EspNowTransmitter::createEspNowMessage(const Command& command)
{
    EspNowPacket message{};
    message.start   = EspNowProtocol::START;
    message.version = EspNowProtocol::VERSION;
    message.reset   = (m_messageCnt == 0) ? true : false;
    message.msgCnt  = ++m_messageCnt;
    message.speed   = command.speed;
    message.steer   = command.steer;
    EspNowProtocol::appendCRC16(reinterpret_cast<uint8_t*>(&message), sizeof(message));

    return message;
}

bool EspNowTransmitter::sendEspNowMessageToPeer(const uint8_t *mac_addr, const EspNowPacket& message)
{
    if(!mac_addr)
    {
        LOG_ERROR(TAG, "MAC address is null!");
        return false;
    }

    esp_now_peer_info_t peer{};
    esp_err_t getResult = esp_now_get_peer(mac_addr, &peer);
    
    if(getResult != ESP_OK)
    {
        LOG_ERROR(TAG, "Peer not registered: " MACSTR, MAC2STR(mac_addr));
        return false;
    }

    esp_err_t result {esp_now_send(mac_addr, reinterpret_cast<const uint8_t*>(&message), sizeof(message))};

    if(result != ESP_OK)
    {
        LOG_ERROR(TAG, "Failed to send ESP NOW message: %s", esp_err_to_name(result));
        return false;
    }

    LOG_DEBUG(TAG, "Sending ESP NOW message: %s", EspNowProtocol::printEspNowPacket(message).c_str());

    return true;
}

bool EspNowTransmitter::sendEspNowMessageAllPeers(const EspNowPacket& message)
{
    bool allSuccess {true};
    for(const auto& receiverMac : m_config.receiverMacs)
    {
        if(!sendEspNowMessageToPeer(receiverMac.data(), message))
        {
            allSuccess = false;
        }
    }
    return allSuccess;
}

bool EspNowTransmitter::registerPeers(const std::vector<std::array<uint8_t, 6>>& receiverMacs, uint8_t channel, bool encrypt)
{
    if(receiverMacs.empty())
    {
        LOG_ERROR(TAG, "No receiver MAC addresses provided!");
        return false;
    }

    for(int i{0}; i < receiverMacs.size(); ++i)
    {
        esp_now_peer_info_t peer{};
        if(esp_now_get_peer(receiverMacs[i].data(), &peer) == ESP_OK)
        {
            LOG_DEBUG(TAG, "Peer already registered, skipping: " MACSTR, MAC2STR(receiverMacs[i].data()));
            continue;
        }

        peer.channel = channel;
        peer.encrypt = encrypt;
        memcpy(peer.peer_addr, receiverMacs[i].data(), sizeof(peer.peer_addr));

        esp_err_t result = esp_now_add_peer(&peer);

        if(result != ESP_OK)
        {
            LOG_ERROR(TAG, "Failed to add peer with MAC: " MACSTR " : %s", MAC2STR(receiverMacs[i].data()), esp_err_to_name(result));
            return false;
        }
    }
    return true;
}

void EspNowTransmitter::calibrateJoystickNeutral()
{
    std::vector<long> xCalibrationSamples{};
    std::vector<long> yCalibrationSamples{};

    // Initialize joystick calibration with default values
    m_joystickXAxisCalib.min = 0;
    m_joystickXAxisCalib.center = ADC_MAX_VALUE / 2;
    m_joystickXAxisCalib.max = ADC_MAX_VALUE;
    m_joystickYAxisCalib.inverted = AXIS_INVERTED;

    m_joystickYAxisCalib.min = 0;
    m_joystickYAxisCalib.center = ADC_MAX_VALUE / 2;
    m_joystickYAxisCalib.max = ADC_MAX_VALUE;
    m_joystickXAxisCalib.inverted = AXIS_INVERTED;

    // Collect calibration samples for joystick neutral position
    for(int i{0}; i < NR_OF_CALIBRATION_SAMPLES; ++i)
    {
        m_joystick.update();
        auto [xPosition, yPosition] = m_joystick.getPosition();
        xCalibrationSamples.push_back(xPosition);
        yCalibrationSamples.push_back(yPosition);
        delay(10);
    }

    // Calculate the average of the collected samples for neutral position
    m_joystickXAxisCalib.center = std::accumulate(xCalibrationSamples.begin(), xCalibrationSamples.end(), 0) / NR_OF_CALIBRATION_SAMPLES;
    m_joystickXAxisCalib.min = 0;
    m_joystickXAxisCalib.max = ADC_MAX_VALUE;

    m_joystickYAxisCalib.center = std::accumulate(yCalibrationSamples.begin(), yCalibrationSamples.end(), 0) / NR_OF_CALIBRATION_SAMPLES;
    m_joystickYAxisCalib.min = 0;
    m_joystickYAxisCalib.max = ADC_MAX_VALUE;

    // Ensure the calculated center values are within a reasonable range and fall back to default if necessary
    if(m_joystickXAxisCalib.center > (ADC_MAX_VALUE / 2 * 1.1) || m_joystickXAxisCalib.center < (ADC_MAX_VALUE / 2 * 0.9))
        m_joystickXAxisCalib.center = ADC_MAX_VALUE / 2;

    if(m_joystickYAxisCalib.center > (ADC_MAX_VALUE / 2 * 1.1) || m_joystickYAxisCalib.center < (ADC_MAX_VALUE / 2 * 0.9))
        m_joystickYAxisCalib.center = ADC_MAX_VALUE / 2;

    LOG_INFO(TAG, "Joystick neutral calibration completed: neutralX=%d, neutralY=%d, minX=%d, maxX=%d, minY=%d, maxY=%d", 
        m_joystickXAxisCalib.center,m_joystickYAxisCalib.center, 
        m_joystickXAxisCalib.min, m_joystickXAxisCalib.max,
        m_joystickYAxisCalib.min, m_joystickYAxisCalib.max);
}

void EspNowTransmitter::printSendStatus()
{
    while(true)
    {
        SendStatus sendStatus{};
        bool hasStatus{false};

        portENTER_CRITICAL(&m_mutex);   
        hasStatus = m_sendStatusBuffer.pop(sendStatus);
        portEXIT_CRITICAL(&m_mutex);

        if(!hasStatus)
            break;

        if(sendStatus.status == ESP_NOW_SEND_SUCCESS)
        {
            LOG_DEBUG(TAG, "ESP NOW packet sent successfully: MAC %02X:%02X:%02X:%02X:%02X:%02X",
                    sendStatus.mac_addr[0], sendStatus.mac_addr[1], sendStatus.mac_addr[2], sendStatus.mac_addr[3], 
                    sendStatus.mac_addr[4], sendStatus.mac_addr[5]);
        }
        else
        {
            LOG_ERROR(TAG, "Failed to send ESP NOW packet: MAC %02X:%02X:%02X:%02X:%02X:%02X",
                    sendStatus.mac_addr[0], sendStatus.mac_addr[1], sendStatus.mac_addr[2], sendStatus.mac_addr[3], 
                    sendStatus.mac_addr[4], sendStatus.mac_addr[5]);
        }
    }
}