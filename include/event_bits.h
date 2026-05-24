#ifndef EVENT_BITS_H
#define EVENT_BITS_H

#include "FreeRTOS.h"
#include "event_groups.h"

#define THERMAL_ALERT_BIT           ( ( EventBits_t ) ( 1U << 0U ) )
#define BATTERY_ALERT_BIT           ( ( EventBits_t ) ( 1U << 1U ) )
#define COMMUNICATION_ALERT_BIT     ( ( EventBits_t ) ( 1U << 2U ) )
#define CPU_ALERT_BIT               ( ( EventBits_t ) ( 1U << 3U ) )
#define MEMORY_ALERT_BIT            ( ( EventBits_t ) ( 1U << 4U ) )
#define RADIATION_ALERT_BIT         ( ( EventBits_t ) ( 1U << 5U ) )

#define ALL_ALERT_BITS              ( THERMAL_ALERT_BIT |        \
                                      BATTERY_ALERT_BIT |        \
                                      COMMUNICATION_ALERT_BIT |  \
                                      CPU_ALERT_BIT |            \
                                      MEMORY_ALERT_BIT |         \
                                      RADIATION_ALERT_BIT )

#endif /* EVENT_BITS_H */
