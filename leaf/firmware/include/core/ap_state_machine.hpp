#pragma once

#include <cstdint>

namespace miot::core {

constexpr uint64_t kDefaultApTimeoutMs = 300000ULL;  // 5 minutes

/**
 * Pure state machine governing the SoftAP lifecycle in dual AP+STA mode.
 *
 * Behavior:
 * - SoftAP activates on boot (5-minute idle timer starts).
 * - Shutdown is deferred while any station is connected or when STA credentials are unconfigured.
 * - Disconnecting the last AP client refreshes the idle timer from that disconnect timestamp.
 * - Can be re-opened on demand (e.g., GPIO0 short press or MQTT "open_ap" command).
 */
class ApStateMachine {
public:
    explicit ApStateMachine(uint64_t apTimeoutMs = kDefaultApTimeoutMs);

    void onBoot(uint64_t nowMs = 0ULL);
    void onApClientConnected(uint64_t nowMs);
    void onApClientDisconnected(uint64_t nowMs, uint32_t remainingCount);
    void onOpenApRequested(uint64_t nowMs);
    void onStaConfigChanged(bool configured);
    void onApDisabled();

    bool shouldDisableAp(uint64_t nowMs) const;

    bool isApActive() const { return apActive_; }
    uint64_t apOpenedAtMs() const { return apOpenedAtMs_; }
    uint64_t lastClientActivityMs() const { return lastClientActivityMs_; }
    uint32_t connectedStations() const { return connectedStations_; }
    bool isStaConfigured() const { return staConfigured_; }
    uint64_t apTimeoutMs() const { return apTimeoutMs_; }

private:
    bool apActive_{false};
    uint64_t apOpenedAtMs_{0ULL};
    uint64_t lastClientActivityMs_{0ULL};
    uint32_t connectedStations_{0U};
    bool staConfigured_{false};
    uint64_t apTimeoutMs_{kDefaultApTimeoutMs};
};

}  // namespace miot::core
