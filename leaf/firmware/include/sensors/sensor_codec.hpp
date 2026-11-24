#pragma once

#include <cstdint>

namespace miot::sensors {

constexpr uint16_t kEsCo2MaxPpm = 50000U;
constexpr float kRtWsMinHumidityRh = 0.0f;
constexpr float kRtWsMaxHumidityRh = 100.0f;
constexpr float kRtWsMinTempC = -40.0f;
constexpr float kRtWsMaxTempC = 125.0f;

/**
 * Decodes ES-CO2-01 holding register into CO2 concentration (ppm).
 * Performs sanity range check [0..50000] ppm; returns 0 and sets *outValid = false if out of range.
 */
uint16_t decodeEsCo2Ppm(uint16_t rawReg, bool* outValid = nullptr);

/**
 * Decodes ES-CO2-01 holding register into outPpm, returning false if outside [0..50000] ppm.
 */
bool tryDecodeEsCo2Ppm(uint16_t rawReg, uint16_t& outPpm);

/**
 * Decodes RT-WS-N01-PE (SHT40) holding registers (0x0000 humidity, 0x0001 signed temperature).
 * Scales by 0.1 and validates humidity [0..100] %RH and temperature [-40..125] C.
 */
bool decodeRtWsN01(uint16_t rawHum,
                   uint16_t rawTemp,
                   float& outHumidityRh,
                   float& outTempC);

}  // namespace miot::sensors
