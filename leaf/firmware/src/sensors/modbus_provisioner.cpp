#include "sensors/modbus_provisioner.hpp"

#include "core/node_config.hpp"
#include "modbus/modbus_rtu_codec.hpp"

namespace miot::sensors {

namespace {

constexpr uint16_t kProbePrimaryAddr = 0x0000U;
constexpr uint16_t kProbePrimaryCount = 2U;
constexpr uint16_t kProbeSecondaryAddr = 0x0002U;
constexpr uint16_t kProbeSecondaryCount = 1U;

bool isValidUnicastId(uint8_t slaveId) {
    return slaveId >= miot::modbus::kMinUnicastSlaveId &&
           slaveId <= miot::modbus::kMaxUnicastSlaveId;
}

}  // namespace

ModbusProvisioner::ModbusProvisioner(miot::modbus::IRs485Bus& bus) : bus_(bus) {}

std::vector<ScanHit> ModbusProvisioner::scanBus(uint32_t baud, uint8_t minId, uint8_t maxId) {
    std::vector<ScanHit> hits;
    if (!miot::core::isSupportedRs485Baud(baud)) {
        return hits;
    }
    if (!isValidUnicastId(minId) || !isValidUnicastId(maxId) || minId > maxId) {
        return hits;
    }

    if (!bus_.lock(miot::modbus::kDefaultBusLockTimeoutMs)) {
        return hits;
    }

    const uint32_t previousBaud = bus_.currentBaud();
    if (bus_.reconfigureBaud(baud)) {
        for (uint16_t id = minId; id <= maxId; ++id) {
            ScanHit hit{};
            if (probeSlave(static_cast<uint8_t>(id), baud, hit)) {
                hits.push_back(hit);
            }
        }
    }

    if (previousBaud != baud && miot::core::isSupportedRs485Baud(previousBaud)) {
        bus_.reconfigureBaud(previousBaud);
    }
    bus_.unlock();
    return hits;
}

bool ModbusProvisioner::probeSlave(uint8_t slaveId, uint32_t baud, ScanHit& outHit) {
    std::vector<uint16_t> regs;
    if (bus_.readHoldingRegisters(slaveId,
                                  kProbePrimaryAddr,
                                  kProbePrimaryCount,
                                  regs,
                                  kScanProbeTimeoutMs,
                                  kScanProbeAttempts) &&
        !regs.empty()) {
        outHit = ScanHit{slaveId, baud, kProbePrimaryAddr, regs[0]};
        return true;
    }

    if (bus_.readHoldingRegisters(slaveId,
                                  kProbeSecondaryAddr,
                                  kProbeSecondaryCount,
                                  regs,
                                  kScanProbeTimeoutMs,
                                  kScanProbeAttempts) &&
        !regs.empty()) {
        outHit = ScanHit{slaveId, baud, kProbeSecondaryAddr, regs[0]};
        return true;
    }

    return false;
}

bool ModbusProvisioner::changeSlaveId(uint8_t currentId, uint8_t newId) {
    if (!isValidUnicastId(currentId) || !isValidUnicastId(newId)) {
        return false;
    }

    return bus_.writeSingleRegister(
        currentId, kModbusSlaveIdConfigReg, static_cast<uint16_t>(newId));
}

}  // namespace miot::sensors
