#pragma once

#include <cstdint>

namespace miot::sensors {

/**
 * Aggregated sensor reading snapshot produced by a poll cycle.
 */
struct SensorReadings {
    uint16_t co2_ppm{0U};
    bool co2_valid{false};
    float temperature_c{0.0f};
    float humidity_rh{0.0f};
    bool th_valid{false};
};

/**
 * Abstraction for polling environmental sensor readings (hardware RS485 or mock source).
 */
class ISensorPoller {
public:
    virtual ~ISensorPoller() = default;

    /**
     * Populates out with the latest sensor values and validity flags.
     *
     * @return true if at least one sensor reading succeeded.
     */
    virtual bool poll(SensorReadings& out) = 0;
};

}  // namespace miot::sensors
