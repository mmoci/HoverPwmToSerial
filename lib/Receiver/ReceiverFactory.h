#pragma once

#include "ReceiverIf.h"

class ReceiverFactory
{
    public:
    static ReceiverIf& createReceiver();
};