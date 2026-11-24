#pragma once

#include <cstdint>
#include <vector>

#include "modbus/rs485_bus.hpp"

namespace miot::sensors {

constexpr uint16_t kModbusSlaveIdConfigReg = 0x07D0U;
constexpr uint32_t kScanProbeTimeoutMs = 80U;
constexpr uint8_t kScanProbeAttempts = 1U;

struct ScanHit {
    uint8_t slaveId{0U};
    uint32_t baud{0U};
    uint16_t probeReg{0U};
    uint16_t sampleValue{0U};
};

/**
 * Commissioning utility to scan the RS485 bus for active Modbus slaves and reassign slave IDs.
 */
class ModbusProvisioner {
public:
    explicit ModbusProvisioner(miot::modbus::IRs485Bus& bus);

    /**
     * Scans slave IDs in [minId..maxId] at the specified baud rate (2400/4800/9600).
     * Probes register 0x0000 (2 regs) and falls back to 0x0002 (1 reg).
     * Restores the bus baud rate after scanning completes.
     */
    std::vector<ScanHit> scanBus(uint32_t baud, uint8_t minId, uint8_t maxId);

    /**
     * Reassigns a sensor's Modbus slave ID by writing register 0x07D0 via FC06.
     *
     * @return false if currentId or newId is outside 1..247 or the write fails.
     */
    bool changeSlaveId(uint8_t currentId, uint8_t newId);

private:
    bool probeSlave(uint8_t slaveId, uint32_t baud, ScanHit& outHit);

    miot::modbus::IRs485Bus& bus_;
};

}  // namespace miot::sensors
