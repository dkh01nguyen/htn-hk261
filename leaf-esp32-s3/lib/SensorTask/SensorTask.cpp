#include <Arduino.h>
#include <atomic>
#include <ModbusMaster.h>
#include <freertos/semphr.h>

#include "config.h"
#include "Modbus.h"
#include "netlist.h"
#include "SensorTask.h"

namespace {
HardwareSerial bus(2);
ModbusMaster co2Sensor;
ModbusMaster thSensor;
SemaphoreHandle_t busMutex = nullptr;
portMUX_TYPE readingsMux = portMUX_INITIALIZER_UNLOCKED;
SensorReadings readings;

void beforeTransmission() {
  if (MIOT_RS485_DE_PIN >= 0) {
    digitalWrite(MIOT_RS485_DE_PIN, HIGH);
  }
}

void afterTransmission() {
  // ModbusMaster calls this after HardwareSerial::flush() completes TX.
  if (MIOT_RS485_DE_PIN >= 0) {
    digitalWrite(MIOT_RS485_DE_PIN, LOW);
  }
}

void waitForResponse() { vTaskDelay(1); }

void initializeSensor(ModbusMaster& sensor, uint8_t slave) {
  sensor.begin(slave, bus);
  sensor.preTransmission(beforeTransmission);
  sensor.postTransmission(afterTransmission);
  sensor.idle(waitForResponse);
}

bool readRegisters(ModbusMaster& sensor, uint16_t address, uint16_t count, uint16_t* values) {
  if (busMutex == nullptr || xSemaphoreTake(busMutex, portMAX_DELAY) != pdTRUE) {
    return false;
  }

  // Hold the mutex for the complete RTU transaction, including bus silence.
  vTaskDelay(pdMS_TO_TICKS(20));
  sensor.clearResponseBuffer();
  bool success = sensor.readHoldingRegisters(address, count) == ModbusMaster::ku8MBSuccess;

  // ModbusMaster 2.0.1 reports FC03 register count minus one via available().
  // Zero-byte replies remain a library limitation: its length can retain an old value.
  success = success && sensor.available() == count - 1;
  if (success) {
    for (uint16_t i = 0; i < count; ++i) {
      values[i] = sensor.getResponseBuffer(i);
    }
  }

  xSemaphoreGive(busMutex);
  return success;
}

}  // namespace

SensorReadings getSensorReadings() {
  portENTER_CRITICAL(&readingsMux);
  const SensorReadings snapshot = readings;
  portEXIT_CRITICAL(&readingsMux);
  return snapshot;
}

float getCO2() { return getSensorReadings().co2; }
float getTemperature() { return getSensorReadings().temperature; }
float getHundity() { return getSensorReadings().humidity; }
float getHumidity() { return getHundity(); }
std::atomic<int> currentLabel{0};

int getLabel() { return currentLabel.load(); }
void setLabel(int label) { currentLabel.store(label); }

bool beginSensors() {
  busMutex = xSemaphoreCreateMutex();
  if (busMutex == nullptr) {
    return false;
  }

  if (MIOT_RS485_DE_PIN >= 0) {
    pinMode(MIOT_RS485_DE_PIN, OUTPUT);
    digitalWrite(MIOT_RS485_DE_PIN, LOW);
  }

  bus.begin(MIOT_RS485_BAUD, SERIAL_8N1, MIOT_RS485_RX_PIN, MIOT_RS485_TX_PIN);
  initializeSensor(co2Sensor, MIOT_CO2_SLAVE_ID);
  initializeSensor(thSensor, MIOT_TH_SLAVE_ID);
  return true;
}

void pollCo2Sensor() {
  uint16_t rawCo2 = 0;
  float co2 = NAN;
  const bool valid = readRegisters(co2Sensor, MIOT_CO2_REGISTER, 1, &rawCo2)
      && modbus::decodeCo2(rawCo2, co2);
  const uint32_t sampledAtMs = millis();

  portENTER_CRITICAL(&readingsMux);
  readings.co2 = co2;
  readings.co2Valid = valid;
  readings.co2SampledAtMs = sampledAtMs;
  portEXIT_CRITICAL(&readingsMux);
}

void pollTemperatureHumiditySensor() {
  uint16_t registers[2] = {0};
  float temperature = NAN;
  float humidity = NAN;
  const bool valid = readRegisters(thSensor, 0, 2, registers)
      && modbus::decodeTemperatureHumidity(
          registers[0], registers[1], temperature, humidity);
  const uint32_t sampledAtMs = millis();

  portENTER_CRITICAL(&readingsMux);
  readings.temperature = temperature;
  readings.humidity = humidity;
  readings.thValid = valid;
  readings.thSampledAtMs = sampledAtMs;
  portEXIT_CRITICAL(&readingsMux);
}
