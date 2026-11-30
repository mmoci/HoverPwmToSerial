#pragma once

class EspNowTransmitter
{
    public:
    struct Config
    {

    };

    EspNowTransmitter(Config config) : m_config{config}
    {} 

    void init();
    void update();

    private:
    Config m_config{};
};