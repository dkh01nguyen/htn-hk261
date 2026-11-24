#include "modbus/rs485_bus.hpp"

#include <algorithm>
#include <array>

#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/task.h"
#include "modbus/modbus_rtu_codec.hpp"

namespace miot::modbus {

namespace {

constexpr const char* kTag = "rs485_bus";
constexpr uart_port_t kRs485UartPort = UART_NUM_2;
constexpr int kUartRxBufferBytes = 256;
constexpr int kUartTxBufferBytes = 0;
constexpr uint32_t kTxDoneTimeoutMs = 100U;
constexpr uint32_t kInterByteTimeoutMs = 20U;
constexpr uint32_t kDeSettleDelayUs = 50U;
constexpr size_t kMaxModbusRtuFrameLen = 256U;
constexpr int8_t kDePinDisabled = -1;

bool isValidGpioPin(int8_t pin) {
    return pin >= 0 && pin <= miot::core::kMaxEsp32GpioPin;
}

bool isValidRs485Config(const Rs485Config& config) {
    if (!miot::core::isSupportedRs485Baud(config.baud_rate)) {
        return false;
    }
    if (!isValidGpioPin(config.tx_pin) || !isValidGpioPin(config.rx_pin)) {
        return false;
    }
    if (config.tx_pin == config.rx_pin) {
        return false;
    }
    if (config.de_pin != kDePinDisabled) {
        if (!isValidGpioPin(config.de_pin)) {
            return false;
        }
        if (config.de_pin == config.tx_pin || config.de_pin == config.rx_pin) {
            return false;
        }
    }
    return true;
}

class ScopedBusLock {
public:
    ScopedBusLock(IRs485Bus& bus, uint32_t timeoutMs)
        : bus_(bus), acquired_(bus.lock(timeoutMs)) {}

    ~ScopedBusLock() {
        if (acquired_) {
            bus_.unlock();
        }
    }

    ScopedBusLock(const ScopedBusLock&) = delete;
    ScopedBusLock& operator=(const ScopedBusLock&) = delete;

    bool isAcquired() const { return acquired_; }

private:
    IRs485Bus& bus_;
    bool acquired_;
};

}  // namespace

UartRs485Bus::~UartRs485Bus() {
    end();
}

bool UartRs485Bus::begin(uint32_t baudRate, int8_t txPin, int8_t rxPin, int8_t dePin) {
    Rs485Config cfg{};
    cfg.baud_rate = baudRate;
    cfg.tx_pin = txPin;
    cfg.rx_pin = rxPin;
    cfg.de_pin = dePin;
    return begin(cfg);
}

bool UartRs485Bus::begin(const Rs485Config& config) {
    if (!isValidRs485Config(config)) {
        ESP_LOGE(kTag,
                 "Invalid RS485 config (baud=%lu tx=%d rx=%d de=%d)",
                 static_cast<unsigned long>(config.baud_rate),
                 static_cast<int>(config.tx_pin),
                 static_cast<int>(config.rx_pin),
                 static_cast<int>(config.de_pin));
        return false;
    }

    if (initialized_) {
        end();
    }

    mutex_ = xSemaphoreCreateRecursiveMutex();
    if (mutex_ == nullptr) {
        ESP_LOGE(kTag, "Failed to create RS485 recursive mutex");
        return false;
    }

    if (!configureDePin(config.de_pin) || !configureUart(config)) {
        end();
        return false;
    }

    config_ = config;
    initialized_ = true;
    ESP_LOGI(kTag,
             "UART2 RS485 initialized (baud=%lu tx=%d rx=%d de=%d)",
             static_cast<unsigned long>(config_.baud_rate),
             static_cast<int>(config_.tx_pin),
             static_cast<int>(config_.rx_pin),
             static_cast<int>(config_.de_pin));
    return true;
}

void UartRs485Bus::end() {
    if (uart_is_driver_installed(kRs485UartPort)) {
        uart_driver_delete(kRs485UartPort);
    }

    if (config_.de_pin >= 0) {
        gpio_reset_pin(static_cast<gpio_num_t>(config_.de_pin));
    }

    if (mutex_ != nullptr) {
        vSemaphoreDelete(mutex_);
        mutex_ = nullptr;
    }

    config_ = Rs485Config{};
    initialized_ = false;
}

bool UartRs485Bus::configureDePin(int8_t dePin) {
    if (dePin == kDePinDisabled) {
        return true;
    }

    const gpio_num_t gpioNum = static_cast<gpio_num_t>(dePin);
    gpio_config_t ioConf{};
    ioConf.pin_bit_mask = (1ULL << static_cast<uint32_t>(dePin));
    ioConf.mode = GPIO_MODE_OUTPUT;
    ioConf.pull_up_en = GPIO_PULLUP_DISABLE;
    ioConf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    ioConf.intr_type = GPIO_INTR_DISABLE;

    if (gpio_config(&ioConf) != ESP_OK) {
        ESP_LOGE(kTag, "Failed to configure DE/RE GPIO %d", static_cast<int>(dePin));
        return false;
    }

    gpio_set_level(gpioNum, 0);
    return true;
}

bool UartRs485Bus::configureUart(const Rs485Config& config) {
    uart_config_t uartCfg{};
    uartCfg.baud_rate = static_cast<int>(config.baud_rate);
    uartCfg.data_bits = UART_DATA_8_BITS;
    uartCfg.parity = UART_PARITY_DISABLE;
    uartCfg.stop_bits = UART_STOP_BITS_1;
    uartCfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    uartCfg.rx_flow_ctrl_thresh = 0;
    uartCfg.source_clk = UART_SCLK_DEFAULT;

    if (uart_driver_install(kRs485UartPort,
                            kUartRxBufferBytes,
                            kUartTxBufferBytes,
                            0,
                            nullptr,
                            0) != ESP_OK) {
        ESP_LOGE(kTag, "uart_driver_install failed");
        return false;
    }

    if (uart_param_config(kRs485UartPort, &uartCfg) != ESP_OK) {
        ESP_LOGE(kTag, "uart_param_config failed");
        return false;
    }

    if (uart_set_pin(kRs485UartPort,
                     config.tx_pin,
                     config.rx_pin,
                     UART_PIN_NO_CHANGE,
                     UART_PIN_NO_CHANGE) != ESP_OK) {
        ESP_LOGE(kTag, "uart_set_pin failed");
        return false;
    }

    return true;
}

void UartRs485Bus::setDirectionTx(bool txEnable) {
    if (config_.de_pin < 0) {
        return;
    }
    gpio_set_level(static_cast<gpio_num_t>(config_.de_pin), txEnable ? 1 : 0);
}

bool UartRs485Bus::lock(uint32_t timeoutMs) {
    if (mutex_ == nullptr) {
        return false;
    }
    return xSemaphoreTakeRecursive(mutex_, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}

void UartRs485Bus::unlock() {
    if (mutex_ != nullptr) {
        xSemaphoreGiveRecursive(mutex_);
    }
}

bool UartRs485Bus::reconfigureBaud(uint32_t baudRate) {
    if (!initialized_ || !miot::core::isSupportedRs485Baud(baudRate)) {
        return false;
    }

    ScopedBusLock guard(*this, kDefaultBusLockTimeoutMs);
    if (!guard.isAcquired()) {
        return false;
    }

    if (config_.baud_rate == baudRate) {
        return true;
    }

    if (uart_set_baudrate(kRs485UartPort, baudRate) != ESP_OK) {
        ESP_LOGE(kTag, "uart_set_baudrate(%lu) failed", static_cast<unsigned long>(baudRate));
        return false;
    }

    uart_flush_input(kRs485UartPort);
    config_.baud_rate = baudRate;
    return true;
}

size_t UartRs485Bus::transact(const uint8_t* tx,
                              size_t txLen,
                              uint8_t* rx,
                              size_t rxMaxLen,
                              uint32_t timeoutMs) {
    if (!initialized_ || tx == nullptr || txLen == 0U || rx == nullptr || rxMaxLen == 0U) {
        return 0U;
    }

    ScopedBusLock guard(*this, kDefaultBusLockTimeoutMs);
    if (!guard.isAcquired()) {
        ESP_LOGW(kTag, "Timed out acquiring RS485 bus lock");
        return 0U;
    }

    return transactUnlocked(tx, txLen, rx, rxMaxLen, timeoutMs);
}

size_t UartRs485Bus::transactUnlocked(const uint8_t* tx,
                                      size_t txLen,
                                      uint8_t* rx,
                                      size_t rxMaxLen,
                                      uint32_t timeoutMs) {
    uart_flush_input(kRs485UartPort);

    setDirectionTx(true);
    if (config_.de_pin >= 0) {
        esp_rom_delay_us(kDeSettleDelayUs);
    }

    const int written = uart_write_bytes(kRs485UartPort, tx, txLen);
    uart_wait_tx_done(kRs485UartPort, pdMS_TO_TICKS(kTxDoneTimeoutMs));
    setDirectionTx(false);

    if (written < 0 || static_cast<size_t>(written) != txLen) {
        ESP_LOGW(kTag, "UART write incomplete (%d/%u)", written, static_cast<unsigned>(txLen));
        return 0U;
    }

    return readResponseFrame(rx, rxMaxLen, timeoutMs);
}

size_t UartRs485Bus::readResponseFrame(uint8_t* rx, size_t rxMaxLen, uint32_t timeoutMs) {
    const TickType_t firstByteTicks = pdMS_TO_TICKS(timeoutMs > 0U ? timeoutMs : 1U);
    const int firstRead = uart_read_bytes(kRs485UartPort, rx, 1U, firstByteTicks);
    if (firstRead <= 0) {
        return 0U;
    }

    size_t totalRead = static_cast<size_t>(firstRead);
    const TickType_t interByteTicks = std::max<TickType_t>(1, pdMS_TO_TICKS(kInterByteTimeoutMs));

    while (totalRead < rxMaxLen) {
        size_t buffered = 0U;
        if (uart_get_buffered_data_len(kRs485UartPort, &buffered) == ESP_OK && buffered > 0U) {
            const size_t toRead = std::min(buffered, rxMaxLen - totalRead);
            const int chunk = uart_read_bytes(kRs485UartPort, rx + totalRead, toRead, 0);
            if (chunk > 0) {
                totalRead += static_cast<size_t>(chunk);
                continue;
            }
        }

        const int nextByte = uart_read_bytes(kRs485UartPort, rx + totalRead, 1U, interByteTicks);
        if (nextByte <= 0) {
            break;
        }
        totalRead += static_cast<size_t>(nextByte);
    }

    return totalRead;
}

bool UartRs485Bus::readHoldingRegisters(uint8_t slaveId,
                                        uint16_t startAddr,
                                        uint16_t count,
                                        std::vector<uint16_t>& outRegs,
                                        uint32_t timeoutMs,
                                        uint8_t maxAttempts) {
    outRegs.clear();
    if (!initialized_ || maxAttempts == 0U) {
        return false;
    }

    std::array<uint8_t, kWriteSingleFrameLen> txFrame{};
    if (!buildReadHoldingRegistersRequest(slaveId, startAddr, count, txFrame)) {
        return false;
    }

    ScopedBusLock guard(*this, kDefaultBusLockTimeoutMs);
    if (!guard.isAcquired()) {
        return false;
    }

    std::array<uint8_t, kMaxModbusRtuFrameLen> rxFrame{};
    for (uint8_t attempt = 0U; attempt < maxAttempts; ++attempt) {
        if (attempt > 0U) {
            vTaskDelay(pdMS_TO_TICKS(kDefaultRetryDelayMs));
        }

        const size_t rxLen =
            transactUnlocked(txFrame.data(), txFrame.size(), rxFrame.data(), rxFrame.size(), timeoutMs);
        if (rxLen == 0U) {
            continue;
        }

        const FrameStatus status =
            parseReadHoldingRegistersResponse(rxFrame.data(), rxLen, slaveId, count, outRegs);
        if (status == FrameStatus::Ok) {
            return true;
        }
        if (status == FrameStatus::ExceptionResponse) {
            return false;
        }
    }

    return false;
}

bool UartRs485Bus::writeSingleRegister(uint8_t slaveId,
                                       uint16_t regAddr,
                                       uint16_t value,
                                       uint32_t timeoutMs,
                                       uint8_t maxAttempts) {
    if (!initialized_ || maxAttempts == 0U) {
        return false;
    }

    std::array<uint8_t, kWriteSingleFrameLen> txFrame{};
    if (!buildWriteSingleRegisterRequest(slaveId, regAddr, value, txFrame)) {
        return false;
    }

    ScopedBusLock guard(*this, kDefaultBusLockTimeoutMs);
    if (!guard.isAcquired()) {
        return false;
    }

    std::array<uint8_t, kMaxModbusRtuFrameLen> rxFrame{};
    for (uint8_t attempt = 0U; attempt < maxAttempts; ++attempt) {
        if (attempt > 0U) {
            vTaskDelay(pdMS_TO_TICKS(kDefaultRetryDelayMs));
        }

        const size_t rxLen =
            transactUnlocked(txFrame.data(), txFrame.size(), rxFrame.data(), rxFrame.size(), timeoutMs);
        if (rxLen == 0U) {
            continue;
        }

        const FrameStatus status =
            parseWriteSingleRegisterResponse(rxFrame.data(), rxLen, slaveId, regAddr, value);
        if (status == FrameStatus::Ok) {
            return true;
        }
        if (status == FrameStatus::ExceptionResponse) {
            return false;
        }
    }

    return false;
}

}  // namespace miot::modbus
