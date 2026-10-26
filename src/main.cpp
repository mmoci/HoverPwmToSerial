#include <Arduino.h>
#include "Config.h"
#include "PwmToSerialConverter.h"
#include "Logger.h"

#define TAG "MAIN"

const PwmToSerialConverter::ConverterConfig converterConfig{
    .rcSpeedPwmPin = RC_SPEED_PWM_PIN,
    .rcSteerPwmPin = RC_STEER_PWM_PIN,
    .hwSerials = {&Serial0, &Serial1}
};
static PwmToSerialConverter converter{converterConfig};

void setup() 
{
    Serial.begin(SERIAL_BAUD_RATE);
    LOG_INFO(TAG, "Setup started");
    converter.init();
}

void loop() 
{
    converter.update();
}