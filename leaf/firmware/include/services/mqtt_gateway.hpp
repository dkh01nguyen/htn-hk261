#pragma once

#include <functional>
#include <string>

#include "core/json_codec.hpp"
#include "core/node_config.hpp"

#ifndef UNIT_TEST_NATIVE
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mqtt_client.h"
#endif

namespace miot::services {

using MqttCommandCallback =
    std::function<void(const std::string& topic, const std::string& payload)>;

/**
 * ESP-IDF esp_mqtt_client wrapper supporting wss:// (with esp_crt_bundle_attach),
 * mqtts://, ws://, and mqtt:// transports, LWT status, telemetry publishing, and /cmd subscription.
 */
class MqttGateway {
public:
    MqttGateway() = default;
    ~MqttGateway();

    MqttGateway(const MqttGateway&) = delete;
    MqttGateway& operator=(const MqttGateway&) = delete;

    /**
     * Registers the callback invoked when a complete command message arrives on /cmd.
     */
    void setCommandCallback(MqttCommandCallback cb);

    /**
     * Arms the MQTT gateway with cfg and connects immediately if STA Wi-Fi is already up.
     */
    bool start(const miot::core::NodeConfig& cfg);

    /**
     * Stops and destroys the underlying esp_mqtt_client handle.
     */
    void stop();

    /**
     * Applies updated MQTT/node configuration, restarting the client if STA is connected.
     */
    bool reconfigure(const miot::core::NodeConfig& cfg);

    /**
     * Notifies the gateway when STA IP connectivity changes.
     */
    void onWifiReady(bool staConnected, const std::string& staIp);

    /**
     * Publishes TelemetrySnapshot JSON to <base_topic>/<node_id>/telemetry.
     */
    bool publishTelemetry(const miot::core::TelemetrySnapshot& snap);

    /**
     * Publishes command acknowledgement JSON to <base_topic>/<node_id>/ack.
     */
    bool publishAck(const std::string& cmd, bool ok, const std::string& msg);

    bool isConnected() const { return connected_; }

private:
#ifndef UNIT_TEST_NATIVE
    static void mqttEventHandler(void* handlerArgs,
                                 esp_event_base_t base,
                                 int32_t eventId,
                                 void* eventData);

    void handleEvent(esp_mqtt_event_handle_t event);
    void handleConnected();
    void handleData(esp_mqtt_event_handle_t event);
    bool createAndStartClient();
    void destroyClient();
    void buildTopicStrings(const miot::core::NodeConfig& cfg);
    static bool isTlsUri(const char* uri);

    esp_mqtt_client_handle_t client_{nullptr};
    mutable SemaphoreHandle_t mutex_{nullptr};
#endif

    miot::core::NodeConfig cfg_{};
    MqttCommandCallback onCommand_{};
    std::string clientId_;
    std::string statusTopic_;
    std::string telemetryTopic_;
    std::string cmdTopic_;
    std::string ackTopic_;
    std::string lwtPayload_;
    std::string staIp_;
    std::string rxTopic_;
    std::string rxPayload_;
    bool rxOversized_{false};
    bool desiredRunning_{false};
    bool staConnected_{false};
    bool connected_{false};
};

}  // namespace miot::services
