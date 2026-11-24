# miotGarden Slave Node — Hardware & Commissioning Guide

This document covers the hardware bill of materials (BOM), power safety requirements, schematic wiring, pin assignments, RS485 Modbus slave ID provisioning, and the step-by-step hardware commissioning checklist for the **ESP32-32U Slave Node**.

---

## 1. Bill of Materials (BOM)

| Qty | Component | Specification / Notes | Reference |
| :-: | :--- | :--- | :--- |
| 1 | **ESP32-32U** | Generic 4 MB Flash module with 2.4 GHz external antenna | — |
| 1 | **ESP32-32U Breakout Board** | With onboard USB-TTL converter, `GPIO0` (`BOOT`) button, `GPIO2` LED | — |
| 1 | **ES-CO2-01** | RS485 Modbus RTU $\text{CO}_2$ sensor (`10–30V DC`, default ID `1`, `4800 bps`) | [Product Docs](https://epcb.vn/products/cam-bien-do-nong-do-khi-co2-es-co2-01) |
| 1 | **RT-WS-N01-PE** | SHT40 RS485 Modbus RTU Temp/Humidity sensor (`5–30V DC`, default ID `1`, `4800 bps`) | [Product Docs](https://hshop.vn/cam-bien-do-am-nhiet-do-sht40-sht40-pe-rs485-temperature-humidity-sensor) |
| 1 | **RS485-to-TTL Module** | `3.3V–5V` auto-direction transceiver (or `MAX485` with `DE/RE`) | [Module Docs](https://www.thegioiic.com/mach-chuyen-doi-rs485-to-ttl-3-3-5vdc) |
| 1 | **12V 1A DC PSU** | Main AC-to-12V DC adapter | — |
| 1 | **MP2307DN Mini 360** | DC-DC buck converter (3 A max) calibrated to **`5.00V`** | [Module Docs](https://www.thegioiic.com/mp2307dn-mini-360-mach-giam-ap-3a) |
| — | **Wiring & Accessories** | Twisted pair for RS485 `A+`/`B-`, Dupont/screw terminals, optional `120 Ω` resistor | — |

---

## 2. Power Safety Warning

> [!CAUTION]
> **Calibrate the MP2307DN Mini 360 Buck Converter FIRST!**
>
> Factory-fresh Mini 360 modules frequently ship with the potentiometer adjusted near input voltage (~12 V). Connecting an uncalibrated output to the ESP32 `VIN/5V` or `3V3` pin will **permanently destroy the ESP32**.
>
> 1. Connect the **12V 1A PSU** to the Mini 360 `IN+` / `IN-` **with the ESP32 and sensors completely disconnected**.
> 2. Measure `OUT+` / `OUT-` with a digital multimeter and adjust the trimpot until the output reads **`5.00V ± 0.05V`**.
> 3. Disconnect the 12 V PSU before wiring the rest of the circuit.

---

## 3. Schematic Wiring Diagram

```mermaid
flowchart LR
    PSU["12V 1A DC PSU"] -->|"12V+"| BUCK["MP2307DN Mini 360 Buck (Calibrated to 5.00V)"]
    PSU -->|"12V+"| CO2["ES-CO2-01 (Brown: 10-30V, Slave ID 1)"]
    PSU -->|"12V+"| TH["RT-WS-N01-PE SHT40 (Red/Brown: 5-30V, Slave ID 2)"]
    PSU -->|"GND"| GND_RAIL["Common GND Rail"]

    BUCK -->|"5.00V Out"| ESP_5V["ESP32-32U Breakout (VIN / 5V)"]
    BUCK -->|"GND"| GND_RAIL
    ESP_5V -->|"3.3V Pin"| RS485_VCC["RS485-to-TTL Module (VCC = 3.3V)"]
    GND_RAIL -->|"GND"| ESP_GND["ESP32 GND"]
    GND_RAIL -->|"GND"| RS485_GND["RS485-to-TTL GND"]
    GND_RAIL -->|"GND"| CO2_GND["ES-CO2-01 (Black: GND)"]
    GND_RAIL -->|"GND"| TH_GND["RT-WS-N01-PE (Black: GND)"]

    ESP_UART["ESP32 UART2: GPIO17 (TX2) / GPIO16 (RX2)"] <-->|"TX2 <-> TXD/RXD"| RS485_TTL["RS485-to-TTL Converter"]
    ESP_GPIO4["ESP32 GPIO4 (Optional DE/RE)"] -.->|"Only if non-auto MAX485"| RS485_TTL
    RS485_TTL <==>|"RS485 Bus A+ / B- (Daisy-Chain)"| BUS["RS485 Twisted Pair"]
    BUS <==>|"Yellow/Gray (A+), Blue (B-)"| CO2
    BUS <==>|"Yellow (A+), Blue (B-)"| TH

    BTN["BOOT Button (GPIO0, Active Low)"] --> ESP_IO["ESP32 Control I/O"]
    ESP_IO --> LED["Status LED (GPIO2 Onboard)"]
```

---

## 4. ESP32-32U Pin Assignment & Indicators

Default pins are defined in [`node_config.hpp`](../firmware/include/core/node_config.hpp) and [`button_led.hpp`](../firmware/include/hal/button_led.hpp) and can be inspected or adjusted (for RS485 pins) in the Web Portal.

| ESP32 Pin | Function | Connected To | Notes |
| :--- | :--- | :--- | :--- |
| `VIN / 5V` | Power Input | MP2307DN Output (`5.00V`) | Supply from calibrated buck converter (or USB during bench testing). |
| `3V3` | Logic Supply | RS485-TTL `VCC` | Keeps UART TTL signaling safely at `3.3V`. |
| `GND` | Common Ground | PSU `-`, Buck `-`, Sensors `GND`, RS485 `GND` | Common ground reference across all modules is required for RS485 stability. |
| `GPIO17` (`U2TXD`) | UART2 TX | RS485-TTL `TXD` / `DI` | Default `kDefaultRs485TxPin = 17` (`4800 bps` 8N1 default). |
| `GPIO16` (`U2RXD`) | UART2 RX | RS485-TTL `RXD` / `RO` | Default `kDefaultRs485RxPin = 16`. |
| `GPIO4` (Optional) | `DE/RE` | RS485-TTL `DE+RE` | Default `kDefaultRs485DePin = -1` (disabled for auto-direction boards). Set to `4` in Web UI if using a 6-pin MAX485 board. |
| `GPIO0` | `BOOT` Button | Onboard tactile button | Internal pull-up, active-low (`kDefaultButtonPin = 0`).<br>**Short press (`50 ms – < 2 s`):** Re-opens SoftAP for 5 minutes.<br>**Long press (`>= 5 s`):** Factory-resets NVS config and reboots. |
| `GPIO2` | Status LED | Onboard Blue LED | Default `kDefaultLedPin = 2`. See blink pattern table below. |

### Status LED (`GPIO2`) Blink Patterns

Implemented in [`ButtonLedController`](../firmware/src/hal/button_led.cpp):

| State (`LedMode`) | Pattern | Meaning |
| :--- | :--- | :--- |
| `ApActive` | Fast blink (`200 ms` ON / `200 ms` OFF) | SoftAP provisioning window is active (`miotGarden-<mac4>`). |
| `StaConnecting` | Slow blink (`800 ms` ON / `800 ms` OFF) | SoftAP is off; connecting to Wi-Fi STA or waiting for MQTT link. |
| `MqttOnline` | Heartbeat (`100 ms` pulse every `3000 ms`) | Wi-Fi STA and MQTT broker connection are both online. |
| `FactoryResetting` | Rapid blink (`80 ms` ON / `80 ms` OFF) | `GPIO0` held `>= 5 s`; erasing NVS and rebooting. |

---

## 5. Single-Sensor Slave ID Provisioning (Web Portal)

Both `ES-CO2-01` and `RT-WS-N01-PE` commonly ship from the factory with **Modbus Slave ID `1`** and **4800 bps (8N1)**. Because two slaves on the same RS485 bus cannot share ID `1`, provision one sensor at a time before daisy-chaining them:

1. **Wire ONLY `RT-WS-N01-PE`** to the 12 V PSU and the RS485-to-TTL converter (`A+` / `B-`). Keep `ES-CO2-01` disconnected.
2. Power the ESP32 and connect to its SoftAP (`miotGarden-<mac4>`, default `http://192.168.4.1`) or its STA IP.
3. Open **RS485 Modbus Tools** in the Web Portal:
   - Select **Scan Baud** (`4800` first, or `9600` / `2400`), **Min ID** `1`, **Max ID** `16`, and click **Scan Bus** (`POST /api/modbus/scan`).
   - Confirm `RT-WS-N01-PE` responds at Slave ID `1`.
4. Under **Change Slave ID (0x07D0)**:
   - Set **Current Slave ID** = `1`, **New Slave ID** = `2`, and click **Change Slave ID (0x07D0)** (`POST /api/modbus/set-id`). The firmware issues Modbus Function Code `0x06` to register `0x07D0`.
   - Power-cycle the sensor if its datasheet requires a restart for the new ID to take effect, then click **Scan Bus** again to confirm it now responds at **ID `2`**.
5. Disconnect `RT-WS-N01-PE`, wire **ONLY `ES-CO2-01`**, and click **Scan Bus** to verify it responds at **ID `1`** (matching `co2_slave_id = 1`).
   - Check the **Sample Raw** value and confirm whether your `ES-CO2-01` batch exposes $\text{CO}_2$ ppm at holding register `0x0002` (default) or `0x0000` (selectable under **CO2 Reg Addr** in Configuration).
6. Power down, wire both `ES-CO2-01` (ID `1`) and `RT-WS-N01-PE` (ID `2`) in parallel on the `A+` / `B-` bus, and power back on.

---

## 6. Manual Hardware Commissioning Checklist

Use this checklist when bringing up physical hardware on the bench:

### Phase 1 — Pre-Power Multimeter Safety
- [ ] Power the **MP2307DN Mini 360** from the 12 V 1 A PSU *alone* (ESP32 and sensors disconnected).
- [ ] Measure `OUT+` / `OUT-` with a multimeter and adjust the trimpot to **`5.00V ± 0.05V`**.
- [ ] Unplug the 12 V PSU before wiring the ESP32, RS485 module, or sensors.

### Phase 2 — USB Bench Smoke Test (No Sensors)
- [ ] Flash firmware: `pio run -d firmware -e esp32dev -t upload` and open monitor: `pio device monitor -d firmware -b 115200`.
- [ ] Confirm boot logs show `ConfigStore` NVS init, `WifiProvisioner` started in `AP+STA` (`miotGarden-<mac4>`), and `WebPortal listening on HTTP port 80`.
- [ ] Confirm `GPIO2` LED blinks fast (`200 ms` half-period) while SoftAP is active.
- [ ] Connect a phone/laptop to `miotGarden-<mac4>` and browse to `http://192.168.4.1`.
- [ ] Verify the Web Portal loads, `AP` badge displays connected client count and countdown, and AP remains alive past 5 minutes while a client is connected.
- [ ] Enter Wi-Fi STA credentials (`wifi_ssid`, `wifi_pass`), click **Save & Apply**, disconnect from the SoftAP, and verify the node connects to the router (`STA` badge) and disables SoftAP after 5 minutes of AP idle time.
- [ ] Test **`GPIO0` (`BOOT`) short press** (`< 2 s`): confirm SoftAP re-opens for 5 minutes and `GPIO2` switches back to fast blink.
- [ ] Test **`GPIO0` (`BOOT`) long press** (`>= 5 s`): confirm `GPIO2` flashes rapidly (`80 ms`), NVS resets to factory defaults, and the node reboots cleanly.

### Phase 3 — Individual Sensor RS485 Provisioning
- [ ] Wire `RT-WS-N01-PE` alone, scan bus, reassign ID from `1` to `2` via `0x07D0`, and re-scan to verify ID `2`.
- [ ] Wire `ES-CO2-01` alone, scan bus, confirm ID `1` and matching baud rate (`4800` bps default) and holding register (`0x0002` or `0x0000`).

### Phase 4 — Full Daisy-Chained Bus & 12V PSU Operation
- [ ] Disconnect USB-TTL power (or avoid dual-supply contention), wire both `ES-CO2-01` (ID `1`) and `RT-WS-N01-PE` (ID `2`) on `A+` / `B-`, and power the system from the 12 V PSU + calibrated `5.00V` Mini 360.
- [ ] Open the Web Portal via the node's STA IP (`http://<sta_ip>`) and confirm live dashboard readings:
  - Indoor $\text{CO}_2$ (~400–1200 ppm); exhale gently near `ES-CO2-01` and verify ppm rises smoothly.
  - Ambient temperature (°C) and relative humidity (%RH) from `RT-WS-N01-PE`.

### Phase 5 — End-to-End MQTT & Remote Command Verification
- [ ] Confirm MQTT URI is set (`wss://mqtt.hungthinhcloud.freeddns.org:443` or LAN `mqtt://<broker-ip>:1883`) and the `MQTT Connected` badge turns green (with `GPIO2` heartbeat pulse).
- [ ] Subscribe to `miotGarden/#` from an MQTT client (e.g., `mosquitto_sub` or MQTTX) and confirm retained `status` (`"online":true`) and periodic `telemetry` payloads arrive.
- [ ] Publish `{"cmd":"set_interval","poll_interval_ms":2000}` to `miotGarden/<node_id>/cmd` and confirm `ack` returns `"ok":true` and telemetry cadence changes to 2 s.
- [ ] Publish `{"cmd":"poll_now"}` and `{"cmd":"open_ap"}` and verify immediate poll + SoftAP re-opening.
- [ ] Unplug 12 V power and verify the broker publishes the LWT message `{"node_id":"<node_id>","online":false}` on `miotGarden/<node_id>/status` within the 60 s keepalive window.
