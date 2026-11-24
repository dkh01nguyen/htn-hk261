#include "services/wifi_provisioner.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "esp_err.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_wifi.h"

namespace miot::services {

namespace {

constexpr const char* kTag = "wifi_prov";
constexpr uint8_t kApChannel = 1U;
constexpr uint8_t kApMaxConnections = 4U;
constexpr size_t kMinApPasswordLen = 8U;
constexpr uint32_t kInitialReconnectBackoffMs = 1000U;
constexpr uint32_t kMaxReconnectBackoffMs = 30000U;
constexpr uint64_t kApMonitorPeriodUs = 1000000ULL;
constexpr uint64_t kUsPerMs = 1000ULL;
constexpr uint32_t kMutexTimeoutMs = 1000U;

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

void copyToFixedBuffer(uint8_t* dst, size_t dstSize, const char* src) {
    if (dst == nullptr || dstSize == 0U) {
        return;
    }
    std::memset(dst, 0, dstSize);
    if (src == nullptr || src[0] == '\0') {
        return;
    }
    const size_t copyLen = std::min(dstSize - 1U, std::strlen(src));
    std::memcpy(dst, src, copyLen);
}

}  // namespace

WifiProvisioner::~WifiProvisioner() {
    stop();
}

uint64_t WifiProvisioner::nowMs() {
    return static_cast<uint64_t>(esp_timer_get_time()) / kUsPerMs;
}

bool WifiProvisioner::begin(const miot::core::NodeConfig& cfg,
                            const std::string& macSuffix,
                            StaLinkCallback onStaChange) {
    if (started_) {
        return true;
    }

    mutex_ = xSemaphoreCreateMutex();
    if (mutex_ == nullptr) {
        ESP_LOGE(kTag, "Failed to create Wi-Fi mutex");
        return false;
    }

    onStaChange_ = std::move(onStaChange);
    const std::string suffix = macSuffix.empty() ? "0000" : macSuffix;
    apSsid_ = std::string("miotGarden-") + suffix;
    if (apSsid_.size() > 32U) {
        apSsid_.resize(32U);
    }

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(kTag, "esp_netif_init failed: %s", esp_err_to_name(err));
        stop();
        return false;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(kTag, "esp_event_loop_create_default failed: %s", esp_err_to_name(err));
        stop();
        return false;
    }

    apNetif_ = esp_netif_create_default_wifi_ap();
    staNetif_ = esp_netif_create_default_wifi_sta();
    if (apNetif_ == nullptr || staNetif_ == nullptr) {
        ESP_LOGE(kTag, "Failed to create default Wi-Fi netifs");
        stop();
        return false;
    }

    wifi_init_config_t initCfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&initCfg);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_wifi_init failed: %s", esp_err_to_name(err));
        stop();
        return false;
    }

    if (esp_event_handler_instance_register(WIFI_EVENT,
                                            ESP_EVENT_ANY_ID,
                                            &WifiProvisioner::wifiEventHandler,
                                            this,
                                            &wifiEventInstance_) != ESP_OK ||
        esp_event_handler_instance_register(IP_EVENT,
                                            ESP_EVENT_ANY_ID,
                                            &WifiProvisioner::wifiEventHandler,
                                            this,
                                            &ipEventInstance_) != ESP_OK) {
        ESP_LOGE(kTag, "Failed to register Wi-Fi/IP event handlers");
        stop();
        return false;
    }

    esp_timer_create_args_t reconnectArgs{};
    reconnectArgs.callback = &WifiProvisioner::reconnectTimerCallback;
    reconnectArgs.arg = this;
    reconnectArgs.name = "wifi_reconn";
    if (esp_timer_create(&reconnectArgs, &reconnectTimer_) != ESP_OK) {
        ESP_LOGE(kTag, "Failed to create STA reconnect timer");
        stop();
        return false;
    }

    esp_timer_create_args_t monitorArgs{};
    monitorArgs.callback = &WifiProvisioner::apMonitorTimerCallback;
    monitorArgs.arg = this;
    monitorArgs.name = "ap_monitor";
    if (esp_timer_create(&monitorArgs, &apMonitorTimer_) != ESP_OK) {
        ESP_LOGE(kTag, "Failed to create AP monitor timer");
        stop();
        return false;
    }

    staEnabled_ = (cfg.wifi_ssid[0] != '\0');
    apSm_.onBoot(nowMs());
    apSm_.onStaConfigChanged(staEnabled_);

    if (esp_wifi_set_mode(WIFI_MODE_APSTA) != ESP_OK ||
        !configureApInterface(cfg) ||
        !configureStaInterface(cfg)) {
        stop();
        return false;
    }

    err = esp_wifi_start();
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_wifi_start failed: %s", esp_err_to_name(err));
        stop();
        return false;
    }

    esp_timer_start_periodic(apMonitorTimer_, kApMonitorPeriodUs);
    started_ = true;
    ESP_LOGI(kTag,
             "Wi-Fi started in AP+STA (ap_ssid=%s sta_configured=%s)",
             apSsid_.c_str(),
             staEnabled_ ? "yes" : "no");
    return true;
}

void WifiProvisioner::stop() {
    if (apMonitorTimer_ != nullptr) {
        esp_timer_stop(apMonitorTimer_);
        esp_timer_delete(apMonitorTimer_);
        apMonitorTimer_ = nullptr;
    }

    if (reconnectTimer_ != nullptr) {
        esp_timer_stop(reconnectTimer_);
        esp_timer_delete(reconnectTimer_);
        reconnectTimer_ = nullptr;
    }

    if (wifiEventInstance_ != nullptr) {
        esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, wifiEventInstance_);
        wifiEventInstance_ = nullptr;
    }

    if (ipEventInstance_ != nullptr) {
        esp_event_handler_instance_unregister(IP_EVENT, ESP_EVENT_ANY_ID, ipEventInstance_);
        ipEventInstance_ = nullptr;
    }

    if (started_) {
        esp_wifi_stop();
        esp_wifi_deinit();
        started_ = false;
    }

    if (mutex_ != nullptr) {
        vSemaphoreDelete(mutex_);
        mutex_ = nullptr;
    }
}

bool WifiProvisioner::configureApInterface(const miot::core::NodeConfig& cfg) {
    wifi_config_t apCfg{};
    copyToFixedBuffer(apCfg.ap.ssid, sizeof(apCfg.ap.ssid), apSsid_.c_str());
    apCfg.ap.ssid_len = static_cast<uint8_t>(apSsid_.size());
    apCfg.ap.channel = kApChannel;
    apCfg.ap.max_connection = kApMaxConnections;

    if (std::strlen(cfg.ap_password) >= kMinApPasswordLen) {
        copyToFixedBuffer(apCfg.ap.password, sizeof(apCfg.ap.password), cfg.ap_password);
        apCfg.ap.authmode = WIFI_AUTH_WPA2_PSK;
    } else {
        apCfg.ap.authmode = WIFI_AUTH_OPEN;
    }

    const esp_err_t err = esp_wifi_set_config(WIFI_IF_AP, &apCfg);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_wifi_set_config(AP) failed: %s", esp_err_to_name(err));
        return false;
    }
    return true;
}

bool WifiProvisioner::configureStaInterface(const miot::core::NodeConfig& cfg) {
    wifi_config_t staCfg{};
    if (cfg.wifi_ssid[0] == '\0') {
        esp_wifi_set_config(WIFI_IF_STA, &staCfg);
        return true;
    }

    copyToFixedBuffer(staCfg.sta.ssid, sizeof(staCfg.sta.ssid), cfg.wifi_ssid);
    copyToFixedBuffer(staCfg.sta.password, sizeof(staCfg.sta.password), cfg.wifi_pass);
    staCfg.sta.threshold.authmode =
        (cfg.wifi_pass[0] != '\0') ? WIFI_AUTH_WPA_WPA2_PSK : WIFI_AUTH_OPEN;

    const esp_err_t err = esp_wifi_set_config(WIFI_IF_STA, &staCfg);
    if (err != ESP_OK) {
        ESP_LOGE(kTag, "esp_wifi_set_config(STA) failed: %s", esp_err_to_name(err));
        return false;
    }
    return true;
}

bool WifiProvisioner::applyConfig(const miot::core::NodeConfig& cfg) {
    if (!started_) {
        return false;
    }

    if (reconnectTimer_ != nullptr) {
        esp_timer_stop(reconnectTimer_);
    }

    const bool newStaEnabled = (cfg.wifi_ssid[0] != '\0');
    bool needEnableAp = false;

    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired()) {
            return false;
        }
        staEnabled_ = newStaEnabled;
        staConnected_ = false;
        staIp_.clear();
        reconnectBackoffMs_ = kInitialReconnectBackoffMs;
        apSm_.onStaConfigChanged(newStaEnabled);
        if (!newStaEnabled && !apSm_.isApActive()) {
            apSm_.onOpenApRequested(nowMs());
            needEnableAp = true;
        }
    }

    if (needEnableAp) {
        ensureApModeEnabled();
    }

    esp_wifi_disconnect();
    if (!configureApInterface(cfg) || !configureStaInterface(cfg)) {
        return false;
    }

    if (newStaEnabled) {
        esp_wifi_connect();
    }
    return true;
}

void WifiProvisioner::ensureApModeEnabled() {
    wifi_mode_t mode = WIFI_MODE_NULL;
    if (esp_wifi_get_mode(&mode) == ESP_OK && mode != WIFI_MODE_APSTA) {
        const esp_err_t err = esp_wifi_set_mode(WIFI_MODE_APSTA);
        if (err != ESP_OK) {
            ESP_LOGE(kTag, "Failed to switch to APSTA mode: %s", esp_err_to_name(err));
        }
    }
}

void WifiProvisioner::openApWindow() {
    if (!started_) {
        return;
    }

    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired()) {
            return;
        }
        apSm_.onOpenApRequested(nowMs());
    }

    ensureApModeEnabled();
    ESP_LOGI(kTag, "SoftAP window opened/refreshed (%s)", apSsid_.c_str());
}

void WifiProvisioner::evaluateApTimeout() {
    if (!started_) {
        return;
    }

    bool disableAp = false;
    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired()) {
            return;
        }
        if (apSm_.shouldDisableAp(nowMs())) {
            apSm_.onApDisabled();
            disableAp = true;
        }
    }

    if (!disableAp) {
        return;
    }

    const esp_err_t err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err == ESP_OK) {
        ESP_LOGI(kTag, "SoftAP idle timeout elapsed; switched to STA-only mode");
    } else {
        ESP_LOGW(kTag, "Failed to switch to STA-only mode: %s", esp_err_to_name(err));
    }
}

WifiStatus WifiProvisioner::getStatus() const {
    WifiStatus status{};
    if (!started_) {
        return status;
    }

    bool staConnSnapshot = false;
    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired()) {
            return status;
        }
        status.ap_active = apSm_.isApActive();
        status.ap_clients = apSm_.connectedStations();
        status.sta_connected = staConnected_;
        status.sta_ip = staIp_;
        status.ap_ip = apIp_;
        status.ap_ssid = apSsid_;

        if (apSm_.isApActive()) {
            if (!apSm_.isStaConfigured() || apSm_.connectedStations() > 0U) {
                status.ap_remaining_s = static_cast<uint32_t>(apSm_.apTimeoutMs() / 1000ULL);
            } else {
                const uint64_t now = nowMs();
                const uint64_t last = apSm_.lastClientActivityMs();
                const uint64_t elapsed = (now >= last) ? (now - last) : 0ULL;
                const uint64_t remainingMs =
                    (elapsed < apSm_.apTimeoutMs()) ? (apSm_.apTimeoutMs() - elapsed) : 0ULL;
                status.ap_remaining_s = static_cast<uint32_t>((remainingMs + 999ULL) / 1000ULL);
            }
        }
        staConnSnapshot = staConnected_;
    }

    if (staConnSnapshot) {
        wifi_ap_record_t apInfo{};
        if (esp_wifi_sta_get_ap_info(&apInfo) == ESP_OK) {
            status.rssi = apInfo.rssi;
        }
    }

    if (status.ap_active && apNetif_ != nullptr) {
        esp_netif_ip_info_t ipInfo{};
        if (esp_netif_get_ip_info(apNetif_, &ipInfo) == ESP_OK) {
            char ipBuf[16] = {};
            std::snprintf(ipBuf, sizeof(ipBuf), IPSTR, IP2STR(&ipInfo.ip));
            status.ap_ip = ipBuf;
        }
    }

    return status;
}

void WifiProvisioner::wifiEventHandler(void* arg,
                                       esp_event_base_t eventBase,
                                       int32_t eventId,
                                       void* eventData) {
    auto* self = static_cast<WifiProvisioner*>(arg);
    if (self == nullptr) {
        return;
    }

    if (eventBase == WIFI_EVENT) {
        self->handleWifiEvent(eventId, eventData);
    } else if (eventBase == IP_EVENT) {
        self->handleIpEvent(eventId, eventData);
    }
}

void WifiProvisioner::handleWifiEvent(int32_t eventId, void* eventData) {
    (void)eventData;
    switch (eventId) {
        case WIFI_EVENT_STA_START: {
            bool connect = false;
            {
                ScopedMutex lock(mutex_);
                connect = lock.isAcquired() && staEnabled_;
            }
            if (connect) {
                esp_wifi_connect();
            }
            break;
        }

        case WIFI_EVENT_STA_DISCONNECTED: {
            bool shouldNotify = false;
            bool shouldReconnect = false;
            {
                ScopedMutex lock(mutex_);
                if (lock.isAcquired()) {
                    shouldNotify = staConnected_;
                    staConnected_ = false;
                    staIp_.clear();
                    shouldReconnect = staEnabled_;
                }
            }
            if (shouldNotify && onStaChange_) {
                onStaChange_(false, "");
            }
            if (shouldReconnect) {
                scheduleStaReconnect();
            }
            break;
        }

        case WIFI_EVENT_AP_STACONNECTED: {
            ScopedMutex lock(mutex_);
            if (lock.isAcquired()) {
                apSm_.onApClientConnected(nowMs());
            }
            ESP_LOGI(kTag, "SoftAP client connected");
            break;
        }

        case WIFI_EVENT_AP_STADISCONNECTED: {
            wifi_sta_list_t staList{};
            uint32_t remaining = 0U;
            if (esp_wifi_ap_get_sta_list(&staList) == ESP_OK && staList.num >= 0) {
                remaining = static_cast<uint32_t>(staList.num);
            }
            {
                ScopedMutex lock(mutex_);
                if (lock.isAcquired()) {
                    apSm_.onApClientDisconnected(nowMs(), remaining);
                }
            }
            ESP_LOGI(kTag, "SoftAP client disconnected (remaining=%lu)",
                     static_cast<unsigned long>(remaining));
            break;
        }

        default:
            break;
    }
}

void WifiProvisioner::handleIpEvent(int32_t eventId, void* eventData) {
    if (eventId == IP_EVENT_STA_GOT_IP && eventData != nullptr) {
        const auto* event = static_cast<const ip_event_got_ip_t*>(eventData);
        char ipBuf[16] = {};
        std::snprintf(ipBuf, sizeof(ipBuf), IPSTR, IP2STR(&event->ip_info.ip));

        if (reconnectTimer_ != nullptr) {
            esp_timer_stop(reconnectTimer_);
        }

        {
            ScopedMutex lock(mutex_);
            if (lock.isAcquired()) {
                staConnected_ = true;
                staIp_ = ipBuf;
                reconnectBackoffMs_ = kInitialReconnectBackoffMs;
            }
        }

        ESP_LOGI(kTag, "STA connected with IP %s", ipBuf);
        if (onStaChange_) {
            onStaChange_(true, std::string(ipBuf));
        }
        return;
    }

    if (eventId == IP_EVENT_STA_LOST_IP) {
        bool wasConnected = false;
        {
            ScopedMutex lock(mutex_);
            if (lock.isAcquired()) {
                wasConnected = staConnected_;
                staConnected_ = false;
                staIp_.clear();
            }
        }
        if (wasConnected && onStaChange_) {
            onStaChange_(false, "");
        }
    }
}

void WifiProvisioner::scheduleStaReconnect() {
    if (reconnectTimer_ == nullptr) {
        return;
    }

    uint32_t delayMs = kInitialReconnectBackoffMs;
    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired() || !staEnabled_) {
            return;
        }
        delayMs = reconnectBackoffMs_;
        reconnectBackoffMs_ = std::min(reconnectBackoffMs_ * 2U, kMaxReconnectBackoffMs);
    }

    esp_timer_stop(reconnectTimer_);
    esp_timer_start_once(reconnectTimer_, static_cast<uint64_t>(delayMs) * kUsPerMs);
}

void WifiProvisioner::reconnectTimerCallback(void* arg) {
    auto* self = static_cast<WifiProvisioner*>(arg);
    if (self == nullptr) {
        return;
    }

    bool shouldConnect = false;
    {
        ScopedMutex lock(self->mutex_);
        shouldConnect = lock.isAcquired() && self->started_ && self->staEnabled_;
    }
    if (shouldConnect) {
        esp_wifi_connect();
    }
}

void WifiProvisioner::apMonitorTimerCallback(void* arg) {
    auto* self = static_cast<WifiProvisioner*>(arg);
    if (self != nullptr) {
        self->evaluateApTimeout();
    }
}

}  // namespace miot::services
