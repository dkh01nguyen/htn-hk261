/**
 * @file display_hal.cpp
 * @brief Hardware abstraction layer implementation for ST7796 TFT with LVGL 9 double-buffering.
 */

#include "display_hal.h"
#include <Arduino.h>
#include <SPI.h>
#include <TFT_eSPI.h>

// Draw buffer sizing: 480 * 12 pixels = 5760 pixels = 11520 bytes each
// Optimized for DRAM coexistence with ESP-NOW Wi-Fi stack
#define DRAW_BUF_PIXELS (SCREEN_WIDTH * 12)

static TFT_eSPI tft = TFT_eSPI();
static uint16_t draw_buf_1[DRAW_BUF_PIXELS];
static uint16_t draw_buf_2[DRAW_BUF_PIXELS];

static void disp_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);

    tft.startWrite();
    tft.setAddrWindow(area->x1, area->y1, w, h);
    tft.pushColors((uint16_t *)px_map, w * h, true);
    tft.endWrite();

    lv_display_flush_ready(disp);
}

static uint32_t lv_tick_cb(void)
{
    return millis();
}

void display_hal_init(void)
{
    // Backlight initialization:
    // GPIO 27: 3.5"" CYD (ESP32-3248S035)
    // GPIO 21: 2.8"" CYD backward compatibility
    pinMode(27, OUTPUT);
    digitalWrite(27, HIGH);
    pinMode(21, OUTPUT);
    digitalWrite(21, HIGH);

    // Initialize TFT controller
    tft.init();
    tft.setRotation(1);  // Landscape (480 x 320)
    tft.fillScreen(TFT_BLACK);
    delay(50);

    // Initialize LVGL
    lv_init();
    lv_tick_set_cb(lv_tick_cb);

    // Create LVGL display with double buffers for parallel rendering & SPI flush
    lv_display_t *disp = lv_display_create(SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_display_set_flush_cb(disp, disp_flush_cb);
    lv_display_set_buffers(disp, draw_buf_1, draw_buf_2, sizeof(draw_buf_1),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
}

uint32_t display_hal_tick(void)
{
    return lv_timer_handler();
}
