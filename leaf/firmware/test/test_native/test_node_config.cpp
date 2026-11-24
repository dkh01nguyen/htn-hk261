#include <unity.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "core/node_config.hpp"
#include "test_suites.hpp"

namespace {

void test_make_default_node_config_uses_mac_suffix_and_fallbacks() {
    // Arrange & Act
    const miot::core::NodeConfig withMac = miot::core::makeDefaultNodeConfig("a1b2");
    const miot::core::NodeConfig withNull = miot::core::makeDefaultNodeConfig(nullptr);
    const miot::core::NodeConfig withEmpty = miot::core::makeDefaultNodeConfig("");
    const miot::core::NodeConfig withDirty = miot::core::makeDefaultNodeConfig("a!b@2");

    // Assert
    std::string err;
    TEST_ASSERT_TRUE(miot::core::validateNodeConfig(withMac, err));
    TEST_ASSERT_TRUE(err.empty());
    TEST_ASSERT_EQUAL_STRING("slave-a1b2", withMac.node_id);
    TEST_ASSERT_EQUAL_STRING("slave-0000", withNull.node_id);
    TEST_ASSERT_EQUAL_STRING("slave-0000", withEmpty.node_id);
    TEST_ASSERT_EQUAL_STRING("slave-ab2", withDirty.node_id);
}

void test_validate_node_config_rejects_bad_magic_and_version() {
    // Arrange
    std::string err;
    miot::core::NodeConfig badMagic = miot::core::makeDefaultNodeConfig("1234");
    badMagic.magic = 0U;

    miot::core::NodeConfig badVer = miot::core::makeDefaultNodeConfig("1234");
    badVer.version = 99U;

    // Act & Assert
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(badMagic, err));
    TEST_ASSERT_FALSE(err.empty());
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(badVer, err));
}

void test_validate_node_config_checks_baud_and_slave_ids() {
    // Arrange
    std::string err;

    // Act & Assert: supported vs unsupported baud rates
    TEST_ASSERT_TRUE(miot::core::isSupportedRs485Baud(2400U));
    TEST_ASSERT_TRUE(miot::core::isSupportedRs485Baud(4800U));
    TEST_ASSERT_TRUE(miot::core::isSupportedRs485Baud(9600U));
    TEST_ASSERT_FALSE(miot::core::isSupportedRs485Baud(115200U));

    miot::core::NodeConfig badBaud = miot::core::makeDefaultNodeConfig("1234");
    badBaud.rs485_baud = 115200U;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(badBaud, err));

    // Act & Assert: slave ID range 1..247 and collision check
    miot::core::NodeConfig zeroCo2 = miot::core::makeDefaultNodeConfig("1234");
    zeroCo2.co2_slave_id = 0U;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(zeroCo2, err));

    miot::core::NodeConfig highTh = miot::core::makeDefaultNodeConfig("1234");
    highTh.th_slave_id = 248U;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(highTh, err));

    miot::core::NodeConfig collidingIds = miot::core::makeDefaultNodeConfig("1234");
    collidingIds.co2_slave_id = 2U;
    collidingIds.th_slave_id = 2U;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(collidingIds, err));
}

void test_validate_node_config_checks_poll_interval_and_gpio_pins() {
    // Arrange
    std::string err;

    // Act & Assert: poll interval bounds [1000..3600000]
    miot::core::NodeConfig lowPoll = miot::core::makeDefaultNodeConfig("1234");
    lowPoll.poll_interval_ms = 999U;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(lowPoll, err));

    miot::core::NodeConfig highPoll = miot::core::makeDefaultNodeConfig("1234");
    highPoll.poll_interval_ms = 3600001U;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(highPoll, err));

    miot::core::NodeConfig minPoll = miot::core::makeDefaultNodeConfig("1234");
    minPoll.poll_interval_ms = 1000U;
    TEST_ASSERT_TRUE(miot::core::validateNodeConfig(minPoll, err));

    // Act & Assert: GPIO bounds and collision checks
    miot::core::NodeConfig badTx = miot::core::makeDefaultNodeConfig("1234");
    badTx.rs485_tx_pin = -2;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(badTx, err));

    miot::core::NodeConfig highRx = miot::core::makeDefaultNodeConfig("1234");
    highRx.rs485_rx_pin = 40;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(highRx, err));

    miot::core::NodeConfig txEqRx = miot::core::makeDefaultNodeConfig("1234");
    txEqRx.rs485_tx_pin = 16;
    txEqRx.rs485_rx_pin = 16;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(txEqRx, err));

    miot::core::NodeConfig badDe = miot::core::makeDefaultNodeConfig("1234");
    badDe.rs485_de_pin = -2;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(badDe, err));

    miot::core::NodeConfig deEqTx = miot::core::makeDefaultNodeConfig("1234");
    deEqTx.rs485_de_pin = deEqTx.rs485_tx_pin;
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(deEqTx, err));

    miot::core::NodeConfig validDe = miot::core::makeDefaultNodeConfig("1234");
    validDe.rs485_de_pin = 4;
    TEST_ASSERT_TRUE(miot::core::validateNodeConfig(validDe, err));
}

void test_validate_node_config_checks_mqtt_uri_topic_and_ap_password() {
    // Arrange
    std::string err;
    miot::core::NodeConfig cfg = miot::core::makeDefaultNodeConfig("1234");

    // Act & Assert: valid MQTT URIs
    std::snprintf(cfg.mqtt_uri, sizeof(cfg.mqtt_uri), "mqtt://192.168.1.10:1883");
    TEST_ASSERT_TRUE(miot::core::validateNodeConfig(cfg, err));

    std::snprintf(cfg.mqtt_uri, sizeof(cfg.mqtt_uri), "mqtts://broker.example.com:8883");
    TEST_ASSERT_TRUE(miot::core::validateNodeConfig(cfg, err));

    // Act & Assert: invalid MQTT URIs
    std::snprintf(cfg.mqtt_uri, sizeof(cfg.mqtt_uri), "http://broker.example.com");
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(cfg, err));

    std::snprintf(cfg.mqtt_uri, sizeof(cfg.mqtt_uri), "wss://");
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(cfg, err));

    std::snprintf(cfg.mqtt_uri, sizeof(cfg.mqtt_uri), "wss://:443");
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(cfg, err));

    std::snprintf(cfg.mqtt_uri, sizeof(cfg.mqtt_uri), "wss://bad host.org:443");
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(cfg, err));

    // Restore valid URI; test MQTT base topic & AP password
    std::snprintf(cfg.mqtt_uri, sizeof(cfg.mqtt_uri), "wss://mqtt.hungthinhcloud.freeddns.org:443");
    std::snprintf(cfg.mqtt_base_topic, sizeof(cfg.mqtt_base_topic), "miotGarden/#");
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(cfg, err));

    std::snprintf(cfg.mqtt_base_topic, sizeof(cfg.mqtt_base_topic), "/miotGarden");
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(cfg, err));

    std::snprintf(cfg.mqtt_base_topic, sizeof(cfg.mqtt_base_topic), "miotGarden/zone1");
    std::snprintf(cfg.ap_password, sizeof(cfg.ap_password), "short");
    TEST_ASSERT_FALSE(miot::core::validateNodeConfig(cfg, err));

    std::snprintf(cfg.ap_password, sizeof(cfg.ap_password), "garden123");
    TEST_ASSERT_TRUE(miot::core::validateNodeConfig(cfg, err));
}

}  // namespace

void runNodeConfigTests() {
    RUN_TEST(test_make_default_node_config_uses_mac_suffix_and_fallbacks);
    RUN_TEST(test_validate_node_config_rejects_bad_magic_and_version);
    RUN_TEST(test_validate_node_config_checks_baud_and_slave_ids);
    RUN_TEST(test_validate_node_config_checks_poll_interval_and_gpio_pins);
    RUN_TEST(test_validate_node_config_checks_mqtt_uri_topic_and_ap_password);
}
