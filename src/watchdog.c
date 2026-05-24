#include <stdio.h>

#include "FreeRTOS.h"
#include "task.h"

#include "logger.h"
#include "system_config.h"
#include "system_data.h"
#include "system_types.h"
#include "watchdog.h"

typedef struct
{
    const SubsystemData_t *subsystem;
    const char *taskName;
} WatchdogMonitorEntry_t;

static const WatchdogMonitorEntry_t g_watchdogMonitorEntries[] =
{
    { &g_temperatureSubsystem, "Temperature_MonitorTask" },
    { &g_batterySubsystem, "Battery_MonitorTask" },
    { &g_communicationSubsystem, "Communication_MonitorTask" },
    { &g_cpuSubsystem, "CPU_MonitorTask" },
    { &g_memorySubsystem, "Memory_MonitorTask" },
    { &g_radiationSubsystem, "Radiation_MonitorTask" }
};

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
        ( void ) snprintf( logBuffer,
                           sizeof( logBuffer ),
                           "Watchdog detected stale task: %s",
                           entry->taskName );

        Logger_SendMessage( LOG_SEVERITY_WATCHDOG, logBuffer );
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
