#include "EspNowReceiver.h"
#include "Logger.h"
#include <cstring>

static constexpr const char* TAG {"EspNowReceiver"};

void EspNowReceiver::init()
{
    if(s_instance && s_instance != this)
    {
        LOG_ERROR(TAG, "Attempt to use new instance of EspNowReceiver... exit init()");
        return;
    }
        
    s_instance = this;

    WiFi.mode(WIFI_STA);

    m_receivedCommand.speed = 0;
    m_receivedCommand.steer = 0;

    int nrOfAttempts{};
    while(nrOfAttempts < ESPNOW_INIT_MAX_ATTEMPTS)
    {
        if(esp_now_init() == ESP_OK)
        {
            LOG_INFO(TAG, "ESP NOW init done");
            break;
        }
            
        ++nrOfAttempts;
        delay(250);
    }

    if(nrOfAttempts == ESPNOW_INIT_MAX_ATTEMPTS)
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

ReceivedCommand EspNowReceiver::getCommand()
{
    ReceivedCommand command{};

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
    return (millis() - lastUpdate_ms) <= STALE_TMO_MS; 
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
    // TODO: CONSIDER macAddress?

    static_assert(std::is_trivially_copyable_v<ReceivedCommand>);

    if(data == nullptr || length != sizeof(ReceivedCommand))
        return;

    ReceivedCommand receivedCommand{};
    std::memcpy(&receivedCommand, data, length);

    portENTER_CRITICAL(&m_mutex);
    m_receivedCommand = receivedCommand;
    m_lastUpdate_ms = millis();
    portEXIT_CRITICAL(&m_mutex);
}