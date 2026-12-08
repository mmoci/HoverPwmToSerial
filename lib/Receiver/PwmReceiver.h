#pragma once

#include "ReceiverIf.h"

class PwmReceiver : public ReceiverIf
{
    friend class ReceiverFactory;

    public:
    struct PwmPins
    {
        uint8_t speed;
        uint8_t steer;
    };

    void init() override;
    ReceivedCommand getCommand() override;
    bool isStaleSpeed() const override;
    bool isStaleSteer() const override;

    protected:
    PwmReceiver(PwmPins pwmPins);
    PwmReceiver(const PwmReceiver&) noexcept = delete;
    PwmReceiver& operator=(const PwmReceiver&) noexcept = delete;
    PwmReceiver(PwmReceiver&&) noexcept = delete;
    PwmReceiver& operator=(PwmReceiver&&) noexcept = delete;

    private:
    int16_t pulseToCommand(uint32_t pulseDuration_us);

    struct InterruptData
    {
        uint8_t pin;
        volatile uint32_t pulseStart{0};
        volatile uint32_t pulseEnd{0};
        volatile uint32_t pulseDuration{0};
        portMUX_TYPE      mutex = portMUX_INITIALIZER_UNLOCKED;

        static void IRAM_ATTR handleInterruptWrapper(void* ptr);
        void IRAM_ATTR        handleInterrupt();
    };

    static constexpr uint32_t MIN_PULSE_DURATION_US     {1000}; // 1 millisecond
    static constexpr uint32_t NEUTRAL_PULSE_DURATION_US {1500}; // 1.5 milliseconds
    static constexpr uint32_t MAX_PULSE_DURATION_US     {2000}; // 2 milliseconds
    static constexpr uint32_t PULSE_DURATION_TOLERANCE  {100};  // Tolerance for pulse duration in microseconds
    static constexpr int32_t PULSE_OFFSET_MIN {-500};
    static constexpr int32_t PULSE_OFFSET_MAX {500};

    PwmPins         m_pwmPins{};
    InterruptData   m_speedInterrupt{};
    InterruptData   m_steerInterrupt{};
};