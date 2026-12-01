# ESP32 Smart Garden Display Node — Architecture & System Design

## 1. Overview & System Topology

The **ESP32-3248S035R** serves as the Central Display and Alert Node in the Smart Garden embedded system. It receives wireless telemetry and warning notifications from field sensor nodes across **MQTT** conforming to the protocol defined in `leaf/docs/MQTT_API.md` and renders them in real-time on a 3.5" 480×320 ST7796 TFT display running **LVGL 9**.

```mermaid
flowchart TD
    subgraph Nodes["Field Sensor Nodes (ESP32-32U / leaf)"]
        CO2["ES-CO2-01 Modbus ID 1 (0..50000 ppm)"]
        SHT["RT-WS-N01-PE SHT40 Modbus ID 2 (T / RH)"]
        MQTTPUB["MqttGateway (ESP-IDF)"]
        CO2 --> MQTTPUB
        SHT --> MQTTPUB
    end

    subgraph Broker["MQTT Broker (WSS / MQTTS / TCP)"]
        T_TEL["miotGarden/+/telemetry"]
        T_STAT["miotGarden/+/status"]
    end

    subgraph DisplayNode["Central Display Node (ESP32-3248S035R)"]
        RX["mqtt_receiver.cpp<br/>• WiFi Station Manager<br/>• esp_mqtt_client (WSS / TLS CA bundle)<br/>• JSON Telemetry & Status Parser"]
        QUEUE[("FreeRTOS Queue (depth 16)<br/>SmartGardenPacket")]
        CORE["main.cpp<br/>• Consumer loop & event dispatch"]
        UI["ui.c (LVGL 9)<br/>• 20px Rounded Card Layout<br/>• 90s Temperature Line Chart<br/>• Humidity Arc Gauge (0-100%)<br/>• CO2 Arc Gauge (0-2000 ppm)<br/>• 5-Event Circular Alert Log Box"]
        HAL["display_hal.cpp<br/>• ST7796 40MHz SPI Driver<br/>• Partial Double Buffering (12 lines)"]
        SCREEN[["3.5'' 480x320 TFT LCD"]]

        RX -->|Push| QUEUE
        QUEUE -->|Pop non-blocking| CORE
        CORE --> UI
        UI --> HAL
        HAL --> SCREEN
    end

    MQTTPUB ==>|Publish QoS 0| T_TEL
    MQTTPUB ==>|Publish / LWT QoS 1| T_STAT
    T_TEL ==>|Subscribe| RX
    T_STAT ==>|Subscribe| RX
```

---

## 2. Directory Structure

```
screen/
+-- include/
¦   +-- telemetry_data.h        # SmartGardenPacket, alert structs, Wi-Fi & MQTT constants
+-- src/
¦   +-- main.cpp                # Firmware lifecycle & queue polling loop
¦   +-- display_hal.h/.cpp      # ST7796 hardware abstraction & LVGL 9 driver
¦   +-- mqtt_receiver.h/.cpp    # FreeRTOS-backed Wi-Fi & MQTT subscriber client
¦   +-- ui.h/.c                 # LVGL 9 widget hierarchy & 1Hz chart timer
¦   +-- ui_theme.h              # 5-color palette & 20px radius tokens
¦   +-- lv_conf.h               # Tuned LVGL 9 memory & widget configuration
+-- docs/
¦   +-- ARCHITECTURE.md         # Technical architecture specification
+-- platformio.ini              # Pin definitions & compile flags
+-- README.md                   # Operational guide
```

---

## 3. Hardware Pinout (ESP32-3248S035R)

| Function | Pin | Specification |
| :--- | :--- | :--- |
| **TFT_MISO** | GPIO 12 | Hardware VSPI/HSPI |
| **TFT_MOSI** | GPIO 13 | High-speed data output |
| **TFT_SCLK** | GPIO 14 | 40MHz SPI clock |
| **TFT_CS** | GPIO 15 | Active-low chip select |
| **TFT_DC** | GPIO 2 | Data / Command selector |
| **TFT_BL** | GPIO 27 & 21 | Backlight control (High = ON) |
