/**
 * @file telemetry_data.h
 * @brief Telemetry data structures and MQTT configurations for Smart Garden ESP32 Display Node.
 */

#ifndef TELEMETRY_DATA_H
#define TELEMETRY_DATA_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// -- Wi-Fi & MQTT Default Configuration --------------------------------
#ifndef DEFAULT_WIFI_SSID
#define DEFAULT_WIFI_SSID       ""
#endif

#ifndef DEFAULT_WIFI_PASS
#define DEFAULT_WIFI_PASS       ""
#endif

#ifndef DEFAULT_MQTT_URI
// Matches leaf/docs/MQTT_API.md default URI
#define DEFAULT_MQTT_URI        "wss://mqtt.hungthinhcloud.freeddns.org:443"
#endif

#ifndef DEFAULT_MQTT_BASE_TOPIC
#define DEFAULT_MQTT_BASE_TOPIC "miotGarden"
#endif

#define MAX_NODE_ID_LEN         32
#define MAX_ALERT_MSG_LEN       48
#define MAX_RECENT_ALERTS       5
#define CHART_HISTORY_SECS      90

#define CO2_MIN_PPM             0
#define CO2_MAX_PPM             2000
#define CO2_ALERT_THRESHOLD_PPM 1500
#define TEMP_ALERT_THRESHOLD_C  35.0f
#define HUM_ALERT_LOW_RH        30.0f

/**
 * @brief Telemetry packet received from sensor nodes over MQTT (decoded format)
 */
typedef struct {
    char     node_id[MAX_NODE_ID_LEN];     // Sensor node ID (e.g. "slave-a1b2")
    float    temperature;                  // Ambient temperature in degrees Celsius
    float    humidity;                     // Relative humidity (0.0 - 100.0 %RH)
    uint16_t co2_ppm;                      // CO2 concentration in ppm (0..50000)
    bool     co2_valid;                    // Sensor valid flag for CO2 (ES-CO2-01)
    bool     th_valid;                     // Sensor valid flag for Temp/Humidity (SHT40)
    uint8_t  alert_code;                   // Alert code (0 = Normal, 1 = Temp High, 2 = CO2 High, 3 = Modbus Error, 4 = Offline)
    char     alert_msg[MAX_ALERT_MSG_LEN]; // Short description text
    uint32_t uptime_s;                     // Node uptime in seconds
    int32_t  rssi;                         // Wi-Fi RSSI in dBm
} SmartGardenPacket;

/**
 * @brief Alert log entry displayed on screen
 */
typedef struct {
    char     node_id[MAX_NODE_ID_LEN];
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
    uint16_t    current_co2_ppm;
    uint32_t    last_pkt_time_ms;
    char        active_node_id[MAX_NODE_ID_LEN];
    bool        has_data;
    GardenAlert recent_alerts[MAX_RECENT_ALERTS];
    uint8_t     alert_count;
} GardenDisplayState;

#ifdef __cplusplus
}
#endif

#endif // TELEMETRY_DATA_H
