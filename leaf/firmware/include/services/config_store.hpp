#pragma once

#include <string>

#include "core/node_config.hpp"

#ifndef UNIT_TEST_NATIVE
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#endif

namespace miot::services {

/**
 * NVS-backed persistent storage for NodeConfig with EFUSE MAC suffix derivation
 * and automatic fallback to validated factory defaults.
 */
class ConfigStore {
public:
    ConfigStore() = default;
    ~ConfigStore();

    ConfigStore(const ConfigStore&) = delete;
    ConfigStore& operator=(const ConfigStore&) = delete;

    /**
     * Initializes NVS flash (erasing and re-initializing if truncated/incompatible),
     * derives the 4-hex-char MAC suffix, and creates the internal access mutex.
     */
    bool begin();

    /**
     * Loads NodeConfig from NVS. Falls back to factory defaults and persists them
     * when the NVS entry is missing, corrupt, or fails validation.
     */
    bool load(miot::core::NodeConfig& outConfig);

    /**
     * Validates cfg via validateNodeConfig() and persists it to NVS.
     */
    bool save(const miot::core::NodeConfig& cfg, std::string& errorOut);

    /**
     * Erases stored NodeConfig, generates defaults, persists them, and returns them.
     */
    bool resetToDefaults(miot::core::NodeConfig& outConfig);

    /**
     * Returns the 4-hex-char lowercase suffix derived from the chip's base MAC.
     */
    const std::string& macSuffix() const { return macSuffix_; }

private:
    bool writeBlobLocked(const miot::core::NodeConfig& cfg, std::string& errorOut);
    void deriveMacSuffix();

    std::string macSuffix_{"0000"};
    bool initialized_{false};
#ifndef UNIT_TEST_NATIVE
    SemaphoreHandle_t mutex_{nullptr};
#endif
};

}  // namespace miot::services
