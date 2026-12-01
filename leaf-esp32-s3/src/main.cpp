#include <Arduino.h>

#include "Co2SensorTask.h"
#include "TemperatureHumiditySensorTask.h"
#include "config.h"
#include "SensorTask.h"
#include "TelemetryTask.h"

void setup() {
  Serial.begin(115200);

  const bool sensorsReady = beginSensors();
  BaseType_t co2TaskStarted = pdFAIL;
  BaseType_t thTaskStarted = pdFAIL;
  if (sensorsReady) {
    co2TaskStarted = xTaskCreatePinnedToCore(
        co2SensorTask,
        "co2Sensor",
        MIOT_CO2_TASK_STACK_BYTES,
        nullptr,
        MIOT_CO2_TASK_PRIORITY,
        nullptr,
        MIOT_CO2_TASK_CORE);

    thTaskStarted = xTaskCreatePinnedToCore(
        temperatureHumiditySensorTask,
        "thSensor",
        MIOT_TH_TASK_STACK_BYTES,
        nullptr,
        MIOT_TH_TASK_PRIORITY,
        nullptr,
        MIOT_TH_TASK_CORE);
  }
  const BaseType_t telemetryTaskStarted = xTaskCreatePinnedToCore(
      telemetryTask,
      "telemetry",
      MIOT_TELEMETRY_TASK_STACK_BYTES,
      nullptr,
      MIOT_TELEMETRY_TASK_PRIORITY,
      nullptr,
      MIOT_TELEMETRY_TASK_CORE);

  if (co2TaskStarted != pdPASS || thTaskStarted != pdPASS
      || telemetryTaskStarted != pdPASS) {
    Serial.println("Task creation failed; rebooting");
    delay(1000);
    ESP.restart();
  }
}

void loop() {
  // All work belongs to the pinned tasks; release Arduino's loop task.
  vTaskDelete(nullptr);
}
