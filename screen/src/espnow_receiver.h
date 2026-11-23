/**
 * @file espnow_receiver.h
 * @brief Thread-safe ESP-NOW Receiver Module for Smart Garden Display.
 */

#ifndef ESPNOW_RECEIVER_H
#define ESPNOW_RECEIVER_H

#include <stdbool.h>
#include "telemetry_data.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initializes Wi-Fi in Station mode and registers the ESP-NOW receive callback.
 * @return true if initialized successfully, false otherwise.
 */
bool espnow_receiver_init(void);

/**
 * @brief Retrieves the next received packet from the internal queue. Non-blocking.
 *
 * @param[out] out_pkt Pointer to write the packet into.
 * @return true if a packet was popped, false if queue is empty.
 */
bool espnow_receiver_pop(SmartGardenPacket *out_pkt);

/**
 * @brief Returns the local Wi-Fi MAC address formatted as a C string.
 */
const char *espnow_receiver_get_mac_str(void);

#ifdef __cplusplus
}
#endif

#endif // ESPNOW_RECEIVER_H
