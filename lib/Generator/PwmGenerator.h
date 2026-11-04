#pragma once

#include <Arduino.h>
#include <algorithm>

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
    uint32_t potToPulseUs(uint32_t value);
    static constexpr uint32_t pulseUsToDuty(uint32_t pulseUs);
    void updatePwmSignal(uint8_t channel, uint8_t pin);

    static constexpr uint32_t PWM_FREQUENCY = 50; // in Hz
    static constexpr uint32_t PWM_RESOLUTION = 14; // in bits
    static constexpr uint8_t  PWM_CHANNEL_SPEED = 0;
    static constexpr uint8_t  PWM_CHANNEL_STEER = 1;
    static constexpr uint32_t MIN_PULSE_WIDTH_MICROSECONDS = 1000; // in microseconds
    static constexpr uint32_t DEFAULT_PULSE_WIDTH_MICROSECONDS = 1500; // in microseconds
    static constexpr uint32_t MAX_PULSE_WIDTH_MICROSECONDS = 2000; // in microseconds
    static constexpr uint32_t PWM_PERIOD_MICROSECONDS = 1000000 / PWM_FREQUENCY; // in microseconds
    static constexpr uint32_t PWM_MAX_VALUE = (1u << PWM_RESOLUTION) - 1; // 16383
    static constexpr uint32_t ADC_MAX_VALUE = 4095; // 12-bit ADC maximum value

    Config m_config{};

};
#else
// dummy implementation for non-bench test builds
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

    PwmGenerator(const Config& config) {}
    void init() {}
    void update() {}
};
#endif // BENCH_TEST