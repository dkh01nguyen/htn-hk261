#pragma once

#include <cstdint>
#include <string>

namespace miot::core {

struct TelemetrySnapshot {
    std::string node_id;
    uint32_t seq{0U};
    uint32_t uptime_s{0U};
    int32_t rssi{0};
    uint16_t co2_ppm{0U};
    float temperature_c{0.0f};
    float humidity_rh{0.0f};
    bool co2_valid{false};
    bool th_valid{false};
};

enum class RemoteCommand : uint8_t {
    PollNow,
    SetInterval,
    OpenAp,
    Reboot,
    Actuator,
    Unknown
};

struct ParsedCommand {
    RemoteCommand type{RemoteCommand::Unknown};
    std::string cmd_name;
    uint32_t poll_interval_ms{0U};
    bool has_poll_interval{false};
    std::string target;
    bool actuator_state{false};
    bool has_actuator_state{false};
    bool valid{false};
};

/**
 * Serializes a TelemetrySnapshot into the MQTT telemetry JSON payload.
 */
std::string encodeTelemetryJson(const TelemetrySnapshot& snap);

/**
 * Serializes node online/offline status (also used for MQTT Last Will and Testament).
 */
std::string encodeStatusJson(const std::string& nodeId,
                             bool online,
                             const std::string& ip = "",
                             const std::string& fwVersion = "");

/**
 * Serializes a command acknowledgement payload for miotGarden/<node_id>/ack.
 */
std::string encodeAckJson(const std::string& cmd, bool ok, const std::string& msg);

/**
 * Parses a remote JSON command payload without external JSON library dependencies.
 */
ParsedCommand parseCommandJson(const std::string& jsonStr);

}  // namespace miot::core
