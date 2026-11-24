#pragma once

#include <cstdint>
#include <string>

namespace miot::core {

constexpr uint32_t kConfigMagic = 0x4D494F54U;  // "MIOT"
constexpr uint16_t kConfigVersion = 1U;

constexpr uint32_t kDefaultPollIntervalMs = 5000U;
constexpr uint32_t kMinPollIntervalMs = 1000U;
constexpr uint32_t kMaxPollIntervalMs = 3600000U;

constexpr uint32_t kDefaultRs485Baud = 4800U;
constexpr int8_t kDefaultRs485TxPin = 17;
constexpr int8_t kDefaultRs485RxPin = 16;
constexpr int8_t kDefaultRs485DePin = -1;  // Auto-direction transceiver by default

constexpr uint8_t kDefaultCo2SlaveId = 1U;
constexpr uint16_t kDefaultCo2RegAddr = 0x0002U;
constexpr uint8_t kDefaultThSlaveId = 2U;

constexpr uint8_t kMinModbusSlaveId = 1U;
constexpr uint8_t kMaxModbusSlaveId = 247U;

constexpr int8_t kMaxEsp32GpioPin = 39;

constexpr const char* kDefaultMqttUri = "wss://mqtt.hungthinhcloud.freeddns.org:443";
constexpr const char* kDefaultMqttBaseTopic = "miotGarden";

/**
 * Persistent configuration for the miotGarden ESP32 Slave Node.
 * Uses fixed-size character arrays so it can be stored directly in NVS without heap fragmentation.
 */
struct NodeConfig {
    uint32_t magic;
    uint16_t version;

    char node_id[32];
    char wifi_ssid[33];
    char wifi_pass[65];
    char ap_password[65];
    char web_admin_pass[65];

    char mqtt_uri[128];
    char mqtt_user[64];
    char mqtt_pass[64];
    char mqtt_base_topic[64];
    bool mqtt_allow_insecure_tls;

    uint32_t poll_interval_ms;
    uint32_t rs485_baud;
    int8_t rs485_tx_pin;
    int8_t rs485_rx_pin;
    int8_t rs485_de_pin;

    uint8_t co2_slave_id;
    uint16_t co2_reg_addr;
    uint8_t th_slave_id;
};

/**
 * Creates a default NodeConfig populated with safe factory values.
 *
 * @param macSuffix Optional 4-hex-char MAC suffix (e.g., "a1b2"); falls back to "0000" if null/empty.
 */
NodeConfig makeDefaultNodeConfig(const char* macSuffix);

/**
 * Validates all fields of a NodeConfig against protocol, Wi-Fi, and GPIO bounds.
 *
 * @param cfg Configuration to validate.
 * @param errorOut Human-readable validation error when returning false; cleared on success.
 * @return true if valid, false otherwise.
 */
bool validateNodeConfig(const NodeConfig& cfg, std::string& errorOut);

/**
 * Returns true if the given baud rate is supported by the RS485 sensor bus (2400, 4800, 9600).
 */
bool isSupportedRs485Baud(uint32_t baud);

}  // namespace miot::core
