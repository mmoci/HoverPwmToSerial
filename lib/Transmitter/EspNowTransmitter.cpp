#include <WiFi.h>
#include <algorithm>
#include <cstring>
#include <numeric>
#include <Preferences.h>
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

    if(s_instance != nullptr)
    {
        LOG_ERROR(TAG, "EspNowTransmitter instance already exists!");
        m_isInitialized = false;
        return;
    }

    m_mutex = portMUX_INITIALIZER_UNLOCKED;
    m_isInitialized = true;
    m_isCalibrating = false;
    m_messageCnt = 0;
    m_lastUpdate_ms = 0;
    m_sendStatusBuffer.clear();

    pinMode(m_config.calibrationLedPin, OUTPUT);
    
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
    m_joystick.registerButtonCallback([this](Joystick::ButtonState state) { onButtonPressed(state); });
    
    defaultJoystickCalibration();

    if(!loadJoystickCalibrationFromNvs())
        calibrateJoystick();
}

void EspNowTransmitter::update()
{
    if(!m_isInitialized)
        return;

    if(m_isCalibrating)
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

void EspNowTransmitter::defaultJoystickCalibration()
{
    m_joystickXAxisCalib.min = 0;
    m_joystickXAxisCalib.center = ADC_MAX_VALUE / 2;
    m_joystickXAxisCalib.max = ADC_MAX_VALUE;
    m_joystickXAxisCalib.inverted = AXIS_INVERTED;

    m_joystickYAxisCalib.min = 0;
    m_joystickYAxisCalib.center = ADC_MAX_VALUE / 2;
    m_joystickYAxisCalib.max = ADC_MAX_VALUE;
    m_joystickYAxisCalib.inverted = AXIS_INVERTED;
}

void EspNowTransmitter::calibrateJoystick()
{
    m_isCalibrating = true;
    digitalWrite(m_config.calibrationLedPin, HIGH);
    Command neutralCommand{0, 0};
    EspNowPacket neutralMessage = createEspNowMessage(neutralCommand);
    sendEspNowMessageAllPeers(neutralMessage);

    if(!calibrateJoystickNeutral() || !calibrateJoystickExtremes())
    {
        m_isCalibrating = false;
        digitalWrite(m_config.calibrationLedPin, LOW);
        return;
    }

    saveJoystickCalibrationToNvs();
    m_isCalibrating = false;
    digitalWrite(m_config.calibrationLedPin, LOW);
}

bool EspNowTransmitter::calibrateJoystickNeutral()
{
    std::array<int, NR_OF_CALIBRATION_SAMPLES> xCalibrationSamples{};
    std::array<int, NR_OF_CALIBRATION_SAMPLES> yCalibrationSamples{};

    // Collect calibration samples for joystick neutral position
    for(int i{0}; i < NR_OF_CALIBRATION_SAMPLES; ++i)
    {
        m_joystick.update();
        auto [xPosition, yPosition] = m_joystick.getPosition();
        xCalibrationSamples[i] = xPosition;
        yCalibrationSamples[i] = yPosition;
        delay(10);
    }

    // Calculate the average of the collected samples for neutral position
    m_joystickXAxisCalib.center = static_cast<int>(std::accumulate(xCalibrationSamples.begin(), xCalibrationSamples.end(), 0) / NR_OF_CALIBRATION_SAMPLES);
    m_joystickXAxisCalib.min = 0;
    m_joystickXAxisCalib.max = ADC_MAX_VALUE;

    m_joystickYAxisCalib.center = static_cast<int>(std::accumulate(yCalibrationSamples.begin(), yCalibrationSamples.end(), 0) / NR_OF_CALIBRATION_SAMPLES);
    m_joystickYAxisCalib.min = 0;
    m_joystickYAxisCalib.max = ADC_MAX_VALUE;

    // Ensure the calculated center values are within a reasonable range and fall back to default if necessary
    if(!verifyJoystickNeutral(m_joystickXAxisCalib.center))
    {
        LOG_WARN(TAG, "Joystick X axis neutral out of expected range, center=%d", m_joystickXAxisCalib.center);
        m_joystickXAxisCalib.center = ADC_MAX_VALUE / 2;
        return false;
    }

    if(!verifyJoystickNeutral(m_joystickYAxisCalib.center))
    {
        LOG_WARN(TAG, "Joystick Y axis neutral out of expected range, center=%d", m_joystickYAxisCalib.center);
        m_joystickYAxisCalib.center = ADC_MAX_VALUE / 2;
        return false;
    }

    LOG_INFO(TAG, "Joystick neutral calibration completed: neutralX=%d, neutralY=%d, minX=%d, maxX=%d, minY=%d, maxY=%d", 
        m_joystickXAxisCalib.center,m_joystickYAxisCalib.center, 
        m_joystickXAxisCalib.min, m_joystickXAxisCalib.max,
        m_joystickYAxisCalib.min, m_joystickYAxisCalib.max);
    return true;
}

bool EspNowTransmitter::calibrateJoystickExtremes()
{
    std::array<int, NR_OF_CALIBRATION_SAMPLES> xCalibrationSamples{};
    std::array<int, NR_OF_CALIBRATION_SAMPLES> yCalibrationSamples{};
    
    // Collect joystick samples for calibration
    for(int i{0}; i < NR_OF_CALIBRATION_SAMPLES; ++i)
    {
        m_joystick.update();
        auto [xPosition, yPosition] = m_joystick.getPosition();
        xCalibrationSamples[i] = xPosition;
        yCalibrationSamples[i] = yPosition;
        delay(200); // sampling for 200ms * 100 iterations = 20 seconds
    }

    // Find min and max samples for X and Y axes
    auto minSampleX = *std::min_element(xCalibrationSamples.begin(), xCalibrationSamples.end());
    auto maxSampleX = *std::max_element(xCalibrationSamples.begin(), xCalibrationSamples.end());
    auto minSampleY = *std::min_element(yCalibrationSamples.begin(), yCalibrationSamples.end());
    auto maxSampleY = *std::max_element(yCalibrationSamples.begin(), yCalibrationSamples.end());

    if(!verifyJoystickExtremes({minSampleX, maxSampleX}))
    {
        LOG_WARN(TAG, "Joystick X axis extreams out of expected range, min=%d, max=%d", minSampleX, maxSampleX);
        return false; // Exit the calibration function if extremes verification fails
    }
    if(!verifyJoystickExtremes({minSampleY, maxSampleY}))
    {
        LOG_WARN(TAG, "Joystick Y axis extreams out of expected range, min=%d, max=%d", minSampleY, maxSampleY);
        return false; // Exit the calibration function if extremes verification fails
    }

    // Update joystick calibration with the new min and max samples
    m_joystickXAxisCalib.min = minSampleX;
    m_joystickXAxisCalib.max = maxSampleX;
    m_joystickYAxisCalib.min = minSampleY;
    m_joystickYAxisCalib.max = maxSampleY;

    LOG_INFO(TAG, "Joystick extremes calibration completed: X[min=%d, max=%d], Y[min=%d, max=%d]",
             m_joystickXAxisCalib.min, m_joystickXAxisCalib.max,
             m_joystickYAxisCalib.min, m_joystickYAxisCalib.max);

    return true;
}

bool EspNowTransmitter::verifyJoystickNeutral(int centerPosition)
{
    // Implement the logic to verify joystick neutral position
    if(centerPosition > (ADC_MAX_VALUE / 2 * 1.1) || centerPosition < (ADC_MAX_VALUE / 2 * 0.9))
    {
        LOG_DEBUG(TAG, "Joystick center not in neutral position, actual: %d, expected: %d", centerPosition, ADC_MAX_VALUE / 2);
        return false;
    }
    return true;
}

bool EspNowTransmitter::verifyJoystickExtremes(std::pair<int, int> minMaxPair)
{
    auto [minSample, maxSample] = minMaxPair;

    // Verify that min and max samples are valid
    if(maxSample < ADC_MAX_VALUE * 0.7)
    {
        LOG_DEBUG(TAG, "Failed to calibrate joystick extremes: max sample too low, using default");
        return false;
    }

    if(minSample > ADC_MAX_VALUE * 0.3)
    {
        LOG_DEBUG(TAG, "Failed to calibrate joystick extremes: min sample too high, using default");
        return false;
    }

    if(maxSample - minSample < ADC_MAX_VALUE * 0.4)
    {
        LOG_DEBUG(TAG, "Failed to calibrate joystick extremes: range too small, using default");
        return false;
    }

    return true;
}

bool EspNowTransmitter::loadJoystickCalibrationFromNvs()
{
    Preferences prefs{};
    bool success{};

    if(!prefs.begin("joystick", true))
    {
        LOG_WARN(TAG, "Failed to begin NVS for joystick calibration");
        return false;
    }

    success = prefs.isKey("x_min") && prefs.isKey("x_center") && prefs.isKey("x_max") && prefs.isKey("x_inverted") &&
              prefs.isKey("y_min") && prefs.isKey("y_center") && prefs.isKey("y_max") && prefs.isKey("y_inverted");

    if(!success)
    {
        LOG_WARN(TAG, "Joystick calibration keys not in NVS, skipping load");
        prefs.end();
        return false;
    }

    auto minX      = prefs.getUShort("x_min", m_joystickXAxisCalib.min);
    auto centerX   = prefs.getUShort("x_center", m_joystickXAxisCalib.center);
    auto maxX      = prefs.getUShort("x_max", m_joystickXAxisCalib.max);
    auto invertedX = prefs.getBool("x_inverted", m_joystickXAxisCalib.inverted);

    auto minY      = prefs.getUShort("y_min", m_joystickYAxisCalib.min);
    auto centerY   = prefs.getUShort("y_center", m_joystickYAxisCalib.center);
    auto maxY      = prefs.getUShort("y_max", m_joystickYAxisCalib.max);
    auto invertedY = prefs.getBool("y_inverted", m_joystickYAxisCalib.inverted);
    prefs.end();

    success = success && verifyJoystickExtremes({minX, maxX}) && verifyJoystickExtremes({minY, maxY}) && 
              verifyJoystickNeutral(centerX) && verifyJoystickNeutral(centerY);

    if(success)
    {
        m_joystickXAxisCalib.min      = minX;
        m_joystickXAxisCalib.center   = centerX;
        m_joystickXAxisCalib.max      = maxX;
        m_joystickXAxisCalib.inverted = invertedX;

        m_joystickYAxisCalib.min      = minY;
        m_joystickYAxisCalib.center   = centerY;
        m_joystickYAxisCalib.max      = maxY;
        m_joystickYAxisCalib.inverted = invertedY;
    }
    return success;
}

void EspNowTransmitter::saveJoystickCalibrationToNvs()
{
    // Implement the logic to save joystick calibration to NVS (Non-Volatile Storage)
    Preferences prefs;
    if(!prefs.begin("joystick", false))
    {
        LOG_ERROR(TAG, "Failed to begin NVS for joystick calibration save");
        return;
    }

    prefs.putUShort("x_min", m_joystickXAxisCalib.min);
    prefs.putUShort("x_center", m_joystickXAxisCalib.center);
    prefs.putUShort("x_max", m_joystickXAxisCalib.max);
    prefs.putBool("x_inverted", m_joystickXAxisCalib.inverted);
    prefs.putUShort("y_min", m_joystickYAxisCalib.min);
    prefs.putUShort("y_center", m_joystickYAxisCalib.center);
    prefs.putUShort("y_max", m_joystickYAxisCalib.max);
    prefs.putBool("y_inverted", m_joystickYAxisCalib.inverted);
    prefs.end();

    LOG_INFO(TAG, "Saved joystick calibration to NVS: X[min=%d, center=%d, max=%d, inverted=%d], Y[min=%d, center=%d, max=%d, inverted=%d]",
             m_joystickXAxisCalib.min, m_joystickXAxisCalib.center, m_joystickXAxisCalib.max, m_joystickXAxisCalib.inverted,
             m_joystickYAxisCalib.min, m_joystickYAxisCalib.center, m_joystickYAxisCalib.max, m_joystickYAxisCalib.inverted);
}

void EspNowTransmitter::onButtonPressed(Joystick::ButtonState state)
{
    if(m_isCalibrating)
        return;

    // Handle button press events here
    LOG_INFO(TAG, "Joystick button pressed: state=%s", m_joystick.toString(state).data());

    switch(state)
    {
        case Joystick::ButtonState::ShortPressed:
            // Handle short press
            break;
        case Joystick::ButtonState::LongPressed:
            calibrateJoystick();
            break;
    }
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