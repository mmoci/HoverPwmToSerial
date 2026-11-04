#include "soc/gpio_reg.h"
#include "Config.h"
#include "PwmToSerialConverter.h"
#include "Logger.h"
#define TAG "PWM"

namespace
{
    static inline bool IRAM_ATTR fastGpioRead(uint8_t pin)
    {
        return (((REG_READ(GPIO_IN_REG) >> pin) & 0x1U) != 0);
    }
}

PwmToSerialConverter::PwmToSerialConverter(const ConverterConfig& config)
    : m_config{config}
{}

void PwmToSerialConverter::init()
{
    LOG_INFO(TAG, "Initializing PwmToSerialConverter");
    pinMode(m_config.rcSpeedPwmPin, INPUT);
    pinMode(m_config.rcSteerPwmPin, INPUT);

    for (size_t i = 0; i < m_config.hwSerials.size(); ++i) 
        m_config.hwSerials[i]->begin(SERIAL_BAUD_RATE, SERIAL_8N1, UART_RX_TX_PINS[i].first, UART_RX_TX_PINS[i].second);

    m_speedInterruptData.pin = m_config.rcSpeedPwmPin;
    m_steerInterruptData.pin = m_config.rcSteerPwmPin;
    m_speedInterruptData.lastPulseDuration = NEUTRAL_PULSE_DURATION;
    m_steerInterruptData.lastPulseDuration = NEUTRAL_PULSE_DURATION;

    attachInterruptArg(digitalPinToInterrupt(m_config.rcSpeedPwmPin), PwmToSerialConverter::InterruptData::handleInterruptWrapper, &m_speedInterruptData, CHANGE);
    attachInterruptArg(digitalPinToInterrupt(m_config.rcSteerPwmPin), PwmToSerialConverter::InterruptData::handleInterruptWrapper, &m_steerInterruptData, CHANGE);
}

void PwmToSerialConverter::update()
{
    unsigned long currentTime = micros();
    if(currentTime - m_lastSerialSendAttempt < SEND_PERIOD_MS * 1000)
    {
        delay(1); // Small delay to yield CPU before next check
        return;
    }

    m_lastSerialSendAttempt = currentTime;

    uint32_t speedPulseEnd {m_speedInterruptData.pulseEnd};
    uint32_t steerPulseEnd {m_steerInterruptData.pulseEnd};
    currentTime = micros();

    // Check if the last pulse ended too long ago and reset to neutral if necessary
    bool staleSpeed{currentTime - speedPulseEnd > RECOVERY_PERIOD_MS * 1000};
    bool staleSteer{currentTime - steerPulseEnd > RECOVERY_PERIOD_MS * 1000};

    if(staleSpeed)
    {
        LOG_DEBUG(TAG, "Recovery period exceeded for speed, resetting to neutral, speedPulseDuration: %lu", 
                m_speedInterruptData.lastPulseDuration);
        m_speedPulseDuration = NEUTRAL_PULSE_DURATION;
    }
    else
        m_speedPulseDuration = m_speedInterruptData.lastPulseDuration;

    if(staleSteer)
    {
        LOG_DEBUG(TAG, "Recovery period exceeded for steer, resetting to neutral, steerPulseDuration: %lu", 
                m_steerInterruptData.lastPulseDuration);
        m_steerPulseDuration = NEUTRAL_PULSE_DURATION;
    }
    else
        m_steerPulseDuration = m_steerInterruptData.lastPulseDuration;

    serialSend(createSerialCommand());
}

void IRAM_ATTR PwmToSerialConverter::InterruptData::handleInterruptWrapper(void* ptr)
{
    static_cast<InterruptData*>(ptr)->handleInterrupt();
}

void IRAM_ATTR PwmToSerialConverter::InterruptData::handleInterrupt()
{
    uint32_t currentTime = micros();
    if (fastGpioRead(pin) == HIGH) 
    {
        pulseStart = currentTime;
    } 
    else 
    {
        auto currentPulseEnd = currentTime;
        auto currentPulseDuration = currentPulseEnd - pulseStart;
        if(currentPulseDuration >= MIN_PULSE_DURATION && currentPulseDuration <= MAX_PULSE_DURATION)
        {
            pulseEnd = currentPulseEnd;
            lastPulseDuration = currentPulseDuration;
        }
    }
}

int16_t PwmToSerialConverter::pulseToCommand(uint32_t pulse_us)
{
    int32_t pulseDelta = static_cast<int32_t>(pulse_us - NEUTRAL_PULSE_DURATION);
    pulseDelta = map(pulseDelta, PULSE_DELTA_MAP_MIN, PULSE_DELTA_MAP_MAX, PULSE_DELTA_MAP_OUT_MIN, PULSE_DELTA_MAP_OUT_MAX);
    pulseDelta = std::clamp(pulseDelta, PULSE_DELTA_MAP_OUT_MIN, PULSE_DELTA_MAP_OUT_MAX);
    LOG_DEBUG(TAG, "Pulse pulse_us: %lu converted to pulse delta after clamping: %d", pulse_us, pulseDelta);
    if (std::abs(pulseDelta) < DEAD_BAND)
    {
        LOG_DEBUG(TAG, "Pulse delta within dead band: %d, pulse_us: %lu", pulseDelta, pulse_us);
        return 0;
    }
    return static_cast<int16_t>(pulseDelta);
}

int16_t PwmToSerialConverter::limitSlew(int16_t current, int16_t target, int16_t maxStep)
{
    return std::clamp(target, static_cast<int16_t>(current - maxStep), static_cast<int16_t>(current + maxStep));
}

PwmToSerialConverter::SerialCommand PwmToSerialConverter::createSerialCommand()
{
    auto steerCommand = limitSlew(m_steerCommand, pulseToCommand(m_steerPulseDuration), 50);
    m_steerCommand = steerCommand;
    auto speedCommand = limitSlew(m_speedCommand, pulseToCommand(m_speedPulseDuration), 50);
    m_speedCommand = speedCommand;

    SerialCommand command{};
    command.start = 0xABCD;
    command.steer = steerCommand;
    command.speed = speedCommand;
    command.checksum = command.start ^ command.steer ^ command.speed;
    LOG_DEBUG(TAG, "Created serial command: steer=%d, speed=%d, checksum=%d", command.steer, command.speed, command.checksum);
    return command;
}

bool PwmToSerialConverter::serialSend(SerialCommand command)
{
    bool isWriteOk {true};
    for (size_t i = 0; i < m_config.hwSerials.size(); ++i) 
    {
        const auto& serial {m_config.hwSerials[i]};
        auto writtent      {serial->write(reinterpret_cast<uint8_t*>(&command), sizeof(command))};

        isWriteOk = isWriteOk && (writtent == sizeof(command));
        // Flush not needed due to periodic sending of commands
    }
    
    if (!isWriteOk)
        LOG_ERROR(TAG, "Failed to send serial write for command: steer=%d, speed=%d, checksum=%d", command.steer, command.speed, command.checksum);
    else
        LOG_DEBUG(TAG, "Successfully sent serial command: steer=%d, speed=%d, checksum=%d", command.steer, command.speed, command.checksum);

    return isWriteOk;
}