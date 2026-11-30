#pragma once

#include <esp_now.h>
#include <WiFi.h>
#include "ReceiverIf.h"

class EspNowReceiver : public ReceiverIf
{
    friend class ReceiverFactory;

    public:
    void init() override;
    ReceivedCommand getCommand() override;
    bool isStaleSpeed() const override;
    bool isStaleSteer() const override;
    
    protected:
    EspNowReceiver() = default;
    EspNowReceiver(const EspNowReceiver&) noexcept = delete;
    EspNowReceiver& operator=(const EspNowReceiver&) noexcept = delete;
    EspNowReceiver(EspNowReceiver&&) noexcept = delete;
    EspNowReceiver& operator=(EspNowReceiver&&) noexcept = delete;

    private:
    static void onReceivedMessage(const uint8_t* macAddress, const uint8_t* data, int length);
    void handleReceivedMessage(const uint8_t* macAddress, const uint8_t* data, int length);
    bool isReceiving() const;
    bool verifyMsgCounter(uint16_t receivedMsgCnt, bool txReset);

    static constexpr uint8_t ESPNOW_INIT_MAX_ATTEMPTS {5};

    ReceivedCommand m_receivedCommand{};
    uint32_t m_lastUpdate_ms{};
    uint16_t m_messageCnt{};
    bool     m_messageCntInit{};
    inline static EspNowReceiver* s_instance{};
    portMUX_TYPE m_mutex = portMUX_INITIALIZER_UNLOCKED;
};