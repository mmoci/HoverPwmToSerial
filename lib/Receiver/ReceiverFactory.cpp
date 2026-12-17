#include "ReceiverFactory.h"
#include "Config.h"
#include "PwmReceiver.h"
#include "EspNowReceiver.h"

ReceiverIf& ReceiverFactory::createReceiver()
{
    #if defined(RECEIVER_ESPNOW) && defined(RECEIVER_PWM)
    #error "Define exactly one receiver type: RECEIVER_ESPNOW or RECEIVER_PWM"
    #endif

    #if defined(RECEIVER_ESPNOW)
    static EspNowReceiver receiver{};
    #elif defined(RECEIVER_PWM)
    static PwmReceiver receiver{{RC_SPEED_PWM_PIN, RC_STEER_PWM_PIN}};
    #endif

    return receiver;
}