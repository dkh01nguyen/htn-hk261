#include <unity.h>

#include <cstring>
#include <limits>
#include <string>
#include <vector>

#include "actuators/actuator_interface.hpp"
#include "core/json_codec.hpp"
#include "services/command_handler.hpp"
#include "test_suites.hpp"

namespace {

class FakeActuator final : public miot::actuators::IActuator {
public:
    explicit FakeActuator(const char* name, bool allowSet = true)
        : name_(name), allowSet_(allowSet) {}

    const char* name() const override { return name_; }

    bool setState(bool on) override {
        ++setCalls_;
        lastRequested_ = on;
        if (!allowSet_) {
            return false;
        }
        state_ = on;
        return true;
    }

    bool getState() const override { return state_; }

    int setCalls() const { return setCalls_; }
    bool lastRequested() const { return lastRequested_; }

private:
    const char* name_;
    bool allowSet_;
    bool state_{false};
    bool lastRequested_{false};
    int setCalls_{0};
};

struct AckRecord {
    std::string cmd;
    bool ok{false};
    std::string msg;
};

void test_encode_telemetry_json_formats_fields_and_negative_temp() {
    // Arrange
    miot::core::TelemetrySnapshot snap{};
    snap.node_id = "slave-a1b2";
    snap.seq = 42U;
    snap.uptime_s = 1234U;
    snap.rssi = -64;
    snap.co2_ppm = 915U;
    snap.temperature_c = -10.1f;
    snap.humidity_rh = 65.8f;
    snap.co2_valid = true;
    snap.th_valid = true;

    // Act
    const std::string json = miot::core::encodeTelemetryJson(snap);

    // Assert
    const std::string expected =
        "{\"node_id\":\"slave-a1b2\",\"seq\":42,\"uptime_s\":1234,\"rssi\":-64,"
        "\"sensors\":{\"co2_ppm\":915,\"temperature_c\":-10.1,\"humidity_rh\":65.8},"
        "\"valid\":{\"co2\":true,\"th\":true}}";
    TEST_ASSERT_EQUAL_STRING(expected.c_str(), json.c_str());
}

void test_encode_telemetry_json_handles_nan_and_escapes_node_id() {
    // Arrange
    miot::core::TelemetrySnapshot snap{};
    snap.node_id = "n\"1\\a";
    snap.temperature_c = std::numeric_limits<float>::quiet_NaN();
    snap.humidity_rh = std::numeric_limits<float>::infinity();

    // Act
    const std::string json = miot::core::encodeTelemetryJson(snap);

    // Assert
    TEST_ASSERT_NOT_NULL(std::strstr(json.c_str(), "\"node_id\":\"n\\\"1\\\\a\""));
    TEST_ASSERT_NOT_NULL(std::strstr(json.c_str(), "\"temperature_c\":0.0"));
    TEST_ASSERT_NOT_NULL(std::strstr(json.c_str(), "\"humidity_rh\":0.0"));
}

void test_encode_status_and_ack_json() {
    // Arrange & Act
    const std::string onlineJson =
        miot::core::encodeStatusJson("slave-1234", true, "192.168.1.50", "0.2.0");
    const std::string offlineLwtJson = miot::core::encodeStatusJson("slave-1234", false);
    const std::string ackJson = miot::core::encodeAckJson("set_interval", true, "Updated \"ok\"");

    // Assert
    TEST_ASSERT_EQUAL_STRING(
        "{\"node_id\":\"slave-1234\",\"online\":true,\"ip\":\"192.168.1.50\",\"fw\":\"0.2.0\"}",
        onlineJson.c_str());
    TEST_ASSERT_EQUAL_STRING(
        "{\"node_id\":\"slave-1234\",\"online\":false}",
        offlineLwtJson.c_str());
    TEST_ASSERT_EQUAL_STRING(
        "{\"cmd\":\"set_interval\",\"ok\":true,\"message\":\"Updated \\\"ok\\\"\"}",
        ackJson.c_str());
}

void test_parse_command_json_accepts_all_supported_commands() {
    // Arrange & Act
    const auto pollCmd = miot::core::parseCommandJson("{\"cmd\":\"poll_now\"}");
    const auto intervalCmd =
        miot::core::parseCommandJson(" { \"cmd\" : \"set_interval\" , \"poll_interval_ms\" : 10000 } ");
    const auto openApCmd = miot::core::parseCommandJson("{\"cmd\":\"open_ap\",\"meta\":{\"id\":1}}");
    const auto rebootCmd = miot::core::parseCommandJson("{\"cmd\":\"reboot\",\"tags\":[1,true,null]}");
    const auto actOnCmd =
        miot::core::parseCommandJson("{\"cmd\":\"actuator\",\"target\":\"pump\",\"state\":true}");
    const auto actOffCmd =
        miot::core::parseCommandJson("{\"cmd\":\"actuator\",\"target\":\"fan\",\"state\":false}");

    // Assert
    TEST_ASSERT_TRUE(pollCmd.valid);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::core::RemoteCommand::PollNow),
                          static_cast<int>(pollCmd.type));

    TEST_ASSERT_TRUE(intervalCmd.valid);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::core::RemoteCommand::SetInterval),
                          static_cast<int>(intervalCmd.type));
    TEST_ASSERT_TRUE(intervalCmd.has_poll_interval);
    TEST_ASSERT_EQUAL_UINT32(10000U, intervalCmd.poll_interval_ms);

    TEST_ASSERT_TRUE(openApCmd.valid);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::core::RemoteCommand::OpenAp),
                          static_cast<int>(openApCmd.type));

    TEST_ASSERT_TRUE(rebootCmd.valid);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::core::RemoteCommand::Reboot),
                          static_cast<int>(rebootCmd.type));

    TEST_ASSERT_TRUE(actOnCmd.valid);
    TEST_ASSERT_EQUAL_INT(static_cast<int>(miot::core::RemoteCommand::Actuator),
                          static_cast<int>(actOnCmd.type));
    TEST_ASSERT_EQUAL_STRING("pump", actOnCmd.target.c_str());
    TEST_ASSERT_TRUE(actOnCmd.has_actuator_state);
    TEST_ASSERT_TRUE(actOnCmd.actuator_state);

    TEST_ASSERT_TRUE(actOffCmd.valid);
    TEST_ASSERT_EQUAL_STRING("fan", actOffCmd.target.c_str());
    TEST_ASSERT_TRUE(actOffCmd.has_actuator_state);
    TEST_ASSERT_FALSE(actOffCmd.actuator_state);
}

void test_parse_command_json_rejects_malformed_and_incomplete_payloads() {
    // Arrange & Act & Assert
    TEST_ASSERT_FALSE(miot::core::parseCommandJson("").valid);
    TEST_ASSERT_FALSE(miot::core::parseCommandJson("{}").valid);
    TEST_ASSERT_FALSE(miot::core::parseCommandJson("{\"poll_interval_ms\":5000}").valid);
    TEST_ASSERT_FALSE(miot::core::parseCommandJson("{\"cmd\":\"poll_now\"").valid);
    TEST_ASSERT_FALSE(miot::core::parseCommandJson("{\"cmd\":\"poll_now\"} trailing").valid);
    TEST_ASSERT_FALSE(miot::core::parseCommandJson("{\"cmd\":\"unknown_op\"}").valid);
    TEST_ASSERT_FALSE(miot::core::parseCommandJson("{\"cmd\":\"set_interval\"}").valid);
    TEST_ASSERT_FALSE(
        miot::core::parseCommandJson("{\"cmd\":\"set_interval\",\"poll_interval_ms\":12.5}").valid);
    TEST_ASSERT_FALSE(
        miot::core::parseCommandJson("{\"cmd\":\"actuator\",\"target\":\"pump\"}").valid);
    TEST_ASSERT_FALSE(
        miot::core::parseCommandJson("{\"cmd\":\"actuator\",\"state\":true}").valid);
}

void test_actuator_registry_enforces_unique_non_empty_names() {
    // Arrange
    miot::actuators::ActuatorRegistry registry;
    FakeActuator emptyName("");
    FakeActuator pump1("pump");
    FakeActuator pump2("pump");

    // Act & Assert
    TEST_ASSERT_FALSE(registry.registerActuator(nullptr));
    TEST_ASSERT_FALSE(registry.registerActuator(&emptyName));
    TEST_ASSERT_TRUE(registry.registerActuator(&pump1));
    TEST_ASSERT_FALSE(registry.registerActuator(&pump2));
    TEST_ASSERT_EQUAL_UINT32(1U, static_cast<uint32_t>(registry.count()));
    TEST_ASSERT_EQUAL_PTR(&pump1, registry.findByName("pump"));
    TEST_ASSERT_NULL(registry.findByName("valve"));
    TEST_ASSERT_TRUE(registry.setState("pump", true));
    TEST_ASSERT_TRUE(pump1.getState());
    TEST_ASSERT_FALSE(registry.setState("valve", true));
}

void test_command_handler_dispatches_commands_and_enforces_bounds() {
    // Arrange
    miot::actuators::ActuatorRegistry registry;
    FakeActuator pump("pump");
    FakeActuator broken("broken", false);
    TEST_ASSERT_TRUE(registry.registerActuator(&pump));
    TEST_ASSERT_TRUE(registry.registerActuator(&broken));

    int pollCount = 0;
    int openApCount = 0;
    int rebootCount = 0;
    uint32_t updatedInterval = 0U;
    std::vector<AckRecord> acks;

    miot::services::CommandActions actions{};
    actions.trigger_poll_now = [&]() { ++pollCount; };
    actions.update_interval_ms = [&](uint32_t ms) {
        updatedInterval = ms;
        return true;
    };
    actions.open_ap = [&]() { ++openApCount; };
    actions.reboot = [&]() { ++rebootCount; };
    actions.send_ack = [&](const std::string& cmd, bool ok, const std::string& msg) {
        acks.push_back(AckRecord{cmd, ok, msg});
    };

    miot::services::CommandHandler handler(registry, actions);

    // Act & Assert: poll_now, open_ap, reboot
    TEST_ASSERT_TRUE(handler.handlePayload("{\"cmd\":\"poll_now\"}"));
    TEST_ASSERT_TRUE(handler.handlePayload("{\"cmd\":\"open_ap\"}"));
    TEST_ASSERT_TRUE(handler.handlePayload("{\"cmd\":\"reboot\"}"));
    TEST_ASSERT_EQUAL_INT(1, pollCount);
    TEST_ASSERT_EQUAL_INT(1, openApCount);
    TEST_ASSERT_EQUAL_INT(1, rebootCount);
    TEST_ASSERT_EQUAL_UINT32(3U, static_cast<uint32_t>(acks.size()));
    TEST_ASSERT_TRUE(acks[0].ok && acks[1].ok && acks[2].ok);

    // Act & Assert: set_interval boundary validation
    TEST_ASSERT_FALSE(handler.handlePayload("{\"cmd\":\"set_interval\",\"poll_interval_ms\":999}"));
    TEST_ASSERT_FALSE(handler.handlePayload("{\"cmd\":\"set_interval\",\"poll_interval_ms\":3600001}"));
    TEST_ASSERT_EQUAL_UINT32(0U, updatedInterval);
    TEST_ASSERT_FALSE(acks[3].ok);
    TEST_ASSERT_FALSE(acks[4].ok);

    TEST_ASSERT_TRUE(handler.handlePayload("{\"cmd\":\"set_interval\",\"poll_interval_ms\":1000}"));
    TEST_ASSERT_EQUAL_UINT32(1000U, updatedInterval);
    TEST_ASSERT_TRUE(acks[5].ok);

    // Act & Assert: actuators (valid, failing hardware, unknown target)
    TEST_ASSERT_TRUE(handler.handlePayload("{\"cmd\":\"actuator\",\"target\":\"pump\",\"state\":true}"));
    TEST_ASSERT_TRUE(pump.getState());
    TEST_ASSERT_TRUE(acks[6].ok);

    TEST_ASSERT_FALSE(handler.handlePayload("{\"cmd\":\"actuator\",\"target\":\"broken\",\"state\":true}"));
    TEST_ASSERT_FALSE(acks[7].ok);

    TEST_ASSERT_FALSE(handler.handlePayload("{\"cmd\":\"actuator\",\"target\":\"unknown\",\"state\":false}"));
    TEST_ASSERT_FALSE(acks[8].ok);
    TEST_ASSERT_EQUAL_STRING("actuator", acks[8].cmd.c_str());

    // Act & Assert: malformed JSON emits unknown/unsupported ack
    TEST_ASSERT_FALSE(handler.handlePayload("{bad_json"));
    TEST_ASSERT_FALSE(acks[9].ok);
}

}  // namespace

void runJsonAndCommandTests() {
    RUN_TEST(test_encode_telemetry_json_formats_fields_and_negative_temp);
    RUN_TEST(test_encode_telemetry_json_handles_nan_and_escapes_node_id);
    RUN_TEST(test_encode_status_and_ack_json);
    RUN_TEST(test_parse_command_json_accepts_all_supported_commands);
    RUN_TEST(test_parse_command_json_rejects_malformed_and_incomplete_payloads);
    RUN_TEST(test_actuator_registry_enforces_unique_non_empty_names);
    RUN_TEST(test_command_handler_dispatches_commands_and_enforces_bounds);
}
