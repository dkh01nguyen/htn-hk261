#include "services/command_handler.hpp"

#include "core/json_codec.hpp"
#include "core/node_config.hpp"

namespace miot::services {

CommandHandler::CommandHandler(miot::actuators::ActuatorRegistry& actuators,
                               CommandActions actions)
    : actuators_(actuators), actions_(std::move(actions)) {}

void CommandHandler::emitAck(const std::string& cmd, bool ok, const std::string& msg) {
    if (actions_.send_ack) {
        actions_.send_ack(cmd, ok, msg);
    }
}

bool CommandHandler::handlePayload(const std::string& payload) {
    const miot::core::ParsedCommand parsed = miot::core::parseCommandJson(payload);
    const std::string cmdLabel = parsed.cmd_name.empty() ? "unknown" : parsed.cmd_name;

    if (!parsed.valid) {
        emitAck(cmdLabel, false, "Invalid or unsupported command payload");
        return false;
    }

    switch (parsed.type) {
        case miot::core::RemoteCommand::PollNow:
            if (actions_.trigger_poll_now) {
                actions_.trigger_poll_now();
            }
            emitAck("poll_now", true, "Poll triggered");
            return true;

        case miot::core::RemoteCommand::SetInterval:
            return handleSetInterval(parsed.poll_interval_ms);

        case miot::core::RemoteCommand::OpenAp:
            if (actions_.open_ap) {
                actions_.open_ap();
            }
            emitAck("open_ap", true, "SoftAP opened for 5 minutes");
            return true;

        case miot::core::RemoteCommand::Reboot:
            // Send ack before rebooting so the broker receives confirmation.
            emitAck("reboot", true, "Rebooting node");
            if (actions_.reboot) {
                actions_.reboot();
            }
            return true;

        case miot::core::RemoteCommand::Actuator:
            return handleActuator(parsed.target, parsed.actuator_state);

        case miot::core::RemoteCommand::Unknown:
        default:
            emitAck(cmdLabel, false, "Unsupported command");
            return false;
    }
}

bool CommandHandler::handleSetInterval(uint32_t intervalMs) {
    if (intervalMs < miot::core::kMinPollIntervalMs ||
        intervalMs > miot::core::kMaxPollIntervalMs) {
        emitAck("set_interval", false, "poll_interval_ms must be between 1000 and 3600000");
        return false;
    }

    if (!actions_.update_interval_ms || !actions_.update_interval_ms(intervalMs)) {
        emitAck("set_interval", false, "Failed to persist new poll interval");
        return false;
    }

    emitAck("set_interval", true, "Poll interval updated");
    return true;
}

bool CommandHandler::handleActuator(const std::string& target, bool state) {
    miot::actuators::IActuator* actuator = actuators_.findByName(target);
    if (actuator == nullptr) {
        emitAck("actuator", false, std::string("Unknown actuator target: ") + target);
        return false;
    }

    if (!actuator->setState(state)) {
        emitAck("actuator", false, std::string("Failed to set actuator: ") + target);
        return false;
    }

    const std::string msg =
        std::string("Actuator ") + target + (state ? " set ON" : " set OFF");
    emitAck("actuator", true, msg);
    return true;
}

}  // namespace miot::services
