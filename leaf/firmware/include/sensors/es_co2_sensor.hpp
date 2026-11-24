#pragma once

#include <cstdint>

#include "modbus/rs485_bus.hpp"

namespace miot::sensors {

constexpr uint16_t kEsCo2DefaultRegAddr = 0x0002U;
constexpr uint16_t kEsCo2AltRegAddr = 0x0000U;

/**
 * Driver for the ES-CO2-01 RS485 Modbus RTU CO2 concentration sensor.
 */
class EsCo2Sensor {
public:
    EsCo2Sensor(miot::modbus::IRs485Bus& bus,
                uint8_t slaveId,
                uint16_t regAddr = kEsCo2DefaultRegAddr);

    /**
     * Updates target slave ID and holding register address at runtime.
     */
    void setTarget(uint8_t slaveId, uint16_t regAddr);

    uint8_t slaveId() const { return slaveId_; }
    uint16_t regAddr() const { return regAddr_; }

    /**
     * Reads CO2 concentration in ppm from the configured holding register.
     *
     * @return true on valid Modbus response and decoded value in [0..50000] ppm.
     */
    bool readCo2Ppm(uint16_t& outPpm);

private:
    miot::modbus::IRs485Bus& bus_;
    uint8_t slaveId_;
    uint16_t regAddr_;
};

}  // namespace miot::sensors
