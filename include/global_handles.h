#ifndef GLOBAL_HANDLES_H
#define GLOBAL_HANDLES_H

#include "FreeRTOS.h"
#include "event_groups.h"
#include "queue.h"
#include "task.h"

extern QueueHandle_t g_loggerQueueHandle;
extern EventGroupHandle_t g_systemEventGroup;

extern TaskHandle_t g_loggerTaskHandle;
extern TaskHandle_t g_commandTaskHandle;
extern TaskHandle_t g_emergencyManagerTaskHandle;
extern TaskHandle_t g_watchdogTaskHandle;
extern TaskHandle_t g_temperatureMonitorTaskHandle;
extern TaskHandle_t g_batteryMonitorTaskHandle;
extern TaskHandle_t g_communicationMonitorTaskHandle;
extern TaskHandle_t g_cpuMonitorTaskHandle;
extern TaskHandle_t g_memoryMonitorTaskHandle;
extern TaskHandle_t g_radiationMonitorTaskHandle;

#endif /* GLOBAL_HANDLES_H */
