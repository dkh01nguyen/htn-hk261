#ifndef MIOT_TELEMETRY_TASK_H
#define MIOT_TELEMETRY_TASK_H

// Call from task context. A false->true edge wakes telemetry immediately.
// While offline, pending edges coalesce into one report after reconnection.
void setAnomaly(bool detected);
bool getAnomaly();
void telemetryTask(void* parameter);

#endif  // MIOT_TELEMETRY_TASK_H
