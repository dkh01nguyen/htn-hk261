# Changelog

All notable changes to the **miotGarden** ESP32-32U Slave Node project will be documented in this file.

## [v0.2.0] - 2026-11-18

### Added
- **Project Tooling & Docs:**
  - Added `.gitmessage` commit template enforcing `[TOPIC] [RELEASE]: [DESCRIPTION]`.
  - Added [docs/HARDWARE.md](docs/HARDWARE.md) with `ESP32-32U` pinout table, Mini 360 `5.00V` calibration safety warning, Mermaid wiring diagram, single-sensor Modbus ID provisioning steps, and hardware commissioning checklist.
  - Added [docs/MQTT_API.md](docs/MQTT_API.md) documenting WSS/MQTTS/WS/MQTT transport modes, `<base>/<node_id>/{telemetry,status,cmd,ack}` JSON schemas, QoS/retain/LWT behavior, and `IActuator` extension guide.
- **Core Domain & Build Setup (`firmware/`):**
  - Configured `firmware/platformio.ini` with C++17 `[env:esp32dev]`, `[env:esp32dev_mock]` (`-DUSE_MOCK_SENSORS=1`), and `[env:native]` (Unity host tests).
  - Added `firmware/sdkconfig.defaults` enabling `CONFIG_MBEDTLS_CERTIFICATE_BUNDLE=y`, `CONFIG_MQTT_TRANSPORT_WEBSOCKET_SECURE=y`, `CONFIG_HTTPD_MAX_REQ_HDR_LEN=1024`, SoftAP/DHCPS, and `CONFIG_PARTITION_TABLE_SINGLE_APP_LARGE=y`.
  - Implemented pure-C++ modules: `NodeConfig` (`core/node_config.*`), `ApStateMachine` (`core/ap_state_machine.*`), `JsonCodec` (`core/json_codec.*`), and `IActuator` / `ActuatorRegistry` (`actuators/actuator_interface.hpp`).
- **Modbus RTU & Sensor Drivers:**
  - Implemented `ModbusRtuCodec` (CRC-16/Modbus, FC `0x03`/`0x06` frame builder/parser) and thread-safe `UartRs485Bus` (UART2 `GPIO17`/`GPIO16` + optional `DE/RE` GPIO).
  - Implemented `EsCo2Sensor` (`0x0002` / `0x0000` holding register), `RtWsN01Sensor` (`0x0000..0x0001` with unsigned humidity and signed two's-complement temperature), `ModbusProvisioner` (bus scan + `0x07D0` slave ID change), and `MockSensorSource`.
- **NVS, Wi-Fi Provisioning, Web Portal & MQTT:**
  - Implemented `ConfigStore` (`nvs_flash` persistence and validation) and `WifiProvisioner` (dual `WIFI_MODE_APSTA`, 5-minute auto-extending SoftAP timer, STA exponential backoff).
  - Implemented `WebPortal` (`esp_http_server` on port `80` with embedded UI, optional HTTP Basic Auth, and `/api/status`, `/api/config`, `/api/modbus/scan`, `/api/modbus/set-id`, `/api/reboot` endpoints).
  - Implemented `MqttGateway` (`esp_mqtt_client` with `esp_crt_bundle_attach`, LWT, telemetry, and `/cmd` subscription), `CommandHandler` (`poll_now`, `set_interval`, `open_ap`, `reboot`, `actuator`), `ButtonLedController` (`GPIO0` short/long press + `GPIO2` blink modes), and `firmware/src/main.cpp`.
- **Verification & Testing:**
  - Added 5 native Unity test suites (`firmware/test/test_native/`) covering Modbus CRC/framing, sensor decoding, JSON/command handling, config validation, and AP state machine (**35/35 tests passing** via `pio test -d firmware -e native -v`).
  - Verified clean compilation of both `esp32dev` and `esp32dev_mock` targets.

### Changed
- Replaced stub `firmware/src/main.c` with modular C++17 entry point `firmware/src/main.cpp`.
- Set `board_build.partitions = partitions_singleapp_large.csv` in `firmware/platformio.ini` (and `CONFIG_PARTITION_TABLE_SINGLE_APP_LARGE=y` in `firmware/sdkconfig.defaults`) to accommodate the ESP-IDF Wi-Fi, HTTP server, mbedTLS CA bundle, and WSS/MQTT stack within 4 MB Flash.
- Updated `README.md` with full firmware architecture, PlatformIO build/test instructions, and Web Portal / documentation references.

## [v0.1.0] - 2026-11-18

### Added
- Initial repository skeleton with `README.md`, `PROMPT.md`, and empty PlatformIO ESP-IDF project under `firmware/`.
