#include "PwmReceiver.h"
#include "EspNowProtocol.h"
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

    m_speedInterrupt.pulseStart = micros();
    m_speedInterrupt.pulseEnd   = micros();
    m_steerInterrupt.pulseStart = micros();
    m_steerInterrupt.pulseEnd   = micros();

    attachInterruptArg(digitalPinToInterrupt(m_speedInterrupt.pin), PwmReceiver::InterruptData::handleInterruptWrapper, &m_speedInterrupt, CHANGE);
    attachInterruptArg(digitalPinToInterrupt(m_steerInterrupt.pin), PwmReceiver::InterruptData::handleInterruptWrapper, &m_steerInterrupt, CHANGE);
}

ReceivedCommand PwmReceiver::getCommand()
{
    ReceivedCommand receivedCommand{};
    uint32_t speedPulseDuration_us{};
    uint32_t steerPulseDuration_us{};

    portENTER_CRITICAL(&m_speedInterrupt.mutex);
    speedPulseDuration_us = m_speedInterrupt.pulseDuration;
    portEXIT_CRITICAL(&m_speedInterrupt.mutex);

    portENTER_CRITICAL(&m_steerInterrupt.mutex);
    steerPulseDuration_us = m_steerInterrupt.pulseDuration;
    portEXIT_CRITICAL(&m_steerInterrupt.mutex);

    receivedCommand.speed = pulseToCommand(speedPulseDuration_us);
    receivedCommand.steer = pulseToCommand(steerPulseDuration_us);
    return receivedCommand;
}

bool PwmReceiver::isStaleSpeed() const
{
    const uint32_t currentTime_us {micros()};
    uint32_t pulseEnd_us{};

    portENTER_CRITICAL(&m_speedInterrupt.mutex);
    pulseEnd_us = m_speedInterrupt.pulseEnd;
    portEXIT_CRITICAL(&m_speedInterrupt.mutex);

    const uint32_t speedLastUpdate_us {currentTime_us - pulseEnd_us};

    return speedLastUpdate_us > (EspNowProtocol::STALE_TMO_MS * 1000UL);
}

bool PwmReceiver::isStaleSteer() const
{
    const uint32_t currentTime_us {micros()};
    uint32_t pulseEnd_us{};

    portENTER_CRITICAL(&m_steerInterrupt.mutex);
    pulseEnd_us = m_steerInterrupt.pulseEnd;
    portEXIT_CRITICAL(&m_steerInterrupt.mutex);

    const uint32_t steerLastUpdate_us {currentTime_us - pulseEnd_us};

    return steerLastUpdate_us > (EspNowProtocol::STALE_TMO_MS * 1000UL);
}

void IRAM_ATTR PwmReceiver::InterruptData::handleInterruptWrapper(void* ptr)
{
    static_cast<InterruptData*>(ptr)->handleInterrupt();
}

void IRAM_ATTR PwmReceiver::InterruptData::handleInterrupt()
{
    auto currentTime = micros();
    if(fastGpioRead(pin))
    {
        pulseStart = currentTime;
    }
    else
    {
        auto currentPulseDuration = currentTime - pulseStart;
        const uint32_t minPulseDuration = MIN_PULSE_DURATION_US - PULSE_DURATION_TOLERANCE;
        const uint32_t maxPulseDuration = MAX_PULSE_DURATION_US + PULSE_DURATION_TOLERANCE;
        if(currentPulseDuration >= minPulseDuration && currentPulseDuration <= maxPulseDuration)
        {
            portENTER_CRITICAL_ISR(&mutex);
            pulseEnd = currentTime;
            pulseDuration = currentPulseDuration;
            portEXIT_CRITICAL_ISR(&mutex);
        }
    }
}

int16_t PwmReceiver::pulseToCommand(uint32_t pulseDuration_us)
{
    int32_t pulseOffset_us = pulseDuration_us - NEUTRAL_PULSE_DURATION_US;
    pulseOffset_us = std::clamp(pulseOffset_us, PULSE_OFFSET_MIN, PULSE_OFFSET_MAX);
    
    int32_t command {map(pulseOffset_us, PULSE_OFFSET_MIN, PULSE_OFFSET_MAX, EspNowProtocol::COMMAND_MIN, EspNowProtocol::COMMAND_MAX)};
    command = std::clamp(static_cast<int16_t>(command), EspNowProtocol::COMMAND_MIN, EspNowProtocol::COMMAND_MAX);

    LOG_DEBUG(TAG, "Pulse pulseDuration_us: %lu converted to command: %d", pulseDuration_us, command);
    
    if (std::abs(command) < EspNowProtocol::DEAD_BAND)
    {
        LOG_DEBUG(TAG, "Command within dead band: %d, pulse_us: %lu", command, pulseDuration_us);
        return 0;
    }

    // Remap command outside the dead band to the full command range
    if(command > 0)
        command = map(command, EspNowProtocol::DEAD_BAND, EspNowProtocol::COMMAND_MAX, 0, EspNowProtocol::COMMAND_MAX);
    if(command < 0)
        command = map(command, -EspNowProtocol::DEAD_BAND, EspNowProtocol::COMMAND_MIN, 0, EspNowProtocol::COMMAND_MIN);

    return static_cast<int16_t>(command);
}