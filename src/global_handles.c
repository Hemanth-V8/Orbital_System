#include "global_handles.h"

QueueHandle_t g_loggerQueueHandle = NULL;
EventGroupHandle_t g_systemEventGroup = NULL;

TaskHandle_t g_loggerTaskHandle = NULL;
TaskHandle_t g_commandTaskHandle = NULL;
TaskHandle_t g_emergencyManagerTaskHandle = NULL;
TaskHandle_t g_watchdogTaskHandle = NULL;
TaskHandle_t g_temperatureMonitorTaskHandle = NULL;
TaskHandle_t g_batteryMonitorTaskHandle = NULL;
TaskHandle_t g_communicationMonitorTaskHandle = NULL;
TaskHandle_t g_cpuMonitorTaskHandle = NULL;
TaskHandle_t g_memoryMonitorTaskHandle = NULL;
TaskHandle_t g_radiationMonitorTaskHandle = NULL;
