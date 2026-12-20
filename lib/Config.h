#pragma once
#include <array>
#include <utility>
#include "Joystick.h"

/**
 * Configuration header for ESP32 and ESP_PLATFORM targets.
 * Function	Pin	Notes
 *  UART1 TX → Board 1 RX	                    GPIO4	
 *  UART2 TX → Board 2 RX	                    GPIO6	
 *  RC speed PWM input	                        GPIO10	interrupt-capable, no ADC needed here
 *  RC steer PWM input	                        GPIO20	same
 *  Pot 1 (simulated speed)	                    GPIO0	ADC1_CH0
 *  Pot 2 (simulated steer)	                    GPIO1	ADC1_CH1
 *  Test PWM output 1 (simulated speed signal)	GPIO3	jumper to GPIO10 when testing
 *  Test PWM output 2 (simulated steer signal)	GPIO5	jumper to GPIO20 when testing
 *  Spare / future telemetry RX from Board 1	GPIO7	add later if you want feedback
 *  Spare / future telemetry RX from Board 2	GPIO21	add later if you want feedback
 *  Avoid entirely	GPIO2, GPIO8, GPIO9	strapping / LED / BOOT button
 */
 #if defined(ESP32) || defined(ESP_PLATFORM)
    #if CONFIG_IDF_TARGET_ESP32C3
        static constexpr uint8_t NUMBER_OF_SERIAL_PORTS = 2;
        static constexpr uint32_t SERIAL_BAUD_RATE = 115200;

        #ifdef BENCH_TEST
        static constexpr std::array<std::pair<uint8_t, uint8_t>, NUMBER_OF_SERIAL_PORTS> UART_RX_TX_PINS = {{{7, 4}, {21, 6}}}; // [0] = UART1_RX_PIN/UART1_TX_PIN, [1] = UART2_RX_PIN/UART2_TX_PIN
        #else
        static constexpr std::array<std::pair<uint8_t, uint8_t>, NUMBER_OF_SERIAL_PORTS> UART_RX_TX_PINS = {{{3, 4}, {5, 6}}}; // [0] = UART1_RX_PIN/UART1_TX_PIN, [1] = UART2_RX_PIN/UART2_TX_PIN
        #endif

        #ifdef RECEIVER_PWM
        static constexpr uint8_t RC_SPEED_PWM_PIN = 10;
        static constexpr uint8_t RC_STEER_PWM_PIN = 20;
        #endif
        
        static constexpr uint8_t TEST_SPEED_PWM_PIN = 3;
        static constexpr uint8_t TEST_STEER_PWM_PIN = 5;
        static constexpr uint8_t POT1_PIN = 0;
        static constexpr uint8_t POT2_PIN = 1;
        static constexpr uint32_t POT1_RESISTOR = 100000; // in ohms
        static constexpr uint32_t POT2_RESISTOR = 100000; // in ohms

        static constexpr uint8_t CALIBRATION_LED_PIN = 2;

        #ifdef TRANSMITTER_ESPNOW
        static constexpr Joystick::Pins JOYSTICK_PINS = {
            .xPin = A0,
            .yPin = A1,
            .buttonPin = 10
        };
        #endif
    #endif
 #endif

static constexpr std::array<std::array<uint8_t, 6>, 2> RECEIVER_MACS{{
    {0xA4, 0xF0, 0x0F, 0x5A, 0x7B, 0x54},
    {0xA4, 0xF0, 0x0F, 0x5A, 0x7B, 0x54}
}};

static constexpr std::array<std::array<uint8_t, 6>, 2> TRANSMITTER_MACS{{
    {0xA4, 0xF0, 0x0F, 0x5A, 0x7B, 0x54},
    {0xA4, 0xF0, 0x0F, 0x5A, 0x7B, 0x54}
}};