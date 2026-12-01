# Phần cứng và đưa hệ thống vào hoạt động

Phần mềm hiện tại chạy trên **ESP32-S3 N16R8**, đọc ES-CO2-01 và RT-WS-N01-PE chung một bus RS485. Xem [SYSTEM.md](SYSTEM.md) để cấu hình và nạp firmware.

## Linh kiện và nguồn

| Linh kiện | Số lượng | Ghi chú |
| :--- | :---: | :--- |
| ESP32-S3 N16R8 trên board DevKitC-1 tương thích | 1 | 16 MB Flash QIO, 8 MB PSRAM Octal |
| ES-CO2-01 | 1 | CO₂, RS485 Modbus RTU; nguồn theo tài liệu bàn giao 10–30 V DC |
| RT-WS-N01-PE | 1 | Nhiệt độ/độ ẩm, RS485 Modbus RTU; nguồn theo tài liệu bàn giao 5–30 V DC |
| RS485-to-TTL hỗ trợ logic 3,3 V | 1 | Auto-direction hoặc loại có DE/RE |
| Adapter 12 V / 1 A | 1 | Cấp cảm biến và đầu vào buck |
| MP2307DN Mini 360 | 1 | Chỉnh đầu ra 5 V trước khi nối ESP32 |
| Dây xoắn đôi, terminal, đồng hồ đo | Theo nhu cầu | Điện trở kết thúc bus nếu bố trí đường truyền yêu cầu |

**Đo và chỉnh Mini 360 xuống `5,00 V ± 0,05 V` khi chưa nối ESP32.** Chỉ nối nguồn 12 V vào IN+/IN− của buck, đo OUT+/OUT−, chỉnh biến trở, rồi ngắt nguồn trước khi đấu mạch. Không đưa 12 V vào chân 5V hoặc 3V3 của ESP32. Khi dùng USB để thử, tránh cấp đồng thời USB và nguồn ngoài nếu board không có mạch phân phối nguồn phù hợp.

## Sơ đồ nối dây

```mermaid
flowchart LR
    PSU["Nguồn 12 V"] --> BUCK["Mini 360<br/>Đã chỉnh 5,00 V"]
    BUCK -->|"5 V → VIN/5V"| ESP["ESP32-S3 N16R8"]
    PSU -->|"12 V"| CO2["ES-CO2-01 · ID 1"]
    PSU -->|"12 V"| TH["RT-WS-N01-PE · ID 2"]
    ESP -->|"3V3 → VCC"| RS["RS485 ↔ TTL<br/>Hỗ trợ 3,3 V"]
    ESP -->|"GPIO17 TX → DI"| RS
    RS -->|"RO → GPIO16 RX"| ESP
    ESP -.->|"GPIO4 → DE/RE nếu cần"| RS
    RS <-->|"A với A, B với B"| CO2
    CO2 <-->|"Bus nối tiếp dọc tuyến"| TH
    GND["GND chung: PSU, buck,<br/>ESP32, RS485, cảm biến"] --- ESP
    GND --- RS
    GND --- CO2
    GND --- TH
```

| ESP32 | Kết nối | Cấu hình |
| :--- | :--- | :--- |
| `5V/VIN` | Buck OUT+ đã đo đúng 5 V | Không nối 12 V trực tiếp |
| `3V3` | VCC module RS485 tương thích 3,3 V | Xác nhận module hoạt động được ở mức này |
| `GND` | GND chung toàn hệ thống | Buck OUT−, PSU−, cảm biến, module |
| `GPIO17` | Đầu vào TTL của transceiver, thường là `DI` | UART2 TX |
| `GPIO16` | Đầu ra TTL của transceiver, thường là `RO` | UART2 RX |
| `GPIO4` tùy chọn | DE và /RE nối chung | Đặt `MIOT_RS485_DE_PIN` thành `4`; mặc định `-1` cho auto-direction |

Với module ghi TXD/RXD thay vì DI/RO, kiểm tra hướng tín hiệu trong sơ đồ module: **TX của ESP32 phải vào đầu nhận TTL của module; RX nhận từ đầu phát TTL của module**. Không suy ra hướng chỉ bằng tên nhãn. Kiểm tra màu dây cảm biến theo tài liệu của đúng lô hàng, không dựa riêng vào màu trong sơ đồ cũ.

Giữ GPIO35–37 cho Octal PSRAM. Cấu hình hiện tại không dùng LED GPIO2 hoặc nút BOOT cho chức năng ứng dụng; BOOT vẫn phục vụ chế độ nạp của board. Console dùng UART0 qua cầu USB-to-UART, 115200 baud.

## Chuẩn bị địa chỉ Modbus

Mặc định firmware: `4800 baud`, `8N1`, CO₂ ID `1`, nhiệt/ẩm ID `2`. CO₂ đọc holding register `0x0002`; một số biến thể dùng `0x0000`, chỉnh `MIOT_CO2_REGISTER` nếu datasheet/lần thử thực tế yêu cầu. RT-WS-N01-PE đọc hai thanh ghi từ `0x0000`: độ ẩm trước, nhiệt độ signed sau, chia 10.

Hai cảm biến có thể cùng xuất xưởng với ID `1`; cần đặt ID khác nhau **trước khi ghép chung bus**:

1. Dùng USB-RS485 và phần mềm cấu hình của hãng hoặc công cụ Modbus phù hợp, chỉ nối một cảm biến mỗi lần.
2. Đặt RT-WS-N01-PE thành ID `2`, giữ CO₂ ID `1`, cùng baud 4800; xác nhận từng thiết bị phản hồi ở ID mới.
3. Ghi địa chỉ theo tài liệu đúng model/lô hàng. Ghi chú cũ đề cập FC06/thanh ghi `0x07D0`; phải xác minh bằng datasheet trước khi ghi, không coi đây là thao tác phổ quát.
4. Ngắt nguồn rồi ghép A/B và GND chung. Firmware hiện chỉ đọc FC03, chưa có scanner hoặc chức năng đổi ID.

## Checklist kiểm tra trên bàn

- [ ] Đo buck 5 V trước khi nối ESP32; xác nhận nguồn và logic module RS485.
- [ ] Xác nhận hai cảm biến có ID riêng, cùng baud, và đọc được riêng lẻ bằng công cụ Modbus.
- [ ] Điền credentials local, build và nạp theo [SYSTEM.md](SYSTEM.md).
- [ ] Mở serial 115200, kiểm tra khởi tạo task và kết nối Wi-Fi/MQTT.
- [ ] Subscribe `miotGarden/#` trong MQTTX hoặc client tương đương; xác nhận `/status` online và `/telemetry` mỗi 30 giây.
- [ ] Xác nhận CO₂/nhiệt/ẩm thay đổi hợp lý; kiểm tra `valid` thay vì chỉ đọc số.
- [ ] Rút một cảm biến: trường dữ liệu tương ứng phải thành `null`, validity `false`, node tiếp tục chạy.
- [ ] Từ task thử nghiệm, gọi `setAnomaly(true)`: telemetry đến sớm; gọi lại `true` không phát liên tục. Đặt `false` rồi `true` để thử đợt mới.
- [ ] Tắt mạng, phát anomaly, nối lại: có bản tin còn chờ; không phát lại toàn bộ lịch sử mẫu.
- [ ] Ngắt điện node và quan sát retained `/status` offline do LWT sau khi broker phát hiện mất kết nối; không giả định thời gian phát hiện đúng 60 giây.

Các bước trên là kiểm tra cần thực hiện trên phần cứng; build/host test không thay thế xác nhận nguồn, giao tiếp cảm biến hoặc kết nối broker thật.

## Tài liệu phần cứng tham khảo

- [ES-CO2-01](https://epcb.vn/products/cam-bien-do-nong-do-khi-co2-es-co2-01)
- [RT-WS-N01-PE](https://hshop.vn/cam-bien-do-am-nhiet-do-sht40-sht40-pe-rs485-temperature-humidity-sensor)
- [Module RS485-to-TTL](https://www.thegioiic.com/mach-chuyen-doi-rs485-to-ttl-3-3-5vdc)
- [MP2307DN Mini 360](https://www.thegioiic.com/mp2307dn-mini-360-mach-giam-ap-3a)
- [Espressif ESP32-S3-DevKitC-1](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32s3/esp32-s3-devkitc-1/user_guide_v1.0.html)
