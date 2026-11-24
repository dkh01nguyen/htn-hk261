#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "actuators/actuator_interface.hpp"

namespace miot::services {

/**
 * Dependency callbacks injected into CommandHandler for decoupled execution and testing.
 */
struct CommandActions {
    std::function<void()> trigger_poll_now;
    std::function<bool(uint32_t intervalMs)> update_interval_ms;
    std::function<void()> open_ap;
    std::function<void()> reboot;
    std::function<void(const std::string& cmd, bool ok, const std::string& msg)> send_ack;
};

/**
 * Parses and dispatches remote JSON commands received over MQTT (/cmd)
 * and publishes structured acknowledgements (/ack).
 */
class CommandHandler {
public:
    CommandHandler(miot::actuators::ActuatorRegistry& actuators, CommandActions actions);

    /**
     * Parses a JSON command payload, executes the matching action, and emits an ack.
     *
     * @return true if the command was valid and succeeded, false otherwise.
     */
    bool handlePayload(const std::string& payload);

private:
    bool handleSetInterval(uint32_t intervalMs);
    bool handleActuator(const std::string& target, bool state);
    void emitAck(const std::string& cmd, bool ok, const std::string& msg);

    miot::actuators::ActuatorRegistry& actuators_;
    CommandActions actions_;
};

}  // namespace miot::services
