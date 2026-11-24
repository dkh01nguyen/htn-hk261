#pragma once

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "modbus/rs485_bus.hpp"

namespace miot::test {

struct RegisterReadCall {
    uint8_t slaveId{0U};
    uint16_t startAddr{0U};
    uint16_t count{0U};
    uint32_t baud{0U};
};

struct RegisterWriteCall {
    uint8_t slaveId{0U};
    uint16_t regAddr{0U};
    uint16_t value{0U};
    uint32_t baud{0U};
};

class FakeRs485Bus final : public miot::modbus::IRs485Bus {
public:
    struct Key {
        uint32_t baud;
        uint8_t slaveId;
        uint16_t startAddr;
        uint16_t count;

        bool operator<(const Key& other) const {
            if (baud != other.baud) return baud < other.baud;
            if (slaveId != other.slaveId) return slaveId < other.slaveId;
            if (startAddr != other.startAddr) return startAddr < other.startAddr;
            return count < other.count;
        }
    };

    void setRegisters(uint32_t baud,
                      uint8_t slaveId,
                      uint16_t startAddr,
                      uint16_t count,
                      std::vector<uint16_t> regs) {
        responses_[Key{baud, slaveId, startAddr, count}] = std::move(regs);
    }

    bool reconfigureBaud(uint32_t baudRate) override {
        if (!allowReconfigureBaud_) {
            return false;
        }
        baud_ = baudRate;
        baudHistory_.push_back(baudRate);
        return true;
    }

    uint32_t currentBaud() const override {
        return baud_;
    }

    size_t transact(const uint8_t* tx,
                    size_t txLen,
                    uint8_t* rx,
                    size_t rxMaxLen,
                    uint32_t timeoutMs) override {
        (void)tx;
        (void)txLen;
        (void)rx;
        (void)rxMaxLen;
        (void)timeoutMs;
        return 0U;
    }

    bool readHoldingRegisters(uint8_t slaveId,
                              uint16_t startAddr,
                              uint16_t count,
                              std::vector<uint16_t>& outRegs,
                              uint32_t timeoutMs = miot::modbus::kDefaultModbusTimeoutMs,
                              uint8_t maxAttempts = miot::modbus::kDefaultModbusRetries) override {
        (void)timeoutMs;
        (void)maxAttempts;
        outRegs.clear();
        readCalls_.push_back(RegisterReadCall{slaveId, startAddr, count, baud_});

        if (forceReadFailure_) {
            return false;
        }

        const auto it = responses_.find(Key{baud_, slaveId, startAddr, count});
        if (it == responses_.end()) {
            return false;
        }
        outRegs = it->second;
        return true;
    }

    bool writeSingleRegister(uint8_t slaveId,
                             uint16_t regAddr,
                             uint16_t value,
                             uint32_t timeoutMs = miot::modbus::kDefaultModbusTimeoutMs,
                             uint8_t maxAttempts = miot::modbus::kDefaultModbusRetries) override {
        (void)timeoutMs;
        (void)maxAttempts;
        writeCalls_.push_back(RegisterWriteCall{slaveId, regAddr, value, baud_});
        return allowWrites_;
    }

    bool lock(uint32_t timeoutMs) override {
        (void)timeoutMs;
        if (!allowLock_) {
            return false;
        }
        ++lockCount_;
        return true;
    }

    void unlock() override {
        ++unlockCount_;
    }

    void setInitialBaud(uint32_t baud) { baud_ = baud; }
    void setAllowReconfigureBaud(bool allow) { allowReconfigureBaud_ = allow; }
    void setForceReadFailure(bool fail) { forceReadFailure_ = fail; }
    void setAllowWrites(bool allow) { allowWrites_ = allow; }
    void setAllowLock(bool allow) { allowLock_ = allow; }

    const std::vector<RegisterReadCall>& readCalls() const { return readCalls_; }
    const std::vector<RegisterWriteCall>& writeCalls() const { return writeCalls_; }
    const std::vector<uint32_t>& baudHistory() const { return baudHistory_; }
    int lockCount() const { return lockCount_; }
    int unlockCount() const { return unlockCount_; }

private:
    uint32_t baud_{4800U};
    bool allowReconfigureBaud_{true};
    bool forceReadFailure_{false};
    bool allowWrites_{true};
    bool allowLock_{true};
    int lockCount_{0};
    int unlockCount_{0};
    std::map<Key, std::vector<uint16_t>> responses_;
    std::vector<RegisterReadCall> readCalls_;
    std::vector<RegisterWriteCall> writeCalls_;
    std::vector<uint32_t> baudHistory_;
};

}  // namespace miot::test
