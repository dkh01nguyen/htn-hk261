# Smart Garden Embedded System

Repository for the **Smart Garden / miotGarden** embedded-system project. It contains the Vietnamese technical report, an ESP32 display node, and an ESP32-S3 sensor node.

## Repository structure

| Path | Description |
| --- | --- |
| [`latex/`](latex/) | LaTeX report source and compiled report ([`main.pdf`](latex/main.pdf)). |
| [`screen/`](screen/) | ESP32-3248S035R display node with LVGL 9 and TFT_eSPI. It receives telemetry over MQTT and renders charts, gauges, and alerts. |
| [`leaf-esp32-s3/`](leaf-esp32-s3/) | ESP32-S3 sensor node using Arduino, FreeRTOS, Modbus RTU sensors, and MQTT telemetry. |
| [`presentation/`](presentation/) | Project presentation slides. |

Useful subsystem documentation:

- [`screen/README.md`](screen/README.md) — display-node overview and upload commands.
- [`screen/docs/ARCHITECTURE.md`](screen/docs/ARCHITECTURE.md) — display-node architecture and pinout.
- [`leaf-esp32-s3/readThisShit/SYSTEM.md`](leaf-esp32-s3/readThisShit/SYSTEM.md) — sensor-node behavior and API.
- [`leaf-esp32-s3/readThisShit/HARDWARE.md`](leaf-esp32-s3/readThisShit/HARDWARE.md) — sensor hardware and wiring requirements.
- [`leaf-esp32-s3/readThisShit/MQTT_API.md`](leaf-esp32-s3/readThisShit/MQTT_API.md) — MQTT topic and payload contract.

## Build and test

Commands below are run from the repository root.

### ESP32-S3 sensor node

Create the local credentials file from the example, fill in local Wi-Fi/MQTT settings, and keep the credentials file uncommitted:

```powershell
Copy-Item leaf-esp32-s3/include/credentials.example.h leaf-esp32-s3/include/credentials.h
```

Then build, upload, or monitor:

```powershell
Push-Location leaf-esp32-s3
pio run -e esp32-s3-devkitc-1
pio run -e esp32-s3-devkitc-1 -t upload
pio device monitor -b 115200
Pop-Location
```

Run the host checks with:

```powershell
bash leaf-esp32-s3/test/run_host_checks.sh
```

The current firmware reads CO₂ and temperature/humidity sensors over Modbus RTU, maintains cached readings, and publishes telemetry/status through MQTT. Web provisioning, actuator control, MQTT commands, and an actual anomaly model are not part of the current implementation.

### Display node

```powershell
Push-Location screen
pio run
pio run -t upload
pio device monitor -b 115200
Pop-Location
```

The display project currently targets the `esp32dev` PlatformIO environment and the ESP32-3248S035R ST7796 display.

### LaTeX report

Compile from the `latex/` directory:

```powershell
Push-Location latex
pdflatex -interaction=nonstopmode -shell-escape main.tex
pdflatex -interaction=nonstopmode -shell-escape main.tex
Pop-Location
```

Intermediate LaTeX build files are ignored by Git; the generated [`latex/main.pdf`](latex/main.pdf) is retained as the report output.

## Repository conventions

- Do not commit credentials, build directories, or temporary tool output.
- Keep report chapters modular under [`latex/content/`](latex/content/).
- Check each subsystem’s local documentation before changing hardware assumptions, MQTT topics, or sensor configuration.
