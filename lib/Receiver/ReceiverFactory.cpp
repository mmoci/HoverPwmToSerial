#include "ReceiverFactory.h"
#include "Config.h"
#include "PwmReceiver.h"
#include "EspNowReceiver.h"

ReceiverIf& ReceiverFactory::createReceiver()
{
#if defined(RECEIVER_ESPNOW) && defined(RECEIVER_PWM)
#error "Define exactly one receiver type: RECEIVER_ESPNOW or RECEIVER_PWM"
#elif !defined(RECEIVER_ESPNOW) && !defined(RECEIVER_PWM)
#error "No receiver type selected. Define RECEIVER_ESPNOW or RECEIVER_PWM"
#endif

#if defined(RECEIVER_ESPNOW)
    static EspNowReceiver receiver{};
#else
    static PwmReceiver receiver{{RC_SPEED_PWM_PIN, RC_STEER_PWM_PIN}};
#endif

    return receiver;
}