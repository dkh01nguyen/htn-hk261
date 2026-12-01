# ESP32-3248S035R Smart Garden Display Node

Central high-performance real-time IoT telemetry and alert dashboard for the **ESP32-3248S035R** (3.5" ST7796 480×320 TFT LCD) powered by **LVGL 9**, **TFT_eSPI**, and wireless peer-to-peer **ESP-NOW**.

---

## ??? Screen Layout & UI Design

Strictly styled with the system 5-color palette (`#47F7FF`, `#47FFC9`, `#47BDFF`, `#0053FF`) and **20px rounded corner** widgets:

1. **Temperature Line Chart (Top-Left, 3/5 width ~274px)**:
   - Real-time line chart plotting temperature history over the **last 90 seconds** at 1Hz sampling.
   - Live numeric readout (`XX.X °C`) and temperature icon.
2. **Humidity Gauge (Top-Center, 1/5 width ~93px)**:
   - Circular arc gauge (`#47FFC9`) displaying percentage `0 - 100%`.
   - Water droplet icon (`LV_SYMBOL_TINT`) and bold reading.
3. **Light Gauge (Top-Right, 1/5 width ~93px)**:
   - Circular arc gauge (`#47BDFF`) displaying intensity `0 - 100%` (or Lux).
   - Sun/Eye icon (`LV_SYMBOL_IMAGE`) and bold reading.
4. **Alert Log Box (Bottom Half, full width 472×154px)**:
   - Displays the **5 most recent warning/alert events** received from sensor nodes.
   - Formatted with `[Node X] <message> (<elapsed time>)` and newest alert on top.
   - Shows system nominal status when clear.

---

## ?? Wireless Communication (ESP-NOW)

- **Protocol**: ESP-NOW peer-to-peer 2.4GHz Wi-Fi (no AP or router needed).
- **Default Wi-Fi Channel**: Channel 1 (`#define ESPNOW_WIFI_CHANNEL 1` in `include/telemetry_data.h`).
- **Data Packet Format**:
```c
typedef struct __attribute__((packed)) {
    uint8_t  node_id;                      // Sensor node ID (1, 2, ...)
    float    temperature;                  // Ambient temperature (°C)
    float    humidity;                     // Humidity / Soil moisture (0-100%)
    float    light_lux;                    // Light intensity (0-100% / Lux)
    uint8_t  alert_code;                   // 0 = Normal, 1 = Temp High, 2 = Dry Soil, 3 = Low Water, 4 = Rain
    char     alert_msg[MAX_ALERT_MSG_LEN]; // Descriptive text (up to 32 chars)
    uint32_t uptime_s;                     // Node uptime counter
} SmartGardenPacket;
```

---

## ?? Building & Uploading

Using PlatformIO:
```powershell
pio run -t upload
```
Or monitor serial logs:
```powershell
pio device monitor -b 115200
```
