/**
 * @file main.cpp
 * @brief Smart Garden Central Display Node — Firmware Entry Point
 *
 * Runs on ESP32-3248S035R (ST7796 3.5"" TFT, 480x320).
 * Orchestrates ST7796 display HAL, LVGL 9 dashboard UI, and ESP-NOW receiver.
 */

#include <Arduino.h>
#include "telemetry_data.h"
#include "display_hal.h"
#include "espnow_receiver.h"
#include "ui.h"

#define BAUD_RATE 115200

static SmartGardenPacket s_rx_packet;

void setup()
{
    // 1. Initialize serial for telemetry logs and diagnostics
    Serial.begin(BAUD_RATE);
    delay(200);
    Serial.println("\n==========================================");
    Serial.println("  ESP32 SMART GARDEN DISPLAY (3248S035R)  ");
    Serial.println("==========================================");

    // 2. Initialize display hardware and LVGL engine (ST7796 + double buffering)
    display_hal_init();

    // 3. Construct 4 primary widgets conforming to 5-color palette & 20px radius
    ui_init();

    // 4. Initialize ESP-NOW wireless receiver with FreeRTOS queue
    if (!espnow_receiver_init()) {
        Serial.println("[ERROR] Failed to initialize ESP-NOW receiver!");
    }

    // 5. Trigger immediate initial render
    display_hal_tick();
    Serial.println("[SYSTEM] Ready and listening for ESP-NOW sensor packets.");
}

void loop()
{
    // 1. Poll incoming ESP-NOW packets from the FreeRTOS queue (non-blocking)
    while (espnow_receiver_pop(&s_rx_packet)) {
        Serial.printf("[RX Node %d] Temp: %.1f C, Hum: %.1f%%, Light: %.1f%%, AlertCode: %d, Msg: %s\n",
                      s_rx_packet.node_id,
                      s_rx_packet.temperature,
                      s_rx_packet.humidity,
                      s_rx_packet.light_lux,
                      s_rx_packet.alert_code,
                      s_rx_packet.alert_msg);

        // Update UI gauges, chart, and alert log box
        ui_update_telemetry(&s_rx_packet);
    }

    // 2. LVGL tick handling and display flush
    uint32_t next_ms = display_hal_tick();

    // 3. Adaptive non-blocking yield (prevents watchdog starvation while staying responsive)
    if (next_ms > 5) {
        delay(5);
    } else if (next_ms > 0) {
        delay(next_ms);
    } else {
        yield();
    }
}
