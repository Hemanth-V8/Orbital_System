#include <stdio.h>

#include "FreeRTOS.h"
#include "event_groups.h"
#include "task.h"

#include "event_bits.h"
#include "global_handles.h"
#include "logger.h"
#include "monitor.h"
#include "subsystem_states.h"
#include "system_config.h"
#include "system_data.h"
#include "system_types.h"
#include "task_priorities.h"

static SubsystemState_t Monitor_EvaluateState( const SubsystemData_t *subsystem )
{
    if( subsystem->criticalThreshold >= subsystem->warningThreshold )
    {
        if( subsystem->currentValue >= subsystem->criticalThreshold )
        {
            return SUBSYSTEM_STATE_CRITICAL;
        }

        if( subsystem->currentValue >= subsystem->warningThreshold )
        {
            return SUBSYSTEM_STATE_WARNING;
        }
    }
    else
    {
        if( subsystem->currentValue <= subsystem->criticalThreshold )
        {
            return SUBSYSTEM_STATE_CRITICAL;
        }

        if( subsystem->currentValue <= subsystem->warningThreshold )
        {
            return SUBSYSTEM_STATE_WARNING;
        }
    }

    return SUBSYSTEM_STATE_NORMAL;
}

static void Monitor_LogStateChange( const SubsystemData_t *subsystem, SubsystemState_t previousState )
{
    char logBuffer[ LOG_MESSAGE_LENGTH ];
    LogSeverity_t severity = LOG_SEVERITY_INFO;
    const char *stateText = "NORMAL";

    if( ( subsystem->currentState == SUBSYSTEM_STATE_NORMAL ) &&
        ( previousState != SUBSYSTEM_STATE_NORMAL ) )
    {
        ( void ) snprintf( logBuffer,
                           sizeof( logBuffer ),
                           "%s subsystem recovered",
                           subsystem->subsystemName );

        Logger_SendMessage( LOG_SEVERITY_RECOVERY, logBuffer );
        return;
    }

    switch( subsystem->currentState )
    {
        case SUBSYSTEM_STATE_NORMAL:
            severity = LOG_SEVERITY_INFO;
            stateText = "NORMAL";
            break;

        case SUBSYSTEM_STATE_WARNING:
            severity = LOG_SEVERITY_WARNING;
            stateText = "WARNING";
            break;

        case SUBSYSTEM_STATE_CRITICAL:
            severity = LOG_SEVERITY_CRITICAL;
            stateText = "CRITICAL";
            break;

        default:
            severity = LOG_SEVERITY_WARNING;
            stateText = "UNKNOWN";
            break;
    }

    ( void ) snprintf( logBuffer,
                       sizeof( logBuffer ),
                       "%s subsystem state changed to %s (value=%d)",
                       subsystem->subsystemName,
                       stateText,
                       ( int ) subsystem->currentValue );

    Logger_SendMessage( severity, logBuffer );
}

static void Monitor_ApplySchedulingPolicy( SubsystemData_t *subsystem )
{
    UBaseType_t taskPriority = TASK_PRIORITY_MONITOR;

    switch( subsystem->currentState )
    {
        case SUBSYSTEM_STATE_NORMAL:
            subsystem->monitorIntervalMs = SYSTEM_MONITOR_NORMAL_INTERVAL_MS;
            taskPriority = TASK_PRIORITY_MONITOR;
            break;

        case SUBSYSTEM_STATE_WARNING:
            subsystem->monitorIntervalMs = SYSTEM_MONITOR_WARNING_INTERVAL_MS;
            taskPriority = TASK_PRIORITY_COMMAND;
            break;

        case SUBSYSTEM_STATE_CRITICAL:
            subsystem->monitorIntervalMs = SYSTEM_MONITOR_CRITICAL_INTERVAL_MS;
            taskPriority = TASK_PRIORITY_COMMAND;
            break;

        default:
            subsystem->monitorIntervalMs = SYSTEM_MONITOR_NORMAL_INTERVAL_MS;
            taskPriority = TASK_PRIORITY_MONITOR;
            break;
    }

    vTaskPrioritySet( NULL, taskPriority );
}

static void Monitor_CheckSubsystem( SubsystemData_t *subsystem, EventBits_t alertBit )
{
    SubsystemState_t previousState;

    if( subsystem == NULL )
    {
        return;
    }

    if( subsystem->monitorFrozen != pdFALSE )
    {
        return;
    }

    previousState = subsystem->currentState;
    subsystem->currentState = Monitor_EvaluateState( subsystem );
    subsystem->lastUpdateTick = xTaskGetTickCount();
    Monitor_ApplySchedulingPolicy( subsystem );

    if( subsystem->currentState != previousState )
    {
        Monitor_LogStateChange( subsystem, previousState );

        if( ( subsystem->currentState == SUBSYSTEM_STATE_CRITICAL ) &&
            ( g_systemEventGroup != NULL ) )
        {
            ( void ) xEventGroupSetBits( g_systemEventGroup, alertBit );
        }
        else if( ( previousState == SUBSYSTEM_STATE_CRITICAL ) &&
                 ( g_systemEventGroup != NULL ) )
        {
            ( void ) xEventGroupClearBits( g_systemEventGroup, alertBit );
        }
    }
}

void Temperature_MonitorTask( void *pvParameters )
{
    ( void ) pvParameters;

    for( ;; )
    {
        Monitor_CheckSubsystem( &g_temperatureSubsystem, THERMAL_ALERT_BIT );
        vTaskDelay( pdMS_TO_TICKS( g_temperatureSubsystem.monitorIntervalMs ) );
    }
}

void Battery_MonitorTask( void *pvParameters )
{
    ( void ) pvParameters;

    for( ;; )
    {
        Monitor_CheckSubsystem( &g_batterySubsystem, BATTERY_ALERT_BIT );
        vTaskDelay( pdMS_TO_TICKS( g_batterySubsystem.monitorIntervalMs ) );
    }
}

void Communication_MonitorTask( void *pvParameters )
{
    ( void ) pvParameters;

    for( ;; )
    {
        Monitor_CheckSubsystem( &g_communicationSubsystem, COMMUNICATION_ALERT_BIT );
        vTaskDelay( pdMS_TO_TICKS( g_communicationSubsystem.monitorIntervalMs ) );
    }
}

void CPU_MonitorTask( void *pvParameters )
{
    ( void ) pvParameters;

    for( ;; )
    {
        Monitor_CheckSubsystem( &g_cpuSubsystem, CPU_ALERT_BIT );
        vTaskDelay( pdMS_TO_TICKS( g_cpuSubsystem.monitorIntervalMs ) );
    }
}

void Memory_MonitorTask( void *pvParameters )
{
    ( void ) pvParameters;

    for( ;; )
    {
        Monitor_CheckSubsystem( &g_memorySubsystem, MEMORY_ALERT_BIT );
        vTaskDelay( pdMS_TO_TICKS( g_memorySubsystem.monitorIntervalMs ) );
    }
}

void Radiation_MonitorTask( void *pvParameters )
{
    ( void ) pvParameters;

    for( ;; )
    {
        Monitor_CheckSubsystem( &g_radiationSubsystem, RADIATION_ALERT_BIT );
        vTaskDelay( pdMS_TO_TICKS( g_radiationSubsystem.monitorIntervalMs ) );
    }
}
