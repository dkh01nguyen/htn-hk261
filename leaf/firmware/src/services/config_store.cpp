#include "services/config_store.hpp"

#include <array>
#include <cstdio>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "nvs.h"
#include "nvs_flash.h"

namespace miot::services {

namespace {

constexpr const char* kTag = "config_store";
constexpr const char* kNvsNamespace = "miot_cfg";
constexpr const char* kNvsKeyNodeCfg = "node_cfg";
constexpr uint32_t kMutexTimeoutMs = 2000U;
constexpr size_t kMacByteLen = 6U;

class ScopedMutex {
public:
    explicit ScopedMutex(SemaphoreHandle_t mutex) : mutex_(mutex) {
        if (mutex_ != nullptr) {
            acquired_ = (xSemaphoreTake(mutex_, pdMS_TO_TICKS(kMutexTimeoutMs)) == pdTRUE);
        }
    }

    ~ScopedMutex() {
        if (acquired_ && mutex_ != nullptr) {
            xSemaphoreGive(mutex_);
        }
    }

    ScopedMutex(const ScopedMutex&) = delete;
    ScopedMutex& operator=(const ScopedMutex&) = delete;

    bool isAcquired() const { return acquired_; }

private:
    SemaphoreHandle_t mutex_;
    bool acquired_{false};
};

}  // namespace

ConfigStore::~ConfigStore() {
    if (mutex_ != nullptr) {
        vSemaphoreDelete(mutex_);
        mutex_ = nullptr;
    }
}

bool ConfigStore::begin() {
    if (initialized_) {
        return true;
    }

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(kTag, "NVS requires erase (err=0x%x); erasing flash partition", err);
        err = nvs_flash_erase();
        if (err != ESP_OK) {
            ESP_LOGE(kTag, "nvs_flash_erase failed: %s", esp_err_to_name(err));
            return false;
        }
        err = nvs_flash_init();
    }

    if (err != ESP_OK) {
        ESP_LOGE(kTag, "nvs_flash_init failed: %s", esp_err_to_name(err));
        return false;
    }

    mutex_ = xSemaphoreCreateMutex();
    if (mutex_ == nullptr) {
        ESP_LOGE(kTag, "Failed to create ConfigStore mutex");
        return false;
    }

    deriveMacSuffix();
    initialized_ = true;
    ESP_LOGI(kTag, "ConfigStore initialized (mac_suffix=%s)", macSuffix_.c_str());
    return true;
}

void ConfigStore::deriveMacSuffix() {
    std::array<uint8_t, kMacByteLen> mac{};
    if (esp_efuse_mac_get_default(mac.data()) != ESP_OK) {
        macSuffix_ = "0000";
        return;
    }

    char buf[8] = {};
    std::snprintf(buf, sizeof(buf), "%02x%02x", mac[4], mac[5]);
    macSuffix_ = buf;
}

bool ConfigStore::load(miot::core::NodeConfig& outConfig) {
    if (!initialized_) {
        return false;
    }

    ScopedMutex lock(mutex_);
    if (!lock.isAcquired()) {
        return false;
    }

    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNvsNamespace, NVS_READONLY, &handle);
    if (err == ESP_OK) {
        miot::core::NodeConfig loaded{};
        size_t requiredSize = sizeof(miot::core::NodeConfig);
        err = nvs_get_blob(handle, kNvsKeyNodeCfg, &loaded, &requiredSize);
        nvs_close(handle);

        std::string validationError;
        if (err == ESP_OK &&
            requiredSize == sizeof(miot::core::NodeConfig) &&
            loaded.magic == miot::core::kConfigMagic &&
            loaded.version == miot::core::kConfigVersion &&
            miot::core::validateNodeConfig(loaded, validationError)) {
            outConfig = loaded;
            return true;
        }

        ESP_LOGW(kTag,
                 "Stored config missing or invalid (%s); resetting to defaults",
                 validationError.empty() ? esp_err_to_name(err) : validationError.c_str());
    } else {
        ESP_LOGI(kTag, "No stored config namespace yet; writing factory defaults");
    }

    outConfig = miot::core::makeDefaultNodeConfig(macSuffix_.c_str());
    std::string saveErr;
    if (!writeBlobLocked(outConfig, saveErr)) {
        ESP_LOGW(kTag, "Failed to persist default config: %s", saveErr.c_str());
    }
    return true;
}

bool ConfigStore::save(const miot::core::NodeConfig& cfg, std::string& errorOut) {
    errorOut.clear();
    if (!initialized_) {
        errorOut = "ConfigStore is not initialized";
        return false;
    }

    if (!miot::core::validateNodeConfig(cfg, errorOut)) {
        return false;
    }

    ScopedMutex lock(mutex_);
    if (!lock.isAcquired()) {
        errorOut = "Timed out acquiring ConfigStore lock";
        return false;
    }

    return writeBlobLocked(cfg, errorOut);
}

bool ConfigStore::resetToDefaults(miot::core::NodeConfig& outConfig) {
    if (!initialized_) {
        return false;
    }

    ScopedMutex lock(mutex_);
    if (!lock.isAcquired()) {
        return false;
    }

    nvs_handle_t handle = 0;
    if (nvs_open(kNvsNamespace, NVS_READWRITE, &handle) == ESP_OK) {
        nvs_erase_key(handle, kNvsKeyNodeCfg);
        nvs_commit(handle);
        nvs_close(handle);
    }

    outConfig = miot::core::makeDefaultNodeConfig(macSuffix_.c_str());
    std::string errorOut;
    if (!writeBlobLocked(outConfig, errorOut)) {
        ESP_LOGE(kTag, "Failed to write defaults during reset: %s", errorOut.c_str());
        return false;
    }

    ESP_LOGI(kTag, "Configuration reset to defaults (node_id=%s)", outConfig.node_id);
    return true;
}

bool ConfigStore::writeBlobLocked(const miot::core::NodeConfig& cfg, std::string& errorOut) {
    nvs_handle_t handle = 0;
    esp_err_t err = nvs_open(kNvsNamespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        errorOut = std::string("nvs_open failed: ") + esp_err_to_name(err);
        return false;
    }

    err = nvs_set_blob(handle, kNvsKeyNodeCfg, &cfg, sizeof(cfg));
    if (err != ESP_OK) {
        nvs_close(handle);
        errorOut = std::string("nvs_set_blob failed: ") + esp_err_to_name(err);
        return false;
    }

    err = nvs_commit(handle);
    nvs_close(handle);
    if (err != ESP_OK) {
        errorOut = std::string("nvs_commit failed: ") + esp_err_to_name(err);
        return false;
    }

    return true;
}

}  // namespace miot::services
