#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "command_handler.h"
#include "global_handles.h"
#include "logger.h"
#include "system_config.h"
#include "system_data.h"
#include "system_types.h"
#include "terminal_ui.h"

static LogMessage_t g_logHistory[ SYSTEM_LOG_HISTORY_LENGTH ];
static size_t g_logHistoryNextIndex = 0U;
static size_t g_logHistoryCount = 0U;
static LogMessage_t g_failureHistory[ SYSTEM_FAILURE_HISTORY_LENGTH ];
static size_t g_failureHistoryNextIndex = 0U;
static size_t g_failureHistoryCount = 0U;
static uint32_t g_logSeverityCounts[ LOG_SEVERITY_WATCHDOG + 1U ];
static uint32_t g_logDroppedCount = 0U;
static uint32_t g_logTotalStoredCount = 0U;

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

static const char *Logger_GetStateColor( SubsystemState_t state )
{
    switch( state )
    {
        case SUBSYSTEM_STATE_NORMAL:
            return TERMINAL_BRIGHT_GREEN;

        case SUBSYSTEM_STATE_WARNING:
            return TERMINAL_BRIGHT_YELLOW;

        case SUBSYSTEM_STATE_CRITICAL:
            return TERMINAL_BRIGHT_RED;

        default:
            return TERMINAL_RESET;
    }
}

static const char *Logger_GetSeverityColor( LogSeverity_t severity )
{
    switch( severity )
    {
        case LOG_SEVERITY_INFO:
            return TERMINAL_BRIGHT_CYAN;

        case LOG_SEVERITY_WARNING:
            return TERMINAL_BRIGHT_YELLOW;

        case LOG_SEVERITY_CRITICAL:
            return TERMINAL_BRIGHT_RED;

        case LOG_SEVERITY_RECOVERY:
            return TERMINAL_BRIGHT_GREEN;

        case LOG_SEVERITY_WATCHDOG:
            return TERMINAL_MAGENTA;

        default:
            return TERMINAL_RESET;
    }
}

static void Logger_PrintSubsystemChip( const char *label,
                                       const SubsystemData_t *subsystem,
                                       const char *unit )
{
    printf( " %s%s=%s%s%d%s%s",
            TERMINAL_DIM,
            label,
            TERMINAL_RESET,
            Logger_GetStateColor( subsystem->currentState ),
            ( int ) subsystem->currentValue,
            unit,
            TERMINAL_RESET );
}

static void Logger_PrintTelemetryBeacon( TickType_t tick )
{
    const uint32_t elapsedMs = ( uint32_t ) ( tick * portTICK_PERIOD_MS );

    printf( "%st=%03u.%03us%s %sTELEMETRY%s",
            TERMINAL_DIM,
            ( unsigned int ) ( elapsedMs / 1000U ),
            ( unsigned int ) ( elapsedMs % 1000U ),
            TERMINAL_RESET,
            TERMINAL_BRIGHT_CYAN,
            TERMINAL_RESET );

    Logger_PrintSubsystemChip( "TEMP", &g_temperatureSubsystem, "C" );
    Logger_PrintSubsystemChip( "BAT", &g_batterySubsystem, "%" );
    Logger_PrintSubsystemChip( "COM", &g_communicationSubsystem, "" );
    Logger_PrintSubsystemChip( "CPU", &g_cpuSubsystem, "%" );
    Logger_PrintSubsystemChip( "MEM", &g_memorySubsystem, "%" );
    Logger_PrintSubsystemChip( "RAD", &g_radiationSubsystem, "rad" );

    printf( "\r\n" );
}

static void Logger_PrintLogLine( const LogMessage_t *message )
{
    uint32_t elapsedMs;

    if( message == NULL )
    {
        return;
    }

    elapsedMs = ( uint32_t ) ( message->timestamp * portTICK_PERIOD_MS );

    printf( "%st=%03u.%03us%s %s%-8s%s %s\r\n",
            TERMINAL_DIM,
            ( unsigned int ) ( elapsedMs / 1000U ),
            ( unsigned int ) ( elapsedMs % 1000U ),
            TERMINAL_RESET,
            Logger_GetSeverityColor( message->severity ),
            Logger_GetSeverityString( message->severity ),
            TERMINAL_RESET,
            message->message );
}

static void Logger_StoreHistory( const LogMessage_t *message )
{
    if( message == NULL )
    {
        return;
    }

    taskENTER_CRITICAL();
    g_logHistory[ g_logHistoryNextIndex ] = *message;
    g_logHistoryNextIndex = ( g_logHistoryNextIndex + 1U ) % SYSTEM_LOG_HISTORY_LENGTH;
    g_logTotalStoredCount++;

    if( message->severity <= LOG_SEVERITY_WATCHDOG )
    {
        g_logSeverityCounts[ message->severity ]++;
    }

    if( message->severity != LOG_SEVERITY_INFO )
    {
        g_failureHistory[ g_failureHistoryNextIndex ] = *message;
        g_failureHistoryNextIndex =
            ( g_failureHistoryNextIndex + 1U ) % SYSTEM_FAILURE_HISTORY_LENGTH;

        if( g_failureHistoryCount < SYSTEM_FAILURE_HISTORY_LENGTH )
        {
            g_failureHistoryCount++;
        }
    }

    if( g_logHistoryCount < SYSTEM_LOG_HISTORY_LENGTH )
    {
        g_logHistoryCount++;
    }
    taskEXIT_CRITICAL();
}

void Logger_SendMessage( LogSeverity_t severity, const char *message )
{
    LogMessage_t logMessage;
    BaseType_t sendResult;

    if( ( g_loggerQueueHandle == NULL ) || ( message == NULL ) )
    {
        return;
    }

    memset( &logMessage, 0, sizeof( logMessage ) );

    logMessage.severity = severity;
    logMessage.timestamp = xTaskGetTickCount();
    strncpy( logMessage.message, message, LOG_MESSAGE_LENGTH - 1U );
    logMessage.message[ LOG_MESSAGE_LENGTH - 1U ] = '\0';

    sendResult = xQueueSend( g_loggerQueueHandle, &logMessage, 0 );

    if( sendResult != pdTRUE )
    {
        taskENTER_CRITICAL();
        g_logDroppedCount++;
        taskEXIT_CRITICAL();
    }
}

static void Logger_CopyRingSnapshot( const LogMessage_t *sourceBuffer,
                                     size_t sourceLength,
                                     size_t sourceNextIndex,
                                     size_t sourceCount,
                                     LogMessage_t *historyBuffer,
                                     size_t *historyCount )
{
    size_t count;
    size_t oldestIndex;
    size_t index;

    if( ( historyBuffer == NULL ) || ( historyCount == NULL ) )
    {
        return;
    }

    count = sourceCount;

    if( count == sourceLength )
    {
        oldestIndex = sourceNextIndex;
    }
    else
    {
        oldestIndex = 0U;
    }

    for( index = 0U; index < count; index++ )
    {
        size_t historyIndex = ( oldestIndex + index ) % sourceLength;
        historyBuffer[ index ] = sourceBuffer[ historyIndex ];
    }

    *historyCount = count;
}

static void Logger_GetHistorySnapshot( LogMessage_t *historyBuffer,
                                       size_t *historyCount )
{
    taskENTER_CRITICAL();
    Logger_CopyRingSnapshot( g_logHistory,
                             SYSTEM_LOG_HISTORY_LENGTH,
                             g_logHistoryNextIndex,
                             g_logHistoryCount,
                             historyBuffer,
                             historyCount );
    taskEXIT_CRITICAL();
}

static void Logger_GetFailureSnapshot( LogMessage_t *historyBuffer,
                                       size_t *historyCount )
{
    taskENTER_CRITICAL();
    Logger_CopyRingSnapshot( g_failureHistory,
                             SYSTEM_FAILURE_HISTORY_LENGTH,
                             g_failureHistoryNextIndex,
                             g_failureHistoryCount,
                             historyBuffer,
                             historyCount );
    taskEXIT_CRITICAL();
}

void Logger_PrintHistory( void )
{
    LogMessage_t historyBuffer[ SYSTEM_FAILURE_HISTORY_LENGTH ];
    size_t historyCount = 0U;
    size_t index;

    Logger_GetFailureSnapshot( historyBuffer, &historyCount );

    printf( "\r\n%s+------------------------------------------------------------+%s\r\n",
            TERMINAL_BRIGHT_RED,
            TERMINAL_RESET );
    printf( "%s| Mission Event Log                                          |%s\r\n",
            TERMINAL_BRIGHT_RED,
            TERMINAL_RESET );
    printf( "%s+------------------------------------------------------------+%s\r\n",
            TERMINAL_BRIGHT_RED,
            TERMINAL_RESET );

    if( historyCount == 0U )
    {
        printf( "%sNo warning, critical, recovery, or watchdog events recorded yet.%s\r\n",
                TERMINAL_DIM,
                TERMINAL_RESET );
    }
    else
    {
        for( index = 0U; index < historyCount; index++ )
        {
            Logger_PrintLogLine( &historyBuffer[ index ] );
        }
    }

    printf( "\r\n" );
}

void Logger_PrintRawHistory( void )
{
    LogMessage_t historyBuffer[ SYSTEM_LOG_HISTORY_LENGTH ];
    size_t historyCount = 0U;
    size_t index;

    Logger_GetHistorySnapshot( historyBuffer, &historyCount );

    printf( "\r\n%s+------------------------------------------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s| Raw Recent Logs                                            |%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s+------------------------------------------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );

    if( historyCount == 0U )
    {
        printf( "%sNo log messages recorded yet.%s\r\n\r\n",
                TERMINAL_DIM,
                TERMINAL_RESET );
        return;
    }

    for( index = 0U; index < historyCount; index++ )
    {
        Logger_PrintLogLine( &historyBuffer[ index ] );
    }

    printf( "\r\n" );
}

void Logger_PrintFailureHistory( void )
{
    LogMessage_t historyBuffer[ SYSTEM_FAILURE_HISTORY_LENGTH ];
    size_t historyCount = 0U;
    size_t index;

    Logger_GetFailureSnapshot( historyBuffer, &historyCount );

    printf( "\r\n%s+------------------------------------------------------------+%s\r\n",
            TERMINAL_BRIGHT_RED,
            TERMINAL_RESET );
    printf( "%s| Recent Failure / Recovery Events                           |%s\r\n",
            TERMINAL_BRIGHT_RED,
            TERMINAL_RESET );
    printf( "%s+------------------------------------------------------------+%s\r\n",
            TERMINAL_BRIGHT_RED,
            TERMINAL_RESET );

    if( historyCount == 0U )
    {
        printf( "%sNo warning, critical, recovery, or watchdog events recorded yet.%s\r\n",
                TERMINAL_DIM,
                TERMINAL_RESET );
    }
    else
    {
        for( index = 0U; index < historyCount; index++ )
        {
            Logger_PrintLogLine( &historyBuffer[ index ] );
        }
    }

    printf( "\r\n" );
}

void Logger_PrintStats( void )
{
    uint32_t severityCounts[ LOG_SEVERITY_WATCHDOG + 1U ];
    uint32_t droppedCount;
    uint32_t totalStoredCount;
    size_t index;

    taskENTER_CRITICAL();
    droppedCount = g_logDroppedCount;
    totalStoredCount = g_logTotalStoredCount;

    for( index = 0U; index <= LOG_SEVERITY_WATCHDOG; index++ )
    {
        severityCounts[ index ] = g_logSeverityCounts[ index ];
    }
    taskEXIT_CRITICAL();

    printf( "\r\n%s+--------------------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s| Logger Queue Summary                 |%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s+-------------+------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );

    for( index = 0U; index <= LOG_SEVERITY_WATCHDOG; index++ )
    {
        const LogSeverity_t severity = ( LogSeverity_t ) index;

        printf( "| %s%-8s%s | %10u messages     |\r\n",
                Logger_GetSeverityColor( severity ),
                Logger_GetSeverityString( severity ),
                TERMINAL_RESET,
                ( unsigned int ) severityCounts[ index ] );
    }

    printf( "%s+-------------+------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "| %-11s | %10u messages     |\r\n",
            "TOTAL",
            ( unsigned int ) totalStoredCount );
    printf( "| %-11s | %10u messages     |\r\n",
            "DROPPED",
            ( unsigned int ) droppedCount );
    printf( "%s+-------------+------------------------+%s\r\n\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
}

void Logger_Task( void *pvParameters )
{
    LogMessage_t receivedMessage;
    TickType_t lastHeartbeatTick = 0U;

    ( void ) pvParameters;

    for( ;; )
    {
        if( g_loggerQueueHandle == NULL )
        {
            vTaskDelay( pdMS_TO_TICKS( 100U ) );
            continue;
        }

        if( xQueueReceive( g_loggerQueueHandle,
                           &receivedMessage,
                           pdMS_TO_TICKS( SYSTEM_LOGGER_HEARTBEAT_MS ) ) == pdTRUE )
        {
            Logger_StoreHistory( &receivedMessage );

            Logger_PrintLogLine( &receivedMessage );
        }
        else if( ( xTaskGetTickCount() - lastHeartbeatTick ) >=
                 pdMS_TO_TICKS( SYSTEM_LOGGER_HEARTBEAT_MS ) )
        {
            lastHeartbeatTick = xTaskGetTickCount();

            if( CommandHandler_IsInputActive() == pdFALSE )
            {
                Logger_PrintTelemetryBeacon( lastHeartbeatTick );
            }
        }
    }
}
