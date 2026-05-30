#include <stdio.h>

#include "FreeRTOS.h"
#include "event_groups.h"
#include "task.h"

#include "emergency_manager.h"
#include "event_bits.h"
#include "global_handles.h"
#include "logger.h"
#include "system_config.h"
#include "system_data.h"
#include "system_types.h"
#include "task_priorities.h"

typedef struct
{
    const char *taskName;
    const char *startMessage;
    const char *recoveryMessage;
    SubsystemData_t *subsystem;
    TaskHandle_t *taskHandle;
    EventBits_t alertBit;
    int32_t safeTarget;
    int32_t recoveryStep;
    UBaseType_t priority;
} EmergencyTaskConfig_t;

static TaskHandle_t g_thermalEmergencyTaskHandle = NULL;
static TaskHandle_t g_batteryEmergencyTaskHandle = NULL;
static TaskHandle_t g_communicationRecoveryTaskHandle = NULL;
static TaskHandle_t g_cpuEmergencyTaskHandle = NULL;
static TaskHandle_t g_memoryRecoveryTaskHandle = NULL;
static TaskHandle_t g_radiationEmergencyTaskHandle = NULL;

static void Emergency_ResponseTask( void *pvParameters );

static EmergencyTaskConfig_t g_emergencyTaskConfigs[] =
{
    {
        "ThermalEmergency",
        "Thermal emergency task created",
        "Thermal emergency task completed",
        &g_temperatureSubsystem,
        &g_thermalEmergencyTaskHandle,
        THERMAL_ALERT_BIT,
        58,
        6,
        TASK_PRIORITY_EMERGENCY
    },
    {
        "BatteryEmergency",
        "Battery emergency task created",
        "Battery emergency task completed",
        &g_batterySubsystem,
        &g_batteryEmergencyTaskHandle,
        BATTERY_ALERT_BIT,
        35,
        5,
        TASK_PRIORITY_EMERGENCY
    },
    {
        "CommRecovery",
        "Communication recovery task created",
        "Communication recovery task completed",
        &g_communicationSubsystem,
        &g_communicationRecoveryTaskHandle,
        COMMUNICATION_ALERT_BIT,
        SYSTEM_COMMUNICATION_HEALTHY,
        1,
        TASK_PRIORITY_EMERGENCY
    },
    {
        "CPUEmergency",
        "CPU emergency task created",
        "CPU emergency task completed",
        &g_cpuSubsystem,
        &g_cpuEmergencyTaskHandle,
        CPU_ALERT_BIT,
        60,
        8,
        TASK_PRIORITY_EMERGENCY_MANAGER
    },
    {
        "MemoryRecovery",
        "Memory recovery task created",
        "Memory recovery task completed",
        &g_memorySubsystem,
        &g_memoryRecoveryTaskHandle,
        MEMORY_ALERT_BIT,
        60,
        8,
        TASK_PRIORITY_EMERGENCY_MANAGER
    },
    {
        "RadiationEmergency",
        "Radiation emergency task created",
        "Radiation emergency task completed",
        &g_radiationSubsystem,
        &g_radiationEmergencyTaskHandle,
        RADIATION_ALERT_BIT,
        35,
        10,
        TASK_PRIORITY_EMERGENCY_MANAGER
    }
};

static BaseType_t Emergency_IsRecovered( const EmergencyTaskConfig_t *config )
{
    if( config->subsystem->criticalThreshold >= config->subsystem->warningThreshold )
    {
        return ( config->subsystem->currentValue <= config->safeTarget ) ? pdTRUE : pdFALSE;
    }

    return ( config->subsystem->currentValue >= config->safeTarget ) ? pdTRUE : pdFALSE;
}

static void Emergency_ApplyRecoveryStep( const EmergencyTaskConfig_t *config )
{
    if( config->subsystem->currentValue > config->safeTarget )
    {
        config->subsystem->currentValue -= config->recoveryStep;

        if( config->subsystem->currentValue < config->safeTarget )
        {
            config->subsystem->currentValue = config->safeTarget;
        }
    }
    else if( config->subsystem->currentValue < config->safeTarget )
    {
        config->subsystem->currentValue += config->recoveryStep;

        if( config->subsystem->currentValue > config->safeTarget )
        {
            config->subsystem->currentValue = config->safeTarget;
        }
    }
}

static void Emergency_LogRecoveryStep( const EmergencyTaskConfig_t *config )
{
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    ( void ) snprintf( logBuffer,
                       sizeof( logBuffer ),
                       "%s mitigation adjusted value to %d",
                       config->subsystem->subsystemName,
                       ( int ) config->subsystem->currentValue );

    Logger_SendMessage( LOG_SEVERITY_INFO, logBuffer );
}

static void Emergency_LogTaskCreated( const EmergencyTaskConfig_t *config )
{
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    ( void ) snprintf( logBuffer,
                       sizeof( logBuffer ),
                       "%s: %s=%d, critical=%d, target=%d",
                       config->startMessage,
                       config->subsystem->subsystemName,
                       ( int ) config->subsystem->currentValue,
                       ( int ) config->subsystem->criticalThreshold,
                       ( int ) config->safeTarget );

    Logger_SendMessage( LOG_SEVERITY_CRITICAL, logBuffer );
}

static void Emergency_LogTaskCompleted( const EmergencyTaskConfig_t *config )
{
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    ( void ) snprintf( logBuffer,
                       sizeof( logBuffer ),
                       "%s: %s=%d",
                       config->recoveryMessage,
                       config->subsystem->subsystemName,
                       ( int ) config->subsystem->currentValue );

    Logger_SendMessage( LOG_SEVERITY_RECOVERY, logBuffer );
}

static void Emergency_ResponseTask( void *pvParameters )
{
    EmergencyTaskConfig_t *config = ( EmergencyTaskConfig_t * ) pvParameters;

    Emergency_LogTaskCreated( config );

    while( Emergency_IsRecovered( config ) == pdFALSE )
    {
        Emergency_ApplyRecoveryStep( config );
        Emergency_LogRecoveryStep( config );
        vTaskDelay( pdMS_TO_TICKS( SYSTEM_EMERGENCY_STEP_MS ) );
    }

    if( g_systemEventGroup != NULL )
    {
        ( void ) xEventGroupClearBits( g_systemEventGroup, config->alertBit );
    }

    config->subsystem->emergencyActive = pdFALSE;
    *( config->taskHandle ) = NULL;
    Emergency_LogTaskCompleted( config );

    vTaskDelete( NULL );
}

static void Emergency_CreateTask( EmergencyTaskConfig_t *config )
{
    BaseType_t result;
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    if( config->subsystem->emergencyActive != pdFALSE )
    {
        if( g_systemEventGroup != NULL )
        {
            ( void ) xEventGroupClearBits( g_systemEventGroup, config->alertBit );
        }

        return;
    }

    config->subsystem->emergencyActive = pdTRUE;

    result = xTaskCreate( Emergency_ResponseTask,
                          config->taskName,
                          SYSTEM_EMERGENCY_TASK_STACK_WORDS,
                          config,
                          config->priority,
                          config->taskHandle );

    if( result != pdPASS )
    {
        config->subsystem->emergencyActive = pdFALSE;
        *( config->taskHandle ) = NULL;

        ( void ) snprintf( logBuffer,
                           sizeof( logBuffer ),
                           "Failed to create %s",
                           config->taskName );

        Logger_SendMessage( LOG_SEVERITY_CRITICAL, logBuffer );
        return;
    }

    if( g_systemEventGroup != NULL )
    {
        ( void ) xEventGroupClearBits( g_systemEventGroup, config->alertBit );
    }
}

void EmergencyManager_Task( void *pvParameters )
{
    EventBits_t activeAlertBits;

    ( void ) pvParameters;

    for( ;; )
    {
        if( g_systemEventGroup == NULL )
        {
            vTaskDelay( pdMS_TO_TICKS( 100U ) );
            continue;
        }

        activeAlertBits = xEventGroupWaitBits( g_systemEventGroup,
                                               ALL_ALERT_BITS,
                                               pdFALSE,
                                               pdFALSE,
                                               portMAX_DELAY );

        if( ( activeAlertBits & THERMAL_ALERT_BIT ) != 0U )
        {
            Emergency_CreateTask( &g_emergencyTaskConfigs[ 0 ] );
        }

        if( ( activeAlertBits & BATTERY_ALERT_BIT ) != 0U )
        {
            Emergency_CreateTask( &g_emergencyTaskConfigs[ 1 ] );
        }

        if( ( activeAlertBits & COMMUNICATION_ALERT_BIT ) != 0U )
        {
            Emergency_CreateTask( &g_emergencyTaskConfigs[ 2 ] );
        }

        if( ( activeAlertBits & CPU_ALERT_BIT ) != 0U )
        {
            Emergency_CreateTask( &g_emergencyTaskConfigs[ 3 ] );
        }

        if( ( activeAlertBits & MEMORY_ALERT_BIT ) != 0U )
        {
            Emergency_CreateTask( &g_emergencyTaskConfigs[ 4 ] );
        }

        if( ( activeAlertBits & RADIATION_ALERT_BIT ) != 0U )
        {
            Emergency_CreateTask( &g_emergencyTaskConfigs[ 5 ] );
        }
    }
}
