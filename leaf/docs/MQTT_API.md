# miotGarden Slave Node — MQTT API Specification

This document specifies the MQTT transport modes, topic hierarchy, JSON payload contracts, QoS/retain semantics, and actuator extension interface implemented by [`MqttGateway`](../firmware/src/services/mqtt_gateway.cpp), [`json_codec.cpp`](../firmware/src/core/json_codec.cpp), and [`CommandHandler`](../firmware/src/services/command_handler.cpp).

---

## 1. Connection Modes & Security

`MqttGateway` wraps ESP-IDF's `esp_mqtt_client` and accepts any URI matching `wss://`, `mqtts://`, `ws://`, or `mqtt://` configured via NVS / Web Portal (`mqtt_uri`).

| Mode | Example URI | TLS Verification | Use Case |
| :--- | :--- | :--- | :--- |
| **WSS (Default)** | `wss://mqtt.hungthinhcloud.freeddns.org:443` | `esp_crt_bundle_attach` (Mozilla/Let's Encrypt full CA bundle) | Public Internet connection via HTTPS/WebSocket TLS. |
| **MQTTS** | `mqtts://broker.example.com:8883` | `esp_crt_bundle_attach` | Direct TLS-encrypted MQTT over TCP port 8883. |
| **LAN MQTT** | `mqtt://192.168.1.10:1883` | None (plaintext) | Local LAN bench testing or isolated network broker. |
| **WS (Plaintext)** | `ws://192.168.1.10:9001` | None (plaintext) | Unencrypted WebSocket broker on LAN. |

### Client Options
- **Client ID:** `miotGarden-<node_id>` (e.g., `miotGarden-slave-a1b2`).
- **Keepalive:** `60` seconds.
- **Authentication:** Optional `mqtt_user` and `mqtt_pass` (omitted when blank).
- **Insecure TLS Override:** Setting `mqtt_allow_insecure_tls = true` in the Web Portal disables CA bundle verification (`crt_bundle_attach = nullptr`, `skip_cert_common_name_check = true`) for self-signed test brokers. Keep `false` in production.

---

## 2. Topic Schema

All topics share the configurable `<base>` prefix (`mqtt_base_topic`, default `miotGarden`) and `<node_id>` (`node_id`, default `slave-<mac4>` where `<mac4>` is the last 4 hex characters of the factory STA MAC address).

| Direction | Topic | QoS | Retain | Purpose |
| :--- | :--- | :-: | :-: | :--- |
| **Slave → Master** | `<base>/<node_id>/telemetry` | `0` | `false` | Periodic (or `poll_now`) sensor readings and Wi-Fi diagnostics. |
| **Slave → Master** | `<base>/<node_id>/status` | `1` | `true` | Retained online presence on connect/IP update, plus Last Will and Testament (LWT) on disconnect. |
| **Master → Slave** | `<base>/<node_id>/cmd` | `1` | `false` | Remote management and actuator commands (max incoming payload: `1024` bytes). |
| **Slave → Master** | `<base>/<node_id>/ack` | `1` | `false` | Execution acknowledgement for every received `/cmd` payload. |

---

## 3. Payload Formats

### 3.1 Telemetry (`<base>/<node_id>/telemetry`)

Published every `poll_interval_ms` (default `5000` ms, valid range `1000..3600000` ms) or immediately upon receiving `poll_now`.

```json
{
  "node_id": "slave-a1b2",
  "seq": 42,
  "uptime_s": 215,
  "rssi": -58,
  "sensors": {
    "co2_ppm": 612,
    "temperature_c": 27.4,
    "humidity_rh": 68.2
  },
  "valid": {
    "co2": true,
    "th": true
  }
}
```

| Field | Type | Description |
| :--- | :--- | :--- |
| `node_id` | `string` | Configured node identifier. |
| `seq` | `uint32` | Monotonic telemetry sequence number since boot. |
| `uptime_s` | `uint32` | Seconds since boot (`esp_timer_get_time() / 1e6`). |
| `rssi` | `int32` | Wi-Fi STA RSSI in dBm (`0` if disconnected). |
| `sensors.co2_ppm` | `uint16` | $\text{CO}_2$ concentration in ppm from `ES-CO2-01` (`0..50000`). |
| `sensors.temperature_c` | `float` | Temperature in °C from `RT-WS-N01-PE` formatted to 1 decimal place (`-40.0..125.0`). |
| `sensors.humidity_rh` | `float` | Relative humidity in %RH from `RT-WS-N01-PE` formatted to 1 decimal place (`0.0..100.0`). |
| `valid.co2` | `bool` | `true` if the `ES-CO2-01` Modbus read and range check succeeded. |
| `valid.th` | `bool` | `true` if the `RT-WS-N01-PE` Modbus read and range check succeeded. |

### 3.2 Status & Last Will (`<base>/<node_id>/status`)

- **Online (published on `MQTT_EVENT_CONNECTED` and STA IP change, QoS `1`, `retain = true`):**
  ```json
  {
    "node_id": "slave-a1b2",
    "online": true,
    "ip": "192.168.1.45",
    "fw": "0.2.0"
  }
  ```
- **Offline LWT (registered in `session.last_will`, QoS `1`, `retain = true`):**
  ```json
  {
    "node_id": "slave-a1b2",
    "online": false
  }
  ```

### 3.3 Remote Commands (`<base>/<node_id>/cmd`)

Parsed by `miot::core::parseCommandJson()` and dispatched by `miot::services::CommandHandler`:

1. **Immediate Sensor Poll (`poll_now`)**
   ```json
   {"cmd":"poll_now"}
   ```
   Wakes `telemetry_task` immediately to read sensors and publish a telemetry frame.

2. **Update Poll Interval (`set_interval`)**
   ```json
   {"cmd":"set_interval","poll_interval_ms":10000}
   ```
   Validates `poll_interval_ms` in `[1000..3600000]`, persists the updated `NodeConfig` to NVS, updates the Web Portal cache, and triggers an immediate poll.

3. **Open Provisioning SoftAP (`open_ap`)**
   ```json
   {"cmd":"open_ap"}
   ```
   Re-opens (or refreshes) the `miotGarden-<mac4>` SoftAP (`192.168.4.1`) for 5 minutes.

4. **Reboot Node (`reboot`)**
   ```json
   {"cmd":"reboot"}
   ```
   Publishes the `ack` message **first**, then restarts the ESP32 via a 500 ms deferred timer (`esp_timer`).

5. **Actuator Control (`actuator`)**
   ```json
   {"cmd":"actuator","target":"relay_1","state":true}
   ```
   Routes `target` and boolean `state` to `ActuatorRegistry`. If no actuator is registered under `target`, the node cleanly replies with `"ok":false` (`"Unknown actuator target: relay_1"`).

### 3.4 Command Acknowledgements (`<base>/<node_id>/ack`)

Every valid or invalid message on `/cmd` produces a QoS `1` (`retain = false`) response on `/ack`:

- **Success example:**
  ```json
  {"cmd":"set_interval","ok":true,"message":"Poll interval updated"}
  ```
- **Failure / Unknown actuator example:**
  ```json
  {"cmd":"actuator","ok":false,"message":"Unknown actuator target: relay_1"}
  ```
- **Malformed / invalid payload example:**
  ```json
  {"cmd":"unknown","ok":false,"message":"Invalid or unsupported command payload"}
  ```

---

## 4. Extending with Physical Actuators (`IActuator`)

To add relays, pumps, or fans in future hardware revisions without modifying `CommandHandler` or `json_codec`:

1. Implement [`miot::actuators::IActuator`](../firmware/include/actuators/actuator_interface.hpp) (`name()`, `setState(bool on)`, `getState()`).
2. Register your concrete instance with `gApp.actuatorRegistry.registerActuator(&myRelay)` in [`firmware/src/main.cpp`](../firmware/src/main.cpp).
3. Remote commands targeting `"target": "<name()>"` will automatically dispatch through `CommandHandler::handleActuator()`.
