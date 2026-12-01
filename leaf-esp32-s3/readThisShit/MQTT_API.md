# MQTT API — node cảm biến ESP32-S3

Hợp đồng này mô tả mã hiện tại trong [TelemetryTask.cpp](../lib/TelemetryTask/TelemetryTask.cpp), theo [prompt.md](prompt.md). Node phát telemetry và trạng thái; chưa subscribe lệnh điều khiển.

## Kết nối

Đặt URI, username/password trong `include/credentials.h` (mẫu: [credentials.example.h](../include/credentials.example.h)). Mặc định URI là `wss://mqtt.hungthinhcloud.freeddns.org:443`. Có thể dùng `mqtt://` / `ws://` cho LAN hoặc `mqtts://` cho TLS trực tiếp.

- ESP-MQTT dùng `esp_crt_bundle_attach` để xác minh chứng chỉ với các transport TLS; không có tùy chọn bỏ kiểm tra TLS.
- Node đồng bộ giờ qua `pool.ntp.org` / `time.google.com` trước khi bắt đầu WSS/MQTTS. Wi-Fi, DNS và SNTP cần hoạt động; nếu chưa có giờ hợp lệ, kết nối bảo mật sẽ chờ.
- Client ID: `miotGarden-<node_id>`. Node ID: `slave-<mac4>`, với bốn ký tự hex cuối của STA MAC; ví dụ `slave-a1b2`.
- Keepalive 60 giây; ESP-MQTT tự kết nối lại, khoảng thử lại 5 giây. Task ứng dụng thử Wi-Fi mỗi 10 giây khi chưa kết nối.

Tham khảo API thư viện: [Espressif ESP-MQTT, ESP-IDF 5.4.2](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32s3/api-reference/protocols/mqtt.html).

## Topic

`<base>` là `MIOT_MQTT_BASE_TOPIC`, mặc định `miotGarden`.

| Topic | Chiều | QoS | Retain | Ý nghĩa |
| :--- | :--- | :---: | :---: | :--- |
| `<base>/<node_id>/telemetry` | Node → broker | 1 | false | Mẫu đầu tiên sau kết nối, mỗi 30 giây và khi có anomaly mới |
| `<base>/<node_id>/status` | Node/broker → subscriber | 1 | true | Online khi kết nối; offline qua LWT |

QoS1 có thể giao lại cùng bản tin; phía nhận nên dùng cặp `node_id`/`seq` trong một phiên chạy để xử lý trùng. `seq` khởi động lại từ 0 khi node reboot, không phải định danh duy nhất qua mọi lần khởi động. Bản theo prompt này nâng telemetry lên QoS1 so với tài liệu cũ dùng QoS0; giữ tên topic và các trường cảm biến cũ.

## Telemetry

```json
{
  "node_id": "slave-a1b2",
  "seq": 42,
  "uptime_s": 215,
  "rssi": -58,
  "online": true,
  "label": 0,
  "anomaly": true,
  "anomaly_event": true,
  "connection": {
    "wifi": true,
    "mqtt": true
  },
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

| Trường | Kiểu | Ý nghĩa |
| :--- | :--- | :--- |
| `node_id` | string | ID suy ra từ MAC |
| `seq` | uint32 | Số thứ tự bản tin được chấp nhận vào hàng đợi MQTT kể từ boot |
| `uptime_s` | number | Số giây từ lúc khởi động, lấy từ `esp_timer_get_time()/1000000` |
| `rssi` | number | Cường độ tín hiệu Wi-Fi, dBm |
| `online`, `connection.wifi`, `connection.mqtt` | bool | Trạng thái tại thời điểm tạo telemetry; bình thường đều true vì chỉ gửi khi online |
| `label` | number | `getLabel()`, hiện luôn 0; chưa chạy model |
| `anomaly` | bool | Cờ hiện tại do `setAnomaly()` đặt |
| `anomaly_event` | bool | Có ít nhất một cạnh false → true đang chờ báo cáo |
| `sensors.co2_ppm` | number hoặc null | CO₂ ppm; khoảng kiểm tra 0–50000 |
| `sensors.temperature_c` | number hoặc null | Nhiệt độ °C; khoảng kiểm tra −40–125 |
| `sensors.humidity_rh` | number hoặc null | Độ ẩm %RH; khoảng kiểm tra 0–100 |
| `valid.co2`, `valid.th` | bool | Lần đọc mới nhất thành công, giá trị hợp lệ và mẫu chưa quá hạn |

CO₂ và nhiệt/ẩm có timestamp riêng, được kiểm tra độ mới độc lập. Mẫu quá hạn khi tuổi vượt `2 × MIOT_SENSOR_POLL_MS + 2 × MIOT_MODBUS_TIMEOUT_MS`, mặc định 8 giây (timeout ModbusMaster 2.0.1 là 2000 ms mỗi giao dịch). Giá trị không hợp lệ được mã hóa `null`, không phải `0` hoặc chuỗi `NaN`. Phía nhận phải đọc `valid` trước khi dùng số liệu.

## Anomaly và lịch gửi

`setAnomaly(true)` từ trạng thái false đánh thức task gửi ngay mẫu cache mới nhất. `true` liên tục không gây gửi liên tục. `setAnomaly(false)` đặt lại cờ để một cạnh true tiếp theo được tính là sự kiện mới; thao tác clear tự nó không yêu cầu gửi ngay.

Khi offline, các cạnh anomaly gộp thành một yêu cầu còn chờ. Nếu cờ đã clear trước lúc kết nối lại, telemetry có thể chứa `"anomaly":false,"anomaly_event":true`: sự kiện đã xảy ra, trạng thái hiện tại đã hết. Không có lịch sử giá trị tại thời điểm xảy ra sự kiện.

Mốc định kỳ 30 giây chạy độc lập từ lúc task bắt đầu; bản tin anomaly không lùi mốc đó. Kết nối/reconnect cũng gửi một snapshot đầu tiên nên có thể có hai bản tin gần nhau nếu sát mốc định kỳ. Nếu offline qua nhiều chu kỳ, chỉ giữ yêu cầu gửi mẫu mới nhất.

ESP-MQTT nhận gói vào outbox RAM giới hạn 8192 byte và gửi QoS1; enqueue thành công không đồng nghĩa broker đã nhận. Thư viện retry các gói chưa ACK, có thể giao trùng. Dữ liệu chờ không bền qua mất điện/reboot; không coi đây là cơ chế lưu trữ lịch sử hay báo động đảm bảo giao nhận.

## Status và LWT

Khi kết nối MQTT, node phát retained status:

```json
{"node_id":"slave-a1b2","online":true,"ip":"192.168.1.45","fw":"0.1.0"}
```

LWT đăng ký trước khi kết nối; broker phát khi phát hiện node mất kết nối bất thường:

```json
{"node_id":"slave-a1b2","online":false}
```

Keepalive là 60 giây, không phải cam kết LWT luôn xuất hiện đúng trong 60 giây. Dashboard nên subscribe cả `/status` để biết offline; node không thể tự gửi telemetry qua đường mạng đã mất.

## Thông tin broker từ bàn giao cũ

Ghi chú bàn giao mô tả `mosquitto_public` trên `hungthinhcloud`, TCP 1883 và WebSocket 9001 phía sau Nginx Proxy Manager/TLS 443. Từng có ghi chú thiếu listener WebSocket, rồi checklist cũ đánh dấu đã sửa. Đợt triển khai firmware này chưa xác minh lại server và không thay đổi cấu hình server; không xem những ghi chú đó là kết quả kiểm tra hiện tại.

Nếu TCP hoạt động nhưng WSS trả 502, người quản trị kiểm tra listener `9001` với `protocol websockets` và upstream proxy; giữ listener 1883 cho các dịch vụ đang dùng. Cần thử pub/sub thật để xác nhận trước khi nghiệm thu.
