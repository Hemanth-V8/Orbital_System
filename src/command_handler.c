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
        printf( "Unknown subsystem: %s\r\n", commandName );
        return;
    }

    entry->subsystem->currentValue = value;

    ( void ) snprintf( logBuffer,
                       sizeof( logBuffer ),
                       "%s value set to %d",
                       entry->subsystem->subsystemName,
                       ( int ) value );

    printf( "%s\r\n", logBuffer );
    Logger_SendMessage( LOG_SEVERITY_INFO, logBuffer );
}

static void CommandHandler_PrintStatus( void )
{
    size_t index;
    const size_t subsystemCount = sizeof( g_commandSubsystems ) / sizeof( g_commandSubsystems[ 0 ] );

    printf( "\r\nSubsystem Status\r\n" );
    printf( "----------------\r\n" );

    for( index = 0U; index < subsystemCount; index++ )
    {
        const SubsystemData_t *subsystem = g_commandSubsystems[ index ].subsystem;

        printf( "%-14s value=%d state=%s emergency=%s interval=%ums\r\n",
                subsystem->subsystemName,
                ( int ) subsystem->currentValue,
                CommandHandler_GetStateString( subsystem->currentState ),
                ( subsystem->emergencyActive != pdFALSE ) ? "yes" : "no",
                ( unsigned int ) subsystem->monitorIntervalMs );
    }

    printf( "\r\n" );
}

static void CommandHandler_StartMultiFailureDemo( void )
{
    Logger_SendMessage( LOG_SEVERITY_WARNING, "Multiple failure demo started" );

    g_temperatureSubsystem.currentValue = 90;
    g_batterySubsystem.currentValue = 10;
    g_communicationSubsystem.currentValue = SYSTEM_COMMUNICATION_CRITICAL;

    printf( "Multiple failure demo injected\r\n" );
}

static void CommandHandler_RecoverSubsystem( CommandSubsystemEntry_t *entry )
{
    char logBuffer[ LOG_MESSAGE_LENGTH ];

    entry->subsystem->currentValue = entry->safeValue;

    ( void ) snprintf( logBuffer,
                       sizeof( logBuffer ),
                       "%s subsystem recovered",
                       entry->subsystem->subsystemName );

    printf( "%s\r\n", logBuffer );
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
    printf( "\r\nAvailable commands:\r\n" );
    printf( "  temp <value>\r\n" );
    printf( "  battery <value>\r\n" );
    printf( "  cpu <value>\r\n" );
    printf( "  memory <value>\r\n" );
    printf( "  radiation <value>\r\n" );
    printf( "  comm <value>\r\n" );
    printf( "  comm fail|restore\r\n" );
    printf( "  status\r\n" );
    printf( "  recover temp|battery|cpu|memory|radiation|comm|all\r\n" );
    printf( "  multi\r\n" );
    printf( "  help\r\n\r\n" );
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
                printf( "Unknown subsystem: %s\r\n", argument );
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

    printf( "Invalid command. Type 'help' for available commands.\r\n" );
}

void CommandHandler_Task( void *pvParameters )
{
    char commandBuffer[ COMMAND_INPUT_LENGTH ];
    size_t commandIndex = 0U;

    ( void ) pvParameters;

    CommandHandler_EnableInput();
    CommandHandler_PrintHelp();
    printf( "orbital> " );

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
            printf( "orbital> " );
        }
        else if( commandIndex < ( COMMAND_INPUT_LENGTH - 1U ) )
        {
            commandBuffer[ commandIndex ] = receivedChar;
            commandIndex++;
            printf( "%c", receivedChar );
        }
    }
}
