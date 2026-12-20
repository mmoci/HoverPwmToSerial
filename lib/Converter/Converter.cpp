#include "Config.h"
#include "Converter.h"
#include "Logger.h"

static constexpr char TAG[] {"Converter"};

Converter::Converter(ReceiverIf& receiver, SerialPorts ports) : m_receiver{receiver}, m_hoverSerial{ports} 
{}

void Converter::init()
{
    m_hoverSerial.init();
    m_receiver.init();
    m_lastSendAttempt = 0;
}

void Converter::update()
{
    auto currentTime {millis()};
    if(currentTime - m_lastSendAttempt < SEND_PERIOD_MS)
    {
        delay(1);
        return;
    }

    Command receivedCommand {m_receiver.getCommand()};
    const bool isStaleSpeed {m_receiver.isStaleSpeed()};
    const bool isStaleSteer {m_receiver.isStaleSteer()};
    
    if(isStaleSpeed)
        receivedCommand.speed = 0;

    if(isStaleSteer)
        receivedCommand.steer = 0;

    if(!isStaleSpeed)
        receivedCommand.speed = slewRateLimit(m_hoverSerial.getHoverSerialCommand().speed, receivedCommand.speed);

    if(!isStaleSteer)
        receivedCommand.steer = slewRateLimit(m_hoverSerial.getHoverSerialCommand().steer, receivedCommand.steer);

    auto serialCommand {HoverSerial::createSerialCommand(receivedCommand.speed, receivedCommand.steer)};

    m_hoverSerial.serialSend(serialCommand);
    m_lastSendAttempt = currentTime;
}

int Converter::slewRateLimit(int fromValue, int toValue)
{
    return std::clamp(toValue, fromValue - COMMAND_MAX_STEP, fromValue + COMMAND_MAX_STEP);
}