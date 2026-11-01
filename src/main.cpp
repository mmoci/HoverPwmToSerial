#include <Arduino.h>
#include "Config.h"
#include "PwmToSerialConverter.h"
#include "Logger.h"

#define TAG "MAIN"

#ifdef BENCH_TEST
#include "PwmGenerator.h"
static PwmGenerator::Config pwmConfig{
    .speedPin = TEST_SPEED_PWM_PIN,
    .steerPin = TEST_STEER_PWM_PIN,
    .potSpeedPin = POT1_PIN,
    .potSteerPin = POT2_PIN
};
static PwmGenerator pwmGenerator{pwmConfig};
#endif // BENCH_TEST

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
    
    #ifdef BENCH_TEST
    pwmGenerator.init();
    #endif // BENCH_TEST

    converter.init();
}

void loop() 
{
    #ifdef BENCH_TEST
    pwmGenerator.update();
    #endif // BENCH_TEST

    converter.update();
}