# Kịch bản thuyết trình dự án miotGarden (CO3053 - HK261)

Tài liệu gợi ý nội dung chi tiết cho **13 slides** trình bày đồ án **Hệ thống giám sát vườn thông minh (`miotGarden`)**, tổng hợp từ báo cáo kỹ thuật (`latex/`) và hiện thực mã nguồn mới nhất trong repository (`leaf-esp32-s3/`, `tinyml/`, `screen/`, `collector/`, `web/`).

---

## Phần 1: Tổng quan dự án (3 Slides)

### Slide 1: Bối cảnh & Mục tiêu dự án
- **Ý chính (Bullet points):**
  - Nông nghiệp đô thị & nhà kính quy mô nhỏ đòi hỏi giám sát liên tục nhiều chỉ số vi khí hậu ($CO_2$, nhiệt độ không khí, độ ẩm tương đối).
  - Hệ thống hẹn giờ cố định truyền thống thiếu phản hồi theo trạng thái sinh lý thực tế, dễ gây lãng phí nước/năng lượng và ảnh hưởng cây trồng (hoa đồng tiền Gerbera).
  - **Mục tiêu kỹ thuật cốt lõi:**
    - Thu thập đa thông số ($CO_2$ NDIR, nhiệt độ $^\circ\text{C}$, độ ẩm $\%$) ổn định qua bus RS485 Modbus RTU.
    - Tích hợp mô hình học máy nhúng (**TinyML**) chạy trực tiếp tại biên để cảnh báo sớm 5 trạng thái vi khí hậu (`0`–`4`).
    - Truyền thông tin cậy qua **MQTT**, trực quan hóa song song trên **ESP-Dashboard (LVGL 9)** và **Web Dashboard** công khai.
- **Ghi chú thuyết trình (Speaker Notes):**
  - Mở đầu bằng vấn đề thực tế: người trồng hoa/vườn đô thị thường chỉ đặt lịch cố định chứ không biết thời điểm cây bị sốc nhiệt, đóng khí khổng hay dư thừa/thiếu $CO_2$.
  - Nhấn mạnh 3 trụ cột giá trị của `miotGarden`: *Đo chính xác (RS485 công nghiệp)* — *Dự báo sớm tại biên (TinyML)* — *Giám sát đa kênh thời gian thực (CYD + Cloud Web)*.
- **Gợi ý minh họa (Visual/Layout):**
  - Chia 2 cột: bên trái đặt hình minh họa nhà kính/vườn đô thị + 3 vấn đề tồn đọng; bên phải đặt 3 biểu tượng mục tiêu (Sensing · TinyML Edge · Real-time Monitoring).

---

### Slide 2: Phạm vi thực hiện & Yêu cầu hệ thống
- **Ý chính (Bullet points):**
  - **Không gian thử nghiệm:** Mô hình nhà kính / chậu cây thí nghiệm trong nhà sử dụng nguồn $12\text{ V DC}$ kết hợp hạ áp DC-DC cách ly.
  - **Thông số & cảm biến công nghiệp:**
    - `ES-CO2-01` (NDIR hồng ngoại không tán xạ, dải $0\text{–}50{,}000\text{ ppm}$, RS485 Modbus).
    - `RT-WS-N01-PE` tích hợp IC `SHT40` (nhiệt độ $-40\text{–}125^\circ\text{C}$, độ ẩm $0\text{–}100\%$, RS485 Modbus).
  - **Đặc tả chức năng (FR-01 → FR-03):**
    - `FR-01`: Đọc định kỳ các thông số vi khí hậu và kiểm tra tính hợp lệ (`valid_co2`, `valid_th`).
    - `FR-02`: Đóng gói JSON gửi qua MQTT Broker, giám sát sống/chết bằng cơ chế LWT (`status`).
    - `FR-03`: Hiển thị đồ thị, đồng hồ đo tại chỗ (LVGL CYD) và giám sát từ xa, xuất CSV/JSON (Web Dashboard).
- **Ghi chú thuyết trình (Speaker Notes):**
  - Làm rõ phạm vi đồ án tập trung vào **giám sát, phát hiện bất thường và cảnh báo**; chưa mở rộng điều khiển cơ cấu chấp hành (van tưới/quạt) hay thẻ nhớ offline (đặt ở hướng phát triển).
  - Giải thích lý do chọn cảm biến RS485 thay vì I2C/Analog rời: chống nhiễu công nghiệp tốt hơn và dễ mở rộng nhiều Slave ID trên cùng 1 cặp dây.
- **Gợi ý minh họa (Visual/Layout):**
  - Bảng tóm tắt 3 yêu cầu `FR-01`, `FR-02`, `FR-03` kèm ảnh chụp/icon 2 cảm biến và khối nguồn 12V→5V/3.3V.

---

### Slide 3: Kiến trúc tổng thể hệ thống
- **Ý chính (Bullet points):**
  - Mô hình phân tán 3 phân hệ giao tiếp qua **Cloud MQTT Broker**:
    1. **Sensor Node Slave (`leaf-esp32-s3/`):** ESP32-S3 đọc cảm biến qua MAX485/SP3485, chạy TinyML, phát telemetry (`30s`/lần hoặc ngay khi có sự kiện bất thường) lên `miotGarden/<node_id>/telemetry`.
    2. **Cloud Backend & Broker:** MQTT Broker (`mosquitto`) kết hợp `collector` Python ghi dữ liệu vào **SQLite WAL**, phục vụ REST API chỉ đọc qua **FastAPI**.
    3. **Kênh hiển thị kép (Dual Display):** Màn hình cục bộ **ESP32-3248S035R (CYD + LVGL 9)** và **Web Frontend (React + ECharts)** tại `miotgarden.hungthinhcloud.freeddns.org`.
- **Ghi chú thuyết trình (Speaker Notes):**
  - Đi theo luồng dữ liệu từ trái sang phải: Cảm biến vật lý → UART2/RS485 → ESP32-S3 (FreeRTOS + TinyML) → Wi-Fi/MQTT (TLS/LWT) → Cloud Server (Collector + SQLite WAL + FastAPI) → Người dùng (Màn hình CYD & Trình duyệt).
  - Nhấn mạnh ưu điểm kiến trúc Pub/Sub: Sensor Node và trạm hiển thị hoàn toàn tách rời, dễ gắn thêm nhiều trạm `slave-xxxx` mới mà không đổi kiến trúc.
- **Gợi ý minh họa (Visual/Layout):**
  - Vẽ lại sơ đồ khối từ Hình 2.1 trong `latex/content/chapter2_hardware.tex` nhưng cập nhật thêm khối `Python Collector → SQLite WAL → FastAPI + React Web` ở tầng Cloud Server.

---

## Phần 2: Thiết lập phần mềm — Software Setup (7 Slides)

### Slide 4: Tech Stack tổng thể hệ thống
- **Ý chính (Bullet points):**
  - **Firmware & Edge AI:** C/C++17 trên PlatformIO (Arduino + ESP-IDF MQTT), FreeRTOS đa nhân, `ModbusMaster`, `cJSON`, `spaziochirale/Chirale_TensorFlowLite`.
  - **ESP-Dashboard (CYD):** `LVGL 9`, `TFT_eSPI` (SPI $40\text{ MHz}$), FreeRTOS Queue tách luồng mạng và đồ họa.
  - **Cloud Data & Backend:** Python 3.12, `paho-mqtt`, SQLite ở chế độ `WAL`, FastAPI (`PRAGMA query_only = ON`), Uvicorn.
  - **Web Frontend & Hạ tầng:** React 18, TypeScript, Vite, TanStack Query, Apache ECharts, `react-grid-layout`, Docker multi-stage + Nginx Proxy Manager (HTTPS).
- **Ghi chú thuyết trình (Speaker Notes):**
  - Giới thiệu bức tranh công nghệ xuyên suốt từ tầng nhúng (C++ / FreeRTOS) đến tầng web (Python / TypeScript), cho thấy tính đồng bộ của hợp đồng dữ liệu JSON/MQTT từ phần cứng lên tới UI.
- **Gợi ý minh họa (Visual/Layout):**
  - Sơ đồ xếp lớp 4 tầng (Hardware/Firmware Layer → TinyML Edge Layer → Broker & Data Layer → Presentation/HMI Layer) kèm logo công nghệ gọn gàng.

---

### Slide 5: Firmware ESP32-S3 Node Slave (`leaf-esp32-s3/`)
- **Ý chính (Bullet points):**
  - **Tổ chức FreeRTOS đa tác vụ (`src/main.cpp`, `lib/`):**
    - Tác vụ cảm biến polling bus RS485 (`Co2SensorTask`, `TemperatureHumiditySensorTask`) dùng `ModbusMaster` + Mutex bảo vệ bus.
    - `TelemetryTask` (`MIOT_TELEMETRY_TASK_STACK_BYTES = 12288`): quản lý Wi-Fi, đồng bộ SNTP UTC, kết nối MQTT kèm **LWT** (`online: false`).
  - **Tiền xử lý chuỗi thời gian cho AI (`GerberaHistory.h`):**
    - Bộ đệm vòng **32 mẫu** (bước lưu `10s`, cửa sổ `5 phút`) để tính độ biến thiên `dCO2_5m`, `dT_5m`, `dRH_5m`.
    - Hàm `isDaytimeUtc()` xác định ban ngày ($06:00\text{–}18:00$ UTC+7) phục vụ suy luận theo chu kỳ quang hợp.
  - **Cơ chế phát tin thông minh:** Định kỳ mỗi $30\text{s}$ và kích hoạt ngay lập tức khi có cạnh lên bất thường (`AnomalyState` + `xTaskNotifyGive`, gắn cờ `anomaly_event: true`).
  - **Kiểm thử logic host (`test/host_checks.cpp`):** Kiểm tra giải mã Modbus, deadline lịch gửi, chốt trạng thái `AnomalyState`, và cửa sổ 5 phút `GerberaHistory`.
- **Ghi chú thuyết trình (Speaker Notes):**
  - Nhấn mạnh chi tiết kỹ thuật mới cập nhật trong commit `3075b7f`: tăng stack TelemetryTask lên `12 kB` để gánh bộ thông dịch TFLite Micro, và lưu lịch sử 5 phút ngay trên RAM để AI hiểu được xu hướng biến đổi chứ không chỉ nhìn giá trị tức thời.
- **Gợi ý minh họa (Visual/Layout):**
  - Sơ đồ luồng `SensorTask -> GerberaHistory (32 pts) -> runMlInferenceStep() -> setLabel(0..4) / setAnomaly(bool) -> MQTT Telemetry JSON`.

---

### Slide 6: Mô hình TinyML phân loại 5 nhãn tại biên (`tinyml/`)
- **Ý chính (Bullet points):**
  - **Dữ liệu & Huấn luyện (`dataset_builder.py`, `train_gerbera_tinyml.py`):** Kết hợp `greenhouse_dataset_cc.csv` (70%) + thời tiết TP.HCM Open-Meteo 2024 (30%), tổng **45,637 mẫu** (Train 31,945 / Test 13,692), dự báo sớm ở $t + 15\text{ phút}$.
  - **8 đặc trưng đầu vào chuẩn hóa `StandardScaler`:** `co2_ppm`, `temp_c`, `rh_pct`, `vpd_kpa` (áp suất hơi bão hòa thiếu hụt), `co2_diff_5m`, `temp_diff_5m`, `rh_diff_5m`, `is_daytime`.
  - **Kiến trúc & Hiệu năng huấn luyện (`training_metrics.json`):** MLP `8 → 192 → 128 → 64 → 32 → 5` (BatchNorm + Softmax); **Train Acc = 93.95%**, **Test Acc = 93.29%** (gap `0.66%`); model INT8 `43.08 kB`, Tensor Arena `32 kB`, thời gian suy luận ước lượng ~`8.2 ms`.
  - **5 nhãn đầu ra (`label` 0..4) & `anomaly` boolean:**
    - `0` (`OPTIMAL` — `anomaly=false`): Vi khí hậu và $CO_2$ an toàn.
    - `1` (`STOMATAL_CLOSURE` — `anomaly=true`): Sốc nhiệt / khô ($T > 30^\circ\text{C}$ hoặc $VPD > 1.6\text{ kPa}$).
    - `2` (`FUNGAL_RISK` — `anomaly=true`): Ẩm bão hòa / nguy cơ nấm ($RH > 88\%$ hoặc $VPD < 0.4\text{ kPa}$).
    - `3` (`CO2_STARVATION` — `anomaly=true`): Thiếu $CO_2$ ban ngày ($CO_2 < 350\text{ ppm}$).
    - `4` (`CO2_EXCESS` — `anomaly=true`): Dư thừa $CO_2$ (Ngày $> 1500\text{ ppm}$ / Đêm $> 800\text{ ppm}$).
- **Ghi chú thuyết trình (Speaker Notes):**
  - **Lưu ý đối chiếu với `/latex`:** Bản báo cáo viết trước đó mô tả bản nháp 4 lớp / 5 đặc trưng; slide cần trình bày đúng mô hình **5 lớp / 8 đặc trưng** hiện tại (có thêm **VPD** — chỉ số sinh lý cốt lõi cho cây hoa đồng tiền — và cờ ngày/đêm).
  - Giải thích tại sao tính $VPD$: cùng một độ ẩm nhưng nhiệt độ khác nhau thì tốc độ thoát hơi nước và đóng mở khí khổng của cây hoàn toàn khác nhau.
- **Gợi ý minh họa (Visual/Layout):**
  - Biểu đồ kiến trúc MLP + bảng 5 nhãn (`0..4`) mã màu rõ ràng (Xanh lá `OPTIMAL`, Đỏ `STOMATAL_CLOSURE`/`CO2_EXCESS`, Xanh dương `FUNGAL_RISK`, Vàng `CO2_STARVATION`).

---

### Slide 7: ESP-Dashboard trên màn hình CYD (`screen/`)
- **Ý chính (Bullet points):**
  - **Phần cứng & Driver (`display_hal.cpp`):** Bo mạch `ESP32-3248S035R` tích hợp LCD TFT 3.5" (`480×320`, `ST7796` qua SPI $40\text{ MHz}$) sử dụng `TFT_eSPI` + `LVGL 9`.
  - **Thu nhận dữ liệu không nghẽn (`mqtt_receiver.cpp`):** Subscribe các chủ đề MQTT từ Broker, parse JSON không cấp phát động tràn heap (`no-alloc parser`), đẩy gói tin qua `QueueHandle_t` (`MQTT_QUEUE_LEN = 16`) sang tác vụ đồ họa.
  - **Bố cục giao diện 5 màu bo góc 20 px (`ui.c`):**
    - Nửa trên: Biểu đồ đường nhiệt độ trượt **90 giây** (`lv_chart`, chiếm 3/5), đồng hồ cung đo độ ẩm (`lv_arc`, 1/5) và đồng hồ $CO_2$ đổi màu theo ngưỡng (1/5).
    - Nửa dưới: Khung nhật ký vòng hiển thị **5 cảnh báo mới nhất** từ TinyML và cảm biến kèm thông tin chẩn đoán kết nối Wi-Fi/MQTT.
- **Ghi chú thuyết trình (Speaker Notes):**
  - Nhấn mạnh vai trò của màn hình CYD như "bảng đồng hồ tại vườn" giúp kỹ thuật viên/người trồng xem ngay mà không cần mở điện thoại hay máy tính.
  - Nêu bật giải pháp tách nhân/tách queue giữa MQTT và LVGL giúp giao diện không bị giật/treo khi Wi-Fi rớt mạng hoặc reconnect.
- **Gợi ý minh họa (Visual/Layout):**
  - Ảnh chụp thực tế màn hình CYD hoặc mockup bố cục $480\times320$ chia 2 nửa (trên: Line Chart + 2 Arc Gauges; dưới: Alert Log 5 dòng).

---

### Slide 8: Thu thập dữ liệu & Backend FastAPI (`collector/` & `web/backend/`)
- **Ý chính (Bullet points):**
  - **Collector Service (`collector/`):** Lắng nghe `miotGarden/+/telemetry` & `status` (QoS 1), chuẩn hóa `label` (`TelemetryLabel` `0..4`) và boolean `anomaly`, lưu bền vững vào SQLite bật chế độ `WAL` (`ix_telemetry_node_time`).
  - **FastAPI Chỉ đọc (`web/backend/`):**
    - Mở SQLite với `PRAGMA query_only = ON` — bảo đảm cổng web công khai không thể ghi/xóa dữ liệu lịch sử.
    - Xử lý an toàn trường hợp DB trống hoặc chưa có bảng (không trả HTTP 500).
  - **Hệ thống API & Xuất dữ liệu:**
    - Endpoints: `/api/health`, `/api/overview`, `/api/stations`, `/api/stations/{id}`, `/api/stations/{id}/telemetry` (downsample mượt), `/api/stations/{id}/status`, `/api/alerts`, `/api/stations/{id}/export` (`CSV`/`JSON`).
    - Đồng bộ chuẩn hóa `TelemetryLabel` (`OPTIMAL`..`CO2_EXCESS`), `label_name`, boolean `anomaly` và phân loại cảnh báo chi tiết theo mã `1..4`.
- **Ghi chú thuyết trình (Speaker Notes):**
  - Giải thích tại sao chọn SQLite WAL + FastAPI tách riêng với Collector container: gọn nhẹ trên VPS cá nhân, đọc/ghi đồng thời không khóa DB, và `query_only = ON` đảm bảo an toàn tuyệt đối cho web public không cần đăng nhập.
- **Gợi ý minh họa (Visual/Layout):**
  - Sơ đồ kiến trúc dữ liệu: `MQTT Broker → Collector Container (RW) → Volume /data/telemetry.db (WAL) ← FastAPI Web Container (PRAGMA query_only=ON)`.

---

### Slide 9: Web Frontend Dashboard (`web/frontend/`)
- **Ý chính (Bullet points):**
  - **Trải nghiệm hiện đại tại `https://miotgarden.hungthinhcloud.freeddns.org`:**
    - Phong cách Glassmorphism xanh đơn sắc dịu mắt (*Dark / Light / Auto*), tránh chớp giao diện lúc tải trang bằng `theme-init.js`.
    - Song ngữ hoàn chỉnh **Tiếng Việt / Tiếng Anh** (`translations.json`).
  - **Các màn hình chính (`/`, `/home`, `/station`, `/station/:id`, `/settings`, `/about`, `/help`):**
    - `/home`: Lưới widget kéo-thả & co giãn (`react-grid-layout`), biểu đồ đa trục ECharts ($CO_2$, Nhiệt độ, Độ ẩm), **TinyML Anomaly Detection widget** (nhãn `0..4`, `anomaly: true/false`, phân bố mẫu gần đây) và nhật ký cảnh báo.
    - `/station` & `/station/:id`: Lọc/tìm kiếm/sắp xếp trạm, bảng lịch sử, thống kê min/avg/max 24h, kết quả TinyML từng trạm và nút tải **CSV / JSON** (không có Edit/Delete).
  - **Local-first Privacy:** Mọi tùy chọn bố cục, ngôn ngữ, theme và ngưỡng cảnh báo tự định nghĩa được lưu 100% ở `localStorage` của trình duyệt người dùng.
- **Ghi chú thuyết trình (Speaker Notes):**
  - Có thể mở live trên trình duyệt hoặc chèn ảnh chụp trang `/home` và `/station/:id` ở cả chế độ Sáng/Tối.
  - Nhấn mạnh tính chất *Public Read-Only Portal* + *TinyML Visibility*: người dùng vừa xem được dữ liệu thô, vừa thấy được AI đang kết luận cây ở trạng thái nào (`0` đến `4`).
- **Gợi ý minh họa (Visual/Layout):**
  - Screenshot trang `/home` (hiển thị KPI cards + ECharts + TinyML Anomaly Detection widget) và `/station/:id` đặt cạnh nhau.

---

### Slide 10: Tổ chức Git Repository & Quy trình triển khai
- **Ý chính (Bullet points):**
  - **Cấu trúc Monorepo (`https://github.com/dkh01nguyen/htn-hk261`):**
    - `leaf-esp32-s3/`: Firmware ESP32-S3 Sensor Node (PlatformIO + C++).
    - `tinyml/`: Script dataset, huấn luyện Keras/TFLite, weights & config chuẩn hóa.
    - `screen/`: Firmware màn hình hiển thị CYD (LVGL 9).
    - `web/` (+ `collector/` trên nhánh `deploy`): Backend FastAPI, Frontend React, Dockerfile & tài liệu kiểm thử (`AGENTS.md`, `CHECKLIST.md`, `CHANGELOG.md`).
    - `latex/` & `presentation/`: Báo cáo khoa học PDF/LaTeX và slide thuyết trình.
  - **Quy trình nhánh & CI/Triển khai:**
    - Phát triển theo module trên nhánh `main` (commit theo chuẩn `[TOPIC] - [DESCRIPTION]`), tích hợp vào nhánh `deploy` trên server `hungthinhcloud`.
    - Đóng gói Docker multi-stage (`node:22-alpine` build tĩnh → `python:3.12-slim` chạy Uvicorn), public HTTPS qua Nginx Proxy Manager + SSL wildcard.
- **Ghi chú thuyết trình (Speaker Notes):**
  - Giải thích cách phân chia thư mục rõ ràng giúp 4 thành viên làm song song (nhóm phần cứng/firmware, nhóm TinyML, nhóm Web/Cloud, nhóm báo cáo/slide) mà ít xung đột code.
  - Nhắc nhẹ về việc quản lý bảo mật: không commit `credentials.h`, mật khẩu MQTT hay file `.db` dữ liệu nhạy cảm lên Git (`.gitignore` whitelist).
- **Gợi ý minh họa (Visual/Layout):**
  - Cây thư mục repo gọn bên trái + sơ đồ nhánh `main → deploy → Docker Compose (collector + web) → NPM HTTPS` bên phải.

---

## Phần 3: Demo (3 Slides — *Lưu ý: Dữ liệu kết quả hiện là Placeholder tạm thời*)

> [!IMPORTANT]
> **Ghi chú biên soạn:** Các số liệu đo lường thực nghiệm trong Chương 4 của `/latex` hiện còn đang hoàn thiện (`[...]`). Các nội dung ở Slide 12 và Slide 13 dưới đây sử dụng **placeholder tạm thời** dựa trên kết quả mô hình TinyML và hệ thống phần mềm hiện có — cần thay thế bằng số đo thực tế trước buổi bảo vệ chính thức.

### Slide 11: Thiết lập kịch bản Demo
- **Ý chính (Bullet points):**
  - **Mô hình phần cứng Demo trực tiếp:**
    - 01 Node cảm biến `ESP32-S3` kết nối cảm biến `ES-CO2-01` & `RT-WS-N01-PE` qua RS485 Modbus (cấp nguồn ổn định).
    - 01 Trạm hiển thị `ESP32-3248S035R (CYD)` nhận dữ liệu qua Wi-Fi/MQTT Broker.
    - Trình duyệt mở song song Cloud Web Dashboard (`https://miotgarden.hungthinhcloud.freeddns.org`).
  - **3 kịch bản trình diễn dự kiến:**
    1. **Hoạt động bình thường (`label = 0 / OPTIMAL`, `anomaly = false`):** Quan sát chu kỳ gửi telemetry $30\text{s}$ đồng bộ giữa Serial Monitor, CYD và Web Dashboard.
    2. **Kích hoạt tăng $CO_2$ / thay đổi nhiệt ẩm giả lập (`label = 1..4`, `anomaly = true`):** Thổi khí/tác động nhiệt để kích hoạt gói tin `anomaly_event = true` tức thời.
    3. **Kiểm tra LWT & Xuất dữ liệu:** Ngắt nguồn tạm thời kiểm chứng trạng thái `Offline` tự động và tải file `CSV/JSON` phân tích hậu kiểm.
- **Ghi chú thuyết trình (Speaker Notes):**
  - Nêu rõ cấu hình mạng demo (Wi-Fi router + MQTT Broker trên `hungthinhcloud`) để giảng viên thấy hệ thống chạy end-to-end thật chứ không phải dữ liệu giả lập.
- **Gợi ý minh họa (Visual/Layout):**
  - Ảnh chụp bàn demo phần cứng thực tế (ESP32-S3 + cảm biến + màn hình CYD đặt cạnh nhau) và sơ đồ 3 bước demo.

---

### Slide 12: Kết quả Demo & Đánh giá ban đầu *(Placeholder tạm thời)*
- **Ý chính (Bullet points):**
  - **Hiệu năng mô hình TinyML (số liệu huấn luyện/lượng tử hóa trên `/tinyml`):**
    - Độ chính xác: Train `93.95%`, Test `93.29%`; F1 nổi bật ở `FUNGAL_RISK` (`0.976`) và `STOMATAL_CLOSURE` (`0.935`).
    - Tài nguyên nhúng: Model ~`43.08 kB` Flash, `32 kB` Arena SRAM, độ trễ suy luận ước lượng ~`8.2 ms`.
  - **Kết quả truyền thông & hiển thị *(Placeholder — chờ đo đạc đầy đủ từ hiện trường)*:**
    - Độ trễ RTT MQTT (Line-of-Sight / qua tường): `[Placeholder: ~XX ms, tỉ lệ mất gói < X%]`.
    - Thời gian phản ứng cảnh báo tức thời so với ngưỡng cứng: `[Placeholder: nhanh hơn ~XX giây]`.
    - Giao diện CYD & Web: Đạt `[Placeholder: XX FPS]` trên CYD; đồng bộ dữ liệu & nhãn `label` `0..4` qua FastAPI/React trong `[Placeholder: < XXX ms]`.
- **Ghi chú thuyết trình (Speaker Notes):**
  - **Lưu ý khi làm slide:** Chỉ đưa các con số đã có thật (`93.29%` Test Acc, `43.08 kB`, chụp màn hình Web Dashboard live & file CSV export thật); phần bảng RTT / đo kiểm đối chuẩn cảm biến để nhãn rõ `[Đang cập nhật số liệu thực nghiệm]` hoặc chèn screenshot thực tế lúc chạy thử để tránh nói quá số liệu chưa đo.
- **Gợi ý minh họa (Visual/Layout):**
  - Ma trận nhầm lẫn / biểu đồ cột F1-score 5 lớp TinyML bên trái + ảnh chụp màn hình Web Dashboard & CYD đang hiển thị live telemetry bên phải.

---

### Slide 13: Kết luận & Hướng phát triển *(Placeholder tạm thời)*
- **Ý chính (Bullet points):**
  - **Mức độ hoàn thành *(Placeholder tổng hợp)*:**
    - Hoàn thiện hệ thống giám sát vi khí hậu end-to-end từ phần cứng Modbus RS485, TinyML 5 nhãn trên ESP32-S3, MQTT + SQLite Collector đến Dual Dashboard (LVGL CYD + Web React/FastAPI).
    - `[Placeholder: Bổ sung kết luận định lượng sau khi hoàn tất đo kiểm ổn định dài hạn XX giờ]`.
  - **Hạn chế còn tồn đọng:**
    - Phụ thuộc kết nối Wi-Fi/Internet để đẩy dữ liệu về Cloud Broker.
    - Chưa có bộ nhớ đệm ngoại tuyến (microSD) và phản hồi điều khiển cơ cấu chấp hành tự động.
  - **Hướng phát triển tiếp theo:**
    - Tích hợp **thẻ nhớ microSD / Offline Logger** tự đồng bộ bù khi có mạng lại.
    - Kết nối **Relay điều khiển tự động** (quạt thông gió khi `CO2_EXCESS`, phun sương hạ nhiệt khi `STOMATAL_CLOSURE`).
    - Mở rộng **4G LTE** cho nông trại xa và **Online Learning** thích nghi theo từng giai đoạn sinh trưởng cây trồng.
- **Ghi chú thuyết trình (Speaker Notes):**
  - Kết thúc bài trình bày bằng tầm nhìn thực tế: từ một trạm giám sát + cảnh báo sớm thông minh, hệ thống sẵn sàng nâng cấp thành vòng lặp điều khiển khép kín (*Monitor → Edge AI Predict → Actuate*).
  - Cảm ơn giảng viên hướng dẫn (Thầy Nguyễn Hòa Hưng) và mời hội đồng đặt câu hỏi.
- **Gợi ý minh họa (Visual/Layout):**
  - Timeline 3 cột roadmap tương lai: *Offline Sync (microSD)* → *Closed-loop Actuators (Relay)* → *4G Farm Scale & Adaptive AI*, kèm QR code dẫn thẳng tới Web Dashboard live.
