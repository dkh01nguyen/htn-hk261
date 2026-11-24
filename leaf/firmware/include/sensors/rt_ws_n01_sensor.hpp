#pragma once

#include <cstdint>

#include "modbus/rs485_bus.hpp"

namespace miot::sensors {

constexpr uint16_t kRtWsStartRegAddr = 0x0000U;
constexpr uint16_t kRtWsRegisterCount = 2U;

/**
 * Driver for the RT-WS-N01-PE (SHT40) RS485 Modbus RTU temperature and humidity sensor.
 */
class RtWsN01Sensor {
public:
    RtWsN01Sensor(miot::modbus::IRs485Bus& bus, uint8_t slaveId);

    void setSlaveId(uint8_t slaveId) { slaveId_ = slaveId; }
    uint8_t slaveId() const { return slaveId_; }

    /**
     * Reads humidity (%RH) from 0x0000 and signed temperature (C) from 0x0001.
     *
     * @return true on valid Modbus response and decoded values within sensor bounds.
     */
    bool readTempHumidity(float& outTempC, float& outHumidityRh);

private:
    miot::modbus::IRs485Bus& bus_;
    uint8_t slaveId_;
};

}  // namespace miot::sensors
