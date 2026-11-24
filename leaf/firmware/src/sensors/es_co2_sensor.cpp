#include "sensors/es_co2_sensor.hpp"

#include <vector>

#include "modbus/modbus_rtu_codec.hpp"
#include "sensors/sensor_codec.hpp"

namespace miot::sensors {

namespace {

constexpr uint16_t kEsCo2RegisterCount = 1U;

bool isValidSlaveId(uint8_t slaveId) {
    return slaveId >= miot::modbus::kMinUnicastSlaveId &&
           slaveId <= miot::modbus::kMaxUnicastSlaveId;
}

}  // namespace

EsCo2Sensor::EsCo2Sensor(miot::modbus::IRs485Bus& bus, uint8_t slaveId, uint16_t regAddr)
    : bus_(bus), slaveId_(slaveId), regAddr_(regAddr) {}

void EsCo2Sensor::setTarget(uint8_t slaveId, uint16_t regAddr) {
    slaveId_ = slaveId;
    regAddr_ = regAddr;
}

bool EsCo2Sensor::readCo2Ppm(uint16_t& outPpm) {
    if (!isValidSlaveId(slaveId_)) {
        return false;
    }

    std::vector<uint16_t> regs;
    if (!bus_.readHoldingRegisters(slaveId_, regAddr_, kEsCo2RegisterCount, regs)) {
        return false;
    }

    if (regs.empty()) {
        return false;
    }

    return tryDecodeEsCo2Ppm(regs[0], outPpm);
}

}  // namespace miot::sensors
