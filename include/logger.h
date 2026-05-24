#ifndef LOGGER_H
#define LOGGER_H

#include "FreeRTOS.h"

#include "system_types.h"

void Logger_SendMessage( LogSeverity_t severity, const char *message );
void Logger_Task( void *pvParameters );

#endif /* LOGGER_H */
