#pragma once

#include <Arduino.h>
#include <array>
#include "Config.h"

class PwmToSerialConverter 
{
    public:
    #pragma pack(push, 1) // Ensure the struct is packed with 1-byte alignment
    struct SerialCommand 
    {
        uint16_t start{0xABCD};     // 0xABCD
        int16_t  steer{0};     // -1000..1000
        int16_t  speed{0};     // -1000..1000
        uint16_t checksum{0};  // start ^ steer ^ speed
    };
    #pragma pack(pop) // Restore previous packing alignment

    struct ConverterConfig
    {
        uint8_t rcSpeedPwmPin{};
        uint8_t rcSteerPwmPin{};
        std::array<HardwareSerial*, NUMBER_OF_SERIAL_PORTS> hwSerials{}; // [0] = speed, [1] = steer
    };

    struct InterruptData
    {
        uint8_t pin;
        volatile uint32_t pulseStart{0};
        volatile uint32_t pulseEnd{0};
        volatile uint32_t lastPulseDuration{NEUTRAL_PULSE_DURATION};
        static void IRAM_ATTR handleInterruptWrapper(void* ptr);
        void IRAM_ATTR        handleInterrupt();
    };

    PwmToSerialConverter(const ConverterConfig& config);

    void init();
    void update();

    private:
    int16_t pulseToCommand(uint32_t pulse_us);
    int16_t limitSlew(int16_t current, int16_t target, int16_t maxStep);
    bool serialSend(SerialCommand command);
    void serialReceive(uint8_t* data, size_t length); // Telemetry from boards
    SerialCommand createSerialCommand();

    static constexpr uint32_t MIN_PULSE_DURATION = 1000; // 1 millisecond
    static constexpr uint32_t MAX_PULSE_DURATION = 2000; // 2 milliseconds
    static constexpr uint32_t NEUTRAL_PULSE_DURATION = 1500; // 1.5 milliseconds
    static constexpr uint32_t RECOVERY_PERIOD_MS = 500; // 500 milliseconds
    static constexpr uint32_t DEAD_BAND = 20;
    static constexpr int32_t PULSE_DELTA_MAP_MIN = -500;
    static constexpr int32_t PULSE_DELTA_MAP_MAX = 500;
    static constexpr int32_t PULSE_DELTA_MAP_OUT_MIN = -1000;
    static constexpr int32_t PULSE_DELTA_MAP_OUT_MAX = 1000;
    static constexpr uint32_t SEND_PERIOD_MS = 20;

    ConverterConfig m_config{};
    InterruptData m_speedInterruptData{};
    InterruptData m_steerInterruptData{};
    uint32_t      m_speedPulseDuration{NEUTRAL_PULSE_DURATION};
    uint32_t      m_steerPulseDuration{NEUTRAL_PULSE_DURATION};
    uint32_t      m_lastSerialSendAttempt{0};
    int16_t       m_steerCommand{0};
    int16_t       m_speedCommand{0};
};