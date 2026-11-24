#pragma once

#include <cstdint>

#include "sensors/sensor_readings.hpp"

namespace miot::sensors {

/**
 * Deterministic synthetic sensor source used when USE_MOCK_SENSORS=1 or in host tests.
 * Produces smooth periodic CO2, temperature, and humidity readings within valid bounds.
 */
class MockSensorSource final : public ISensorPoller {
public:
    MockSensorSource() = default;

    bool poll(SensorReadings& out) override;

    void reset() { sampleIndex_ = 0U; }
    uint32_t sampleIndex() const { return sampleIndex_; }

private:
    uint32_t sampleIndex_{0U};
};

}  // namespace miot::sensors
