#ifndef MIOT_SENSOR_TASK_H
#define MIOT_SENSOR_TASK_H

#include <cmath>
#include <cstdint>

struct SensorReadings {
  float co2 = 100;
  float temperature = 25.0;
  float humidity = 50.0;
  bool co2Valid = false;
  bool thValid = false;
  uint32_t co2SampledAtMs = 0;
  uint32_t thSampledAtMs = 0;
};

inline bool isSensorReadingFresh(uint32_t sampledAtMs, uint32_t nowMs, uint32_t maxAgeMs) {
  return sampledAtMs != 0 && nowMs - sampledAtMs <= maxAgeMs;
}

// Check the validity flags before using cached sensor values.
SensorReadings getSensorReadings();
float getCO2();
float getTemperature();
float getHundity();
float getHumidity();
int getLabel();  // Mock until a real model is installed; always returns 0.
bool beginSensors();
void pollCo2Sensor();
void pollTemperatureHumiditySensor();

#endif  // MIOT_SENSOR_TASK_H
