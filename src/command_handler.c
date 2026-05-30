#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "task.h"

#include "command_handler.h"
#include "logger.h"
#include "subsystem_states.h"
#include "system_config.h"
#include "system_data.h"
#include "system_types.h"
#include "terminal_ui.h"

#define COMMAND_INPUT_LENGTH            96U
#define COMMAND_NAME_LENGTH             24U

#define DEFAULT_TEMPERATURE_VALUE       50
#define DEFAULT_BATTERY_VALUE           80
#define DEFAULT_COMMUNICATION_VALUE     SYSTEM_COMMUNICATION_HEALTHY
#define DEFAULT_CPU_VALUE               35
#define DEFAULT_MEMORY_VALUE            40
#define DEFAULT_RADIATION_VALUE         15

#ifndef _WIN32
#define COMMAND_UART0_ADDRESS           ( 0x40004000UL )
#define COMMAND_UART0_DATA              ( *( ( volatile uint32_t * ) ( COMMAND_UART0_ADDRESS + 0UL ) ) )
#define COMMAND_UART0_STATE             ( *( ( volatile uint32_t * ) ( COMMAND_UART0_ADDRESS + 4UL ) ) )
#define COMMAND_UART0_CTRL              ( *( ( volatile uint32_t * ) ( COMMAND_UART0_ADDRESS + 8UL ) ) )
#define COMMAND_UART_RX_READY           ( 1UL << 1UL )
#define COMMAND_UART_RX_ENABLE          ( 1UL << 1UL )
#endif

typedef struct
{
    const char *commandName;
    SubsystemData_t *subsystem;
    int32_t safeValue;
} CommandSubsystemEntry_t;

static CommandSubsystemEntry_t g_commandSubsystems[] =
{
    { "temp", &g_temperatureSubsystem, DEFAULT_TEMPERATURE_VALUE },
    { "battery", &g_batterySubsystem, DEFAULT_BATTERY_VALUE },
    { "comm", &g_communicationSubsystem, DEFAULT_COMMUNICATION_VALUE },
    { "cpu", &g_cpuSubsystem, DEFAULT_CPU_VALUE },
    { "memory", &g_memorySubsystem, DEFAULT_MEMORY_VALUE },
    { "radiation", &g_radiationSubsystem, DEFAULT_RADIATION_VALUE }
};

static volatile BaseType_t g_commandInputHasBufferedText = pdFALSE;
static volatile TickType_t g_commandLastInputTick = 0U;

static void CommandHandler_MarkInputActive( BaseType_t hasBufferedText )
{
    taskENTER_CRITICAL();
    g_commandInputHasBufferedText = hasBufferedText;
    g_commandLastInputTick = xTaskGetTickCount();
    taskEXIT_CRITICAL();
}

BaseType_t CommandHandler_IsInputActive( void )
{
    BaseType_t hasBufferedText;
    TickType_t lastInputTick;
    TickType_t currentTick = xTaskGetTickCount();

    taskENTER_CRITICAL();
    hasBufferedText = g_commandInputHasBufferedText;
    lastInputTick = g_commandLastInputTick;
    taskEXIT_CRITICAL();

    if( hasBufferedText != pdFALSE )
    {
        return pdTRUE;
    }

    if( ( lastInputTick != 0U ) &&
        ( ( currentTick - lastInputTick ) < pdMS_TO_TICKS( SYSTEM_COMMAND_INPUT_GRACE_MS ) ) )
    {
        return pdTRUE;
    }

    return pdFALSE;
}

static const char *CommandHandler_GetStateString( SubsystemState_t state )
{
    switch( state )
    {
        case SUBSYSTEM_STATE_NORMAL:
            return "NORMAL";

        case SUBSYSTEM_STATE_WARNING:
            return "WARNING";

        case SUBSYSTEM_STATE_CRITICAL:
            return "CRITICAL";

        default:
            return "UNKNOWN";
    }
}

static const char *CommandHandler_GetStateColor( SubsystemState_t state )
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

static void CommandHandler_PrintGauge( const SubsystemData_t *subsystem,
                                       int32_t minimumValue,
                                       int32_t maximumValue )
{
    const uint32_t gaugeWidth = 20U;
    uint32_t filledWidth;
    uint32_t index;
    int32_t clampedValue = subsystem->currentValue;
    int32_t range = maximumValue - minimumValue;

    if( clampedValue < minimumValue )
    {
        clampedValue = minimumValue;
    }

    if( clampedValue > maximumValue )
    {
        clampedValue = maximumValue;
    }

    if( range <= 0 )
    {
        range = 1;
    }

    filledWidth = ( uint32_t ) ( ( ( clampedValue - minimumValue ) * ( int32_t ) gaugeWidth ) / range );

    if( filledWidth > gaugeWidth )
    {
        filledWidth = gaugeWidth;
    }

    printf( "%s[", CommandHandler_GetStateColor( subsystem->currentState ) );

    for( index = 0U; index < gaugeWidth; index++ )
    {
        printf( "%c", ( index < filledWidth ) ? '#' : '-' );
    }

    printf( "]%s", TERMINAL_RESET );
}

static void CommandHandler_PrintDashboardRow( const char *label,
                                              const SubsystemData_t *subsystem,
                                              int32_t minimumValue,
                                              int32_t maximumValue,
                                              const char *unit )
{
    printf( "| %-13s ", label );
    CommandHandler_PrintGauge( subsystem, minimumValue, maximumValue );
    printf( " %4d %-5s %s%-8s%s |\r\n",
            ( int ) subsystem->currentValue,
            unit,
            CommandHandler_GetStateColor( subsystem->currentState ),
            CommandHandler_GetStateString( subsystem->currentState ),
            TERMINAL_RESET );
}

static void CommandHandler_PrintDashboard( void )
{
    printf( "\r\n%s+----------------------------------------------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s| Live Orbital Telemetry                                         |%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s+---------------+----------------------+-----------+----------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );

    CommandHandler_PrintDashboardRow( "Temperature", &g_temperatureSubsystem, 0, SYSTEM_TEMPERATURE_MAX_C, "C" );
    CommandHandler_PrintDashboardRow( "Battery", &g_batterySubsystem, 0, SYSTEM_BATTERY_MAX_PERCENT, "%" );
    CommandHandler_PrintDashboardRow( "Comms", &g_communicationSubsystem, 0, SYSTEM_COMMUNICATION_CRITICAL, "lvl" );
    CommandHandler_PrintDashboardRow( "CPU Load", &g_cpuSubsystem, 0, 100, "%" );
    CommandHandler_PrintDashboardRow( "Memory", &g_memorySubsystem, 0, 100, "%" );
    CommandHandler_PrintDashboardRow( "Radiation", &g_radiationSubsystem, 0, 100, "rad" );

    printf( "%s+---------------+----------------------+-----------+----------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%sTip:%s run 'multi' to light up concurrent emergency recovery, then 'logs'.\r\n\r\n",
            TERMINAL_BRIGHT_CYAN,
            TERMINAL_RESET );
}

static void CommandHandler_PrintWatchdogStatus( void )
{
    size_t index;
    const size_t subsystemCount = sizeof( g_commandSubsystems ) / sizeof( g_commandSubsystems[ 0 ] );
    const TickType_t currentTick = xTaskGetTickCount();

    printf( "\r\n%s+---------------------------------------------------------------------+%s\r\n",
            TERMINAL_MAGENTA,
            TERMINAL_RESET );
    printf( "%s| Watchdog Monitor Status                                             |%s\r\n",
            TERMINAL_MAGENTA,
            TERMINAL_RESET );
    printf( "%s+----------------+-----------+------------+-------------+-------------+%s\r\n",
            TERMINAL_MAGENTA,
            TERMINAL_RESET );
    printf( "%s| Subsystem      | Frozen    | Fault      | Last Beat   | Restarts    |%s\r\n",
            TERMINAL_MAGENTA,
            TERMINAL_RESET );
    printf( "%s+----------------+-----------+------------+-------------+-------------+%s\r\n",
            TERMINAL_MAGENTA,
            TERMINAL_RESET );

    for( index = 0U; index < subsystemCount; index++ )
    {
        const SubsystemData_t *subsystem = g_commandSubsystems[ index ].subsystem;
        const uint32_t heartbeatAgeMs =
            ( uint32_t ) ( ( currentTick - subsystem->lastUpdateTick ) * portTICK_PERIOD_MS );
        const char *frozenColor = ( subsystem->monitorFrozen != pdFALSE ) ?
                                  TERMINAL_BRIGHT_RED :
                                  TERMINAL_BRIGHT_GREEN;
        const char *faultColor = ( subsystem->watchdogFaultActive != pdFALSE ) ?
                                 TERMINAL_BRIGHT_RED :
                                 TERMINAL_BRIGHT_GREEN;

        printf( "| %-14s | %s%-9s%s | %s%-10s%s | %7ums   | %7u     |\r\n",
                subsystem->subsystemName,
                frozenColor,
                ( subsystem->monitorFrozen != pdFALSE ) ? "yes" : "no",
                TERMINAL_RESET,
                faultColor,
                ( subsystem->watchdogFaultActive != pdFALSE ) ? "active" : "clear",
                TERMINAL_RESET,
                ( unsigned int ) heartbeatAgeMs,
                ( unsigned int ) subsystem->watchdogRestartCount );
    }

    printf( "%s+----------------+-----------+------------+-------------+-------------+%s\r\n\r\n",
            TERMINAL_MAGENTA,
            TERMINAL_RESET );
}

static CommandSubsystemEntry_t *CommandHandler_FindSubsystem( const char *commandName )
{
    size_t index;
    const size_t subsystemCount = sizeof( g_commandSubsystems ) / sizeof( g_commandSubsystems[ 0 ] );

    for( index = 0U; index < subsystemCount; index++ )
    {
        if( strcmp( commandName, g_commandSubsystems[ index ].commandName ) == 0 )
        {
            return &g_commandSubsystems[ index ];
        }
    }

    return NULL;
}

static void CommandHandler_SetSubsystemValue( const char *commandName, int32_t value )
{
    CommandSubsystemEntry_t *entry = CommandHandler_FindSubsystem( commandName );
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    if( entry == NULL )
    {
        printf( "%sERROR%s Unknown subsystem: %s\r\n",
                TERMINAL_BRIGHT_RED,
                TERMINAL_RESET,
                commandName );
        return;
    }

    entry->subsystem->currentValue = value;

    ( void ) snprintf( logBuffer,
                       sizeof( logBuffer ),
                       "%s value set to %d",
                       entry->subsystem->subsystemName,
                       ( int ) value );

    printf( "%sOK%s %s\r\n",
            TERMINAL_BRIGHT_GREEN,
            TERMINAL_RESET,
            logBuffer );
    Logger_SendMessage( LOG_SEVERITY_INFO, logBuffer );
}

static void CommandHandler_PrintStatus( void )
{
    size_t index;
    const size_t subsystemCount = sizeof( g_commandSubsystems ) / sizeof( g_commandSubsystems[ 0 ] );

    printf( "\r\n%s+--------------------------------------------------------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s| Spacecraft Subsystem Status                                              |%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s+----------------+--------+----------+-----------+-------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s| Subsystem      | Value  | State    | Emergency | Monitor Interval        |%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s+----------------+--------+----------+-----------+-------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );

    for( index = 0U; index < subsystemCount; index++ )
    {
        const SubsystemData_t *subsystem = g_commandSubsystems[ index ].subsystem;
        const char *stateString = CommandHandler_GetStateString( subsystem->currentState );
        const char *stateColor = CommandHandler_GetStateColor( subsystem->currentState );
        const char *emergencyString = ( subsystem->emergencyActive != pdFALSE ) ? "yes" : "no";
        const char *emergencyColor = ( subsystem->emergencyActive != pdFALSE ) ?
                                     TERMINAL_BRIGHT_RED :
                                     TERMINAL_BRIGHT_GREEN;

        printf( "| %-14s | %6d | %s%-8s%s | %s%-9s%s | %5ums                 |\r\n",
                subsystem->subsystemName,
                ( int ) subsystem->currentValue,
                stateColor,
                stateString,
                TERMINAL_RESET,
                emergencyColor,
                emergencyString,
                TERMINAL_RESET,
                ( unsigned int ) subsystem->monitorIntervalMs );
    }

    printf( "%s+----------------+--------+----------+-----------+-------------------------+%s\r\n\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
}

static void CommandHandler_StartMultiFailureDemo( void )
{
    Logger_SendMessage( LOG_SEVERITY_WARNING, "Multiple failure demo started" );

    g_temperatureSubsystem.currentValue = 90;
    g_batterySubsystem.currentValue = 10;
    g_communicationSubsystem.currentValue = SYSTEM_COMMUNICATION_CRITICAL;

    printf( "%sDEMO%s Multiple failure scenario injected\r\n",
            TERMINAL_BRIGHT_YELLOW,
            TERMINAL_RESET );
}

static void CommandHandler_FreezeSubsystem( CommandSubsystemEntry_t *entry )
{
    TickType_t currentTick = xTaskGetTickCount();
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    entry->subsystem->monitorFrozen = pdTRUE;
    entry->subsystem->watchdogFaultActive = pdFALSE;

    if( currentTick > pdMS_TO_TICKS( SYSTEM_WATCHDOG_TIMEOUT_MS + SYSTEM_WATCHDOG_INTERVAL_MS ) )
    {
        entry->subsystem->lastUpdateTick =
            currentTick - pdMS_TO_TICKS( SYSTEM_WATCHDOG_TIMEOUT_MS + SYSTEM_WATCHDOG_INTERVAL_MS );
    }
    else
    {
        entry->subsystem->lastUpdateTick = 1U;
    }

    ( void ) snprintf( logBuffer,
                       sizeof( logBuffer ),
                       "Simulated monitor freeze injected for %s",
                       entry->subsystem->subsystemName );

    printf( "%sFAULT%s %s\r\n",
            TERMINAL_BRIGHT_RED,
            TERMINAL_RESET,
            logBuffer );
    Logger_SendMessage( LOG_SEVERITY_WATCHDOG, logBuffer );
}

static void CommandHandler_UnfreezeSubsystem( CommandSubsystemEntry_t *entry )
{
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    entry->subsystem->monitorFrozen = pdFALSE;
    entry->subsystem->watchdogFaultActive = pdFALSE;
    entry->subsystem->lastUpdateTick = xTaskGetTickCount();

    ( void ) snprintf( logBuffer,
                       sizeof( logBuffer ),
                       "Monitor freeze cleared for %s",
                       entry->subsystem->subsystemName );

    printf( "%sRECOVERY%s %s\r\n",
            TERMINAL_BRIGHT_GREEN,
            TERMINAL_RESET,
            logBuffer );
    Logger_SendMessage( LOG_SEVERITY_RECOVERY, logBuffer );
}

static void CommandHandler_RecoverSubsystem( CommandSubsystemEntry_t *entry )
{
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    entry->subsystem->currentValue = entry->safeValue;

    ( void ) snprintf( logBuffer,
                       sizeof( logBuffer ),
                       "%s subsystem recovered",
                       entry->subsystem->subsystemName );

    printf( "%sRECOVERY%s %s\r\n",
            TERMINAL_BRIGHT_GREEN,
            TERMINAL_RESET,
            logBuffer );
    Logger_SendMessage( LOG_SEVERITY_RECOVERY, logBuffer );
}

static void CommandHandler_RecoverAllSubsystems( void )
{
    size_t index;
    const size_t subsystemCount = sizeof( g_commandSubsystems ) / sizeof( g_commandSubsystems[ 0 ] );

    for( index = 0U; index < subsystemCount; index++ )
    {
        CommandHandler_RecoverSubsystem( &g_commandSubsystems[ index ] );
    }
}

static void CommandHandler_PrintHelp( void )
{
    printf( "\r\n%s+------------------------------------------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s| Orbital System Console                                    |%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "%s+------------------------------------------------------------+%s\r\n",
            TERMINAL_CYAN,
            TERMINAL_RESET );
    printf( "  %-36s %sInject temperature value%s\r\n",
            "temp <value>",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sInject battery percentage%s\r\n",
            "battery <value>",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sInject CPU load%s\r\n",
            "cpu <value>",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sInject memory pressure%s\r\n",
            "memory <value>",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sInject radiation level%s\r\n",
            "radiation <value>",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sSet communication health%s\r\n",
            "comm <value>",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sForce communication state%s\r\n",
            "comm fail|restore",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sShow subsystem dashboard%s\r\n",
            "status",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sShow live telemetry gauges%s\r\n",
            "dashboard",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sShow recent log history%s\r\n",
            "logs",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sShow raw INFO-heavy log stream%s\r\n",
            "rawlogs",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sShow logger queue counters%s\r\n",
            "logstats",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sShow important event history%s\r\n",
            "failures",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sShow watchdog health table%s\r\n",
            "watchdog",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sSimulate frozen monitor%s\r\n",
            "freeze <target>",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sClear simulated monitor freeze%s\r\n",
            "unfreeze <target>",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sRestore safe values%s\r\n",
            "recover <target|all>",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sTrigger concurrent failures%s\r\n",
            "multi",
            TERMINAL_DIM,
            TERMINAL_RESET );
    printf( "  %-36s %sShow this command list%s\r\n\r\n",
            "help",
            TERMINAL_DIM,
            TERMINAL_RESET );
}

static BaseType_t CommandHandler_ReadChar( char *receivedChar )
{
#ifdef _WIN32
    int inputChar = getchar();

    if( inputChar == EOF )
    {
        return pdFALSE;
    }

    *receivedChar = ( char ) inputChar;
    return pdTRUE;
#else
    if( ( COMMAND_UART0_STATE & COMMAND_UART_RX_READY ) == 0U )
    {
        return pdFALSE;
    }

    *receivedChar = ( char ) ( COMMAND_UART0_DATA & 0xFFU );
    return pdTRUE;
#endif
}

static void CommandHandler_EnableInput( void )
{
#ifndef _WIN32
    COMMAND_UART0_CTRL |= COMMAND_UART_RX_ENABLE;
#endif
}

void CommandHandler_ProcessCommand( const char *command )
{
    char commandName[ COMMAND_NAME_LENGTH ];
    char argument[ COMMAND_NAME_LENGTH ];
    long parsedValue;

    if( command == NULL )
    {
        return;
    }

    if( sscanf( command, " %23s %ld", commandName, &parsedValue ) == 2 )
    {
        CommandHandler_SetSubsystemValue( commandName, ( int32_t ) parsedValue );
        return;
    }

    if( sscanf( command, " %23s %23s", commandName, argument ) == 2 )
    {
        if( strcmp( commandName, "comm" ) == 0 )
        {
            if( strcmp( argument, "fail" ) == 0 )
            {
                CommandHandler_SetSubsystemValue( "comm", SYSTEM_COMMUNICATION_CRITICAL );
                return;
            }

            if( strcmp( argument, "restore" ) == 0 )
            {
                CommandHandler_SetSubsystemValue( "comm", SYSTEM_COMMUNICATION_HEALTHY );
                return;
            }
        }

        if( strcmp( commandName, "recover" ) == 0 )
        {
            if( strcmp( argument, "all" ) == 0 )
            {
                CommandHandler_RecoverAllSubsystems();
                return;
            }

            CommandSubsystemEntry_t *entry = CommandHandler_FindSubsystem( argument );

            if( entry != NULL )
            {
                CommandHandler_RecoverSubsystem( entry );
            }
            else
            {
                printf( "%sERROR%s Unknown subsystem: %s\r\n",
                        TERMINAL_BRIGHT_RED,
                        TERMINAL_RESET,
                        argument );
            }

            return;
        }

        if( strcmp( commandName, "freeze" ) == 0 )
        {
            CommandSubsystemEntry_t *entry = CommandHandler_FindSubsystem( argument );

            if( entry != NULL )
            {
                CommandHandler_FreezeSubsystem( entry );
            }
            else
            {
                printf( "%sERROR%s Unknown subsystem: %s\r\n",
                        TERMINAL_BRIGHT_RED,
                        TERMINAL_RESET,
                        argument );
            }

            return;
        }

        if( strcmp( commandName, "unfreeze" ) == 0 )
        {
            CommandSubsystemEntry_t *entry = CommandHandler_FindSubsystem( argument );

            if( entry != NULL )
            {
                CommandHandler_UnfreezeSubsystem( entry );
            }
            else
            {
                printf( "%sERROR%s Unknown subsystem: %s\r\n",
                        TERMINAL_BRIGHT_RED,
                        TERMINAL_RESET,
                        argument );
            }

            return;
        }
    }

    if( sscanf( command, " %23s", commandName ) == 1 )
    {
        if( strcmp( commandName, "status" ) == 0 )
        {
            CommandHandler_PrintStatus();
            return;
        }

        if( strcmp( commandName, "dashboard" ) == 0 )
        {
            CommandHandler_PrintDashboard();
            return;
        }

        if( strcmp( commandName, "logs" ) == 0 )
        {
            Logger_PrintHistory();
            return;
        }

        if( strcmp( commandName, "rawlogs" ) == 0 )
        {
            Logger_PrintRawHistory();
            return;
        }

        if( strcmp( commandName, "logstats" ) == 0 )
        {
            Logger_PrintStats();
            return;
        }

        if( strcmp( commandName, "failures" ) == 0 )
        {
            Logger_PrintFailureHistory();
            return;
        }

        if( strcmp( commandName, "watchdog" ) == 0 )
        {
            CommandHandler_PrintWatchdogStatus();
            return;
        }

        if( strcmp( commandName, "multi" ) == 0 )
        {
            CommandHandler_StartMultiFailureDemo();
            return;
        }

        if( strcmp( commandName, "help" ) == 0 )
        {
            CommandHandler_PrintHelp();
            return;
        }
    }

    printf( "%sERROR%s Invalid command. Type 'help' for available commands.\r\n",
            TERMINAL_BRIGHT_RED,
            TERMINAL_RESET );
}

void CommandHandler_Task( void *pvParameters )
{
    char commandBuffer[ COMMAND_INPUT_LENGTH ];
    size_t commandIndex = 0U;

    ( void ) pvParameters;

    CommandHandler_EnableInput();
    CommandHandler_PrintHelp();
    CommandHandler_MarkInputActive( pdFALSE );
    printf( "%sorbital>%s ", TERMINAL_BRIGHT_CYAN, TERMINAL_RESET );

    for( ;; )
    {
        char receivedChar;

        if( CommandHandler_ReadChar( &receivedChar ) == pdFALSE )
        {
            vTaskDelay( pdMS_TO_TICKS( 50U ) );
            continue;
        }

        if( ( receivedChar == '\r' ) || ( receivedChar == '\n' ) )
        {
            printf( "\r\n" );
            commandBuffer[ commandIndex ] = '\0';

            if( commandIndex > 0U )
            {
                CommandHandler_ProcessCommand( commandBuffer );
            }

            commandIndex = 0U;
            CommandHandler_MarkInputActive( pdFALSE );
            printf( "%sorbital>%s ", TERMINAL_BRIGHT_CYAN, TERMINAL_RESET );
        }
        else if( commandIndex < ( COMMAND_INPUT_LENGTH - 1U ) )
        {
            commandBuffer[ commandIndex ] = receivedChar;
            commandIndex++;
            CommandHandler_MarkInputActive( pdTRUE );
            printf( "%c", receivedChar );
        }
    }
}
