#ifndef MIOT_MODBUS_H
#define MIOT_MODBUS_H

#include <cstdint>

// Sensor register decoding only; ModbusMaster owns RTU framing and CRC.
namespace modbus {
inline bool decodeCo2(uint16_t raw, float& co2) {
  if (raw > 50000) {
    return false;
  }
  co2 = raw;
  return true;
}

inline bool decodeTemperatureHumidity(uint16_t rawHumidity, uint16_t rawTemperature,
    float& temperature, float& humidity) {
  // Decode two's-complement explicitly, including on host compilers.
  const int32_t signedTemperature = rawTemperature <= 0x7fff
      ? int32_t(rawTemperature) : int32_t(rawTemperature) - 65536;
  if (rawHumidity > 1000 || signedTemperature < -400 || signedTemperature > 1250) {
    return false;
  }
  temperature = signedTemperature / 10.0f;
  humidity = rawHumidity / 10.0f;
  return true;
}
}  // namespace modbus

#endif  // MIOT_MODBUS_H
