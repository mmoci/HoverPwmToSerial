#pragma once

#include <Arduino.h>

#ifdef BENCH_TEST
class PwmGenerator
{
    public:
    struct Config
    {
        uint8_t speedPin{};
        uint8_t steerPin{};
        uint8_t potSpeedPin{};
        uint8_t potSteerPin{};
    };

    PwmGenerator(const Config& config);
    void init();
    void update();

    private:
    uint32_t readPotentiometer();
    void updatePwmSignal();

    static constexpr uint32_t PWM_FREQUENCY = 50; // in Hz
    static constexpr uint32_t PWM_RESOLUTION = 14; // in bits
    static constexpr uint32_t PWM_PERIOD_MICROSECONDS = 15000 / PWM_FREQUENCY; // 15 milliseconds for 50 Hz
    static constexpr uint32_t MIN_PULSE_WIDTH_MICROSECONDS = 10000; // 10 milliseconds
    static constexpr uint32_t MAX_PULSE_WIDTH_MICROSECONDS = 20000; // 20 milliseconds

    Config m_config{};

};
#else
// dummy implementation for non-bench test builds
#endif // BENCH_TEST