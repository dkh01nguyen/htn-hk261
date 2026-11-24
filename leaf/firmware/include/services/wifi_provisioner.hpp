#pragma once

#include <cstdint>
#include <functional>
#include <string>

#include "core/ap_state_machine.hpp"
#include "core/node_config.hpp"

#ifndef UNIT_TEST_NATIVE
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#endif

namespace miot::services {

/**
 * Thread-safe snapshot of SoftAP and STA Wi-Fi state.
 */
struct WifiStatus {
    bool ap_active{false};
    uint32_t ap_clients{0U};
    bool sta_connected{false};
    std::string sta_ip;
    std::string ap_ip;
    int8_t rssi{0};
    std::string ap_ssid;
    uint32_t ap_remaining_s{0U};
};

using StaLinkCallback = std::function<void(bool connected, const std::string& ip)>;

/**
 * Dual AP+STA Wi-Fi manager integrating ApStateMachine for 5-minute auto-shutdown,
 * client-activity extension, on-demand AP re-opening, and bounded exponential STA backoff.
 */
class WifiProvisioner {
public:
    WifiProvisioner() = default;
    ~WifiProvisioner();

    WifiProvisioner(const WifiProvisioner&) = delete;
    WifiProvisioner& operator=(const WifiProvisioner&) = delete;

    /**
     * Initializes netif, event loop, Wi-Fi driver in WIFI_MODE_APSTA, and timers.
     */
    bool begin(const miot::core::NodeConfig& cfg,
               const std::string& macSuffix,
               StaLinkCallback onStaChange = nullptr);

    /**
     * Stops timers, unregisters event handlers, and stops Wi-Fi.
     */
    void stop();

    /**
     * Applies updated Wi-Fi STA/SoftAP credentials at runtime.
     */
    bool applyConfig(const miot::core::NodeConfig& cfg);

    /**
     * Re-opens (or refreshes) the SoftAP provisioning window for 5 minutes.
     */
    void openApWindow();

    /**
     * Evaluates ApStateMachine and disables SoftAP if the idle timeout elapsed.
     */
    void evaluateApTimeout();

    /**
     * Returns a thread-safe snapshot of current AP and STA status.
     */
    WifiStatus getStatus() const;

private:
#ifndef UNIT_TEST_NATIVE
    static void wifiEventHandler(void* arg,
                                 esp_event_base_t eventBase,
                                 int32_t eventId,
                                 void* eventData);
    static void reconnectTimerCallback(void* arg);
    static void apMonitorTimerCallback(void* arg);

    void handleWifiEvent(int32_t eventId, void* eventData);
    void handleIpEvent(int32_t eventId, void* eventData);
    void scheduleStaReconnect();
    bool configureApInterface(const miot::core::NodeConfig& cfg);
    bool configureStaInterface(const miot::core::NodeConfig& cfg);
    void ensureApModeEnabled();
    static uint64_t nowMs();

    esp_netif_t* apNetif_{nullptr};
    esp_netif_t* staNetif_{nullptr};
    esp_event_handler_instance_t wifiEventInstance_{nullptr};
    esp_event_handler_instance_t ipEventInstance_{nullptr};
    esp_timer_handle_t reconnectTimer_{nullptr};
    esp_timer_handle_t apMonitorTimer_{nullptr};
    SemaphoreHandle_t mutex_{nullptr};
#endif

    miot::core::ApStateMachine apSm_{};
    StaLinkCallback onStaChange_{};
    std::string apSsid_;
    std::string staIp_;
    std::string apIp_{"192.168.4.1"};
    uint32_t reconnectBackoffMs_{1000U};
    bool staConnected_{false};
    bool staEnabled_{false};
    bool started_{false};
};

}  // namespace miot::services
