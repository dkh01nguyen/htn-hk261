Node đọc cảm biến (ESP32-S3 N16R8)

Đọc cảm biến CO2 bằng ES-CO2-01 qua Modbus RTU
Đọc cảm biến  nhiệt độ, độ ẩm bằng RT-WS-N01-PE qua Modbus RTU

Các thông số sẽ được khai thác bằng API:
    getCO2() --> lấy thông số CO2
    getTemperature() --> lấy nhiệt độ
    getHundity() --> lấy độ ẩm

API để lấy nhãn:
    getLabel()
(Tuy nhiên hiện tại chưa có model để nhúng lên board, nên chỉ tại mock API lấy nhãn là 0. Sau này, khi đã nhúng được model lên board thì getLabel() sẽ trả về nhãn khác 0 tùy vào kết quả do model trả về)

Mỗi 30s, device sẽ gửi telemetry lên server như đã được thông tin ở hungthinhcloud.
Dùng 1 flag boolean để xác định xem có anomaly không. Nếu có, ngay lập tức gửi telemetry lên server.

Trong telemetry:
    Trạng thái kết nối
    Temperature
    Humidity
    CO2
    Label

Sử dụng MQTT

Tổ chức chương trình theo RTOS:
    /include/netlist.h: chứa thông tin các chân GPIO
    /include/config.h: chứa thông số presetup
    /include/credentials.h: chứa các thông tin không nên push lên github và đưa vào .gitignore
    /lib/ : chứa phần hiện thực của các task
        (mỗi task tách thành 1 thư mục: có cả .h và .cpp)
    main.cpp --> khởi tạo các task (gắn vào lõi, set độ ưu tiên hợp, khai báo kích thước hơpj lí)
    /readThisShit/ : chứa các docs giải thích hệ thống (kèm illustration) (có thể tạo mới hoặc sửa các file đã có sẵn)