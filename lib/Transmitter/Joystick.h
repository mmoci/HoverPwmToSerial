#pragma once

#include <Arduino.h>
#include <functional>
#include <vector>

class Joystick 
{
    public:
    struct Pins
    {
        uint8_t xPin;
        uint8_t yPin;
        uint8_t buttonPin;
    };

    enum class ButtonState
    {
        ShortPressed,
        LongPressed
    };

    using ButtonPressCallback = std::function<void(ButtonState)>;

    Joystick(Pins pins = {});

    void init();
    void update();
    std::pair<int, int> getPosition() const;
    void registerButtonCallback(ButtonPressCallback callback);
    std::string_view toString(ButtonState state) const;
    
    private:
    static void IRAM_ATTR handleButtonInterruptWrapper(void* arg);
    void IRAM_ATTR handleButtonInterrupt();

    int m_xValue;
    int m_yValue;
    Pins m_pins;
    std::vector<ButtonPressCallback> m_onButtonPressCbs;
    volatile unsigned long m_buttonPressStartTime;
    volatile unsigned long m_buttonPressDuration;
    volatile bool m_buttonPressed;
    volatile bool m_buttonPressStarted;
    portMUX_TYPE m_mutex;

    static constexpr unsigned long DEBOUNCE_TIME   {30000}; // 30ms debounce time for button press
    static constexpr unsigned long LONG_PRESS_TIME {1000000}; // 1s long press time for button press
    
};