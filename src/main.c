#include <stdio.h>

#include "FreeRTOS.h"
#include "event_groups.h"
#include "queue.h"
#include "task.h"

#include "command_handler.h"
#include "emergency_manager.h"
#include "logger.h"
#include "monitor.h"
#include "watchdog.h"
#include "global_handles.h"
#include "system_types.h"
#include "task_priorities.h"
#include "terminal_ui.h"

#include "hardware_init.h"


#define MAIN_TASK_STACK_WORDS       1000U
#define MAIN_LOGGER_QUEUE_LENGTH    16U

static BaseType_t Main_CreateTask( TaskFunction_t pxTaskCode,
                                   const char *taskName,
                                   UBaseType_t priority,
                                   TaskHandle_t *taskHandle )
{
    BaseType_t result;

    result = xTaskCreate( pxTaskCode,
                          taskName,
                          MAIN_TASK_STACK_WORDS,
                          NULL,
                          priority,
                          taskHandle );

    if( result != pdPASS )
    {
        printf( "ERROR: Failed to create task: %s\r\n", taskName );
    }

    return result;
}

static BaseType_t Main_InitializeResources( void )
{
    g_loggerQueueHandle = xQueueCreate( MAIN_LOGGER_QUEUE_LENGTH, sizeof( LogMessage_t ) );

    if( g_loggerQueueHandle == NULL )
    {
        printf( "ERROR: Failed to create logger queue\r\n" );
        return pdFAIL;
    }

    g_systemEventGroup = xEventGroupCreate();

    if( g_systemEventGroup == NULL )
    {
        printf( "ERROR: Failed to create system event group\r\n" );
        return pdFAIL;
    }

    return pdPASS;
}

static BaseType_t Main_CreateSystemTasks( void )
{
    if( Main_CreateTask( Logger_Task,
                         "Logger",
                         TASK_PRIORITY_LOGGER,
                         &g_loggerTaskHandle ) != pdPASS )
    {
        return pdFAIL;
    }

    if( Main_CreateTask( CommandHandler_Task,
                         "Command",
                         TASK_PRIORITY_COMMAND,
                         &g_commandTaskHandle ) != pdPASS )
    {
        return pdFAIL;
    }

    if( Main_CreateTask( EmergencyManager_Task,
                         "Emergency",
                         TASK_PRIORITY_EMERGENCY_MANAGER,
                         &g_emergencyManagerTaskHandle ) != pdPASS )
    {
        return pdFAIL;
    }

    if( Main_CreateTask( Temperature_MonitorTask,
                         "TempMonitor",
                         TASK_PRIORITY_MONITOR,
                         &g_temperatureMonitorTaskHandle ) != pdPASS )
    {
        return pdFAIL;
    }

    if( Main_CreateTask( Battery_MonitorTask,
                         "BatteryMonitor",
                         TASK_PRIORITY_MONITOR,
                         &g_batteryMonitorTaskHandle ) != pdPASS )
    {
        return pdFAIL;
    }

    if( Main_CreateTask( Communication_MonitorTask,
                         "CommMonitor",
                         TASK_PRIORITY_MONITOR,
                         &g_communicationMonitorTaskHandle ) != pdPASS )
    {
        return pdFAIL;
    }

    if( Main_CreateTask( CPU_MonitorTask,
                         "CPUMonitor",
                         TASK_PRIORITY_MONITOR,
                         &g_cpuMonitorTaskHandle ) != pdPASS )
    {
        return pdFAIL;
    }

    if( Main_CreateTask( Memory_MonitorTask,
                         "MemoryMonitor",
                         TASK_PRIORITY_MONITOR,
                         &g_memoryMonitorTaskHandle ) != pdPASS )
    {
        return pdFAIL;
    }

    if( Main_CreateTask( Radiation_MonitorTask,
                         "RadiationMonitor",
                         TASK_PRIORITY_MONITOR,
                         &g_radiationMonitorTaskHandle ) != pdPASS )
    {
        return pdFAIL;
    }

    if( Main_CreateTask( Watchdog_Task,
                         "Watchdog",
                         TASK_PRIORITY_WATCHDOG,
                         &g_watchdogTaskHandle ) != pdPASS )
    {
        return pdFAIL;
    }

    return pdPASS;
}

int main( void )
{
    HwInit();
    printf( "\033[2J\033[H" );
    printf( "%s+============================================================+%s\r\n",
            TERMINAL_BRIGHT_CYAN,
            TERMINAL_RESET );
    printf( "%s| ORBITAL SYSTEM SIMULATION                                  |%s\r\n",
            TERMINAL_BRIGHT_CYAN,
            TERMINAL_RESET );
    printf( "%s| FreeRTOS spacecraft monitor and emergency manager          |%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s+============================================================+%s\r\n",
            TERMINAL_BRIGHT_CYAN,
            TERMINAL_RESET );
    printf( "%sBoot sequence nominal%s\r\n",
            TERMINAL_BRIGHT_CYAN,
            TERMINAL_RESET );

    if( Main_InitializeResources() != pdPASS )
    {
        return 1;
    }

    if( Main_CreateSystemTasks() != pdPASS )
    {
        return 1;
    }

    printf( "%sStarting scheduler and telemetry tasks%s\r\n",
            TERMINAL_BRIGHT_CYAN,
            TERMINAL_RESET );
    vTaskStartScheduler();

    printf( "ERROR: Scheduler exited unexpectedly\r\n" );

    return 1;
}
