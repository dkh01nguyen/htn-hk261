#include "sensors/mock_sensor_source.hpp"

#include <cmath>

namespace miot::sensors {

namespace {

constexpr float kTwoPi = 6.28318530718f;
constexpr float kPhaseStepRad = 0.25f;

constexpr float kBaseCo2Ppm = 780.0f;
constexpr float kCo2AmplitudePpm = 220.0f;

constexpr float kBaseTempC = 25.5f;
constexpr float kTempAmplitudeC = 3.5f;

constexpr float kBaseHumidityRh = 62.0f;
constexpr float kHumidityAmplitudeRh = 10.0f;

constexpr float kTenthScale = 10.0f;

float roundToTenth(float value) {
    return std::round(value * kTenthScale) / kTenthScale;
}

}  // namespace

bool MockSensorSource::poll(SensorReadings& out) {
    const float phase = std::fmod(static_cast<float>(sampleIndex_) * kPhaseStepRad, kTwoPi);
    const float sinVal = std::sin(phase);
    const float cosVal = std::cos(phase);

    out.co2_ppm = static_cast<uint16_t>(std::lround(kBaseCo2Ppm + (kCo2AmplitudePpm * sinVal)));
    out.co2_valid = true;

    out.temperature_c = roundToTenth(kBaseTempC + (kTempAmplitudeC * sinVal));
    out.humidity_rh = roundToTenth(kBaseHumidityRh + (kHumidityAmplitudeRh * cosVal));
    out.th_valid = true;

    ++sampleIndex_;
    return true;
}

}  // namespace miot::sensors
