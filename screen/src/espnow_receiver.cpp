/**
 * @file espnow_receiver.cpp
 * @brief Thread-safe ESP-NOW Receiver Implementation with FreeRTOS Queue.
 */

#include "espnow_receiver.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

#define ESPNOW_QUEUE_LEN 16

static QueueHandle_t s_espnow_queue = NULL;
static char s_mac_str[20] = {0};

static void on_espnow_data_recv(const uint8_t *mac_addr, const uint8_t *data, int data_len)
{
    if (data == NULL || data_len != (int)sizeof(SmartGardenPacket) || s_espnow_queue == NULL) {
        return;
    }

    SmartGardenPacket pkt;
    memcpy(&pkt, data, sizeof(SmartGardenPacket));

    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xQueueSendFromISR(s_espnow_queue, &pkt, &xHigherPriorityTaskWoken);
    if (xHigherPriorityTaskWoken == pdTRUE) {
        portYIELD_FROM_ISR();
    }
}

bool espnow_receiver_init(void)
{
    // 1. Create FreeRTOS Queue for safe thread handover
    s_espnow_queue = xQueueCreate(ESPNOW_QUEUE_LEN, sizeof(SmartGardenPacket));
    if (s_espnow_queue == NULL) {
        Serial.println("[ESPNOW] Failed to create queue");
        return false;
    }

    // 2. Configure Wi-Fi in Station mode with sleep disabled for real-time reception
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();

    // Cache MAC address string
    String mac = WiFi.macAddress();
    strncpy(s_mac_str, mac.c_str(), sizeof(s_mac_str) - 1);
    s_mac_str[sizeof(s_mac_str) - 1] = '\0';
    Serial.printf("[ESPNOW] Station MAC: %s\n", s_mac_str);

    // 3. Set Wi-Fi Channel
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_channel(ESPNOW_WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
    esp_wifi_set_promiscuous(false);
    Serial.printf("[ESPNOW] Wi-Fi set to Channel %d\n", ESPNOW_WIFI_CHANNEL);

    // 4. Initialize ESP-NOW protocol
    if (esp_now_init() != ESP_OK) {
        Serial.println("[ESPNOW] esp_now_init() failed!");
        return false;
    }

    // 5. Register receive callback
    esp_err_t err = esp_now_register_recv_cb(on_espnow_data_recv);
    if (err != ESP_OK) {
        Serial.printf("[ESPNOW] Failed to register recv cb: %d\n", err);
        return false;
    }

    Serial.println("[ESPNOW] Initialized successfully. Ready to receive.");
    return true;
}

bool espnow_receiver_pop(SmartGardenPacket *out_pkt)
{
    if (s_espnow_queue == NULL || out_pkt == NULL) {
        return false;
    }
    return (xQueueReceive(s_espnow_queue, out_pkt, 0) == pdTRUE);
}

const char *espnow_receiver_get_mac_str(void)
{
    return s_mac_str;
}
