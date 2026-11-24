#pragma once

#include <functional>
#include <string>

#include "core/node_config.hpp"
#include "sensors/modbus_provisioner.hpp"
#include "sensors/sensor_readings.hpp"
#include "services/config_store.hpp"
#include "services/wifi_provisioner.hpp"

#ifndef UNIT_TEST_NATIVE
#include "esp_http_server.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#endif

namespace miot::services {

/**
 * External dependencies and callbacks injected into WebPortal.
 */
struct WebPortalDeps {
    ConfigStore* config_store{nullptr};
    WifiProvisioner* wifi_provisioner{nullptr};
    miot::sensors::ModbusProvisioner* modbus_provisioner{nullptr};
    std::function<miot::sensors::SensorReadings()> get_readings;
    std::function<bool()> is_mqtt_connected;
    std::function<void(const miot::core::NodeConfig&)> on_config_updated;
};

/**
 * Embedded HTTP configuration portal and REST API on port 80.
 * Provides live sensor status, NVS-backed config management (with masked secrets),
 * optional HTTP Basic Auth, Modbus bus scanning/ID reassignment, and remote reboot.
 */
class WebPortal {
public:
    WebPortal() = default;
    ~WebPortal();

    WebPortal(const WebPortal&) = delete;
    WebPortal& operator=(const WebPortal&) = delete;

    /**
     * Starts esp_http_server on port 80 and registers all UI/REST URI handlers.
     */
    bool begin(const WebPortalDeps& deps, const miot::core::NodeConfig& initialConfig);

    /**
     * Stops the HTTP server and releases internal timers/mutexes.
     */
    void stop();

    /**
     * Updates the portal's cached NodeConfig (e.g., when changed remotely via MQTT).
     */
    void updateCachedConfig(const miot::core::NodeConfig& cfg);

#ifndef UNIT_TEST_NATIVE
    bool isRunning() const { return server_ != nullptr; }
#else
    bool isRunning() const { return false; }
#endif

private:
#ifndef UNIT_TEST_NATIVE
    static esp_err_t handleIndexGet(httpd_req_t* req);
    static esp_err_t handleStatusGet(httpd_req_t* req);
    static esp_err_t handleConfigGet(httpd_req_t* req);
    static esp_err_t handleConfigPost(httpd_req_t* req);
    static esp_err_t handleModbusScanPost(httpd_req_t* req);
    static esp_err_t handleModbusSetIdPost(httpd_req_t* req);
    static esp_err_t handleRebootPost(httpd_req_t* req);
    static void rebootTimerCallback(void* arg);

    bool authorizeRequest(httpd_req_t* req);
    esp_err_t onStatusGet(httpd_req_t* req);
    esp_err_t onConfigGet(httpd_req_t* req);
    esp_err_t onConfigPost(httpd_req_t* req);
    esp_err_t onModbusScanPost(httpd_req_t* req);
    esp_err_t onModbusSetIdPost(httpd_req_t* req);
    esp_err_t onRebootPost(httpd_req_t* req);

    bool registerUri(const char* uri, httpd_method_t method, esp_err_t (*handler)(httpd_req_t*));
    miot::core::NodeConfig getConfigCopy() const;

    httpd_handle_t server_{nullptr};
    esp_timer_handle_t rebootTimer_{nullptr};
    SemaphoreHandle_t mutex_{nullptr};
#endif

    WebPortalDeps deps_{};
    miot::core::NodeConfig cachedConfig_{};
};

}  // namespace miot::services
