#pragma once

#include <Arduino.h>

struct ReceivedCommand
{
    int16_t speed{};
    int16_t steer{};
};

class ReceiverIf
{
    public:
    virtual ~ReceiverIf() = default;
    virtual void init() = 0;
    virtual ReceivedCommand getCommand() = 0;
    virtual bool isStaleSpeed() const = 0;
    virtual bool isStaleSteer() const = 0;

    protected:
    static constexpr uint32_t STALE_TMO_MS {200};
};