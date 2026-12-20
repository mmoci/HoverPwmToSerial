#pragma once

#include <esp_now.h>
#include "Joystick.h"
#include "EspNowProtocol.h"
#include "Utility.h"

using EspNowPacket = EspNowProtocol::EspNowPacket;

struct Command
{
    int16_t speed{};
    int16_t steer{};
};

class EspNowTransmitter
{
    public:
    struct Config
    {
        Joystick::Pins joystickPins;
        uint8_t calibrationLedPin;
        std::vector<std::array<uint8_t, 6>> receiverMacs;
        // Add any additional configuration parameters here if needed
    };

    struct SendStatus
    {
        uint8_t mac_addr[ESP_NOW_ETH_ALEN];
        esp_now_send_status_t status;
    };

    struct AxisCalibration
    {
        int min;
        int center;
        int max;
        bool inverted;
    };

    EspNowTransmitter(Config config); 

    void init();
    void update();

    private:
    // ESP-NOW send callback for handling send status of messages and peers registration
    static void IRAM_ATTR onEspNowSend(const uint8_t *mac_addr, esp_now_send_status_t status);
    void handleEspNowSendStatus(const uint8_t *mac_addr, esp_now_send_status_t status);
    Command convertToCommand(const std::pair<int, int>& joystickValues);
    EspNowPacket createEspNowMessage(const Command& command);
    bool sendEspNowMessageToPeer(const uint8_t *mac_addr, const EspNowPacket& message);
    bool sendEspNowMessageAllPeers(const EspNowPacket& message);
    bool registerPeers(const std::vector<std::array<uint8_t, 6>>& receiverMacs, uint8_t channel, bool encrypt);
    void printSendStatus();

    // Joystick calibration
    bool loadJoystickCalibrationFromNvs();
    bool verifyJoystickNeutral(int centerPosition);
    bool verifyJoystickExtremes(std::pair<int, int> minMaxPair);
    void saveJoystickCalibrationToNvs();
    void defaultJoystickCalibration();
    void calibrateJoystick();
    bool calibrateJoystickNeutral();
    bool calibrateJoystickExtremes();

    // Joystick button handling
    void onButtonPressed(Joystick::ButtonState state);
    
    // ADC and calibration constants
    static constexpr int      ADC_RESOLUTION            {12}; // 12-bit ADC resolution (0-4095)
    static constexpr int      ADC_MAX_VALUE             {(1 << ADC_RESOLUTION) - 1}; // Maximum ADC value (4095 for 12-bit)
    static constexpr uint32_t SEND_PERIOD_MS            {20};
    static constexpr int      NR_OF_CALIBRATION_SAMPLES {100};
    static constexpr bool     AXIS_INVERTED             {false};

    // Member variables for configuration, joystick, calibration, and ESP-NOW status
    Config           m_config;
    Joystick         m_joystick;
    AxisCalibration  m_joystickXAxisCalib;
    AxisCalibration  m_joystickYAxisCalib;
    uint16_t         m_messageCnt;
    uint32_t         m_lastUpdate_ms;
    bool             m_isInitialized;
    bool             m_isCalibrating;
    portMUX_TYPE     m_mutex;
    CircularBuffer<SendStatus, 10>   m_sendStatusBuffer;
    inline static EspNowTransmitter* s_instance;
};