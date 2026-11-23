# ESP32 Smart Garden Display Node — Architecture & System Design

## 1. Overview & System Topology

The **ESP32-3248S035R** serves as the Central Display and Alert Node in the Smart Garden embedded system. It receives wireless telemetry and warning notifications directly from outdoor sensor nodes across peer-to-peer **ESP-NOW** (IEEE 802.11 action frames) and renders them in real-time on a 3.5" 480×320 ST7796 TFT display running **LVGL 9**.

```mermaid
flowchart TD
    subgraph Nodes["Field Sensor Nodes (ESP32)"]
        S1["Zone A: Soil Moisture & DHT22"]
        S2["Zone B: Light Sensor BH1750 & Water Tank"]
    end

    subgraph RF["Wireless Layer (2.4GHz)"]
        ESPNOW["ESP-NOW Broadcast / Unicast<br/>Packed SmartGardenPacket (44 bytes)"]
    end

    subgraph DisplayNode["Central Display Node (ESP32-3248S035R)"]
        RX["espnow_receiver.cpp<br/>• Non-blocking WiFi Promiscuous filter<br/>• FreeRTOS Queue (depth 16)"]
        CORE["main.cpp<br/>• Consumer loop & event dispatch"]
        UI["ui.c (LVGL 9)<br/>• 20px Rounded Card Layout<br/>• 90s Temperature Line Chart<br/>• Humidity & Light Arc Gauges<br/>• 5-Event Circular Alert Log"]
        HAL["display_hal.cpp<br/>• ST7796 40MHz SPI Driver<br/>• Partial Double Buffering (12 lines)"]
        SCREEN[["3.5'' 480x320 TFT LCD"]]

        RX --> CORE
        CORE --> UI
        UI --> HAL
        HAL --> SCREEN
    end

    Nodes ==>|"ESP-NOW Channel 1"| ESPNOW
    ESPNOW ==> RX
```

---

## 2. Directory Structure

```
screen/
+-- include/
¦   +-- telemetry_data.h        # SmartGardenPacket packed struct & channel config
+-- src/
¦   +-- main.cpp                # Firmware lifecycle & queue polling loop
¦   +-- display_hal.h/.cpp      # ST7796 hardware abstraction & LVGL 9 driver
¦   +-- espnow_receiver.h/.cpp  # FreeRTOS-backed ESP-NOW receiver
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
