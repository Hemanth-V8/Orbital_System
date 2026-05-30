#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"

#include "global_handles.h"
#include "logger.h"
#include "monitor.h"
#include "system_config.h"
#include "system_data.h"
#include "system_types.h"
#include "task_priorities.h"
#include "watchdog.h"

typedef struct
{
    SubsystemData_t *subsystem;
    const char *taskName;
    TaskFunction_t taskFunction;
    TaskHandle_t *taskHandle;
} WatchdogMonitorEntry_t;

static const WatchdogMonitorEntry_t g_watchdogMonitorEntries[] =
{
    { &g_temperatureSubsystem, "TempMonitor", Temperature_MonitorTask, &g_temperatureMonitorTaskHandle },
    { &g_batterySubsystem, "BatteryMonitor", Battery_MonitorTask, &g_batteryMonitorTaskHandle },
    { &g_communicationSubsystem, "CommMonitor", Communication_MonitorTask, &g_communicationMonitorTaskHandle },
    { &g_cpuSubsystem, "CPUMonitor", CPU_MonitorTask, &g_cpuMonitorTaskHandle },
    { &g_memorySubsystem, "MemoryMonitor", Memory_MonitorTask, &g_memoryMonitorTaskHandle },
    { &g_radiationSubsystem, "RadiationMonitor", Radiation_MonitorTask, &g_radiationMonitorTaskHandle }
};

static void Watchdog_RestartMonitorTask( const WatchdogMonitorEntry_t *entry, TickType_t currentTick )
{
    BaseType_t result;
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    if( *( entry->taskHandle ) != NULL )
    {
        vTaskDelete( *( entry->taskHandle ) );
        *( entry->taskHandle ) = NULL;
    }

    entry->subsystem->monitorFrozen = pdFALSE;
    entry->subsystem->lastUpdateTick = currentTick;
    entry->subsystem->monitorIntervalMs = SYSTEM_MONITOR_NORMAL_INTERVAL_MS;

    result = xTaskCreate( entry->taskFunction,
                          entry->taskName,
                          SYSTEM_MONITOR_TASK_STACK_WORDS,
                          NULL,
                          TASK_PRIORITY_MONITOR,
                          entry->taskHandle );

    if( result == pdPASS )
    {
        entry->subsystem->watchdogFaultActive = pdFALSE;
        entry->subsystem->watchdogRestartCount++;

        ( void ) snprintf( logBuffer,
                           sizeof( logBuffer ),
                           "Watchdog restarted %s (restart count=%u)",
                           entry->taskName,
                           ( unsigned int ) entry->subsystem->watchdogRestartCount );

        Logger_SendMessage( LOG_SEVERITY_RECOVERY, logBuffer );
    }
    else
    {
        ( void ) snprintf( logBuffer,
                           sizeof( logBuffer ),
                           "Watchdog failed to restart %s",
                           entry->taskName );

        Logger_SendMessage( LOG_SEVERITY_CRITICAL, logBuffer );
    }
}

static void Watchdog_CheckMonitorTask( const WatchdogMonitorEntry_t *entry, TickType_t currentTick )
{
    TickType_t elapsedTicks;
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    if( entry->subsystem->lastUpdateTick == 0U )
    {
        return;
    }

    elapsedTicks = currentTick - entry->subsystem->lastUpdateTick;

    if( elapsedTicks > pdMS_TO_TICKS( SYSTEM_WATCHDOG_TIMEOUT_MS ) )
    {
        if( entry->subsystem->watchdogFaultActive == pdFALSE )
        {
            entry->subsystem->watchdogFaultActive = pdTRUE;

            ( void ) snprintf( logBuffer,
                               sizeof( logBuffer ),
                               "Watchdog detected stale monitor: %s (no heartbeat for %ums)",
                               entry->taskName,
                               ( unsigned int ) ( elapsedTicks * portTICK_PERIOD_MS ) );

            Logger_SendMessage( LOG_SEVERITY_WATCHDOG, logBuffer );
        }

        Watchdog_RestartMonitorTask( entry, currentTick );
    }
}

void Watchdog_Task( void *pvParameters )
{
    size_t index;
    const size_t monitorCount = sizeof( g_watchdogMonitorEntries ) / sizeof( g_watchdogMonitorEntries[ 0 ] );

    ( void ) pvParameters;

    for( ;; )
    {
        const TickType_t currentTick = xTaskGetTickCount();

        for( index = 0U; index < monitorCount; index++ )
        {
            Watchdog_CheckMonitorTask( &g_watchdogMonitorEntries[ index ], currentTick );
        }

        vTaskDelay( pdMS_TO_TICKS( SYSTEM_WATCHDOG_INTERVAL_MS ) );
    }
}
