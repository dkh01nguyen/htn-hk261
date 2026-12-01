#include <Arduino.h>

#include "SensorTask.h"
#include "TemperatureHumiditySensorTask.h"
#include "config.h"

void temperatureHumiditySensorTask(void*) {
  for (;;) {
    const TickType_t started = xTaskGetTickCount();
    pollTemperatureHumiditySensor();
    const SensorReadings sample = getSensorReadings();
    Serial.printf(
          "[TH] temperature: %.1f C, humidity: %.1f %%\n",
          sample.temperature,
          sample.humidity);

    const TickType_t elapsed = xTaskGetTickCount() - started;
    const TickType_t period = pdMS_TO_TICKS(MIOT_SENSOR_POLL_MS);
    vTaskDelay(elapsed < period ? period - elapsed : 1);
  }
}
