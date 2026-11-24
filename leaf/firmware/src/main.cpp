#include <cstring>
#include <memory>
#include <string>

#include "actuators/actuator_interface.hpp"
#include "core/json_codec.hpp"
#include "core/node_config.hpp"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "hal/button_led.hpp"
#include "sensors/sensor_readings.hpp"
#include "services/command_handler.hpp"
#include "services/config_store.hpp"
#include "services/mqtt_gateway.hpp"
#include "services/web_portal.hpp"
#include "services/wifi_provisioner.hpp"

#ifdef USE_MOCK_SENSORS
#include "sensors/mock_sensor_source.hpp"
#else
#include "modbus/rs485_bus.hpp"
#include "sensors/es_co2_sensor.hpp"
#include "sensors/modbus_provisioner.hpp"
#include "sensors/rt_ws_n01_sensor.hpp"
#endif

#ifndef FW_VERSION
#define FW_VERSION "0.2.0"
#endif

namespace {

constexpr const char* kTag = "miot_main";
constexpr uint32_t kTelemetryTaskStackBytes = 6144U;
constexpr UBaseType_t kTelemetryTaskPriority = 5U;
constexpr uint32_t kButtonLedTaskStackBytes = 4096U;
constexpr UBaseType_t kButtonLedTaskPriority = 4U;
constexpr uint32_t kButtonPollPeriodMs = 20U;
constexpr uint32_t kFactoryResetLedDelayMs = 400U;
constexpr uint64_t kRebootDelayUs = 500000ULL;
constexpr uint64_t kUsPerSecond = 1000000ULL;
constexpr uint32_t kStateLockTimeoutMs = 1000U;

#ifndef USE_MOCK_SENSORS
class ModbusSensorPoller final : public miot::sensors::ISensorPoller {
public:
    ModbusSensorPoller(miot::sensors::EsCo2Sensor& co2,
                       miot::sensors::RtWsN01Sensor& th)
        : co2_(co2), th_(th) {}

    bool poll(miot::sensors::SensorReadings& out) override {
        out = miot::sensors::SensorReadings{};
        out.co2_valid = co2_.readCo2Ppm(out.co2_ppm);
        out.th_valid = th_.readTempHumidity(out.temperature_c, out.humidity_rh);
        return out.co2_valid || out.th_valid;
    }

private:
    miot::sensors::EsCo2Sensor& co2_;
    miot::sensors::RtWsN01Sensor& th_;
};
#endif

struct AppContext {
    miot::services::ConfigStore configStore;
    miot::services::WifiProvisioner wifiProvisioner;
    miot::services::MqttGateway mqttGateway;
    miot::services::WebPortal webPortal;
    miot::hal::ButtonLedController buttonLed;
    miot::actuators::ActuatorRegistry actuatorRegistry;
    std::unique_ptr<miot::services::CommandHandler> commandHandler;

#ifdef USE_MOCK_SENSORS
    miot::sensors::MockSensorSource mockSource;
    miot::sensors::ISensorPoller* sensorPoller{&mockSource};
    miot::sensors::ModbusProvisioner* modbusProvisionerPtr{nullptr};
#else
    miot::modbus::UartRs485Bus rs485Bus;
    miot::sensors::EsCo2Sensor co2Sensor{
        rs485Bus, miot::core::kDefaultCo2SlaveId, miot::core::kDefaultCo2RegAddr};
    miot::sensors::RtWsN01Sensor thSensor{rs485Bus, miot::core::kDefaultThSlaveId};
    miot::sensors::ModbusProvisioner modbusProvisioner{rs485Bus};
    ModbusSensorPoller modbusPoller{co2Sensor, thSensor};
    miot::sensors::ISensorPoller* sensorPoller{&modbusPoller};
    miot::sensors::ModbusProvisioner* modbusProvisionerPtr{&modbusProvisioner};
#endif

    miot::core::NodeConfig activeConfig{};
    miot::sensors::SensorReadings latestReadings{};
    SemaphoreHandle_t stateMutex{nullptr};
    TaskHandle_t telemetryTaskHandle{nullptr};
    esp_timer_handle_t rebootTimer{nullptr};
    uint32_t telemetrySeq{0U};
    bool factoryResetActive{false};
};

AppContext gApp;

bool hasMqttConfigChanged(const miot::core::NodeConfig& a, const miot::core::NodeConfig& b) {
    return std::strcmp(a.node_id, b.node_id) != 0 ||
           std::strcmp(a.mqtt_uri, b.mqtt_uri) != 0 ||
           std::strcmp(a.mqtt_user, b.mqtt_user) != 0 ||
           std::strcmp(a.mqtt_pass, b.mqtt_pass) != 0 ||
           std::strcmp(a.mqtt_base_topic, b.mqtt_base_topic) != 0 ||
           a.mqtt_allow_insecure_tls != b.mqtt_allow_insecure_tls;
}

void applySensorBusConfig(AppContext& app,
                          const miot::core::NodeConfig& prevCfg,
                          const miot::core::NodeConfig& nextCfg) {
#ifndef USE_MOCK_SENSORS
    app.co2Sensor.setTarget(nextCfg.co2_slave_id, nextCfg.co2_reg_addr);
    app.thSensor.setSlaveId(nextCfg.th_slave_id);

    const bool pinsChanged =
        prevCfg.rs485_tx_pin != nextCfg.rs485_tx_pin ||
        prevCfg.rs485_rx_pin != nextCfg.rs485_rx_pin ||
        prevCfg.rs485_de_pin != nextCfg.rs485_de_pin;
    if (pinsChanged) {
        app.rs485Bus.begin(nextCfg.rs485_baud,
                           nextCfg.rs485_tx_pin,
                           nextCfg.rs485_rx_pin,
                           nextCfg.rs485_de_pin);
    } else if (prevCfg.rs485_baud != nextCfg.rs485_baud) {
        app.rs485Bus.reconfigureBaud(nextCfg.rs485_baud);
    }
#else
    (void)app;
    (void)prevCfg;
    (void)nextCfg;
#endif
}

miot::core::NodeConfig getConfigSnapshot(const AppContext& app) {
    miot::core::NodeConfig copy{};
    if (app.stateMutex != nullptr &&
        xSemaphoreTake(app.stateMutex, pdMS_TO_TICKS(kStateLockTimeoutMs)) == pdTRUE) {
        copy = app.activeConfig;
        xSemaphoreGive(app.stateMutex);
    }
    return copy;
}

miot::sensors::SensorReadings getReadingsSnapshot(const AppContext& app) {
    miot::sensors::SensorReadings copy{};
    if (app.stateMutex != nullptr &&
        xSemaphoreTake(app.stateMutex, pdMS_TO_TICKS(kStateLockTimeoutMs)) == pdTRUE) {
        copy = app.latestReadings;
        xSemaphoreGive(app.stateMutex);
    }
    return copy;
}

void scheduleDeferredReboot(AppContext& app) {
    if (app.rebootTimer != nullptr) {
        esp_timer_stop(app.rebootTimer);
        esp_timer_start_once(app.rebootTimer, kRebootDelayUs);
    } else {
        esp_restart();
    }
}

void rebootTimerCallback(void* arg) {
    (void)arg;
    ESP_LOGI(kTag, "Rebooting node now");
    esp_restart();
}

void triggerTelemetryPoll(AppContext& app) {
    if (app.telemetryTaskHandle != nullptr) {
        xTaskNotifyGive(app.telemetryTaskHandle);
    }
}

void handleConfigUpdated(AppContext& app, const miot::core::NodeConfig& nextCfg) {
    miot::core::NodeConfig prevCfg{};
    if (xSemaphoreTake(app.stateMutex, pdMS_TO_TICKS(kStateLockTimeoutMs)) == pdTRUE) {
        prevCfg = app.activeConfig;
        app.activeConfig = nextCfg;
        xSemaphoreGive(app.stateMutex);
    }

    applySensorBusConfig(app, prevCfg, nextCfg);

    if (hasMqttConfigChanged(prevCfg, nextCfg)) {
        app.mqttGateway.reconfigure(nextCfg);
    }

    triggerTelemetryPoll(app);
}

bool updatePollInterval(AppContext& app, uint32_t newIntervalMs) {
    miot::core::NodeConfig updated = getConfigSnapshot(app);
    updated.poll_interval_ms = newIntervalMs;

    std::string err;
    if (!app.configStore.save(updated, err)) {
        ESP_LOGW(kTag, "Failed to save updated poll_interval_ms: %s", err.c_str());
        return false;
    }

    if (xSemaphoreTake(app.stateMutex, pdMS_TO_TICKS(kStateLockTimeoutMs)) == pdTRUE) {
        app.activeConfig = updated;
        xSemaphoreGive(app.stateMutex);
    }
    app.webPortal.updateCachedConfig(updated);
    triggerTelemetryPoll(app);
    return true;
}

void handleFactoryReset(AppContext& app) {
    ESP_LOGW(kTag, "GPIO0 long press: performing factory NVS reset");
    app.factoryResetActive = true;
    app.buttonLed.setLedMode(miot::hal::LedMode::FactoryResetting);

    miot::core::NodeConfig defaults{};
    app.configStore.resetToDefaults(defaults);
    vTaskDelay(pdMS_TO_TICKS(kFactoryResetLedDelayMs));
    esp_restart();
}

void telemetryTask(void* arg) {
    auto* app = static_cast<AppContext*>(arg);
    if (app == nullptr) {
        vTaskDelete(nullptr);
        return;
    }

    while (true) {
        const miot::core::NodeConfig cfg = getConfigSnapshot(*app);
        miot::sensors::SensorReadings readings{};
        if (app->sensorPoller != nullptr) {
            app->sensorPoller->poll(readings);
        }

        if (xSemaphoreTake(app->stateMutex, pdMS_TO_TICKS(kStateLockTimeoutMs)) == pdTRUE) {
            app->latestReadings = readings;
            xSemaphoreGive(app->stateMutex);
        }

        const miot::services::WifiStatus wifi = app->wifiProvisioner.getStatus();
        if (app->mqttGateway.isConnected()) {
            miot::core::TelemetrySnapshot snap{};
            snap.node_id = cfg.node_id;
            snap.seq = ++app->telemetrySeq;
            snap.uptime_s =
                static_cast<uint32_t>(static_cast<uint64_t>(esp_timer_get_time()) / kUsPerSecond);
            snap.rssi = wifi.rssi;
            snap.co2_ppm = readings.co2_ppm;
            snap.temperature_c = readings.temperature_c;
            snap.humidity_rh = readings.humidity_rh;
            snap.co2_valid = readings.co2_valid;
            snap.th_valid = readings.th_valid;

            app->mqttGateway.publishTelemetry(snap);
        }

        const uint32_t waitMs =
            (cfg.poll_interval_ms >= miot::core::kMinPollIntervalMs)
                ? cfg.poll_interval_ms
                : miot::core::kDefaultPollIntervalMs;
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(waitMs));
    }
}

void buttonLedTask(void* arg) {
    auto* app = static_cast<AppContext*>(arg);
    if (app == nullptr) {
        vTaskDelete(nullptr);
        return;
    }

    while (true) {
        if (!app->factoryResetActive) {
            if (app->mqttGateway.isConnected()) {
                app->buttonLed.setLedMode(miot::hal::LedMode::MqttOnline);
            } else if (app->wifiProvisioner.getStatus().ap_active) {
                app->buttonLed.setLedMode(miot::hal::LedMode::ApActive);
            } else {
                app->buttonLed.setLedMode(miot::hal::LedMode::StaConnecting);
            }
        }

        app->buttonLed.tick();
        vTaskDelay(pdMS_TO_TICKS(kButtonPollPeriodMs));
    }
}

bool initSensors(AppContext& app, const miot::core::NodeConfig& cfg) {
#ifdef USE_MOCK_SENSORS
    (void)app;
    (void)cfg;
    ESP_LOGI(kTag, "Sensor mode: MOCK (USE_MOCK_SENSORS=1)");
    return true;
#else
    if (!app.rs485Bus.begin(cfg.rs485_baud,
                            cfg.rs485_tx_pin,
                            cfg.rs485_rx_pin,
                            cfg.rs485_de_pin)) {
        ESP_LOGE(kTag, "Failed to initialize UART2 RS485 bus");
        return false;
    }
    app.co2Sensor.setTarget(cfg.co2_slave_id, cfg.co2_reg_addr);
    app.thSensor.setSlaveId(cfg.th_slave_id);
    ESP_LOGI(kTag,
             "Sensor mode: RS485 Modbus (co2_id=%u reg=0x%04x th_id=%u)",
             static_cast<unsigned>(cfg.co2_slave_id),
             static_cast<unsigned>(cfg.co2_reg_addr),
             static_cast<unsigned>(cfg.th_slave_id));
    return true;
#endif
}

}  // namespace

extern "C" void app_main(void) {
    ESP_LOGI(kTag, "Booting miotGarden Slave Node v%s", FW_VERSION);

    gApp.stateMutex = xSemaphoreCreateMutex();
    if (gApp.stateMutex == nullptr) {
        ESP_LOGE(kTag, "Failed to create state mutex; halting");
        return;
    }

    esp_timer_create_args_t rebootArgs{};
    rebootArgs.callback = &rebootTimerCallback;
    rebootArgs.arg = nullptr;
    rebootArgs.name = "main_reboot";
    esp_timer_create(&rebootArgs, &gApp.rebootTimer);

    if (!gApp.configStore.begin() || !gApp.configStore.load(gApp.activeConfig)) {
        ESP_LOGE(kTag, "Failed to initialize ConfigStore; halting");
        return;
    }

    initSensors(gApp, gApp.activeConfig);

    miot::services::CommandActions cmdActions{};
    cmdActions.trigger_poll_now = []() { triggerTelemetryPoll(gApp); };
    cmdActions.update_interval_ms = [](uint32_t ms) { return updatePollInterval(gApp, ms); };
    cmdActions.open_ap = []() { gApp.wifiProvisioner.openApWindow(); };
    cmdActions.reboot = []() { scheduleDeferredReboot(gApp); };
    cmdActions.send_ack = [](const std::string& cmd, bool ok, const std::string& msg) {
        gApp.mqttGateway.publishAck(cmd, ok, msg);
    };
    gApp.commandHandler =
        std::make_unique<miot::services::CommandHandler>(gApp.actuatorRegistry, cmdActions);

    gApp.mqttGateway.setCommandCallback([](const std::string& topic, const std::string& payload) {
        (void)topic;
        if (gApp.commandHandler) {
            gApp.commandHandler->handlePayload(payload);
        }
    });

    gApp.buttonLed.begin(
        miot::hal::kDefaultButtonPin,
        miot::hal::kDefaultLedPin,
        []() { gApp.wifiProvisioner.openApWindow(); },
        []() { handleFactoryReset(gApp); });

    gApp.wifiProvisioner.begin(
        gApp.activeConfig,
        gApp.configStore.macSuffix(),
        [](bool connected, const std::string& staIp) {
            gApp.mqttGateway.onWifiReady(connected, staIp);
        });

    gApp.mqttGateway.start(gApp.activeConfig);

    miot::services::WebPortalDeps portalDeps{};
    portalDeps.config_store = &gApp.configStore;
    portalDeps.wifi_provisioner = &gApp.wifiProvisioner;
    portalDeps.modbus_provisioner = gApp.modbusProvisionerPtr;
    portalDeps.get_readings = []() { return getReadingsSnapshot(gApp); };
    portalDeps.is_mqtt_connected = []() { return gApp.mqttGateway.isConnected(); };
    portalDeps.on_config_updated = [](const miot::core::NodeConfig& cfg) {
        handleConfigUpdated(gApp, cfg);
    };
    gApp.webPortal.begin(portalDeps, gApp.activeConfig);

    xTaskCreate(&telemetryTask,
                "telemetry_task",
                kTelemetryTaskStackBytes,
                &gApp,
                kTelemetryTaskPriority,
                &gApp.telemetryTaskHandle);

    xTaskCreate(&buttonLedTask,
                "btn_led_task",
                kButtonLedTaskStackBytes,
                &gApp,
                kButtonLedTaskPriority,
                nullptr);

    ESP_LOGI(kTag, "Node %s initialization complete", gApp.activeConfig.node_id);
}
