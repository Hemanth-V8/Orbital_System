#ifndef MONITOR_H
#define MONITOR_H

#include "FreeRTOS.h"

void Temperature_MonitorTask( void *pvParameters );
void Battery_MonitorTask( void *pvParameters );
void Communication_MonitorTask( void *pvParameters );
void CPU_MonitorTask( void *pvParameters );
void Memory_MonitorTask( void *pvParameters );
void Radiation_MonitorTask( void *pvParameters );

#endif /* MONITOR_H */
