#ifndef MIOT_CONFIG_H
#define MIOT_CONFIG_H

#define MIOT_RS485_BAUD 9600
#define MIOT_CO2_SLAVE_ID 1
#define MIOT_TH_SLAVE_ID 2
// Verified against the ES-CO2-01 connected to this node.
#define MIOT_CO2_REGISTER 0x0001
#define MIOT_SENSOR_POLL_MS 2000
#define MIOT_TELEMETRY_INTERVAL_MS 30000
// ModbusMaster 2.0.1 has a fixed private response timeout; this mirrors it for freshness checks.
// Changing this value does not reconfigure the library timeout.
#define MIOT_MODBUS_TIMEOUT_MS 2000
#define MIOT_WIFI_RETRY_MS 10000
#define MIOT_MQTT_BASE_TOPIC "miotGarden"
#define MIOT_FIRMWARE_VERSION "0.1.0"

// ESP-IDF FreeRTOS task stack sizes are bytes, not words.
#define MIOT_CO2_TASK_CORE 1
#define MIOT_TH_TASK_CORE 1
#define MIOT_TELEMETRY_TASK_CORE 0
#define MIOT_CO2_TASK_PRIORITY 2
#define MIOT_TH_TASK_PRIORITY 2
#define MIOT_TELEMETRY_TASK_PRIORITY 1
#define MIOT_CO2_TASK_STACK_BYTES 4096
#define MIOT_TH_TASK_STACK_BYTES 4096
#define MIOT_TELEMETRY_TASK_STACK_BYTES 8192

static_assert(MIOT_CO2_SLAVE_ID >= 1 && MIOT_CO2_SLAVE_ID <= 247);
static_assert(MIOT_TH_SLAVE_ID >= 1 && MIOT_TH_SLAVE_ID <= 247);
static_assert(MIOT_CO2_SLAVE_ID != MIOT_TH_SLAVE_ID, "Each Modbus sensor needs a unique ID");
static_assert(MIOT_SENSOR_POLL_MS > 0 && MIOT_TELEMETRY_INTERVAL_MS > 0);

#endif  // MIOT_CONFIG_H
