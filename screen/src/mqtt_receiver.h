/**
 * @file mqtt_receiver.h
 * @brief Thread-safe Wi-Fi and MQTT Subscriber Module with deep diagnostics.
 * Conforms to leaf/docs/MQTT_API.md specification.
 */

#ifndef MQTT_RECEIVER_H
#define MQTT_RECEIVER_H

#include <stdbool.h>
#include "telemetry_data.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CONN_STATE_DISCONNECTED = 0,
    CONN_STATE_WIFI_CONNECTING,
    CONN_STATE_WIFI_CONNECTED,
    CONN_STATE_MQTT_CONNECTING,
    CONN_STATE_MQTT_CONNECTED,
    CONN_STATE_ERROR
} CommConnectionState;

/**
 * @brief Initializes Wi-Fi STA and MQTT subscriber client with deep event diagnostics.
 * @return true if initialized successfully, false otherwise.
 */
bool mqtt_receiver_init(void);

/**
 * @brief Retrieves the next received telemetry or status packet from the internal queue. Non-blocking.
 *
 * @param[out] out_pkt Pointer to write the packet into.
 * @return true if a packet was popped, false if queue is empty.
 */
bool mqtt_receiver_pop(SmartGardenPacket *out_pkt);

/**
 * @brief Retrieves current connection state enum.
 */
CommConnectionState mqtt_receiver_get_connection_state(void);

/**
 * @brief Returns true if MQTT client is currently connected.
 */
bool mqtt_receiver_is_connected(void);

/**
 * @brief Periodic maintenance tick for Wi-Fi and MQTT reconnection handling.
 */
void mqtt_receiver_tick(void);

/**
 * @brief Returns local IP address as string.
 */
const char *mqtt_receiver_get_ip_str(void);

/**
 * @brief Returns Wi-Fi RSSI in dBm.
 */
int8_t mqtt_receiver_get_wifi_rssi(void);

/**
 * @brief Returns live diagnostic status text to display on screen header.
 */
const char *mqtt_receiver_get_diagnostic_str(void);

#ifdef __cplusplus
}
#endif

#endif // MQTT_RECEIVER_H
