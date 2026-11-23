/**
 * @file telemetry_data.h
 * @brief Telemetry data structures for Smart Garden ESP32 Display Node.
 */

#ifndef TELEMETRY_DATA_H
#define TELEMETRY_DATA_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// -- Wi-Fi Channel Configuration ---------------------------------------
// To change the Wi-Fi channel in the future, modify this value (1-14).
// Ensure all transmitting sensor nodes use the exact same channel.
#define ESPNOW_WIFI_CHANNEL 1

#define MAX_ALERT_MSG_LEN   32
#define MAX_RECENT_ALERTS   5
#define CHART_HISTORY_SECS  90

/**
 * @brief Telemetry packet received from sensor nodes over ESP-NOW (packed format)
 */
typedef struct __attribute__((packed)) {
    uint8_t  node_id;                      // Sensor node ID (e.g. 1 = Zone A, 2 = Zone B)
    float    temperature;                  // Ambient temperature in degrees Celsius
    float    humidity;                     // Humidity or soil moisture (0.0 - 100.0%)
    float    light_lux;                    // Light intensity (Lux or percentage)
    uint8_t  alert_code;                   // Alert code (0 = Normal, 1 = Temp High, 2 = Dry Soil, 3 = Low Reservoir, 4 = Rain)
    char     alert_msg[MAX_ALERT_MSG_LEN]; // Short description text
    uint32_t uptime_s;                     // Node uptime in seconds
} SmartGardenPacket;

/**
 * @brief Alert log entry displayed on screen
 */
typedef struct {
    uint8_t  node_id;
    uint8_t  alert_code;
    char     msg[MAX_ALERT_MSG_LEN];
    uint32_t received_at_ms;
    bool     is_valid;
} GardenAlert;

/**
 * @brief Current display state on the central screen node
 */
typedef struct {
    float       current_temp;
    float       current_humidity;
    float       current_light;
    uint32_t    last_pkt_time_ms;
    uint8_t     active_node_id;
    bool        has_data;
    GardenAlert recent_alerts[MAX_RECENT_ALERTS];
    uint8_t     alert_count;
} GardenDisplayState;

#ifdef __cplusplus
}
#endif

#endif // TELEMETRY_DATA_H
