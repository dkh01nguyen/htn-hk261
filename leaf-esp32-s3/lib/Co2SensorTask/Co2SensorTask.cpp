#include <Arduino.h>

#include "Co2SensorTask.h"
#include "SensorTask.h"
#include "config.h"

void co2SensorTask(void*) {
  for (;;) {
    const TickType_t started = xTaskGetTickCount();
    pollCo2Sensor();
    const SensorReadings sample = getSensorReadings();
    Serial.printf("[CO2] %.0f ppm\n", sample.co2);

    const TickType_t elapsed = xTaskGetTickCount() - started;
    const TickType_t period = pdMS_TO_TICKS(MIOT_SENSOR_POLL_MS);
    vTaskDelay(elapsed < period ? period - elapsed : 1);
  }
}
