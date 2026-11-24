#pragma once

#include <atomic>
#include <cstdint>
#include <functional>

namespace miot::hal {

constexpr int8_t kDefaultButtonPin = 0;
constexpr int8_t kDefaultLedPin = 2;

enum class LedMode : uint8_t {
    ApActive = 0,
    StaConnecting,
    MqttOnline,
    FactoryResetting
};

/**
 * Controls the onboard status LED (GPIO2) blink patterns and debounces the BOOT button (GPIO0).
 * Short press (>= 50 ms, < 2 s) invokes onShortPress; long press (>= 5 s) invokes onLongPress.
 */
class ButtonLedController {
public:
    ButtonLedController() = default;

    /**
     * Configures button input (pull-up) and LED output GPIOs.
     */
    bool begin(int8_t buttonPin,
               int8_t ledPin,
               std::function<void()> onShortPress,
               std::function<void()> onLongPress);

    /**
     * Thread-safely updates the active LED blink pattern.
     */
    void setLedMode(LedMode mode);

    LedMode ledMode() const {
        return static_cast<LedMode>(ledMode_.load(std::memory_order_relaxed));
    }

    /**
     * Polls button debounce/hold timers and updates the LED output state.
     * Intended to be called periodically (e.g., every 20 ms) from a dedicated task.
     */
    void tick();

private:
    void pollButton(uint64_t nowMs);
    void updateLed(uint64_t nowMs);
    void writeLed(bool on);

    int8_t buttonPin_{kDefaultButtonPin};
    int8_t ledPin_{kDefaultLedPin};
    std::function<void()> onShortPress_{};
    std::function<void()> onLongPress_{};

    std::atomic<uint8_t> ledMode_{static_cast<uint8_t>(LedMode::ApActive)};
    bool initialized_{false};

    bool rawLastState_{false};
    bool debouncedPressed_{false};
    bool longPressFired_{false};
    uint64_t lastDebounceChangeMs_{0ULL};
    uint64_t pressStartedMs_{0ULL};

    bool ledOn_{false};
    uint64_t lastLedUpdateMs_{0ULL};
};

}  // namespace miot::hal
