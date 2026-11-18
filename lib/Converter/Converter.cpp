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

    auto serialCommand {m_hoverSerial.createSerialCommand(receivedCommand.speed, receivedCommand.steer)};
    serialCommand = slewRateLimit(m_hoverSerial.getHoverSerialCommand(), serialCommand);

    m_hoverSerial.serialSend(serialCommand);
    m_lastSendAttempt = currentTime;
}

int Converter::slewRateLimit(int fromValue, int toValue)
{
    return std::clamp(toValue, fromValue - COMMAND_MAX_STEP, fromValue + COMMAND_MAX_STEP);
}

SerialCommand Converter::slewRateLimit(const SerialCommand& fromCommand, const SerialCommand& toCommand)
{
    SerialCommand command{};
    command.start = toCommand.start;
    command.speed = slewRateLimit(fromCommand.speed, toCommand.speed);
    command.steer = slewRateLimit(fromCommand.steer, toCommand.steer);
    command.checksum = command.start ^ command.steer ^ command.speed;
    return command;
}