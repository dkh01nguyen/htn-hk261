#include "hal/button_led.hpp"

#include "core/node_config.hpp"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"

namespace miot::hal {

namespace {

constexpr const char* kTag = "btn_led";
constexpr uint64_t kUsPerMs = 1000ULL;

constexpr uint64_t kDebounceMs = 50ULL;
constexpr uint64_t kShortPressMaxMs = 2000ULL;
constexpr uint64_t kLongPressThresholdMs = 5000ULL;

constexpr uint64_t kApBlinkHalfPeriodMs = 200ULL;
constexpr uint64_t kStaBlinkHalfPeriodMs = 800ULL;
constexpr uint64_t kFactoryResetHalfPeriodMs = 80ULL;
constexpr uint64_t kHeartbeatCycleMs = 3000ULL;
constexpr uint64_t kHeartbeatOnMs = 100ULL;

bool isValidPin(int8_t pin) {
    return pin >= 0 && pin <= miot::core::kMaxEsp32GpioPin;
}

uint64_t currentMs() {
    return static_cast<uint64_t>(esp_timer_get_time()) / kUsPerMs;
}

}  // namespace

bool ButtonLedController::begin(int8_t buttonPin,
                                int8_t ledPin,
                                std::function<void()> onShortPress,
                                std::function<void()> onLongPress) {
    if (!isValidPin(buttonPin) || !isValidPin(ledPin) || buttonPin == ledPin) {
        ESP_LOGE(kTag, "Invalid button/LED GPIO (%d, %d)",
                 static_cast<int>(buttonPin), static_cast<int>(ledPin));
        return false;
    }

    gpio_config_t btnCfg{};
    btnCfg.pin_bit_mask = (1ULL << static_cast<uint32_t>(buttonPin));
    btnCfg.mode = GPIO_MODE_INPUT;
    btnCfg.pull_up_en = GPIO_PULLUP_ENABLE;
    btnCfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    btnCfg.intr_type = GPIO_INTR_DISABLE;
    if (gpio_config(&btnCfg) != ESP_OK) {
        ESP_LOGE(kTag, "Failed to configure button GPIO %d", static_cast<int>(buttonPin));
        return false;
    }

    gpio_config_t ledCfg{};
    ledCfg.pin_bit_mask = (1ULL << static_cast<uint32_t>(ledPin));
    ledCfg.mode = GPIO_MODE_OUTPUT;
    ledCfg.pull_up_en = GPIO_PULLUP_DISABLE;
    ledCfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
    ledCfg.intr_type = GPIO_INTR_DISABLE;
    if (gpio_config(&ledCfg) != ESP_OK) {
        ESP_LOGE(kTag, "Failed to configure LED GPIO %d", static_cast<int>(ledPin));
        return false;
    }

    buttonPin_ = buttonPin;
    ledPin_ = ledPin;
    onShortPress_ = std::move(onShortPress);
    onLongPress_ = std::move(onLongPress);
    rawLastState_ = (gpio_get_level(static_cast<gpio_num_t>(buttonPin_)) == 0);
    debouncedPressed_ = false;
    longPressFired_ = false;
    lastDebounceChangeMs_ = currentMs();
    lastLedUpdateMs_ = lastDebounceChangeMs_;
    writeLed(false);

    initialized_ = true;
    return true;
}

void ButtonLedController::setLedMode(LedMode mode) {
    ledMode_.store(static_cast<uint8_t>(mode), std::memory_order_relaxed);
}

void ButtonLedController::tick() {
    if (!initialized_) {
        return;
    }
    const uint64_t nowMs = currentMs();
    pollButton(nowMs);
    updateLed(nowMs);
}

void ButtonLedController::pollButton(uint64_t nowMs) {
    const bool rawPressed = (gpio_get_level(static_cast<gpio_num_t>(buttonPin_)) == 0);
    if (rawPressed != rawLastState_) {
        rawLastState_ = rawPressed;
        lastDebounceChangeMs_ = nowMs;
    }

    if ((nowMs - lastDebounceChangeMs_) >= kDebounceMs && rawPressed != debouncedPressed_) {
        debouncedPressed_ = rawPressed;
        if (debouncedPressed_) {
            pressStartedMs_ = nowMs;
            longPressFired_ = false;
        } else {
            const uint64_t heldMs = (nowMs >= pressStartedMs_) ? (nowMs - pressStartedMs_) : 0ULL;
            if (!longPressFired_ && heldMs >= kDebounceMs && heldMs < kShortPressMaxMs) {
                if (onShortPress_) {
                    onShortPress_();
                }
            }
        }
    }

    if (debouncedPressed_ && !longPressFired_) {
        const uint64_t heldMs = (nowMs >= pressStartedMs_) ? (nowMs - pressStartedMs_) : 0ULL;
        if (heldMs >= kLongPressThresholdMs) {
            longPressFired_ = true;
            if (onLongPress_) {
                onLongPress_();
            }
        }
    }
}

void ButtonLedController::updateLed(uint64_t nowMs) {
    const LedMode mode = ledMode();
    if (mode == LedMode::MqttOnline) {
        const uint64_t cyclePos = nowMs % kHeartbeatCycleMs;
        const bool shouldBeOn = (cyclePos < kHeartbeatOnMs);
        if (shouldBeOn != ledOn_) {
            writeLed(shouldBeOn);
        }
        return;
    }

    uint64_t halfPeriodMs = kApBlinkHalfPeriodMs;
    if (mode == LedMode::StaConnecting) {
        halfPeriodMs = kStaBlinkHalfPeriodMs;
    } else if (mode == LedMode::FactoryResetting) {
        halfPeriodMs = kFactoryResetHalfPeriodMs;
    }

    if ((nowMs - lastLedUpdateMs_) >= halfPeriodMs) {
        lastLedUpdateMs_ = nowMs;
        writeLed(!ledOn_);
    }
}

void ButtonLedController::writeLed(bool on) {
    ledOn_ = on;
    gpio_set_level(static_cast<gpio_num_t>(ledPin_), on ? 1 : 0);
}

}  // namespace miot::hal
