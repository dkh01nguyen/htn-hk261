/**
 * @file mqtt_receiver.cpp
 * @brief Thread-safe Wi-Fi & MQTT Subscriber Implementation for Smart Garden Display.
 * Conforms to leaf/docs/MQTT_API.md specification.
 */

#include "mqtt_receiver.h"
#include <Arduino.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <mqtt_client.h>
#include <esp_crt_bundle.h>
#include <cstring>
#include <cstdlib>
#include <cctype>

#define MQTT_QUEUE_LEN          16
#define MQTT_RECONNECT_INTERVAL 10000

static QueueHandle_t s_mqtt_queue = NULL;
static esp_mqtt_client_handle_t s_mqtt_client = NULL;
static CommConnectionState s_conn_state = CONN_STATE_DISCONNECTED;

static char s_local_ip[20] = {0};
static char s_client_id[40] = {0};
static uint32_t s_last_wifi_check_ms = 0;

// -- Safe Zero-Allocation JSON Extraction Helpers -----------------------

static const char *find_json_key(const char *json, const char *key)
{
    if (!json || !key) return NULL;
    char needle[64];
    snprintf(needle, sizeof(needle), "\"%s\"", key);
    const char *pos = strstr(json, needle);
    if (!pos) return NULL;
    pos += strlen(needle);
    while (*pos && (*pos == ' ' || *pos == '\t' || *pos == '\r' || *pos == '\n')) pos++;
    if (*pos == ':') pos++;
    while (*pos && (*pos == ' ' || *pos == '\t' || *pos == '\r' || *pos == '\n')) pos++;
    return pos;
}

static bool parse_json_string(const char *json, const char *key, char *out, size_t max_len)
{
    const char *pos = find_json_key(json, key);
    if (!pos || *pos != '"') return false;
    pos++; // Skip opening quote
    size_t i = 0;
    while (*pos && *pos != '"' && (i + 1) < max_len) {
        if (*pos == '\\' && *(pos + 1)) pos++; // Skip escape
        out[i++] = *pos++;
    }
    out[i] = '\0';
    return (*pos == '"');
}

static bool parse_json_float(const char *json, const char *key, float *out)
{
    const char *pos = find_json_key(json, key);
    if (!pos) return false;
    char *endptr = NULL;
    float val = strtof(pos, &endptr);
    if (endptr == pos) return false;
    *out = val;
    return true;
}

static bool parse_json_uint16(const char *json, const char *key, uint16_t *out)
{
    const char *pos = find_json_key(json, key);
    if (!pos || !isdigit((unsigned char)*pos)) return false;
    char *endptr = NULL;
    unsigned long val = strtoul(pos, &endptr, 10);
    if (endptr == pos) return false;
    *out = (uint16_t)val;
    return true;
}

static bool parse_json_uint32(const char *json, const char *key, uint32_t *out)
{
    const char *pos = find_json_key(json, key);
    if (!pos || !isdigit((unsigned char)*pos)) return false;
    char *endptr = NULL;
    unsigned long val = strtoul(pos, &endptr, 10);
    if (endptr == pos) return false;
    *out = (uint32_t)val;
    return true;
}

static bool parse_json_int32(const char *json, const char *key, int32_t *out)
{
    const char *pos = find_json_key(json, key);
    if (!pos || (!isdigit((unsigned char)*pos) && *pos != '-')) return false;
    char *endptr = NULL;
    long val = strtol(pos, &endptr, 10);
    if (endptr == pos) return false;
    *out = (int32_t)val;
    return true;
}

static bool parse_json_bool(const char *json, const char *key, bool *out)
{
    const char *pos = find_json_key(json, key);
    if (!pos) return false;
    if (strncmp(pos, "true", 4) == 0) {
        *out = true;
        return true;
    }
    if (strncmp(pos, "false", 5) == 0) {
        *out = false;
        return true;
    }
    return false;
}

// -- Process Incoming Telemetry Payload ---------------------------------
static void process_telemetry_payload(const char *topic, const char *payload)
{
    SmartGardenPacket pkt;
    memset(&pkt, 0, sizeof(SmartGardenPacket));
    pkt.co2_valid = true;
    pkt.th_valid = true;

    // 1. Extract Node ID from JSON or topic
    if (!parse_json_string(payload, "node_id", pkt.node_id, sizeof(pkt.node_id))) {
        // Fallback: extract from topic "miotGarden/<node_id>/telemetry"
        const char *first_slash = strchr(topic, '/');
        if (first_slash) {
            const char *second_slash = strchr(first_slash + 1, '/');
            if (second_slash) {
                size_t len = (size_t)(second_slash - (first_slash + 1));
                if (len >= sizeof(pkt.node_id)) len = sizeof(pkt.node_id) - 1;
                strncpy(pkt.node_id, first_slash + 1, len);
                pkt.node_id[len] = '\0';
            }
        }
    }
    if (pkt.node_id[0] == '\0') {
        strncpy(pkt.node_id, "node_unknown", sizeof(pkt.node_id) - 1);
    }

    // 2. Parse sensor readings conforming to leaf/docs/MQTT_API.md
    parse_json_uint32(payload, "uptime_s", &pkt.uptime_s);
    parse_json_int32(payload, "rssi", &pkt.rssi);
    parse_json_uint16(payload, "co2_ppm", &pkt.co2_ppm);
    parse_json_float(payload, "temperature_c", &pkt.temperature);
    parse_json_float(payload, "humidity_rh", &pkt.humidity);

    // 3. Sensor validity flags
    parse_json_bool(payload, "co2", &pkt.co2_valid);
    parse_json_bool(payload, "th", &pkt.th_valid);

    // 4. Derive alerts from health flags and measurement thresholds (in English)
    if (!pkt.co2_valid) {
        pkt.alert_code = 3;
        snprintf(pkt.alert_msg, sizeof(pkt.alert_msg), "CO2 Sensor Modbus Fault");
    } else if (!pkt.th_valid) {
        pkt.alert_code = 3;
        snprintf(pkt.alert_msg, sizeof(pkt.alert_msg), "SHT40 Sensor Modbus Fault");
    } else if (pkt.co2_ppm >= CO2_ALERT_THRESHOLD_PPM) {
        pkt.alert_code = 2;
        snprintf(pkt.alert_msg, sizeof(pkt.alert_msg), "High CO2: %u ppm", pkt.co2_ppm);
    } else if (pkt.temperature >= TEMP_ALERT_THRESHOLD_C) {
        pkt.alert_code = 1;
        snprintf(pkt.alert_msg, sizeof(pkt.alert_msg), "High Temp: %.1f C", pkt.temperature);
    } else if (pkt.humidity < HUM_ALERT_LOW_RH && pkt.humidity > 0.1f) {
        pkt.alert_code = 1;
        snprintf(pkt.alert_msg, sizeof(pkt.alert_msg), "Low Humidity: %.1f%%", pkt.humidity);
    } else {
        pkt.alert_code = 0;
        pkt.alert_msg[0] = '\0';
    }

    // 5. Enqueue into FreeRTOS Queue
    if (s_mqtt_queue) {
        xQueueSend(s_mqtt_queue, &pkt, 0);
    }
}

// -- Process Incoming Status Payload -----------------------------------
static void process_status_payload(const char *topic, const char *payload)
{
    SmartGardenPacket pkt;
    memset(&pkt, 0, sizeof(SmartGardenPacket));

    if (!parse_json_string(payload, "node_id", pkt.node_id, sizeof(pkt.node_id))) {
        strncpy(pkt.node_id, "slave", sizeof(pkt.node_id) - 1);
    }

    bool online = false;
    if (parse_json_bool(payload, "online", &online)) {
        if (!online) {
            // Last Will and Testament received
            pkt.alert_code = 4;
            snprintf(pkt.alert_msg, sizeof(pkt.alert_msg), "Node %s Offline (LWT)", pkt.node_id);
            if (s_mqtt_queue) {
                xQueueSend(s_mqtt_queue, &pkt, 0);
            }
        } else {
            // Node came online
            char ip[20] = {0};
            parse_json_string(payload, "ip", ip, sizeof(ip));
            pkt.alert_code = 0;
            if (ip[0] != '\0') {
                snprintf(pkt.alert_msg, sizeof(pkt.alert_msg), "Node %s Online (%s)", pkt.node_id, ip);
            } else {
                snprintf(pkt.alert_msg, sizeof(pkt.alert_msg), "Node %s Online", pkt.node_id);
            }
            if (s_mqtt_queue) {
                xQueueSend(s_mqtt_queue, &pkt, 0);
            }
        }
    }
}

// -- ESP-IDF MQTT Event Handler ----------------------------------------
static void mqtt_event_handler(void *handler_args,
                               esp_event_base_t base,
                               int32_t event_id,
                               void *event_data)
{
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;
    esp_mqtt_client_handle_t client = event->client;

    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED: {
        Serial.println("[MQTT] Connected to Broker!");
        s_conn_state = CONN_STATE_MQTT_CONNECTED;

        // Subscribe to <base>/+/telemetry
        char sub_telemetry[64];
        snprintf(sub_telemetry, sizeof(sub_telemetry), "%s/+/telemetry", DEFAULT_MQTT_BASE_TOPIC);
        int msg_id1 = esp_mqtt_client_subscribe(client, sub_telemetry, 0);
        Serial.printf("[MQTT] Subscribed to %s (msg_id=%d)\n", sub_telemetry, msg_id1);

        // Subscribe to <base>/+/status
        char sub_status[64];
        snprintf(sub_status, sizeof(sub_status), "%s/+/status", DEFAULT_MQTT_BASE_TOPIC);
        int msg_id2 = esp_mqtt_client_subscribe(client, sub_status, 1);
        Serial.printf("[MQTT] Subscribed to %s (msg_id=%d)\n", sub_status, msg_id2);
        break;
    }
    case MQTT_EVENT_DISCONNECTED:
        Serial.println("[MQTT] Disconnected from Broker!");
        s_conn_state = (WiFi.status() == WL_CONNECTED) ? CONN_STATE_WIFI_CONNECTED : CONN_STATE_DISCONNECTED;
        break;

    case MQTT_EVENT_DATA: {
        // Safe null-terminated copy of topic and payload
        char topic_str[96];
        size_t t_len = (size_t)event->topic_len;
        if (t_len >= sizeof(topic_str)) t_len = sizeof(topic_str) - 1;
        memcpy(topic_str, event->topic, t_len);
        topic_str[t_len] = '\0';

        char payload_str[1024];
        size_t p_len = (size_t)event->data_len;
        if (p_len >= sizeof(payload_str)) p_len = sizeof(payload_str) - 1;
        memcpy(payload_str, event->data, p_len);
        payload_str[p_len] = '\0';

        if (strstr(topic_str, "/telemetry")) {
            process_telemetry_payload(topic_str, payload_str);
        } else if (strstr(topic_str, "/status")) {
            process_status_payload(topic_str, payload_str);
        }
        break;
    }
    case MQTT_EVENT_ERROR:
        Serial.println("[MQTT] Encountered an error event");
        break;

    default:
        break;
    }
}

// -- Public Interface --------------------------------------------------

bool mqtt_receiver_init(void)
{
    // 1. Create FreeRTOS queue
    s_mqtt_queue = xQueueCreate(MQTT_QUEUE_LEN, sizeof(SmartGardenPacket));
    if (!s_mqtt_queue) {
        Serial.println("[MQTT] Failed to create queue!");
        return false;
    }

    // 2. Generate Client ID with factory MAC
    uint8_t mac[6];
    WiFi.macAddress(mac);
    snprintf(s_client_id, sizeof(s_client_id), "miotGarden-display-%02x%02x", mac[4], mac[5]);
    Serial.printf("[MQTT] Client ID: %s\n", s_client_id);

    // 3. Connect to Wi-Fi Station
    WiFi.mode(WIFI_STA);
    WiFi.begin(DEFAULT_WIFI_SSID, DEFAULT_WIFI_PASS);
    s_conn_state = CONN_STATE_WIFI_CONNECTING;
    Serial.printf("[WIFI] Connecting to '%s'...\n", DEFAULT_WIFI_SSID);

    // 4. Configure esp_mqtt_client
    esp_mqtt_client_config_t mqtt_cfg;
    memset(&mqtt_cfg, 0, sizeof(mqtt_cfg));
    mqtt_cfg.uri = DEFAULT_MQTT_URI;
    mqtt_cfg.client_id = s_client_id;
    mqtt_cfg.buffer_size = 2048;
    mqtt_cfg.keepalive = 60;

    // Attach Mozilla TLS CA bundle if using WSS or MQTTS
    if (strncmp(DEFAULT_MQTT_URI, "wss://", 6) == 0 || strncmp(DEFAULT_MQTT_URI, "mqtts://", 8) == 0) {
        mqtt_cfg.crt_bundle_attach = arduino_esp_crt_bundle_attach;
        Serial.println("[MQTT] Attached esp_crt_bundle for TLS validation");
    }

    s_mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (!s_mqtt_client) {
        Serial.println("[MQTT] esp_mqtt_client_init failed!");
        s_conn_state = CONN_STATE_ERROR;
        return false;
    }

    esp_mqtt_client_register_event(s_mqtt_client, (esp_mqtt_event_id_t)ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(s_mqtt_client);
    Serial.printf("[MQTT] Client started targeting URI: %s\n", DEFAULT_MQTT_URI);

    return true;
}

bool mqtt_receiver_pop(SmartGardenPacket *out_pkt)
{
    if (!s_mqtt_queue || !out_pkt) return false;
    return (xQueueReceive(s_mqtt_queue, out_pkt, 0) == pdTRUE);
}

CommConnectionState mqtt_receiver_get_connection_state(void)
{
    return s_conn_state;
}

bool mqtt_receiver_is_connected(void)
{
    return (s_conn_state == CONN_STATE_MQTT_CONNECTED);
}

void mqtt_receiver_tick(void)
{
    uint32_t now = millis();
    if (now - s_last_wifi_check_ms > 2000) {
        s_last_wifi_check_ms = now;
        if (WiFi.status() == WL_CONNECTED) {
            if (s_local_ip[0] == '\0') {
                String ip = WiFi.localIP().toString();
                strncpy(s_local_ip, ip.c_str(), sizeof(s_local_ip) - 1);
                Serial.printf("[WIFI] Connected! IP: %s, RSSI: %d dBm\n", s_local_ip, WiFi.RSSI());
                if (s_conn_state < CONN_STATE_WIFI_CONNECTED) {
                    s_conn_state = CONN_STATE_WIFI_CONNECTED;
                }
            }
        } else {
            s_local_ip[0] = '\0';
            if (s_conn_state != CONN_STATE_WIFI_CONNECTING) {
                s_conn_state = CONN_STATE_DISCONNECTED;
            }
        }
    }
}

const char *mqtt_receiver_get_ip_str(void)
{
    return s_local_ip;
}

int8_t mqtt_receiver_get_wifi_rssi(void)
{
    return (int8_t)WiFi.RSSI();
}
