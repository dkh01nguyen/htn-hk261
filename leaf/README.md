# miotGarden

A simple IoT Garden monitoring and control project for **CO3053 Embedded Systems — Team 18** using **ESP32**.

This repository contains the **ESP32-32U Slave Node** firmware (C++17 on ESP-IDF via PlatformIO).

---

## System Overview

### Slave Node (This Repository)

The slave node reads $\text{CO}_2$ concentration and ambient temperature/humidity over a shared **RS485 Modbus RTU** bus, publishes telemetry and status to an **MQTT** broker (`wss://`, `mqtts://`, `ws://`, or `mqtt://`), executes remote management commands from the master node, and serves a live **Web Configuration Portal** over dual **AP+STA** Wi-Fi backed by **NVS** persistence.

#### Hardware Components

1. Generic **ESP32-32U** (4 MB Flash) with 2.4 GHz external antenna.
2. Generic breakout board for the ESP32-32U with USB-TTL converter.
3. **ES-CO2-01** (`ES-C02-01`) $\text{CO}_2$ sensor ([docs](https://epcb.vn/products/cam-bien-do-nong-do-khi-co2-es-co2-01)).
4. **RT-WS-N01-PE** SHT40 temperature and humidity sensor ([docs](https://hshop.vn/cam-bien-do-am-nhiet-do-sht40-sht40-pe-rs485-temperature-humidity-sensor)).
5. **RS485-to-TTL** 3.3V–5V converter module ([docs](https://www.thegioiic.com/mach-chuyen-doi-rs485-to-ttl-3-3-5vdc)).
6. Generic **12V 1A** power supply (AC plug cord).
7. **MP2307DN Mini 360** DC-DC buck converter module ([docs](https://www.thegioiic.com/mp2307dn-mini-360-mach-giam-ap-3a)) — **must be calibrated to `5.00V` before connecting the ESP32**.
8. Cables, connectors, and miscellaneous wiring.

See [docs/HARDWARE.md](docs/HARDWARE.md) for the complete wiring schematic, pinout table, single-sensor Modbus ID provisioning steps, and hardware commissioning checklist.

### Master / TFT Display / EdgeAI (Teammate Repositories)

- **Master (`ESP32-S3`):** Designed by a teammate in a separate repository; subscribes to slave nodes over MQTT, runs local EdgeAI inference, serves an HTTP dashboard, and sends remote commands to slave nodes.
- **TFT Display:** 3.5" SPI touchscreen attached to the master node for local visualization and interaction.
- **EdgeAI:** Pre-trained model running on the master node for garden automation decisions.

---

## Implemented Slave Firmware Features (`v0.2.0`)

- **Modular C++17 ESP-IDF Architecture:** Pure-C++ domain logic decoupled from ESP-IDF hardware drivers for host unit testing.
- **RS485 Modbus RTU Bus (`UART2`):**
  - Thread-safe `UartRs485Bus` (`GPIO17` TX, `GPIO16` RX, configurable `DE/RE` pin `-1` default for auto-direction or GPIO e.g. `4`).
  - `EsCo2Sensor` driver (configurable slave ID default `1`, holding register `0x0002` or `0x0000`, `0..50000` ppm validation).
  - `RtWsN01Sensor` driver (configurable slave ID default `2`, registers `0x0000..0x0001`, unsigned `%RH / 10` and signed two's-complement `°C / 10`).
  - `ModbusProvisioner` bus scanner (`2400`/`4800`/`9600` bps) and slave ID rewriter (FC `0x06` on register `0x07D0`).
  - `MockSensorSource` compiled under `-DUSE_MOCK_SENSORS=1` for bench testing without physical sensors.
- **Dual AP-STA Wi-Fi & NVS Configuration (`ConfigStore` / `WifiProvisioner`):**
  - Boots in `WIFI_MODE_APSTA` with SoftAP `miotGarden-<mac4>` (`192.168.4.1`) active for **5 minutes**.
  - Automatically extends the SoftAP window while any client is connected or while STA Wi-Fi credentials are unconfigured; shuts down SoftAP 5 minutes after idle disconnect.
  - Bounded exponential backoff (`1 s` to `30 s`) for STA reconnection.
  - Physical **`GPIO0` (`BOOT`) button**: short press (`< 2 s`) re-opens SoftAP for 5 minutes; long press (`>= 5 s`) factory-resets NVS and reboots. **`GPIO2`** status LED shows AP, STA connecting, MQTT heartbeat, and reset patterns.
- **Web Configuration Portal (`WebPortal`, HTTP Port `80`):**
  - Accessible on both `http://192.168.4.1` (when SoftAP is active) and `http://<sta_ip>`.
  - Optional HTTP Basic Auth (`web_admin_pass`), masked secret handling, live sensor/Wi-Fi/MQTT status, configuration editor, Modbus bus scanner/ID changer, and reboot button.
  - REST API endpoints:
    - `GET /` — Embedded single-page UI
    - `GET /api/status` — Live sensor, Wi-Fi, MQTT, and uptime snapshot
    - `GET /api/config` — Active configuration (secrets reported as `has_*` booleans)
    - `POST /api/config` — Validate, persist to NVS, and apply configuration live
    - `POST /api/modbus/scan` — Scan RS485 bus across an ID range and baud rate
    - `POST /api/modbus/set-id` — Reassign a sensor's Modbus slave ID (`0x07D0`)
    - `POST /api/reboot` — Deferred device restart
- **MQTT Gateway & Remote Commands (`MqttGateway` / `CommandHandler`):**
  - Supports `wss://` (default `wss://mqtt.hungthinhcloud.freeddns.org:443` using `esp_crt_bundle_attach`), `mqtts://`, `ws://`, and `mqtt://` with optional username/password.
  - Publishes telemetry, retained online/LWT status, and handles `poll_now`, `set_interval`, `open_ap`, `reboot`, and extensible `IActuator` commands. See [docs/MQTT_API.md](docs/MQTT_API.md).

---

## Project Structure

```text
miotGarden/
├── .gitmessage                          # Commit template: [TOPIC] [RELEASE]: [DESCRIPTION]
├── CHANGELOG.md                         # Release history
├── README.md                            # Project overview, build, and usage
├── docs/
│   ├── HARDWARE.md                      # Wiring schematic, pinout, and commissioning checklist
│   └── MQTT_API.md                      # MQTT topics, payloads, commands, and actuator HAL
└── firmware/
    ├── platformio.ini                   # Environments: esp32dev, esp32dev_mock, native
    ├── sdkconfig.defaults               # 4MB flash, singleapp_large partition, TLS/WSS/HTTPD
    ├── include/
    │   ├── actuators/                   # IActuator & ActuatorRegistry
    │   ├── core/                        # NodeConfig, ApStateMachine, JsonCodec
    │   ├── hal/                         # ButtonLedController
    │   ├── modbus/                      # ModbusRtuCodec, UartRs485Bus
    │   ├── sensors/                     # EsCo2Sensor, RtWsN01Sensor, ModbusProvisioner, Mock
    │   └── services/                    # ConfigStore, WifiProvisioner, WebPortal, MqttGateway, CommandHandler
    ├── src/                             # C++17 implementations + main.cpp
    └── test/test_native/                # Host-side Unity test suites (35 unit tests)
```

---

## Build, Flash & Test (PlatformIO)

### Environments (`firmware/platformio.ini`)

| Environment | Target | Purpose |
| :--- | :--- | :--- |
| `esp32dev` | `ESP32-32U` (ESP-IDF, C++17) | Production firmware with RS485 Modbus RTU sensors (`partitions_singleapp_large.csv`). |
| `esp32dev_mock` | `ESP32-32U` (`-DUSE_MOCK_SENSORS=1`) | Bench firmware using simulated `MockSensorSource` readings without physical RS485 sensors. |
| `native` | Host PC (`Unity`) | Fast host-side unit test runner for pure C++ domain logic, Modbus codec, sensor math, and command handler. |

### Commands

```powershell
# Run all 35 host-side Unity unit tests
pio test -d firmware -e native -v

# Build production ESP32 firmware
pio run -d firmware -e esp32dev

# Build mock-sensor ESP32 firmware
pio run -d firmware -e esp32dev_mock

# Flash ESP32-32U and open serial monitor (115200 baud)
pio run -d firmware -e esp32dev -t upload
pio device monitor -d firmware -b 115200
```

---

## Documentation

- [Hardware & Commissioning Guide](docs/HARDWARE.md)
- [MQTT API & Command Specification](docs/MQTT_API.md)
- [Changelog](CHANGELOG.md)

### License

MIT - Copyright 2026 - CO3053 Embedded Systems Team 18

---

18/11/2026 - v0.2.0
