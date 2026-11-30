#include "Config.h"
#include "Converter.h"
#include "Logger.h"

#define TAG "Converter"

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

    ReceivedCommand receivedCommand {m_receiver.getCommand()};
    
    if(m_receiver.isStaleSpeed())
        receivedCommand.speed = 0;

    if(m_receiver.isStaleSteer())
        receivedCommand.steer = 0;

    if(!m_receiver.isStaleSpeed())
        receivedCommand.speed = slewRateLimit(m_hoverSerial.getHoverSerialCommand().speed, receivedCommand.speed);

    if(!m_receiver.isStaleSteer())
        receivedCommand.steer = slewRateLimit(m_hoverSerial.getHoverSerialCommand().steer, receivedCommand.steer);

    auto serialCommand {HoverSerial::createSerialCommand(receivedCommand.speed, receivedCommand.steer)};

    m_hoverSerial.serialSend(serialCommand);
    m_lastSendAttempt = currentTime;
}

int Converter::slewRateLimit(int fromValue, int toValue)
{
    return std::clamp(toValue, fromValue - COMMAND_MAX_STEP, fromValue + COMMAND_MAX_STEP);
}