/**
 * @file main.cpp
 * @brief Smart Garden Central Display Node — Firmware Entry Point
 *
 * Runs on ESP32-3248S035R (ST7796 3.5" TFT, 480x320).
 * Orchestrates ST7796 display HAL, LVGL 9 dashboard UI, and MQTT Subscriber.
 * Conforms to leaf/docs/MQTT_API.md protocol specification.
 */

#include <Arduino.h>
#include "telemetry_data.h"
#include "display_hal.h"
#include "mqtt_receiver.h"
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
    Serial.println("  MQTT Mode (miotGarden Protocol)        ");
    Serial.println("==========================================");

    // 2. Initialize display hardware and LVGL engine (ST7796 + double buffering)
    display_hal_init();

    // 3. Construct 4 primary widgets: Temp chart, Humidity arc, CO2 ppm arc, and Alert log
    ui_init();

    // 4. Initialize Wi-Fi Station and MQTT subscriber client
    if (!mqtt_receiver_init()) {
        Serial.println("[ERROR] Failed to initialize MQTT receiver!");
    }

    // 5. Trigger immediate initial render
    display_hal_tick();
    Serial.println("[SYSTEM] Ready and listening for MQTT telemetry topics.");
}

void loop()
{
    // 1. Network maintenance tick (Wi-Fi reconnection tracking)
    mqtt_receiver_tick();

    // 2. Poll incoming MQTT telemetry/status packets from the FreeRTOS queue (non-blocking)
    while (mqtt_receiver_pop(&s_rx_packet)) {
        Serial.printf("[RX %s] Temp: %.1f C, Hum: %.1f%%, CO2: %u ppm, AlertCode: %d, Msg: %s\n",
                      s_rx_packet.node_id,
                      s_rx_packet.temperature,
                      s_rx_packet.humidity,
                      s_rx_packet.co2_ppm,
                      s_rx_packet.alert_code,
                      s_rx_packet.alert_msg);

        // Update UI gauges, chart, and alert log box
        ui_update_telemetry(&s_rx_packet);
    }

    // 3. LVGL tick handling and display flush
    uint32_t next_ms = display_hal_tick();

    // 4. Adaptive non-blocking yield (prevents watchdog starvation while staying responsive)
    if (next_ms > 5) {
        delay(5);
    } else if (next_ms > 0) {
        delay(next_ms);
    } else {
        yield();
    }
}
