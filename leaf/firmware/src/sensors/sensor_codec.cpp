#include "sensors/sensor_codec.hpp"

namespace miot::sensors {

uint16_t decodeEsCo2Ppm(uint16_t rawReg, bool* outValid) {
    const bool valid = (rawReg <= kEsCo2MaxPpm);
    if (outValid != nullptr) {
        *outValid = valid;
    }
    return valid ? rawReg : 0U;
}

bool tryDecodeEsCo2Ppm(uint16_t rawReg, uint16_t& outPpm) {
    if (rawReg > kEsCo2MaxPpm) {
        return false;
    }
    outPpm = rawReg;
    return true;
}

bool decodeRtWsN01(uint16_t rawHum,
                   uint16_t rawTemp,
                   float& outHumidityRh,
                   float& outTempC) {
    const float humidityRh = static_cast<float>(rawHum) / 10.0f;
    // Negative temperatures are encoded as signed 16-bit two's complement tenths of a degree C.
    const float tempC = static_cast<float>(static_cast<int16_t>(rawTemp)) / 10.0f;

    if (humidityRh < kRtWsMinHumidityRh || humidityRh > kRtWsMaxHumidityRh) {
        return false;
    }

    if (tempC < kRtWsMinTempC || tempC > kRtWsMaxTempC) {
        return false;
    }

    outHumidityRh = humidityRh;
    outTempC = tempC;
    return true;
}

}  // namespace miot::sensors
