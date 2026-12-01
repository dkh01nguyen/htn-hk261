# miotGarden — ghi chú dự án và phân công agent

## Nguồn yêu cầu hiện tại

[prompt.md](prompt.md) là yêu cầu triển khai hiện tại: **node cảm biến ESP32-S3 N16R8**, Arduino + FreeRTOS, API đọc mẫu cache, nhãn mock 0, MQTT mỗi 30 giây và khi cờ anomaly có cạnh false → true. Xem [SYSTEM.md](SYSTEM.md), [HARDWARE.md](HARDWARE.md), [MQTT_API.md](MQTT_API.md) để biết hành vi và cách dùng.

Nếu ghi chú bàn giao cũ khác prompt hoặc mã hiện tại, không dùng checklist cũ làm bằng chứng đã triển khai. Không sửa prompt để khớp code.

## Trạng thái mã hiện tại

- PlatformIO environment `esp32-s3-devkitc-1`, board chuẩn với override N16R8: Flash 16 MB QIO, PSRAM Octal; pioarduino 54.03.21-2, Arduino 3.2.1 / ESP-IDF 5.4, C++17.
- `include/netlist.h`: GPIO16 RX / GPIO17 TX UART2; DE/RE mặc định −1 cho auto-direction, có thể đổi GPIO4.
- `include/config.h`: Modbus 4800 8N1, CO₂ ID1 register 0x0002, nhiệt/ẩm ID2 registers 0x0000–0x0001; mỗi task cảm biến poll mục tiêu 2 giây, telemetry 30 giây; core/priority/stack cho ba task.
- `include/credentials.h`: Wi-Fi/MQTT local, gitignored; chỉ commit mẫu không chứa bí mật `credentials.example.h`.
- `lib/Co2SensorTask` và `lib/TemperatureHumiditySensorTask`: hai task độc lập, mỗi task có `.h/.cpp` riêng. `lib/SensorTask` cung cấp UART2/mutex, hai thao tác poll, cache/timestamp riêng, các getter và `getLabel()` mock 0.
- Timeout phản hồi ModbusMaster 2.0.1 cố định 2000 ms; `MIOT_MODBUS_TIMEOUT_MS` chỉ phản ánh timeout đó cho kiểm tra độ mới mẫu, không cấu hình thư viện.
- `lib/TelemetryTask`: Wi-Fi STA, SNTP trước TLS, ESP-MQTT/WSS xác minh CA, telemetry/status/LWT; API `setAnomaly` / `getAnomaly`.
- `src/main.cpp`: khởi tạo bus/mutex và tạo ba task có kiểm tra lỗi. Hai task cảm biến core1/priority2/stack4096 byte; telemetry core0/priority1/stack8192 byte.
- `test/`: kiểm tra host cho logic thuần C++; kết quả build/test phải được báo từ lệnh thực chạy, không sao chép số lượng test từ phiên bản cũ.

Chưa có trong bản này: Web Portal/SoftAP provisioning, cấu hình NVS, scanner/đổi ID Modbus, MQTT command/ack, relay/pump HAL, BOOT factory reset, LED trạng thái hoặc model AI thực. Việc cấu hình ID cảm biến thực hiện bằng công cụ ngoài trước khi ghép bus.

## Xác minh

Từ thư mục gốc:

```sh
bash test/run_host_checks.sh
pio run -e esp32-s3-devkitc-1
```

Host test và build không chứng minh mạch thật hoạt động. Chạy checklist trong HARDWARE.md để nghiệm thu nguồn, sensor và kết nối MQTT thật. Không đánh dấu hoàn tất các phép thử phần cứng khi chưa thực hiện.

## Lịch sử bàn giao

Ghi chú cũ mô tả ESP32-32U/esp32dev, ESP-IDF thuần, source dưới `firmware/`, chu kỳ mặc định 5 giây, AP/web provisioning, command/ack và toàn bộ milestone 0–7 đã hoàn tất (bao gồm 35 test). Các nội dung đó không tương ứng với project mẫu Arduino được cung cấp ở repo này; đã thay phần mô tả hiện hành bằng phạm vi prompt, không coi các dấu `[x]` cũ là chứng cứ.

Server bàn giao: Ubuntu `hungthinhcloud`, Docker stack `/opt/docker/docker-compose.yml`, broker **`mosquitto_public`** (khác broker riêng `mosquitto`), Nginx Proxy Manager proxy WSS 443 đến WebSocket 9001. Ghi chú cũ nói thiếu listener9001 gây 502, checklist cũ lại nói đã sửa. Chưa kiểm tra lại server trong đợt triển khai này. Không thay cấu hình server nếu không thuộc yêu cầu; không ảnh hưởng bridge đang dùng TCP1883.

Không commit bí mật hoặc tự push. Những chỉ dẫn git/milestone cũ không thay thế quyền truy cập thực tế của workspace; chỉ báo commit khi lệnh commit đã thành công.

## Phân công khi làm việc nhiều agent

Orchestrator đọc yêu cầu, điều phối, review và kiểm tra tích hợp. **Không solo phần triển khai**; giao cho specialist tương ứng. Yêu cầu mới của người dùng được ưu tiên hơn roadmap cũ.

| Specialist | Phạm vi |
| :--- | :--- |
| `firmware-architect` | PlatformIO, cấu hình GPIO/preset/credentials và hợp đồng liên module |
| `embedded-coder` | Driver Modbus, task cảm biến/network, API và main |
| `qa-verifier` | Host tests, build, review concurrency và xử lý lỗi |
| `docs-maintainer` | Hướng dẫn hệ thống/phần cứng/MQTT và ghi chú dự án |
| `infra-devops` | Chỉ kiểm tra/sửa broker/server khi yêu cầu có phần hạ tầng |

Tên task agent có thể dùng dấu gạch dưới thay dấu gạch nối theo công cụ orchestration. Chỉ sửa những file thuộc phạm vi được giao; thông báo thay đổi hợp đồng trước khi agent khác viết code phụ thuộc.
