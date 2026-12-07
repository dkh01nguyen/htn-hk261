#include <Arduino.h>
#include <WiFi.h>
#include <atomic>
#include <cstring>
#include <ctime>

#include "cJSON.h"
#include "config.h"
#include "credentials.h"
#include "esp_crt_bundle.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "mqtt_client.h"
#include "AnomalyState.h"
#include "GerberaHistory.h"
#include "SensorTask.h"
#include "TelemetrySchedule.h"
#include "TelemetryTask.h"
#include "gerbera_classifier.hpp"

namespace {
portMUX_TYPE anomalyMux = portMUX_INITIALIZER_UNLOCKED;
AnomalyState anomaly;
GerberaClassifier gerberaClassifier;
GerberaHistory gerberaHistory;
TaskHandle_t telemetryHandle = nullptr;
std::atomic<bool> mqttConnected{false};
std::atomic<bool> statusPending{false};

AnomalyState anomalyState() {
  portENTER_CRITICAL(&anomalyMux);
  const AnomalyState state = anomaly;
  portEXIT_CRITICAL(&anomalyMux);
  return state;
}

void mqttEvent(void*, esp_event_base_t, int32_t eventId, void*) {
  if (eventId == MQTT_EVENT_CONNECTED) {
    mqttConnected.store(true);
    statusPending.store(true);
    Serial.println("MQTT connected");
  } else if (eventId == MQTT_EVENT_DISCONNECTED) {
    mqttConnected.store(false);
    Serial.println("MQTT disconnected; retrying automatically");
  }
}

bool enqueueJson(esp_mqtt_client_handle_t client, const char* topic, cJSON* json, bool retain) {
  if (!json) {
    return false;
  }
  char* payload = cJSON_PrintUnformatted(json);
  cJSON_Delete(json);
  if (!payload) {
    return false;
  }
  const int result = esp_mqtt_client_enqueue(client, topic, payload, 0, 1, retain, true);
  cJSON_free(payload);
  return result >= 0;
}

bool publishStatus(esp_mqtt_client_handle_t client, const char* topic, const char* nodeId) {
  cJSON* json = cJSON_CreateObject();
  if (!json) {
    return false;
  }
  cJSON_AddStringToObject(json, "node_id", nodeId);
  cJSON_AddBoolToObject(json, "online", true);
  cJSON_AddStringToObject(json, "ip", WiFi.localIP().toString().c_str());
  cJSON_AddStringToObject(json, "fw", MIOT_FIRMWARE_VERSION);
  return enqueueJson(client, topic, json, true);
}

void addReading(cJSON* object, const char* name, float value, bool valid) {
  if (valid && std::isfinite(value)) {
    cJSON_AddNumberToObject(object, name, value);
  } else {
    cJSON_AddNullToObject(object, name);
  }
}

bool publishTelemetry(esp_mqtt_client_handle_t client, const char* topic, const char* nodeId,
    uint32_t seq, bool anomalyActive, bool anomalyEvent) {
  const SensorReadings sample = getSensorReadings();
  const uint32_t now = millis();
  const uint32_t freshnessLimit = MIOT_SENSOR_POLL_MS * 2 + MIOT_MODBUS_TIMEOUT_MS * 2;
  const bool co2Fresh = isSensorReadingFresh(sample.co2SampledAtMs, now, freshnessLimit);
  const bool thFresh = isSensorReadingFresh(sample.thSampledAtMs, now, freshnessLimit);
  const bool co2Valid = sample.co2Valid && co2Fresh;
  const bool thValid = sample.thValid && thFresh;
  cJSON* json = cJSON_CreateObject();
  if (!json) {
    return false;
  }
  cJSON_AddStringToObject(json, "node_id", nodeId);
  cJSON_AddNumberToObject(json, "seq", seq);
  cJSON_AddNumberToObject(json, "uptime_s", esp_timer_get_time() / 1000000);
  cJSON_AddNumberToObject(json, "rssi", WiFi.RSSI());
  cJSON_AddBoolToObject(json, "online", true);
  cJSON_AddNumberToObject(json, "label", getLabel());
  cJSON_AddBoolToObject(json, "anomaly", anomalyActive);
  cJSON_AddBoolToObject(json, "anomaly_event", anomalyEvent);
  cJSON* connection = cJSON_AddObjectToObject(json, "connection");
  cJSON* sensors = cJSON_AddObjectToObject(json, "sensors");
  cJSON* valid = cJSON_AddObjectToObject(json, "valid");
  if (!connection || !sensors || !valid) {
    cJSON_Delete(json);
    return false;
  }
  cJSON_AddBoolToObject(connection, "wifi", true);
  cJSON_AddBoolToObject(connection, "mqtt", true);
  addReading(sensors, "co2_ppm", sample.co2, co2Valid);
  addReading(sensors, "temperature_c", sample.temperature, thValid);
  addReading(sensors, "humidity_rh", sample.humidity, thValid);
  cJSON_AddBoolToObject(valid, "co2", co2Valid);
  cJSON_AddBoolToObject(valid, "th", thValid);
  return enqueueJson(client, topic, json, false);
}

esp_mqtt_client_handle_t startMqtt(const char* clientId, const char* statusTopic, const char* will) {
  esp_mqtt_client_config_t settings = {};
  settings.broker.address.uri = MIOT_MQTT_URI;
  settings.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
  settings.credentials.client_id = clientId;
  if (MIOT_MQTT_USERNAME[0]) {
    settings.credentials.username = MIOT_MQTT_USERNAME;
  }
  if (MIOT_MQTT_PASSWORD[0]) {
    settings.credentials.authentication.password = MIOT_MQTT_PASSWORD;
  }
  settings.session.keepalive = 60;
  settings.session.last_will.topic = statusTopic;
  settings.session.last_will.msg = will;
  settings.session.last_will.qos = 1;
  settings.session.last_will.retain = true;
  settings.network.reconnect_timeout_ms = 5000;
  settings.network.timeout_ms = 5000;
  settings.outbox.limit = 8192;
  esp_mqtt_client_handle_t client = esp_mqtt_client_init(&settings);
  if (!client) {
    return nullptr;
  }
  if (esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, mqttEvent, nullptr) != ESP_OK
      || esp_mqtt_client_start(client) != ESP_OK) {
    esp_mqtt_client_destroy(client);
    return nullptr;
  }
  return client;
}
void runMlInferenceStep(uint32_t now, bool mlReady) {
  const SensorReadings sample = getSensorReadings();
  const uint32_t freshnessLimit = MIOT_SENSOR_POLL_MS * 2 + MIOT_MODBUS_TIMEOUT_MS * 2;
  const bool co2Valid = sample.co2Valid
      && isSensorReadingFresh(sample.co2SampledAtMs, now, freshnessLimit);
  const bool thValid = sample.thValid
      && isSensorReadingFresh(sample.thSampledAtMs, now, freshnessLimit);
  if (!co2Valid || !thValid
      || !std::isfinite(sample.co2)
      || !std::isfinite(sample.temperature)
      || !std::isfinite(sample.humidity)) {
    return;
  }

  gerberaHistory.record(now, sample.co2, sample.temperature, sample.humidity);
  if (!mlReady) {
    return;
  }

  float co2Diff = 0.0f;
  float tempDiff = 0.0f;
  float rhDiff = 0.0f;
  gerberaHistory.computeDiffs(
      now, sample.co2, sample.temperature, sample.humidity, co2Diff, tempDiff, rhDiff);

  const bool daytime = isDaytimeUtc(time(nullptr));
  const auto pred = gerberaClassifier.predict(
      sample.co2, sample.temperature, sample.humidity, co2Diff, tempDiff, rhDiff, daytime);
  setLabel(static_cast<int>(pred.alert_code));
  setAnomaly(pred.alert_code != GERBERA_ALERT_OPTIMAL);
}
}  // namespace

void setAnomaly(bool detected) {
  TaskHandle_t task = nullptr;
  portENTER_CRITICAL(&anomalyMux);
  if (anomaly.set(detected)) {
    task = telemetryHandle;
  }
  portEXIT_CRITICAL(&anomalyMux);
  if (task) {
    xTaskNotifyGive(task);
  }
}

bool getAnomaly() { return anomalyState().active; }

void telemetryTask(void*) {
  portENTER_CRITICAL(&anomalyMux);
  telemetryHandle = xTaskGetCurrentTaskHandle();
  portEXIT_CRITICAL(&anomalyMux);

  uint8_t mac[6];
  ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_WIFI_STA));
  char nodeId[20], clientId[32], statusTopic[96], telemetryTopic[96], will[80];
  snprintf(nodeId, sizeof(nodeId), "slave-%02x%02x", mac[4], mac[5]);
  snprintf(clientId, sizeof(clientId), "miotGarden-%s", nodeId);
  snprintf(statusTopic, sizeof(statusTopic), "%s/%s/status", MIOT_MQTT_BASE_TOPIC, nodeId);
  snprintf(telemetryTopic, sizeof(telemetryTopic), "%s/%s/telemetry", MIOT_MQTT_BASE_TOPIC, nodeId);
  snprintf(will, sizeof(will), "{\"node_id\":\"%s\",\"online\":false}", nodeId);
  Serial.printf("Node %s ready\n", nodeId);

  const bool secure = strncmp(MIOT_MQTT_URI, "wss://", 6) == 0
      || strncmp(MIOT_MQTT_URI, "mqtts://", 8) == 0;
  const bool validUri = secure || strncmp(MIOT_MQTT_URI, "ws://", 5) == 0
      || strncmp(MIOT_MQTT_URI, "mqtt://", 7) == 0;
  if (!MIOT_WIFI_SSID[0]) {
    Serial.println("Set Wi-Fi credentials in include/credentials.h");
  }
  if (!validUri) {
    Serial.println("Unsupported MQTT URI; check include/credentials.h");
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  esp_mqtt_client_handle_t client = nullptr;
  uint32_t lastWifiAttempt = millis() - MIOT_WIFI_RETRY_MS;
  uint32_t lastMqttAttempt = millis() - MIOT_WIFI_RETRY_MS;
  uint32_t handledGeneration = 0;
  uint32_t seq = 0;
  bool clockStarted = false;
  const bool mlReady = gerberaClassifier.begin();
  uint32_t lastMlRun = millis() - MIOT_SENSOR_POLL_MS;
  bool periodicPending = true;  // Also send a first snapshot after connection.
  TelemetrySchedule schedule(millis(), MIOT_TELEMETRY_INTERVAL_MS);
  for (;;) {
    const uint32_t now = millis();
    if (now - lastMlRun >= MIOT_SENSOR_POLL_MS) {
      lastMlRun = now;
      runMlInferenceStep(now, mlReady);
    }
    if (schedule.periodicDue(now)) {
      periodicPending = true;
    }
    const bool wifiConnected = WiFi.status() == WL_CONNECTED;
    if (!wifiConnected && MIOT_WIFI_SSID[0]
        && now - lastWifiAttempt >= MIOT_WIFI_RETRY_MS) {
      lastWifiAttempt = now;
      WiFi.begin(MIOT_WIFI_SSID, MIOT_WIFI_PASSWORD);
    }
    if (wifiConnected && !clockStarted) {
      configTime(0, 0, "pool.ntp.org", "time.google.com");
      clockStarted = true;
    }
    // Certificate validation needs a real wall clock. Do not disable TLS checks to bypass SNTP.
    const bool clockReady = !secure || time(nullptr) >= 1704067200;
    if (wifiConnected && clockReady && validUri && !client
        && now - lastMqttAttempt >= MIOT_WIFI_RETRY_MS) {
      lastMqttAttempt = now;
      client = startMqtt(clientId, statusTopic, will);
      if (!client) {
        Serial.println("MQTT initialization failed; retrying");
      }
    }
    if (wifiConnected && client && mqttConnected.load()) {
      if (statusPending.exchange(false)) {
        if (!publishStatus(client, statusTopic, nodeId)) {
          statusPending.store(true);
        }
        periodicPending = true;
      }
      const AnomalyState state = anomalyState();
      // ponytail: coalesce offline edges; add persistent event storage only if history is required.
      const bool anomalyEvent = state.pendingAfter(handledGeneration);
      if ((periodicPending || anomalyEvent)
          && publishTelemetry(client, telemetryTopic, nodeId, seq, state.active, anomalyEvent)) {
        ++seq;
        handledGeneration = state.generation;
        periodicPending = false;
      }
    }
    ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(250));
  }
}
