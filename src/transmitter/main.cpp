#include <Arduino.h>
#include "EspNowTransmitter.h"
#include "Config.h"
#include <array>
#include <vector>

static constexpr char TAG[] {"MAIN"};

std::vector<std::array<uint8_t, 6>> receiverMacs{RECEIVER_MACS.begin(), RECEIVER_MACS.end()};
EspNowTransmitter::Config config{.joystickPins = JOYSTICK_PINS, .calibrationLedPin = CALIBRATION_LED_PIN, .receiverMacs = std::move(receiverMacs)};
EspNowTransmitter transmitter{config};

void setup()
{
    transmitter.init();
}


void loop()
{
    transmitter.update();
}
