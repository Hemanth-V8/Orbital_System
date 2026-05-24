#include "FreeRTOS.h"
#include "event_groups.h"

#include "emergency_manager.h"
#include "event_bits.h"
#include "global_handles.h"
#include "logger.h"
#include "system_data.h"

static void Emergency_HandleThermal( void )
{
    Logger_SendMessage( LOG_SEVERITY_CRITICAL, "Thermal emergency response activated" );
}

static void Emergency_HandleBattery( void )
{
    Logger_SendMessage( LOG_SEVERITY_CRITICAL, "Battery power-saving mode activated" );
}

static void Emergency_HandleCommunication( void )
{
    Logger_SendMessage( LOG_SEVERITY_CRITICAL, "Communication recovery procedure activated" );
}

static void Emergency_HandleCPU( void )
{
    Logger_SendMessage( LOG_SEVERITY_CRITICAL, "CPU overload mitigation activated" );
}

static void Emergency_HandleMemory( void )
{
    Logger_SendMessage( LOG_SEVERITY_CRITICAL, "Memory cleanup procedure activated" );
}

static void Emergency_HandleRadiation( void )
{
    Logger_SendMessage( LOG_SEVERITY_CRITICAL, "Radiation shielding protocol activated" );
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
            Emergency_HandleThermal();
            ( void ) xEventGroupClearBits( g_systemEventGroup, THERMAL_ALERT_BIT );
        }

        if( ( activeAlertBits & BATTERY_ALERT_BIT ) != 0U )
        {
            Emergency_HandleBattery();
            ( void ) xEventGroupClearBits( g_systemEventGroup, BATTERY_ALERT_BIT );
        }

        if( ( activeAlertBits & COMMUNICATION_ALERT_BIT ) != 0U )
        {
            Emergency_HandleCommunication();
            ( void ) xEventGroupClearBits( g_systemEventGroup, COMMUNICATION_ALERT_BIT );
        }

        if( ( activeAlertBits & CPU_ALERT_BIT ) != 0U )
        {
            Emergency_HandleCPU();
            ( void ) xEventGroupClearBits( g_systemEventGroup, CPU_ALERT_BIT );
        }

        if( ( activeAlertBits & MEMORY_ALERT_BIT ) != 0U )
        {
            Emergency_HandleMemory();
            ( void ) xEventGroupClearBits( g_systemEventGroup, MEMORY_ALERT_BIT );
        }

        if( ( activeAlertBits & RADIATION_ALERT_BIT ) != 0U )
        {
            Emergency_HandleRadiation();
            ( void ) xEventGroupClearBits( g_systemEventGroup, RADIATION_ALERT_BIT );
        }
    }
}
