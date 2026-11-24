#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/node_config.hpp"

#ifndef UNIT_TEST_NATIVE
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#endif

namespace miot::modbus {

constexpr uint32_t kDefaultModbusTimeoutMs = 200U;
constexpr uint8_t kDefaultModbusRetries = 2U;
constexpr uint32_t kDefaultRetryDelayMs = 20U;
constexpr uint32_t kDefaultBusLockTimeoutMs = 1000U;

/**
 * Hardware-independent RS485 Modbus RTU bus interface.
 */
class IRs485Bus {
public:
    virtual ~IRs485Bus() = default;

    /**
     * Reconfigures the UART baud rate dynamically (e.g., during bus scanning).
     */
    virtual bool reconfigureBaud(uint32_t baudRate) = 0;

    /**
     * Returns the currently configured baud rate in bps.
     */
    virtual uint32_t currentBaud() const = 0;

    /**
     * Sends a raw frame and reads the response frame within timeoutMs.
     *
     * @return Number of bytes received into rx (0 on timeout or error).
     */
    virtual size_t transact(const uint8_t* tx,
                            size_t txLen,
                            uint8_t* rx,
                            size_t rxMaxLen,
                            uint32_t timeoutMs) = 0;

    /**
     * Executes a Modbus FC03 Read Holding Registers transaction with retry support.
     */
    virtual bool readHoldingRegisters(uint8_t slaveId,
                                      uint16_t startAddr,
                                      uint16_t count,
                                      std::vector<uint16_t>& outRegs,
                                      uint32_t timeoutMs = kDefaultModbusTimeoutMs,
                                      uint8_t maxAttempts = kDefaultModbusRetries) = 0;

    /**
     * Executes a Modbus FC06 Write Single Register transaction with retry support.
     */
    virtual bool writeSingleRegister(uint8_t slaveId,
                                     uint16_t regAddr,
                                     uint16_t value,
                                     uint32_t timeoutMs = kDefaultModbusTimeoutMs,
                                     uint8_t maxAttempts = kDefaultModbusRetries) = 0;

    /**
     * Acquires exclusive access to the bus (no-op for single-threaded mocks).
     */
    virtual bool lock(uint32_t timeoutMs) {
        (void)timeoutMs;
        return true;
    }

    /**
     * Releases exclusive access to the bus.
     */
    virtual void unlock() {}
};

#ifndef UNIT_TEST_NATIVE

struct Rs485Config {
    uint32_t baud_rate{miot::core::kDefaultRs485Baud};
    int8_t tx_pin{miot::core::kDefaultRs485TxPin};
    int8_t rx_pin{miot::core::kDefaultRs485RxPin};
    int8_t de_pin{miot::core::kDefaultRs485DePin};
};

/**
 * ESP-IDF UART2 RS485 bus driver protected by a FreeRTOS recursive mutex.
 * Supports optional manual DE/RE transceiver control or auto-direction modules.
 */
class UartRs485Bus final : public IRs485Bus {
public:
    UartRs485Bus() = default;
    ~UartRs485Bus() override;

    UartRs485Bus(const UartRs485Bus&) = delete;
    UartRs485Bus& operator=(const UartRs485Bus&) = delete;

    /**
     * Initializes UART2, optional DE/RE GPIO, and the bus mutex.
     */
    bool begin(const Rs485Config& config);

    /**
     * Convenience overload to initialize UART2 from individual parameters.
     */
    bool begin(uint32_t baudRate, int8_t txPin, int8_t rxPin, int8_t dePin);

    /**
     * Uninstalls the UART2 driver and releases the bus mutex.
     */
    void end();

    bool isInitialized() const { return initialized_; }

    bool reconfigureBaud(uint32_t baudRate) override;
    uint32_t currentBaud() const override { return config_.baud_rate; }

    size_t transact(const uint8_t* tx,
                    size_t txLen,
                    uint8_t* rx,
                    size_t rxMaxLen,
                    uint32_t timeoutMs) override;

    bool readHoldingRegisters(uint8_t slaveId,
                              uint16_t startAddr,
                              uint16_t count,
                              std::vector<uint16_t>& outRegs,
                              uint32_t timeoutMs = kDefaultModbusTimeoutMs,
                              uint8_t maxAttempts = kDefaultModbusRetries) override;

    bool writeSingleRegister(uint8_t slaveId,
                             uint16_t regAddr,
                             uint16_t value,
                             uint32_t timeoutMs = kDefaultModbusTimeoutMs,
                             uint8_t maxAttempts = kDefaultModbusRetries) override;

    bool lock(uint32_t timeoutMs) override;
    void unlock() override;

private:
    bool configureDePin(int8_t dePin);
    bool configureUart(const Rs485Config& config);
    void setDirectionTx(bool txEnable);
    size_t transactUnlocked(const uint8_t* tx,
                            size_t txLen,
                            uint8_t* rx,
                            size_t rxMaxLen,
                            uint32_t timeoutMs);
    size_t readResponseFrame(uint8_t* rx, size_t rxMaxLen, uint32_t timeoutMs);

    Rs485Config config_{};
    SemaphoreHandle_t mutex_{nullptr};
    bool initialized_{false};
};

#endif  // UNIT_TEST_NATIVE

}  // namespace miot::modbus
