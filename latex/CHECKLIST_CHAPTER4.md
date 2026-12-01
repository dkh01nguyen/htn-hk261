# BẢNG CHECKLIST THEO DÕI NỘI DUNG ĐIỀN VÀO CHƯƠNG 4
**Đề tài:** Hệ Thống Giám Sát và Điều Khiển Vườn (CO3053 - HK261)  
**Chương 4:** Kết quả thực nghiệm và đánh giá hiệu năng  
**File nguồn LaTeX:** `latex/content/chapter4_results.tex`  

---

## 1. Mục 4.1: Kết quả kiểm nghiệm và hiệu chuẩn cảm biến

### 1.1. Bảng 4.1: Kiểm nghiệm đối chuẩn cảm biến nhiệt ẩm RT-WS-N01-PE (SHT40)
- [ ] **Thiết bị đo chuẩn đối sánh:** Xác định máy đo chuẩn phòng thí nghiệm (ví dụ: Testo 625).
- [ ] **Dải nhiệt độ & độ ẩm kiểm nghiệm:** Điền khoảng min - max môi trường đo ($[\dots]^\circ\text{C}$ đến $[\dots]^\circ\text{C}$, $[\dots]$\% đến $[\dots]$\% RH).
- [ ] **Dữ liệu 5 lần đo đối chuẩn:**
  - [ ] Lần 1: Thiết bị chuẩn ($^\circ\text{C}$), SHT40 ($^\circ\text{C}$), Chuẩn RH (\%), SHT40 RH (\%).
  - [ ] Lần 2: Thiết bị chuẩn ($^\circ\text{C}$), SHT40 ($^\circ\text{C}$), Chuẩn RH (\%), SHT40 RH (\%).
  - [ ] Lần 3: Thiết bị chuẩn ($^\circ\text{C}$), SHT40 ($^\circ\text{C}$), Chuẩn RH (\%), SHT40 RH (\%).
  - [ ] Lần 4: Thiết bị chuẩn ($^\circ\text{C}$), SHT40 ($^\circ\text{C}$), Chuẩn RH (\%), SHT40 RH (\%).
  - [ ] Lần 5: Thiết bị chuẩn ($^\circ\text{C}$), SHT40 ($^\circ\text{C}$), Chuẩn RH (\%), SHT40 RH (\%).
- [ ] **Sai số trung bình:**
  - [ ] Sai số nhiệt độ trung bình: $\pm [\dots]^\circ\text{C}$.
  - [ ] Sai số độ ẩm trung bình: $\pm [\dots]$\% RH.

### 1.2. Bảng 4.2: Kiểm nghiệm đối chuẩn cảm biến nồng độ khí $CO_2$ NDIR (ES-CO2-01)
- [ ] **Thiết bị chuẩn đối sánh:** Xác định máy đo $CO_2$ chuẩn (ví dụ: Testo 535) và môi trường buồng khí thử nghiệm.
- [ ] **Dải nồng độ thử nghiệm:** Từ mức khí quyển ($[\dots]$ ppm) đến ngưỡng cao ($[\dots]$ ppm).
- [ ] **Dữ liệu 5 điểm chuẩn:**
  - [ ] Điểm 1 (~400 ppm): Máy chuẩn (ppm), ES-CO2-01 (ppm), Chênh lệch (ppm), Sai số (\%).
  - [ ] Điểm 2 (~800 ppm): Máy chuẩn (ppm), ES-CO2-01 (ppm), Chênh lệch (ppm), Sai số (\%).
  - [ ] Điểm 3 (~1200 ppm): Máy chuẩn (ppm), ES-CO2-01 (ppm), Chênh lệch (ppm), Sai số (\%).
  - [ ] Điểm 4 (~1600 ppm): Máy chuẩn (ppm), ES-CO2-01 (ppm), Chênh lệch (ppm), Sai số (\%).
  - [ ] Điểm 5 (~2000 ppm): Máy chuẩn (ppm), ES-CO2-01 (ppm), Chênh lệch (ppm), Sai số (\%).
- [ ] **Tổng kết sai số:**
  - [ ] Chênh lệch trung bình: $\pm [\dots]$ ppm.
  - [ ] Sai số tương đối trung bình toàn dải: $\pm [\dots]$\%.
  - [ ] So sánh với ngưỡng cho phép của nhà sản xuất ($\pm [\dots]$\%).

### 1.3. Độ tin cậy đường truyền công nghiệp RS485 Modbus RTU
- [ ] **Số lượng khung truyền:** Thử nghiệm phát liên tục $[\dots]$ khung Modbus RTU.
- [ ] **Các cự ly cáp kiểm tra:** $[\dots]$ m, $[\dots]$ m, $[\dots]$ m, $[\dots]$ m.
- [ ] **Tỉ lệ lỗi khung truyền (Frame Error Rate - FER):** Đạt $[\dots]$\% tại cự ly xa nhất.

---

## 2. Mục 4.2: Đánh giá hiệu năng mô hình học máy nhúng TinyML trên ESP32-S3

### 2.1. Bảng 4.3: Chỉ số hiệu năng mô hình TinyML
- [ ] **Dung lượng Flash:** FP32 ($[\dots]$ kB) vs INT8 ($[\dots]$ kB) $\rightarrow$ Giảm $[\dots]$\% dung lượng.
- [ ] **Vùng nhớ Tensor Arena RAM:** FP32 ($[\dots]$ kB) vs INT8 ($[\dots]$ kB) $\rightarrow$ Tiết kiệm $[\dots]$\% SRAM.
- [ ] **Thời gian suy luận (Inference Latency):** FP32 ($[\dots]$ ms) vs INT8 ($[\dots]$ ms) $\rightarrow$ Nhanh hơn $[\dots]$ lần nhờ tập lệnh vector ESP-NN.
- [ ] **Độ chính xác phân loại tổng thể:** FP32 ($[\dots]$\%) vs INT8 ($[\dots]$\%) $\rightarrow$ Suy giảm $[\dots]$\%.

### 2.2. Đánh giá chất lượng phân loại trên tập kiểm thử ($[\dots]$ mẫu)
- [ ] **F1-score lớp Vi khí hậu bình thường (Optimal):** $[\dots]$.
- [ ] **F1-score lớp Cảnh báo sốc nhiệt (Heat Stress):** $[\dots]$.
- [ ] **F1-score lớp Cảnh báo tích tụ $CO_2$ cao:** $[\dots]$.
- [ ] **F1-score lớp Phát hiện dị thường môi trường:** $[\dots]$.
- [ ] **Thời gian suy luận mỗi chu kỳ thực tế:** $[\dots]$ ms.

---

## 3. Mục 4.3: Đánh giá hiệu năng truyền thông không dây MQTT qua Cloud Broker

### 3.1. Bảng 4.4: Độ trễ RTT và mất gói tin theo cự ly và vật cản
- [ ] **Tổng số gói tin phát thử nghiệm:** $[\dots]$ gói telemetry liên tục ở QoS 0 và QoS 1.
- [ ] **Kết quả 5 kịch bản cự ly:**
  - [ ] Kịch bản 1: Cự ly $[\dots]$ m - Trực diện (Line-of-Sight) $\rightarrow$ RTT: $[\dots]$ ms, Mất gói: $[\dots]$, Tin cậy: $[\dots]$\%.
  - [ ] Kịch bản 2: Cự ly $[\dots]$ m - Qua 1 lớp kính ban công $\rightarrow$ RTT: $[\dots]$ ms, Mất gói: $[\dots]$, Tin cậy: $[\dots]$\%.
  - [ ] Kịch bản 3: Cự ly $[\dots]$ m - Qua 1 tường gạch $\rightarrow$ RTT: $[\dots]$ ms, Mất gói: $[\dots]$, Tin cậy: $[\dots]$\%.
  - [ ] Kịch bản 4: Cự ly $[\dots]$ m - Qua 2 tường gạch $\rightarrow$ RTT: $[\dots]$ ms, Mất gói: $[\dots]$, Tin cậy: $[\dots]$\%.
  - [ ] Kịch bản 5: Cự ly $[\dots]$ m - Ngoài vườn có tán cây rậm $\rightarrow$ RTT: $[\dots]$ ms, Mất gói: $[\dots]$, Tin cậy: $[\dots]$\%.

### 3.2. Độ tin cậy và khôi phục mạng
- [ ] **Tỉ lệ mất dữ liệu tối đa:** Dưới $[\dots]$\%.
- [ ] **Thời gian tự động tái lập kết nối (Exponential Backoff):** Dưới $[\dots]$ giây sau khi có lại sóng Wi-Fi.

---

## 4. Mục 4.4: Đánh giá hiệu năng đồ họa và giao diện người dùng LVGL 9

- [ ] **Tốc độ khung hình (Frame Rate):** Dao động ổn định từ $[\dots]$ FPS đến $[\dots]$ FPS khi hiển thị đồ thị 90s và gauge meter.
- [ ] **Độ dài cửa sổ trượt đồ thị:** $[\dots]$ giây.
- [ ] **Chiếm dụng tài nguyên bộ nhớ CYD (ESP32-3248S035R):**
  - [ ] Flash firmware: $[\dots]$ kB (chiếm $[\dots]$\% phân vùng).
  - [ ] RAM Heap: Vận hành ổn định ở mức $[\dots]$ kB SRAM / $[\dots]$ kB khả dụng.
  - [ ] Kiểm tra rò rỉ bộ nhớ (Memory Leak Test): Ổn định sau $[\dots]$ giờ chạy liên tục.
- [ ] **Độ trễ đồng bộ Cloud Web Dashboard:** Dưới $[\dots]$ ms so với màn hình cục bộ CYD.

---

## 5. Mục 4.5: Kiểm thử kịch bản cảnh báo nguy hiểm và Webserver tại chỗ

### 5.1. Kịch bản nồng độ $CO_2$ tăng vọt
- [ ] **Mức nồng độ kích hoạt:** Tăng từ $[\dots]$ ppm lên trên $[\dots]$ ppm.
- [ ] **Ngưỡng đạo hàm phát hiện nguy cơ sớm:** $dCO_2/dt > [\dots]$ ppm/s.
- [ ] **Thời gian kích hoạt cảnh báo:** $[\dots]$ ms (nhanh hơn $[\dots]$ s so với ngưỡng cứng).
- [ ] **Topic MQTT cảnh báo:** `miotGarden/[...]/alerts`.

### 5.2. Kịch bản sốc nhiệt vi khí hậu (Heat Stress)
- [ ] **Ngưỡng nhiệt độ môi trường:** Vượt $[\dots]^\circ\text{C}$.
- [ ] **Ngưỡng độ ẩm môi trường:** Giảm dưới $[\dots]$\% RH.
- [ ] **Xác nhận giao diện:** Sự kiện được đẩy vào bảng 5 cảnh báo gần nhất trên CYD.

### 5.3. Thử nghiệm Webserver cấu hình tại hiện trường
- [ ] **Thông số chu kỳ lấy mẫu mới thử nghiệm:** $[\dots]$ ms.
- [ ] **Thông số ngưỡng cảnh báo $CO_2$ mới thử nghiệm:** $[\dots]$ ppm.
- [ ] **Thời gian áp dụng:** Lưu tức thời vào NVS mà không cần khởi động lại.

---

## 6. Mục 4.6: Đánh giá công suất tiêu thụ điện năng

### 6.1. Bảng 4.5: Bảng phân tích dòng điện và công suất tiêu thụ của các phân hệ
- [ ] **Sensor Node (ESP32-S3 hoạt động toàn phần):** Điện áp ($[\dots]$ V), Dòng TB ($[\dots]$ mA), Công suất ($[\dots]$ W).
- [ ] **Sensor Node (Chế độ Modem-Sleep):** Điện áp ($[\dots]$ V), Dòng TB ($[\dots]$ mA), Công suất ($[\dots]$ W).
- [ ] **Cặp cảm biến ES-CO2-01 & SHT40 (Chế độ sấy NDIR / đo):** Điện áp ($[\dots]$ V), Dòng TB ($[\dots]$ mA), Công suất ($[\dots]$ W).
- [ ] **Central Display Node (CYD 100% độ sáng):** Điện áp ($[\dots]$ V), Dòng TB ($[\dots]$ mA), Công suất ($[\dots]$ W).
- [ ] **Central Display Node (CYD giảm sáng $[\dots]$\%):** Điện áp ($[\dots]$ V), Dòng TB ($[\dots]$ mA), Công suất ($[\dots]$ W).
- [ ] **Toàn hệ thống (Hoạt động đồng thời cực đại):** Điện áp ($[\dots]$ V), Dòng TB ($[\dots]$ mA), Công suất ($[\dots]$ W).

### 6.2. Tổng công suất tiêu thụ
- [ ] **Công suất trung bình hoạt động liên tục toàn hệ thống:** Xấp xỉ $[\dots]$ W.
