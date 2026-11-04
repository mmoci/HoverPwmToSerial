#include <Arduino.h>
#include "Config.h"
#include "PwmToSerialConverter.h"
#include "Logger.h"
#include "PwmGenerator.h"
#define TAG "MAIN"

static PwmGenerator::Config pwmConfig{
    .speedPin = TEST_SPEED_PWM_PIN,
    .steerPin = TEST_STEER_PWM_PIN,
    .potSpeedPin = POT1_PIN,
    .potSteerPin = POT2_PIN
};
static PwmGenerator pwmGenerator{pwmConfig};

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
    pwmGenerator.init();
    converter.init();
}

void loop() 
{
    pwmGenerator.update();
    converter.update();
}