#include "Joystick.h"

static constexpr char TAG[] {"Joystick"};

Joystick::Joystick(Pins pins) : m_pins{pins}, m_xValue{0}, m_yValue{0}, 
                                m_buttonPressStartTime{0}, m_buttonPressDuration{0}, 
                                m_buttonPressed{false}, m_buttonPressStarted{false}
{}

void Joystick::init()
{
    m_mutex = portMUX_INITIALIZER_UNLOCKED;
    
    pinMode(m_pins.xPin, INPUT);
    pinMode(m_pins.yPin, INPUT);
    pinMode(m_pins.buttonPin, INPUT_PULLUP);

    attachInterruptArg(digitalPinToInterrupt(m_pins.buttonPin), Joystick::handleButtonInterruptWrapper, this, CHANGE);
}

void Joystick::update()
{
    m_xValue = analogRead(m_pins.xPin);
    m_yValue = analogRead(m_pins.yPin);

    portENTER_CRITICAL(&m_mutex);
    auto buttonPressed = m_buttonPressed;
    auto buttonPressDuration = m_buttonPressDuration;
    m_buttonPressed = false;
    portEXIT_CRITICAL(&m_mutex);
    
    if(buttonPressed)
    {
        ButtonState state = buttonPressDuration > LONG_PRESS_TIME ? ButtonState::LongPressed : ButtonState::ShortPressed;
        for(auto& onButtonPressCb : m_onButtonPressCbs)
            onButtonPressCb(state);
    }
}

std::pair<int, int> Joystick::getPosition() const
{
    return {m_xValue, m_yValue};
}

void Joystick::registerButtonCallback(ButtonPressCallback callback)
{
    m_onButtonPressCbs.push_back(callback);
}

void IRAM_ATTR Joystick::handleButtonInterruptWrapper(void* arg)
{
    static_cast<Joystick*>(arg)->handleButtonInterrupt();
}

void IRAM_ATTR Joystick::handleButtonInterrupt()
{
    // Read the button state
    auto currentTime = micros();
    auto buttonValue = digitalRead(m_pins.buttonPin);

    if(buttonValue == LOW && currentTime - m_buttonPressStartTime > DEBOUNCE_TIME) // Button pressed
    {
        portENTER_CRITICAL_ISR(&m_mutex);
        m_buttonPressStartTime = currentTime;
        m_buttonPressStarted = true;
        portEXIT_CRITICAL_ISR(&m_mutex);
    }
    else if(buttonValue == HIGH && m_buttonPressStarted && static_cast<long>(currentTime - m_buttonPressStartTime) > DEBOUNCE_TIME) // Button released & duration exceeded
    {
        portENTER_CRITICAL_ISR(&m_mutex);
        m_buttonPressDuration = currentTime - m_buttonPressStartTime;
        m_buttonPressed = true;
        m_buttonPressStarted = false;
        portEXIT_CRITICAL_ISR(&m_mutex);
    }
}

std::string_view Joystick::toString(ButtonState state) const
{
    switch(state)
    {
        case ButtonState::ShortPressed: return "ShortPressed";
        case ButtonState::LongPressed:  return "LongPressed";
    }
    return "Unknown";
}

