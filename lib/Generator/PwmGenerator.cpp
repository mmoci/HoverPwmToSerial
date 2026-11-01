#include "PwmGenerator.h"

#ifdef BENCH_TEST
PwmGenerator::PwmGenerator(const Config& config)
    : m_config(config)
{}

void PwmGenerator::init()
{
    ledcSetup(PWM_CHANNEL_SPEED, PWM_FREQUENCY, PWM_RESOLUTION);
    ledcSetup(PWM_CHANNEL_STEER, PWM_FREQUENCY, PWM_RESOLUTION);
    ledcAttachPin(m_config.speedPin, PWM_CHANNEL_SPEED);
    ledcAttachPin(m_config.steerPin, PWM_CHANNEL_STEER);
    ledcWrite(PWM_CHANNEL_SPEED, pulseUsToDuty(DEFAULT_PULSE_WIDTH_MICROSECONDS));
    ledcWrite(PWM_CHANNEL_STEER, pulseUsToDuty(DEFAULT_PULSE_WIDTH_MICROSECONDS));
}

void PwmGenerator::update()
{
    updatePwmSignal(PWM_CHANNEL_SPEED, m_config.potSpeedPin);
    updatePwmSignal(PWM_CHANNEL_STEER, m_config.potSteerPin);
}

uint32_t PwmGenerator::potToPulseUs(uint32_t value)
{
    value = std::clamp<uint32_t>(value, 0u, ADC_MAX_VALUE);
    return map(value, 0, ADC_MAX_VALUE, MIN_PULSE_WIDTH_MICROSECONDS, MAX_PULSE_WIDTH_MICROSECONDS);
}

constexpr uint32_t PwmGenerator::pulseUsToDuty(uint32_t pulseUs)
{
    pulseUs = std::clamp(pulseUs, MIN_PULSE_WIDTH_MICROSECONDS, MAX_PULSE_WIDTH_MICROSECONDS);
    return pulseUs * PWM_MAX_VALUE / PWM_PERIOD_MICROSECONDS;
}

void PwmGenerator::updatePwmSignal(uint8_t channel, uint8_t pin)
{
    // Compile-time checks for pulseUsToDuty function
    static_assert(pulseUsToDuty(1000) == 819);
    static_assert(pulseUsToDuty(1500) == 1228);
    static_assert(pulseUsToDuty(2000) == 1638);

    // Update PWM signal based on potentiometer reading
    uint32_t potValue = analogRead(pin);
    uint32_t pulseDuration = potToPulseUs(potValue);

    ledcWrite(channel, pulseUsToDuty(pulseDuration));
}
#endif // BENCH_TEST