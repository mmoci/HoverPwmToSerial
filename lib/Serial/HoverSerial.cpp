#include "HoverSerial.h"
#include "Logger.h"

static constexpr const char* TAG {"HoverSerial"}; 

HoverSerial::HoverSerial(SerialPorts serialPorts) : m_serialPorts{serialPorts}
{}

void HoverSerial::init()
{
    for(int i{0}; i < m_serialPorts.size(); ++i)
        m_serialPorts[i]->begin(SERIAL_BAUD_RATE, SERIAL_8N1, UART_RX_TX_PINS[i].first, UART_RX_TX_PINS[i].second);

    m_serialCommand.start = 0xABCD;
    m_serialCommand.steer = 0;
    m_serialCommand.speed = 0;
    m_serialCommand.checksum = m_serialCommand.start ^ m_serialCommand.steer ^ m_serialCommand.speed;

    m_lastSerialSendTime = 0;
}

SerialCommand HoverSerial::createSerialCommand(int16_t speed, int16_t steer)
{
    SerialCommand command{};
    command.start = 0xABCD;
    command.steer = steer;
    command.speed = speed;
    command.checksum = command.start ^ command.steer ^ command.speed;

    LOG_DEBUG(TAG, "Created serial command: steer=%d, speed=%d, checksum=%d", command.steer, command.speed, command.checksum);

    return command;
}

bool HoverSerial::serialSend(SerialCommand command)
{
    bool isWriteOk{true};

    for(int i{0}; i < m_serialPorts.size(); ++i)
    {
        bool writeSuccess {m_serialPorts[i]->write(reinterpret_cast<uint8_t*>(&command), sizeof(command)) == sizeof(command)};
        isWriteOk = isWriteOk && writeSuccess;
    }

    if (!isWriteOk)
        LOG_WARN(TAG, "Failed to send serial write for command: steer=%d, speed=%d, checksum=%d", command.steer, command.speed, command.checksum);
    else
    {
        LOG_DEBUG(TAG, "Successfully sent serial command: steer=%d, speed=%d, checksum=%d", command.steer, command.speed, command.checksum);
        m_serialCommand = command;
        m_lastSerialSendTime = millis();
    }

    return isWriteOk;
}

void HoverSerial::serialReceive(uint8_t* data, size_t length)
{
    //TDB
}

const SerialCommand& HoverSerial::getHoverSerialCommand() const
{
    return m_serialCommand;
}

bool HoverSerial::isSerialAvailable() const
{
    return (millis() - m_lastSerialSendTime) < SERIAL_TMO_MS;
}