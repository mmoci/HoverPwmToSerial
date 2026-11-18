#pragma once

#include "ReceiverIf.h"
#include "HoverSerial.h"
#include "Config.h"

class Converter 
{
    public:
    Converter(ReceiverIf& receiver, SerialPorts ports);

    void init();
    void update();

    private:
    SerialCommand slewRateLimit(const SerialCommand& fromCommand, const SerialCommand& toCommand);
    int slewRateLimit(int fromValue, int toValue);

    static constexpr int COMMAND_MAX_STEP {20};
    static constexpr uint32_t SEND_PERIOD_MS {20}; 

    ReceiverIf& m_receiver;
    HoverSerial m_hoverSerial;
    uint32_t m_lastSendAttempt;
};