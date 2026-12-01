/**
 * @file display_hal.h
 * @brief Display Hardware Abstraction Layer for ESP32-3248S035 (ST7796 3.5" CYD).
 */

#ifndef DISPLAY_HAL_H
#define DISPLAY_HAL_H

#include <stdint.h>
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SCREEN_WIDTH   480
#define SCREEN_HEIGHT  320

/**
 * @brief Initializes display hardware (ST7796, dual backlights) and LVGL 9 display driver.
 */
void display_hal_init(void);

/**
 * @brief Runs LVGL timer handler and returns the recommended sleep/delay time in ms.
 *
 * @return Milliseconds until next timer expires.
 */
uint32_t display_hal_tick(void);

#ifdef __cplusplus
}
#endif

#endif // DISPLAY_HAL_H
