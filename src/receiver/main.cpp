#include <Arduino.h>
#include "Config.h"
#include "Converter.h"
#include "Logger.h"
#include "PwmGenerator.h"
#include "ReceiverFactory.h"

static constexpr char TAG[] {"MAIN"};

static PwmGenerator::Config pwmConfig{
    .speedPin = TEST_SPEED_PWM_PIN,
    .steerPin = TEST_STEER_PWM_PIN,
    .potSpeedPin = POT1_PIN,
    .potSteerPin = POT2_PIN
};
static PwmGenerator pwmGenerator{pwmConfig};

static ReceiverIf& receiver {ReceiverFactory::createReceiver()};
static Converter converter  {receiver, {&Serial0, &Serial1}};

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
