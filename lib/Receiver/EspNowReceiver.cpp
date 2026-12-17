#include "EspNowReceiver.h"
#include "EspNowProtocol.h"
#include "Logger.h"
#include "Config.h"
#include <cstring>
#include <limits>

static constexpr const char* TAG {"EspNowReceiver"};

void EspNowReceiver::init()
{
    if(s_instance && s_instance != this)
    {
        LOG_ERROR(TAG, "Attempt to use new instance of EspNowReceiver... exit init()");
        return;
    }
        
    s_instance = this;

    m_messageCnt = 0;
    m_messageCntInit = true;

    m_receivedCommand.speed = 0;
    m_receivedCommand.steer = 0;

    WiFi.mode(WIFI_STA);

    int nrOfAttempts{};
    while(nrOfAttempts < EspNowProtocol::ESPNOW_INIT_MAX_ATTEMPTS)
    {
        if(esp_now_init() == ESP_OK)
        {
            LOG_INFO(TAG, "ESP NOW init done");
            break;
        }
            
        ++nrOfAttempts;
        delay(250);
    }

    if(nrOfAttempts == EspNowProtocol::ESPNOW_INIT_MAX_ATTEMPTS)
    {
        LOG_ERROR(TAG, "Failed to initialize ESP NOW!");
        return;
    }

    if(esp_now_register_recv_cb(&EspNowReceiver::onReceivedMessage) != ESP_OK)
    {
        LOG_ERROR(TAG, "Failed to register ESP NOW receiver callback!");
        return;
    }

    LOG_INFO(TAG, "Initialization done");
}

Command EspNowReceiver::getCommand()
{
    Command command{};

    portENTER_CRITICAL(&m_mutex);
    command = m_receivedCommand;
    portEXIT_CRITICAL(&m_mutex);

    return command;
}

bool EspNowReceiver::isReceiving() const
{

    uint32_t lastUpdate_ms{};
    portENTER_CRITICAL(&m_mutex);
    lastUpdate_ms = m_lastUpdate_ms;
    portEXIT_CRITICAL(&m_mutex);
    return (millis() - lastUpdate_ms) <= EspNowProtocol::STALE_TMO_MS; 
}

bool EspNowReceiver::isStaleSpeed() const
{
    return !isReceiving();
}

bool EspNowReceiver::isStaleSteer() const
{
    return !isReceiving();
}

void EspNowReceiver::onReceivedMessage(const uint8_t* macAddress, const uint8_t* data, int length)
{
    if(!s_instance)
    {
        LOG_ERROR(TAG, "Static s_instance nullptr");
        return;
    }
    s_instance->handleReceivedMessage(macAddress, data, length);
}

void EspNowReceiver::handleReceivedMessage(const uint8_t* macAddress, const uint8_t* data, int length)
{
    static_assert(std::is_trivially_copyable_v<EspNowProtocol::EspNowPacket>);

    if(data == nullptr || length != sizeof(EspNowProtocol::EspNowPacket))
    {
        LOG_WARN(TAG, "Invalid data received");
        return;
    }
        
    if(!verifyTransmitterMac(macAddress))
    {
        LOG_WARN(TAG, "Received MAC: does not matches expected MAC: ");
        return;
    }

    if(!EspNowProtocol::validateCRC16(data, length))
    {
        LOG_ERROR(TAG, "Message with invalid CRC16 received");
        return;
    }

    EspNowProtocol::EspNowPacket receivedMessage{};
    std::memcpy(&receivedMessage, data, length);

    if(receivedMessage.version != EspNowProtocol::VERSION)
    {
        LOG_ERROR(TAG, "Protocol version missmatch");
        return;
    }

    if(receivedMessage.start != EspNowProtocol::START)
    {
        LOG_ERROR(TAG, "Received start byte: 0x%2X does not matches expected start byte: 0x%2X", receivedMessage.start,  EspNowProtocol::START);
        return;
    }

    if(!verifyMsgCounter(receivedMessage.msgCnt, receivedMessage.reset))
    {
        LOG_ERROR(TAG, "Message counter missmatch");
        return;
        //TODO: Think of adding additional logic
    }

    Command receivedCommand{.speed = std::clamp(receivedMessage.speed, EspNowProtocol::COMMAND_MIN, EspNowProtocol::COMMAND_MAX),
                            .steer = std::clamp(receivedMessage.steer, EspNowProtocol::COMMAND_MIN, EspNowProtocol::COMMAND_MAX)};

    portENTER_CRITICAL(&m_mutex);
    m_receivedCommand = receivedCommand;
    m_lastUpdate_ms = millis();
    portEXIT_CRITICAL(&m_mutex);
}

bool EspNowReceiver::verifyTransmitterMac(const uint8_t* macAddress)
{
    for(const auto& mac : TRANSMITTER_MACS)
    {
        if(std::memcmp(mac.data(), macAddress, sizeof(mac)) == 0)
            return true;
    }
    return false;
}

bool EspNowReceiver::verifyMsgCounter(uint16_t receivedMsgCnt, bool txReset)
{
    const uint16_t delta = static_cast<uint16_t>(receivedMsgCnt - m_messageCnt);

    if(!m_messageCntInit && !txReset && isReceiving())
    {
        if(delta == 0)
        {
            LOG_WARN(TAG, "Duplicated message, ignoring...");
            return false;
        }

        if(delta > (std::numeric_limits<uint16_t>::max() / 2))
        {
            LOG_WARN(TAG, "Out of order message");
            return false;
        }

        if (delta > 1)
        {
            const uint16_t droppedMsgs = static_cast<uint16_t>(delta - 1);
            LOG_WARN(TAG, "Dropped %u messages", droppedMsgs);
        }
    }
    m_messageCnt = receivedMsgCnt;
    m_messageCntInit = false;
    return true;
}