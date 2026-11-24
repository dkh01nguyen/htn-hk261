#include "services/mqtt_gateway.hpp"

#include <cstring>

#include "esp_crt_bundle.h"
#include "esp_log.h"

#ifndef FW_VERSION
#define FW_VERSION "0.2.0"
#endif

namespace miot::services {

namespace {

constexpr const char* kTag = "mqtt_gw";
constexpr int kTelemetryQos = 0;
constexpr int kStatusQos = 1;
constexpr int kCmdQos = 1;
constexpr int kAckQos = 1;
constexpr int kKeepaliveSeconds = 60;
constexpr size_t kMaxIncomingPayloadBytes = 1024U;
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

}  // namespace

MqttGateway::~MqttGateway() {
    stop();
    if (mutex_ != nullptr) {
        vSemaphoreDelete(mutex_);
        mutex_ = nullptr;
    }
}

void MqttGateway::setCommandCallback(MqttCommandCallback cb) {
    if (mutex_ == nullptr) {
        onCommand_ = std::move(cb);
        return;
    }
    ScopedMutex lock(mutex_);
    if (lock.isAcquired()) {
        onCommand_ = std::move(cb);
    }
}

bool MqttGateway::isTlsUri(const char* uri) {
    if (uri == nullptr) {
        return false;
    }
    return std::strncmp(uri, "wss://", 6U) == 0 ||
           std::strncmp(uri, "mqtts://", 8U) == 0;
}

void MqttGateway::buildTopicStrings(const miot::core::NodeConfig& cfg) {
    const std::string base = std::string(cfg.mqtt_base_topic) + "/" + cfg.node_id;
    clientId_ = std::string("miotGarden-") + cfg.node_id;
    statusTopic_ = base + "/status";
    telemetryTopic_ = base + "/telemetry";
    cmdTopic_ = base + "/cmd";
    ackTopic_ = base + "/ack";
    lwtPayload_ = miot::core::encodeStatusJson(cfg.node_id, false);
}

bool MqttGateway::start(const miot::core::NodeConfig& cfg) {
    if (mutex_ == nullptr) {
        mutex_ = xSemaphoreCreateMutex();
        if (mutex_ == nullptr) {
            ESP_LOGE(kTag, "Failed to create MqttGateway mutex");
            return false;
        }
    }

    bool shouldConnectNow = false;
    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired()) {
            return false;
        }
        cfg_ = cfg;
        buildTopicStrings(cfg_);
        desiredRunning_ = true;
        shouldConnectNow = staConnected_;
    }

    if (shouldConnectNow) {
        return createAndStartClient();
    }

    ESP_LOGI(kTag, "MQTT armed (waiting for STA IP): %s", cfg.mqtt_uri);
    return true;
}

void MqttGateway::stop() {
    if (mutex_ != nullptr) {
        ScopedMutex lock(mutex_);
        if (lock.isAcquired()) {
            desiredRunning_ = false;
            connected_ = false;
        }
    }
    destroyClient();
}

bool MqttGateway::reconfigure(const miot::core::NodeConfig& cfg) {
    destroyClient();

    bool shouldConnectNow = false;
    if (mutex_ == nullptr) {
        return start(cfg);
    }

    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired()) {
            return false;
        }
        cfg_ = cfg;
        buildTopicStrings(cfg_);
        connected_ = false;
        desiredRunning_ = true;
        shouldConnectNow = staConnected_;
    }

    if (shouldConnectNow) {
        return createAndStartClient();
    }
    return true;
}

void MqttGateway::onWifiReady(bool staConnected, const std::string& staIp) {
    bool startClient = false;
    bool stopClient = false;
    bool publishUpdatedIp = false;
    std::string statusTopicCopy;
    std::string onlinePayload;

    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired()) {
            return;
        }
        staConnected_ = staConnected;
        staIp_ = staIp;

        if (!staConnected) {
            connected_ = false;
            stopClient = (client_ != nullptr);
        } else if (desiredRunning_) {
            if (client_ == nullptr) {
                startClient = true;
            } else if (connected_) {
                publishUpdatedIp = true;
                statusTopicCopy = statusTopic_;
                onlinePayload = miot::core::encodeStatusJson(cfg_.node_id, true, staIp_, FW_VERSION);
            }
        }
    }

    if (stopClient) {
        destroyClient();
    } else if (startClient) {
        createAndStartClient();
    } else if (publishUpdatedIp && client_ != nullptr) {
        esp_mqtt_client_publish(client_,
                                statusTopicCopy.c_str(),
                                onlinePayload.c_str(),
                                static_cast<int>(onlinePayload.size()),
                                kStatusQos,
                                1);
    }
}

bool MqttGateway::createAndStartClient() {
    destroyClient();

    esp_mqtt_client_config_t mqttCfg{};
    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired()) {
            return false;
        }

        mqttCfg.broker.address.uri = cfg_.mqtt_uri;

        if (isTlsUri(cfg_.mqtt_uri)) {
            if (cfg_.mqtt_allow_insecure_tls) {
                mqttCfg.broker.verification.crt_bundle_attach = nullptr;
                mqttCfg.broker.verification.skip_cert_common_name_check = true;
                ESP_LOGW(kTag, "TLS verification disabled via mqtt_allow_insecure_tls");
            } else {
                mqttCfg.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
            }
        }

        mqttCfg.credentials.client_id = clientId_.c_str();
        if (cfg_.mqtt_user[0] != '\0') {
            mqttCfg.credentials.username = cfg_.mqtt_user;
        }
        if (cfg_.mqtt_pass[0] != '\0') {
            mqttCfg.credentials.authentication.password = cfg_.mqtt_pass;
        }

        mqttCfg.session.keepalive = kKeepaliveSeconds;
        mqttCfg.session.last_will.topic = statusTopic_.c_str();
        mqttCfg.session.last_will.msg = lwtPayload_.c_str();
        mqttCfg.session.last_will.msg_len = static_cast<int>(lwtPayload_.size());
        mqttCfg.session.last_will.qos = kStatusQos;
        mqttCfg.session.last_will.retain = 1;
    }

    esp_mqtt_client_handle_t newClient = esp_mqtt_client_init(&mqttCfg);
    if (newClient == nullptr) {
        ESP_LOGE(kTag, "esp_mqtt_client_init failed");
        return false;
    }

    if (esp_mqtt_client_register_event(newClient,
                                       static_cast<esp_mqtt_event_id_t>(ESP_EVENT_ANY_ID),
                                       &MqttGateway::mqttEventHandler,
                                       this) != ESP_OK ||
        esp_mqtt_client_start(newClient) != ESP_OK) {
        ESP_LOGE(kTag, "Failed to register/start MQTT client");
        esp_mqtt_client_destroy(newClient);
        return false;
    }

    {
        ScopedMutex lock(mutex_);
        if (lock.isAcquired()) {
            client_ = newClient;
        }
    }

    ESP_LOGI(kTag, "MQTT client started (%s)", cfg_.mqtt_uri);
    return true;
}

void MqttGateway::destroyClient() {
    esp_mqtt_client_handle_t handle = nullptr;
    if (mutex_ != nullptr) {
        ScopedMutex lock(mutex_);
        if (lock.isAcquired()) {
            handle = client_;
            client_ = nullptr;
            connected_ = false;
        }
    } else {
        handle = client_;
        client_ = nullptr;
        connected_ = false;
    }

    if (handle != nullptr) {
        esp_mqtt_client_stop(handle);
        esp_mqtt_client_destroy(handle);
    }
}

bool MqttGateway::publishTelemetry(const miot::core::TelemetrySnapshot& snap) {
    esp_mqtt_client_handle_t handle = nullptr;
    std::string topic;
    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired() || !connected_ || client_ == nullptr) {
            return false;
        }
        handle = client_;
        topic = telemetryTopic_;
    }

    const std::string payload = miot::core::encodeTelemetryJson(snap);
    const int msgId = esp_mqtt_client_publish(handle,
                                              topic.c_str(),
                                              payload.c_str(),
                                              static_cast<int>(payload.size()),
                                              kTelemetryQos,
                                              0);
    return msgId >= 0;
}

bool MqttGateway::publishAck(const std::string& cmd, bool ok, const std::string& msg) {
    esp_mqtt_client_handle_t handle = nullptr;
    std::string topic;
    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired() || !connected_ || client_ == nullptr) {
            return false;
        }
        handle = client_;
        topic = ackTopic_;
    }

    const std::string payload = miot::core::encodeAckJson(cmd, ok, msg);
    const int msgId = esp_mqtt_client_publish(handle,
                                              topic.c_str(),
                                              payload.c_str(),
                                              static_cast<int>(payload.size()),
                                              kAckQos,
                                              0);
    return msgId >= 0;
}

void MqttGateway::mqttEventHandler(void* handlerArgs,
                                   esp_event_base_t base,
                                   int32_t eventId,
                                   void* eventData) {
    (void)base;
    (void)eventId;
    auto* self = static_cast<MqttGateway*>(handlerArgs);
    auto* event = static_cast<esp_mqtt_event_handle_t>(eventData);
    if (self != nullptr && event != nullptr) {
        self->handleEvent(event);
    }
}

void MqttGateway::handleEvent(esp_mqtt_event_handle_t event) {
    switch (event->event_id) {
        case MQTT_EVENT_CONNECTED:
            handleConnected();
            break;

        case MQTT_EVENT_DISCONNECTED: {
            ScopedMutex lock(mutex_);
            if (lock.isAcquired()) {
                connected_ = false;
            }
            ESP_LOGW(kTag, "MQTT disconnected");
            break;
        }

        case MQTT_EVENT_DATA:
            handleData(event);
            break;

        case MQTT_EVENT_ERROR:
            if (event->error_handle != nullptr) {
                ESP_LOGW(kTag,
                         "MQTT error type=%d tls_err=0x%x sock_errno=%d",
                         static_cast<int>(event->error_handle->error_type),
                         event->error_handle->esp_tls_last_esp_err,
                         event->error_handle->esp_transport_sock_errno);
            }
            break;

        default:
            break;
    }
}

void MqttGateway::handleConnected() {
    esp_mqtt_client_handle_t handle = nullptr;
    std::string cmdTopicCopy;
    std::string statusTopicCopy;
    std::string onlinePayload;

    {
        ScopedMutex lock(mutex_);
        if (!lock.isAcquired() || client_ == nullptr) {
            return;
        }
        connected_ = true;
        handle = client_;
        cmdTopicCopy = cmdTopic_;
        statusTopicCopy = statusTopic_;
        onlinePayload = miot::core::encodeStatusJson(cfg_.node_id, true, staIp_, FW_VERSION);
    }

    esp_mqtt_client_subscribe_single(handle, cmdTopicCopy.c_str(), kCmdQos);
    esp_mqtt_client_publish(handle,
                            statusTopicCopy.c_str(),
                            onlinePayload.c_str(),
                            static_cast<int>(onlinePayload.size()),
                            kStatusQos,
                            1);

    ESP_LOGI(kTag, "MQTT connected; subscribed to %s", cmdTopicCopy.c_str());
}

void MqttGateway::handleData(esp_mqtt_event_handle_t event) {
    if (event->current_data_offset == 0) {
        rxTopic_.clear();
        rxPayload_.clear();
        rxOversized_ = false;

        if (event->total_data_len < 0 ||
            static_cast<size_t>(event->total_data_len) > kMaxIncomingPayloadBytes) {
            rxOversized_ = true;
            ESP_LOGW(kTag, "Discarding oversized MQTT payload (%d bytes)", event->total_data_len);
            return;
        }

        if (event->topic != nullptr && event->topic_len > 0) {
            rxTopic_.assign(event->topic, static_cast<size_t>(event->topic_len));
        }
        rxPayload_.reserve(static_cast<size_t>(event->total_data_len));
    }

    if (rxOversized_) {
        return;
    }

    if (event->data != nullptr && event->data_len > 0) {
        const size_t chunkLen = static_cast<size_t>(event->data_len);
        if (rxPayload_.size() + chunkLen > kMaxIncomingPayloadBytes) {
            rxOversized_ = true;
            rxPayload_.clear();
            return;
        }
        rxPayload_.append(event->data, chunkLen);
    }

    const int endOffset = event->current_data_offset + event->data_len;
    if (endOffset < event->total_data_len) {
        return;
    }

    std::string topic = std::move(rxTopic_);
    std::string payload = std::move(rxPayload_);
    rxTopic_.clear();
    rxPayload_.clear();

    MqttCommandCallback cb;
    {
        ScopedMutex lock(mutex_);
        if (lock.isAcquired()) {
            cb = onCommand_;
        }
    }

    if (cb) {
        cb(topic, payload);
    }
}

}  // namespace miot::services
