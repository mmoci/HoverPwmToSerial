#include "PwmReceiver.h"
#include "Logger.h"
#include "soc/gpio_reg.h"

static constexpr const char* TAG {"PwmReceiver"};

namespace
{
    bool IRAM_ATTR fastGpioRead(uint8_t pin)
    {
        return (((REG_READ(GPIO_IN_REG) >> pin) & 0x1U) != 0);
    }
}

PwmReceiver::PwmReceiver(PwmPins pwmPins) : m_pwmPins{pwmPins}
{}

void PwmReceiver::init()
{
    LOG_INFO(TAG, "Initializing PwmReceiver");
    pinMode(m_pwmPins.speed, INPUT);
    pinMode(m_pwmPins.steer, INPUT);

    m_speedInterrupt.pin = m_pwmPins.speed;
    m_steerInterrupt.pin = m_pwmPins.steer;

    m_speedInterrupt.pulseDuration = NEUTRAL_PULSE_DURATION_US;
    m_steerInterrupt.pulseDuration = NEUTRAL_PULSE_DURATION_US;

    attachInterruptArg(digitalPinToInterrupt(m_speedInterrupt.pin), PwmReceiver::InterruptData::handleInterruptWrapper, &m_speedInterrupt, CHANGE);
    attachInterruptArg(digitalPinToInterrupt(m_steerInterrupt.pin), PwmReceiver::InterruptData::handleInterruptWrapper, &m_steerInterrupt, CHANGE);
}

ReceivedCommand PwmReceiver::getCommand()
{
    ReceivedCommand receivedCommand{};
    receivedCommand.speed = pulseToCommand(m_speedInterrupt.pulseDuration);
    receivedCommand.steer = pulseToCommand(m_steerInterrupt.pulseDuration);
    return receivedCommand;
}

bool PwmReceiver::isStaleSpeed() const
{
    auto currentTime_us {micros()};
    auto speedLastUpdate_us {currentTime_us - m_speedInterrupt.pulseEnd};

    return speedLastUpdate_us > (STALE_TMO_MS * 1000UL);
}

bool PwmReceiver::isStaleSteer() const
{
    auto currentTime_us {micros()};
    auto steerLastUpdate_us {currentTime_us - m_steerInterrupt.pulseEnd};

    return steerLastUpdate_us > (STALE_TMO_MS * 1000UL);
}

void IRAM_ATTR PwmReceiver::InterruptData::handleInterruptWrapper(void* ptr)
{
    static_cast<InterruptData*>(ptr)->handleInterrupt();
}

void IRAM_ATTR PwmReceiver::InterruptData::handleInterrupt()
{
    auto currentTime = micros();
    if(fastGpioRead(pin)) // Would it be good to check (currentTime - pulseStart >= 1/50Hz)?
    {
        pulseStart = currentTime;
    }
    else
    {
        auto currentPulseDuration = currentTime - pulseStart;
        if(currentPulseDuration >= MIN_PULSE_DURATION_US && currentPulseDuration <= MAX_PULSE_DURATION_US)
        {
            pulseEnd = currentTime;
            pulseDuration = currentPulseDuration;
        }
    }
}

int16_t PwmReceiver::pulseToCommand(uint32_t pulseDuration_us)
{
    int32_t pulseOffset_us = pulseDuration_us - NEUTRAL_PULSE_DURATION_US;
    int32_t command {map(pulseOffset_us, PULSE_OFFSET_MIN, PULSE_OFFSET_MAX, COMMAND_MIN, COMMAND_MAX)};
    command = std::clamp(command, COMMAND_MIN, COMMAND_MAX);

    LOG_DEBUG(TAG, "Pulse pulseDuration_us: %lu converted to command: %d", pulseDuration_us, command);
    
    if (std::abs(command) < DEAD_BAND)
    {
        LOG_DEBUG(TAG, "Command within dead band: %d, pulse_us: %lu", command, pulseDuration_us);
        return 0;
    }
    return static_cast<int16_t>(command);
}