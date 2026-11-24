#include "core/node_config.hpp"

#include <cctype>
#include <cstdio>
#include <cstring>

namespace miot::core {

namespace {

constexpr size_t kMinApPasswordLen = 8U;
constexpr size_t kMaxWpaPasswordLen = 63U;

template <size_t N>
bool isNullTerminated(const char (&buf)[N]) {
    return std::memchr(buf, '\0', N) != nullptr;
}

template <size_t N>
void copyStringSafe(char (&dst)[N], const char* src) {
    if (src == nullptr) {
        dst[0] = '\0';
        return;
    }
    std::snprintf(dst, N, "%s", src);
}

bool isValidIdentifierChar(char ch) {
    const auto uch = static_cast<unsigned char>(ch);
    return std::isalnum(uch) != 0 || ch == '-' || ch == '_';
}

bool isValidNodeId(const char* nodeId) {
    const size_t len = std::strlen(nodeId);
    if (len == 0U) {
        return false;
    }
    for (size_t i = 0; i < len; ++i) {
        if (!isValidIdentifierChar(nodeId[i])) {
            return false;
        }
    }
    return true;
}

bool isValidMqttUri(const char* uri) {
    static constexpr const char* kPrefixes[] = {
        "mqtt://",
        "mqtts://",
        "ws://",
        "wss://",
    };

    const char* hostStart = nullptr;
    for (const char* prefix : kPrefixes) {
        const size_t prefixLen = std::strlen(prefix);
        if (std::strncmp(uri, prefix, prefixLen) == 0) {
            hostStart = uri + prefixLen;
            break;
        }
    }

    if (hostStart == nullptr || *hostStart == '\0') {
        return false;
    }

    // Host segment cannot immediately start with path/port separators or whitespace.
    if (*hostStart == '/' || *hostStart == ':' || std::isspace(static_cast<unsigned char>(*hostStart)) != 0) {
        return false;
    }

    for (const char* p = uri; *p != '\0'; ++p) {
        if (std::isspace(static_cast<unsigned char>(*p)) != 0) {
            return false;
        }
    }

    return true;
}

bool isValidMqttBaseTopic(const char* topic) {
    const size_t len = std::strlen(topic);
    if (len == 0U) {
        return false;
    }
    if (topic[0] == '/' || topic[len - 1U] == '/') {
        return false;
    }

    for (size_t i = 0; i < len; ++i) {
        const char ch = topic[i];
        if (ch == '+' || ch == '#' || std::isspace(static_cast<unsigned char>(ch)) != 0) {
            return false;
        }
        if (ch == '/' && i + 1U < len && topic[i + 1U] == '/') {
            return false;
        }
    }
    return true;
}

bool isValidGpioPin(int8_t pin) {
    return pin >= 0 && pin <= kMaxEsp32GpioPin;
}

bool validateStringsAndAuth(const NodeConfig& cfg, std::string& errorOut) {
    if (!isNullTerminated(cfg.node_id) || !isNullTerminated(cfg.wifi_ssid) ||
        !isNullTerminated(cfg.wifi_pass) || !isNullTerminated(cfg.ap_password) ||
        !isNullTerminated(cfg.web_admin_pass) || !isNullTerminated(cfg.mqtt_uri) ||
        !isNullTerminated(cfg.mqtt_user) || !isNullTerminated(cfg.mqtt_pass) ||
        !isNullTerminated(cfg.mqtt_base_topic)) {
        errorOut = "Unterminated string field in config";
        return false;
    }

    if (!isValidNodeId(cfg.node_id)) {
        errorOut = "node_id must be non-empty and contain only [A-Za-z0-9_-]";
        return false;
    }

    const size_t apPassLen = std::strlen(cfg.ap_password);
    if (apPassLen != 0U && (apPassLen < kMinApPasswordLen || apPassLen > kMaxWpaPasswordLen)) {
        errorOut = "ap_password must be empty (open AP) or 8..63 characters";
        return false;
    }

    if (std::strlen(cfg.wifi_pass) > kMaxWpaPasswordLen) {
        errorOut = "wifi_pass exceeds 63 characters";
        return false;
    }

    if (!isValidMqttUri(cfg.mqtt_uri)) {
        errorOut = "mqtt_uri must use mqtt://, mqtts://, ws://, or wss:// with a valid host";
        return false;
    }

    if (!isValidMqttBaseTopic(cfg.mqtt_base_topic)) {
        errorOut = "mqtt_base_topic must be non-empty without wildcards (+, #), whitespace, or leading/trailing '/'";
        return false;
    }

    return true;
}

bool validateHardwareAndBus(const NodeConfig& cfg, std::string& errorOut) {
    if (cfg.poll_interval_ms < kMinPollIntervalMs || cfg.poll_interval_ms > kMaxPollIntervalMs) {
        errorOut = "poll_interval_ms must be between 1000 and 3600000 ms";
        return false;
    }

    if (!isSupportedRs485Baud(cfg.rs485_baud)) {
        errorOut = "rs485_baud must be 2400, 4800, or 9600";
        return false;
    }

    if (!isValidGpioPin(cfg.rs485_tx_pin) || !isValidGpioPin(cfg.rs485_rx_pin)) {
        errorOut = "rs485_tx_pin and rs485_rx_pin must be valid GPIOs (0..39)";
        return false;
    }

    if (cfg.rs485_tx_pin == cfg.rs485_rx_pin) {
        errorOut = "rs485_tx_pin and rs485_rx_pin must be distinct";
        return false;
    }

    if (cfg.rs485_de_pin != -1) {
        if (!isValidGpioPin(cfg.rs485_de_pin)) {
            errorOut = "rs485_de_pin must be -1 (disabled) or a valid GPIO (0..39)";
            return false;
        }
        if (cfg.rs485_de_pin == cfg.rs485_tx_pin || cfg.rs485_de_pin == cfg.rs485_rx_pin) {
            errorOut = "rs485_de_pin must not collide with TX or RX pins";
            return false;
        }
    }

    if (cfg.co2_slave_id < kMinModbusSlaveId || cfg.co2_slave_id > kMaxModbusSlaveId) {
        errorOut = "co2_slave_id must be in range 1..247";
        return false;
    }

    if (cfg.th_slave_id < kMinModbusSlaveId || cfg.th_slave_id > kMaxModbusSlaveId) {
        errorOut = "th_slave_id must be in range 1..247";
        return false;
    }

    if (cfg.co2_slave_id == cfg.th_slave_id) {
        errorOut = "co2_slave_id and th_slave_id must be distinct on the RS485 bus";
        return false;
    }

    return true;
}

}  // namespace

bool isSupportedRs485Baud(uint32_t baud) {
    return baud == 2400U || baud == 4800U || baud == 9600U;
}

NodeConfig makeDefaultNodeConfig(const char* macSuffix) {
    NodeConfig cfg{};
    cfg.magic = kConfigMagic;
    cfg.version = kConfigVersion;

    char sanitizedSuffix[16] = {};
    if (macSuffix != nullptr && macSuffix[0] != '\0') {
        size_t outIdx = 0;
        for (size_t i = 0; macSuffix[i] != '\0' && outIdx + 1U < sizeof(sanitizedSuffix); ++i) {
            if (isValidIdentifierChar(macSuffix[i])) {
                sanitizedSuffix[outIdx++] = macSuffix[i];
            }
        }
        sanitizedSuffix[outIdx] = '\0';
    }

    const char* effectiveSuffix = (sanitizedSuffix[0] != '\0') ? sanitizedSuffix : "0000";
    std::snprintf(cfg.node_id, sizeof(cfg.node_id), "slave-%s", effectiveSuffix);

    cfg.wifi_ssid[0] = '\0';
    cfg.wifi_pass[0] = '\0';
    cfg.ap_password[0] = '\0';
    cfg.web_admin_pass[0] = '\0';

    copyStringSafe(cfg.mqtt_uri, kDefaultMqttUri);
    cfg.mqtt_user[0] = '\0';
    cfg.mqtt_pass[0] = '\0';
    copyStringSafe(cfg.mqtt_base_topic, kDefaultMqttBaseTopic);
    cfg.mqtt_allow_insecure_tls = false;

    cfg.poll_interval_ms = kDefaultPollIntervalMs;
    cfg.rs485_baud = kDefaultRs485Baud;
    cfg.rs485_tx_pin = kDefaultRs485TxPin;
    cfg.rs485_rx_pin = kDefaultRs485RxPin;
    cfg.rs485_de_pin = kDefaultRs485DePin;

    cfg.co2_slave_id = kDefaultCo2SlaveId;
    cfg.co2_reg_addr = kDefaultCo2RegAddr;
    cfg.th_slave_id = kDefaultThSlaveId;

    return cfg;
}

bool validateNodeConfig(const NodeConfig& cfg, std::string& errorOut) {
    errorOut.clear();

    if (cfg.magic != kConfigMagic) {
        errorOut = "Invalid config magic";
        return false;
    }

    if (cfg.version != kConfigVersion) {
        errorOut = "Unsupported config version";
        return false;
    }

    if (!validateStringsAndAuth(cfg, errorOut)) {
        return false;
    }

    return validateHardwareAndBus(cfg, errorOut);
}

}  // namespace miot::core
