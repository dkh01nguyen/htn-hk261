# Node cảm biến miotGarden — ESP32-S3 N16R8

Firmware hiện tại thực hiện [prompt.md](prompt.md): đọc CO₂, nhiệt độ, độ ẩm qua Modbus RTU; cung cấp API lấy mẫu gần nhất; gửi MQTT mỗi 30 giây và khi xuất hiện anomaly. Chương trình dùng Arduino 3.2.1 / ESP-IDF 5.4 với FreeRTOS, C++17.

## Luồng dữ liệu và task

```mermaid
flowchart LR
    CO2["ES-CO2-01 · ID 1"] --> BUS["RS485 · 4800 baud · 8N1"]
    TH["RT-WS-N01-PE · ID 2"] --> BUS
    BUS --> CO2_TASK["co2SensorTask · core 1<br/>Chu kỳ mục tiêu 2 giây"]
    BUS --> TH_TASK["temperatureHumiditySensorTask · core 1<br/>Chu kỳ mục tiêu 2 giây"]
    CO2_TASK --> CACHE["Cache CO₂ + thời điểm riêng"]
    TH_TASK --> CACHE["Cache nhiệt/ẩm + thời điểm riêng"]
    CACHE --> API["getCO2 / getTemperature<br/>getHundity / getHumidity"]
    CACHE --> NET["TelemetryTask · core 0"]
    LABEL["getLabel() = 0<br/>Mock model"] --> NET
    FLAG["setAnomaly(true)<br/>cạnh false → true"] -->|"Task notification"| NET
    TIMER["Mốc mỗi 30 giây"] --> NET
    NET -->|"Wi-Fi + MQTT/WSS"| SERVER["hungthinhcloud<br/>miotGarden/node_id/telemetry"]
```

| Task ứng dụng | Core | Priority | Stack ban đầu | Trách nhiệm |
| :--- | :---: | :---: | ---: | :--- |
| `co2SensorTask` | 1 | 2 | 4096 byte | Đọc ES-CO2-01 và cập nhật cache CO₂ |
| `temperatureHumiditySensorTask` | 1 | 2 | 4096 byte | Đọc RT-WS-N01-PE và cập nhật cache nhiệt/ẩm |
| `telemetryTask` | 0 | 1 | 8192 byte | Kết nối Wi-Fi, đồng bộ giờ, khởi tạo MQTT, lên lịch gửi và xử lý anomaly |

Các giá trị trên nằm trong [config.h](../include/config.h). ESP-IDF tính stack bằng **byte**. Hai task cảm biến dùng chung UART2 qua mutex nên mỗi thời điểm chỉ có một giao dịch Modbus. Wi-Fi và ESP-MQTT còn có task nội bộ của thư viện. `main.cpp` khởi tạo bus, tạo task và kiểm tra kết quả; getter và callback mạng không thực hiện giao dịch Modbus.

## API trong firmware

Include [SensorTask.h](../lib/SensorTask/SensorTask.h) và [TelemetryTask.h](../lib/TelemetryTask/TelemetryTask.h) tại nơi sử dụng.

| API | Kết quả / tác dụng |
| :--- | :--- |
| `getCO2()` | CO₂, ppm |
| `getTemperature()` | Nhiệt độ, °C |
| `getHundity()` | Độ ẩm tương đối, %RH; giữ nguyên tên theo prompt |
| `getHumidity()` | Alias đúng chính tả của `getHundity()` |
| `getSensorReadings()` | Snapshot đồng nhất của các giá trị, validity và thời điểm lấy mẫu |
| `getLabel()` | Luôn trả `0` trong bản mock hiện tại |
| `setAnomaly(bool)` | Cập nhật cờ từ task context; cạnh `false → true` yêu cầu gửi ngay |
| `getAnomaly()` | Giá trị cờ hiện tại |

Các getter đọc cache, không đợi cảm biến. Giá trị khởi tạo có thể là preset; chỉ dùng số đo khi `valid.co2` / `valid.th` là `true`. Khi lần poll mới nhất lỗi, giá trị tương ứng là `NAN`; telemetry mã hóa thành JSON `null`. Khi cần nhiều thông số cùng một lần lấy mẫu, dùng `getSensorReadings()` thay vì gọi riêng từng getter.

`getLabel()` chưa chạy suy luận và chưa có quy tắc tự đặt anomaly. Khi có model, thay phần mock, sau đó gọi `setAnomaly(...)` bằng kết quả quyết định của model từ một task. Không gọi API này trực tiếp từ ISR.

## Lịch gửi và mất kết nối

- Hai task cảm biến dùng hai instance ModbusMaster 2.0.1 để đọc holding registers (FC03), tạo khung RTU, kiểm tra CRC và lỗi giao dịch. `Modbus.h` chỉ giải mã giá trị thanh ghi. Mutex bao trọn khoảng nghỉ bus và giao dịch để hai task không ghi/đọc UART2 đồng thời.
- Mỗi task có chu kỳ poll mục tiêu 2 giây và timestamp riêng. ModbusMaster 2.0.1 có timeout phản hồi cố định 2000 ms, không có API thay đổi; `MIOT_MODBUS_TIMEOUT_MS` phản ánh giá trị đó cho kiểm tra độ mới dữ liệu. Task bỏ mốc đã lỡ, không chạy dồn để bù. Telemetry vẫn theo chu kỳ riêng 30 giây và đánh giá độ mới của CO₂, nhiệt/ẩm độc lập.
- Callback `idle()` nhường CPU lúc chờ phản hồi; callbacks trước/sau TX điều khiển DE/RE nếu được cấu hình. Mỗi giao dịch có khoảng nghỉ 20 ms trước khi gửi.
- Dependency được ghim đúng 2.0.1: phiên bản này báo số thanh ghi FC03 qua `available()` lệch một đơn vị, nên code kiểm tra `count - 1` để từ chối phản hồi thiếu thanh ghi nhiệt/ẩm. Phản hồi hỏng nhưng CRC hợp lệ với byte-count bằng 0 vẫn là hạn chế của thư viện (độ dài cũ có thể còn giữ); chưa bổ sung bộ phân tích RTU riêng để xử lý trường hợp đó.
- `setAnomaly(true)` khi cờ trước đó là `false` đánh thức TelemetryTask ngay. Gọi lặp `true` không tạo bão bản tin; gọi `false` rồi `true` để báo một đợt mới.
- Bản tin anomaly không dời mốc gửi định kỳ. “Ngay” là đánh thức task, không phải cam kết thời gian thực về việc server nhận gói tin.
- Khi offline, firmware giữ yêu cầu gửi còn chờ và gộp nhiều sự kiện thành một báo cáo; không lưu lịch sử mọi mẫu. Khi kết nối lại, gửi dữ liệu mới nhất. Xem chính xác ý nghĩa trường anomaly trong [MQTT_API.md](MQTT_API.md).

## Cấu trúc project

```text
include/
  netlist.h              GPIO RS485
  config.h               Baud, ID, chu kỳ, core, priority, stack
  credentials.example.h  Mẫu cấu hình kết nối để commit
  credentials.h          Cấu hình local, được .gitignore
lib/
  Co2SensorTask/         Task đọc ES-CO2-01
  TemperatureHumiditySensorTask/
                         Task đọc RT-WS-N01-PE
  SensorTask/            Bus, mutex, cache và giải mã dùng chung
  TelemetryTask/         TelemetryTask.h/.cpp + TelemetrySchedule.h + AnomalyState.h
src/main.cpp             Khởi tạo các task
readThisShit/            Yêu cầu và hướng dẫn hệ thống
```

## Cấu hình, build và nạp

1. Nếu chưa có, sao chép `include/credentials.example.h` thành `include/credentials.h`.
2. Điền `MIOT_WIFI_SSID`, `MIOT_WIFI_PASSWORD`, `MIOT_MQTT_URI` và tài khoản MQTT nếu broker yêu cầu. Không đưa thông tin thật vào file example hoặc commit `credentials.h`.
3. Kiểm tra chân trong `netlist.h`, ID/baud/thanh ghi trong `config.h`; đối chiếu [HARDWARE.md](HARDWARE.md) trước khi cấp nguồn.
4. Chạy từ thư mục gốc project:

```sh
pio run -e esp32-s3-devkitc-1
pio run -e esp32-s3-devkitc-1 -t upload
pio device monitor -b 115200
```

Dùng cổng **USB-to-UART** trên board cho nạp/console. Cấu hình build nhắm N16R8: Flash 16 MB QIO và PSRAM Octal. Task stack hiện là giá trị khởi đầu; cần đo mức sử dụng khi chạy phần cứng/model thật.

Console 115200 baud in một dòng sau mỗi lần poll: `[CO2] ... ppm` cho cảm biến CO₂ và `[TH] temperature: ... C, humidity: ... %` cho cảm biến nhiệt/ẩm. Khi giao dịch Modbus lỗi, task tương ứng in `read failed`.

Bản hiện tại dùng cấu hình lúc biên dịch, chưa có Web Portal, SoftAP cấu hình, NVS config, đổi ID Modbus qua web, MQTT command hoặc driver actuator. Những tính năng này thuộc thiết kế cũ trong ghi chú bàn giao, không phải điều kiện sử dụng bản theo `prompt.md`.
