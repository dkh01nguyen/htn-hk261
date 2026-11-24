#include "core/ap_state_machine.hpp"

namespace miot::core {

ApStateMachine::ApStateMachine(uint64_t apTimeoutMs)
    : apTimeoutMs_(apTimeoutMs) {}

void ApStateMachine::onBoot(uint64_t nowMs) {
    apActive_ = true;
    apOpenedAtMs_ = nowMs;
    lastClientActivityMs_ = nowMs;
    connectedStations_ = 0U;
}

void ApStateMachine::onApClientConnected(uint64_t nowMs) {
    ++connectedStations_;
    lastClientActivityMs_ = nowMs;
}

void ApStateMachine::onApClientDisconnected(uint64_t nowMs, uint32_t remainingCount) {
    connectedStations_ = remainingCount;
    lastClientActivityMs_ = nowMs;
}

void ApStateMachine::onOpenApRequested(uint64_t nowMs) {
    apActive_ = true;
    apOpenedAtMs_ = nowMs;
    lastClientActivityMs_ = nowMs;
}

void ApStateMachine::onStaConfigChanged(bool configured) {
    staConfigured_ = configured;
}

void ApStateMachine::onApDisabled() {
    apActive_ = false;
    connectedStations_ = 0U;
}

bool ApStateMachine::shouldDisableAp(uint64_t nowMs) const {
    if (!apActive_) {
        return false;
    }

    // Keep SoftAP alive for recovery when no STA network is configured.
    if (!staConfigured_) {
        return false;
    }

    // Never shut down SoftAP while a user device is actively connected.
    if (connectedStations_ > 0U) {
        return false;
    }

    if (nowMs < lastClientActivityMs_) {
        return false;
    }

    return (nowMs - lastClientActivityMs_) >= apTimeoutMs_;
}

}  // namespace miot::core
