#include "sensors/rt_ws_n01_sensor.hpp"

#include <vector>

#include "modbus/modbus_rtu_codec.hpp"
#include "sensors/sensor_codec.hpp"

namespace miot::sensors {

namespace {

bool isValidSlaveId(uint8_t slaveId) {
    return slaveId >= miot::modbus::kMinUnicastSlaveId &&
           slaveId <= miot::modbus::kMaxUnicastSlaveId;
}

}  // namespace

RtWsN01Sensor::RtWsN01Sensor(miot::modbus::IRs485Bus& bus, uint8_t slaveId)
    : bus_(bus), slaveId_(slaveId) {}

bool RtWsN01Sensor::readTempHumidity(float& outTempC, float& outHumidityRh) {
    if (!isValidSlaveId(slaveId_)) {
        return false;
    }

    std::vector<uint16_t> regs;
    if (!bus_.readHoldingRegisters(slaveId_, kRtWsStartRegAddr, kRtWsRegisterCount, regs)) {
        return false;
    }

    if (regs.size() < kRtWsRegisterCount) {
        return false;
    }

    return decodeRtWsN01(regs[0], regs[1], outHumidityRh, outTempC);
}

}  // namespace miot::sensors
