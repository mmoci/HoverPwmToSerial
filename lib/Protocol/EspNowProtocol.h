#pragma once

#include <Arduino.h>
#include "Logger.h"
#include "Config.h"

class EspNowProtocol
{
    public:
    #pragma pack(push, 1)
    struct EspNowPacket 
    {
        uint8_t  start;     // fixed value, "this is my protocol"
        uint8_t  version;   // protocol version
        bool     reset;     // transmitter restart
        uint16_t msgCnt;    // increments every packet, wraps at 65535
        int16_t  speed;     // -1000..1000
        int16_t  steer;     // -1000..1000
        uint16_t crc;       // over all bytes before this field
    };
    #pragma pack(pop)
    static_assert(sizeof(EspNowPacket) == 11); 
    
    static bool validateCRC16(const uint8_t* data, std::size_t length);
    static void appendCRC16(uint8_t* data, std::size_t length);
    static std::string printEspNowPacket(const EspNowPacket& packet);

    static constexpr uint8_t  START        {0xAA};
    static constexpr uint8_t  VERSION      {1};
    static constexpr uint16_t STALE_TMO_MS {200};
    static constexpr uint16_t DEAD_BAND    {20};
    static constexpr int16_t  COMMAND_MIN  {-1000};
    static constexpr int16_t  COMMAND_MAX  {1000};

    static constexpr uint8_t ESPNOW_INIT_MAX_ATTEMPTS {5};

    private:
    static uint16_t calculateCRC16(const uint8_t* data, std::size_t length);
};

inline uint16_t EspNowProtocol::calculateCRC16(const uint8_t* data, std::size_t length)
{
    uint16_t crc{0xFFFF};

    for(std::size_t i{0}; i < length; ++i)
    {
        crc ^= data[i];

        for(int bit{0}; bit < 8; ++bit)
        {
            if(crc & 1)
                crc = (crc >> 1) ^ 0xA001;
            else
                crc >>= 1;
        }
    }
    return crc;
}

inline bool EspNowProtocol::validateCRC16(const uint8_t* data, std::size_t length)
{
    if(length < 2)
        return false;

    const uint16_t calculatedCRC16 {calculateCRC16(data, length - 2)};
    const uint16_t receivedCRC16   {static_cast<uint16_t>(data[length - 2] << 8 | data[length - 1])};
    return calculatedCRC16 == receivedCRC16;
}

inline void EspNowProtocol::appendCRC16(uint8_t* data, std::size_t length)
{
    if(length < 2)
        return;

    uint16_t crc16 {calculateCRC16(data, length - 2)};

    data[length - 2] = crc16 >> 8;
    data[length - 1] = crc16 & 0xFF;
}

inline std::string EspNowProtocol::printEspNowPacket(const EspNowPacket& packet)
{
    char buffer[128];
    snprintf(buffer, sizeof(buffer),
             "Start: %02X, Version: %d, Reset: %d, MsgCnt: %u, Speed: %d, Steer: %d, CRC: %04X",
             packet.start, packet.version, packet.reset, packet.msgCnt, packet.speed, packet.steer, packet.crc);
    return std::string{buffer};
}
