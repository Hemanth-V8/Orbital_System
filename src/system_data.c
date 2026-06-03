#include "system_config.h"
#include "system_types.h"
#include "subsystem_states.h"

SubsystemData_t g_temperatureSubsystem =
{
    .subsystemName = "Temperature",
    .currentValue = 50,
    .warningThreshold = SYSTEM_TEMPERATURE_WARNING_C,
    .criticalThreshold = SYSTEM_TEMPERATURE_CRITICAL_C,
    .currentState = SUBSYSTEM_STATE_NORMAL,
    .lastUpdateTick = 0,
    .emergencyActive = pdFALSE,
    .monitorFrozen = pdFALSE,
    .watchdogFaultActive = pdFALSE,
    .monitorIntervalMs = SYSTEM_MONITOR_NORMAL_INTERVAL_MS,
    .watchdogRestartCount = 0U
};

SubsystemData_t g_batterySubsystem =
{
    .subsystemName = "Battery",
    .currentValue = 61,
    .warningThreshold = SYSTEM_BATTERY_WARNING_PERCENT,
    .criticalThreshold = SYSTEM_BATTERY_CRITICAL_PERCENT,
    .currentState = SUBSYSTEM_STATE_NORMAL,
    .lastUpdateTick = 0,
    .emergencyActive = pdFALSE,
    .monitorFrozen = pdFALSE,
    .watchdogFaultActive = pdFALSE,
    .monitorIntervalMs = SYSTEM_MONITOR_NORMAL_INTERVAL_MS,
    .watchdogRestartCount = 0U
};

SubsystemData_t g_communicationSubsystem =
{
    .subsystemName = "Communication",
    .currentValue = SYSTEM_COMMUNICATION_HEALTHY,
    .warningThreshold = SYSTEM_COMMUNICATION_WARNING,
    .criticalThreshold = SYSTEM_COMMUNICATION_CRITICAL,
    .currentState = SUBSYSTEM_STATE_NORMAL,
    .lastUpdateTick = 0,
    .emergencyActive = pdFALSE,
    .monitorFrozen = pdFALSE,
    .watchdogFaultActive = pdFALSE,
    .monitorIntervalMs = SYSTEM_MONITOR_NORMAL_INTERVAL_MS,
    .watchdogRestartCount = 0U
};

SubsystemData_t g_cpuSubsystem =
{
    .subsystemName = "CPU",
    .currentValue = 37,
    .warningThreshold = SYSTEM_CPU_WARNING_PERCENT,
    .criticalThreshold = SYSTEM_CPU_CRITICAL_PERCENT,
    .currentState = SUBSYSTEM_STATE_NORMAL,
    .lastUpdateTick = 0,
    .emergencyActive = pdFALSE,
    .monitorFrozen = pdFALSE,
    .watchdogFaultActive = pdFALSE,
    .monitorIntervalMs = SYSTEM_MONITOR_NORMAL_INTERVAL_MS,
    .watchdogRestartCount = 0U
};

SubsystemData_t g_memorySubsystem =
{
    .subsystemName = "Memory",
    .currentValue = 42,
    .warningThreshold = SYSTEM_MEMORY_WARNING_PERCENT,
    .criticalThreshold = SYSTEM_MEMORY_CRITICAL_PERCENT,
    .currentState = SUBSYSTEM_STATE_NORMAL,
    .lastUpdateTick = 0,
    .emergencyActive = pdFALSE,
    .monitorFrozen = pdFALSE,
    .watchdogFaultActive = pdFALSE,
    .monitorIntervalMs = SYSTEM_MONITOR_NORMAL_INTERVAL_MS,
    .watchdogRestartCount = 0U
};

SubsystemData_t g_radiationSubsystem =
{
    .subsystemName = "Radiation",
    .currentValue = 17,
    .warningThreshold = SYSTEM_RADIATION_WARNING_RAD,
    .criticalThreshold = SYSTEM_RADIATION_CRITICAL_RAD,
    .currentState = SUBSYSTEM_STATE_NORMAL,
    .lastUpdateTick = 0,
    .emergencyActive = pdFALSE,
    .monitorFrozen = pdFALSE,
    .watchdogFaultActive = pdFALSE,
    .monitorIntervalMs = SYSTEM_MONITOR_NORMAL_INTERVAL_MS,
    .watchdogRestartCount = 0U
};
