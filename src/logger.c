#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "global_handles.h"
#include "logger.h"
#include "system_types.h"

static const char *Logger_GetSeverityString( LogSeverity_t severity )
{
    switch( severity )
    {
        case LOG_SEVERITY_INFO:
            return "INFO";

        case LOG_SEVERITY_WARNING:
            return "WARNING";

        case LOG_SEVERITY_CRITICAL:
            return "CRITICAL";

        case LOG_SEVERITY_RECOVERY:
            return "RECOVERY";

        case LOG_SEVERITY_WATCHDOG:
            return "WATCHDOG";

        default:
            return "UNKNOWN";
    }
}

void Logger_SendMessage( LogSeverity_t severity, const char *message )
{
    LogMessage_t logMessage;

    if( ( g_loggerQueueHandle == NULL ) || ( message == NULL ) )
    {
        return;
    }

    memset( &logMessage, 0, sizeof( logMessage ) );

    logMessage.severity = severity;
    logMessage.timestamp = xTaskGetTickCount();
    strncpy( logMessage.message, message, LOG_MESSAGE_LENGTH - 1U );
    logMessage.message[ LOG_MESSAGE_LENGTH - 1U ] = '\0';

    ( void ) xQueueSend( g_loggerQueueHandle, &logMessage, 0 );
}

void Logger_Task( void *pvParameters )
{
    LogMessage_t receivedMessage;

    ( void ) pvParameters;

    for( ;; )
    {
        if( g_loggerQueueHandle == NULL )
        {
            vTaskDelay( pdMS_TO_TICKS( 100U ) );
            continue;
        }

        if( xQueueReceive( g_loggerQueueHandle, &receivedMessage, portMAX_DELAY ) == pdTRUE )
        {
            printf( "[%u] [%s] %s\r\n",
                    ( unsigned int ) receivedMessage.timestamp,
                    Logger_GetSeverityString( receivedMessage.severity ),
                    receivedMessage.message );
        }
    }
}
