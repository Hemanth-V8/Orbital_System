#ifndef COMMAND_HANDLER_H
#define COMMAND_HANDLER_H

#include "FreeRTOS.h"

void CommandHandler_Task( void *pvParameters );
void CommandHandler_ProcessCommand( const char *command );
BaseType_t CommandHandler_IsInputActive( void );

#endif /* COMMAND_HANDLER_H */
