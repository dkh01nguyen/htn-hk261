/**
 * @file ui.h
 * @brief UI Controller header for Smart Garden ESP32-3248S035 Display (LVGL 9).
 */

#ifndef UI_H
#define UI_H

#include <stdint.h>
#include <stdbool.h>
#include "telemetry_data.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initializes LVGL styles, screens, containers, and 4 primary widgets.
 */
void ui_init(void);

/**
 * @brief Updates telemetry readouts, gauges, and pushes new alerts if present.
 *
 * @param pkt Newly received packet from MQTT subscriber.
 */
void ui_update_telemetry(const SmartGardenPacket *pkt);

/**
 * @brief 1Hz timer tick to advance the 90-second temperature chart and refresh alert elapsed times.
 */
void ui_tick_1hz(void);

/**
 * @brief Adds an alert to the circular 5-alert display buffer.
 */
void ui_add_alert(const char *node_id, uint8_t alert_code, const char *msg);

#ifdef __cplusplus
}
#endif

#endif // UI_H
