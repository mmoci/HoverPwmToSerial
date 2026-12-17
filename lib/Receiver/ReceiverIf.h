#pragma once

#include <Arduino.h>

struct Command
{
    int16_t speed{};
    int16_t steer{};
};

class ReceiverIf
{
    public:
    virtual ~ReceiverIf() = default;
    virtual void init() = 0;
    virtual Command getCommand() = 0;
    virtual bool isStaleSpeed() const = 0;
    virtual bool isStaleSteer() const = 0;
};