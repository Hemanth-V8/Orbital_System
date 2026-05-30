#ifndef SYSTEM_TYPES_H
#define SYSTEM_TYPES_H

#include <stdint.h>

#include "FreeRTOS.h"

#include "subsystem_states.h"

#define LOG_MESSAGE_LENGTH     96U

typedef enum
{
    LOG_SEVERITY_INFO = 0,
    LOG_SEVERITY_WARNING,
    LOG_SEVERITY_CRITICAL,
    LOG_SEVERITY_RECOVERY,
    LOG_SEVERITY_WATCHDOG
} LogSeverity_t;

typedef struct
{
    char subsystemName[ 32 ];
    int32_t currentValue;
    int32_t warningThreshold;
    int32_t criticalThreshold;
    SubsystemState_t currentState;
    TickType_t lastUpdateTick;
    BaseType_t emergencyActive;
    BaseType_t monitorFrozen;
    BaseType_t watchdogFaultActive;
    uint32_t monitorIntervalMs;
    uint32_t watchdogRestartCount;
} SubsystemData_t;

typedef struct
{
    char message[ LOG_MESSAGE_LENGTH ];
    LogSeverity_t severity;
    TickType_t timestamp;
} LogMessage_t;

typedef struct
{
    BaseType_t taskAlive;
    TickType_t lastHeartbeatTick;
} HeartbeatData_t;

#endif /* SYSTEM_TYPES_H */
