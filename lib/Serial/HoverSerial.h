#pragma once

#include <Arduino.h>
#include <array>
#include "Config.h"

using SerialPorts = std::array<HardwareSerial*, NUMBER_OF_SERIAL_PORTS>;

#pragma pack(push, 1)
struct SerialCommand
{
    int16_t start{static_cast<int16_t>(0xABCD)};
    int16_t steer{0};
    int16_t speed{0};
    int16_t checksum{0};
};
#pragma pack(pop)

class HoverSerial
{
    public:
    HoverSerial(SerialPorts serialPorts);

    void init();
    SerialCommand createSerialCommand(int16_t speed, int16_t steer);
    bool serialSend(SerialCommand command);
    void serialReceive(uint8_t* data, size_t length); // Telemetry from boards
    const SerialCommand& getHoverSerialCommand() const;
    bool isSerialAvailable() const;

    private:
    static constexpr uint32_t SERIAL_TMO_MS {500};

    SerialPorts m_serialPorts{};
    SerialCommand m_serialCommand{};
    uint32_t m_lastSerialSendTime{};
};