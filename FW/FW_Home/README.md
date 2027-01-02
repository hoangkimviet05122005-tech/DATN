# FW_Home · ESP32-C3 SuperMini

Home chạy HTTP server cổng 80 trong cùng WiFi 2,4 GHz với PC. AI Assistant gửi giọng nói đến PC. PC kiểm tra ý định và quyền, gọi API Home, đọc kết quả rồi tạo câu trả lời cho bot. Bo Home không cần Internet hoặc MQTT.

## Nạp lần đầu

Đọc [ghi chú cấp nguồn và lắp ráp](../../HW/HW_Home/Home/Lap_rap.md) trước khi thử. Theo ghi chú của bo, tháo tải J2, J3, J4 khi nạp qua USB máy tính. Kiểm tra thứ tự chân transistor J5 và khả năng cấp dòng của đúng kit trước khi thử tải. Không cấp thêm nguồn vào chân 5V khi đang cắm USB.

Mở ESP-IDF 5.4.2 PowerShell, thay COM5 bằng cổng USB Serial/JTAG của bo. Cấu hình mặc định chọn ESP32-C3, flash 4 MB.

```powershell
Set-Location D:\DATN\FW\FW_Home
idf.py build
idf.py -p COM5 flash monitor
```

1. Lần đầu nhập SSID, mật khẩu WiFi (dấu `-` cho WiFi mở), X-API-Key và X-Door-Key trong monitor. Nhấn Enter sau từng mục. Nếu đã lỡ dòng nhắc đầu, reset bo khi monitor đang mở.
2. Đặt hai khóa khác nhau, mỗi khóa 16–64 ký tự ASCII in được, không khoảng trắng. Có thể tạo từng khóa trên PC bằng `python -c "import secrets; print(secrets.token_hex(24))"`. Giữ bản sao để cấu hình chương trình PC.
3. NVS lưu thông tin qua các lần khởi động. Gõ `setup` rồi Enter trong monitor để nhập lại toàn bộ. Bo khởi động lại sau khi lưu. Không cần xóa flash khi đổi WiFi.
4. Tìm dòng `Wifi: IP ...`. Dùng địa chỉ đó thay IP ví dụ bên dưới. Đợi server báo sẵn sàng. Nếu địa chỉ thường thay đổi, đặt DHCP reservation trên router.

HTTP và NVS mặc định không mã hóa các khóa. Chỉ dùng trên LAN thử nghiệm tin cậy, không mở cổng ra Internet. Chương trình PC giữ khóa, không chuyển khóa cho mô hình AI. Khóa cửa riêng chỉ phân quyền cho ứng dụng có khóa. PC vẫn phải xác nhận người yêu cầu trước khi gửi lệnh cửa.

## Chân theo Home_Sch.SchDoc và Home_PCB.PcbDoc

| GPIO | Net | Phần cứng |
|---|---|---|
| 0 | GAS_ADC | J2.4 MQ-6 AO, ADC1_CH0, R3 33 kΩ và R4 22 kΩ |
| 3 | DHT_IO | U2 DHT11 qua Q1, đọc bằng RMT |
| 4 | DOOR_PWM | J3.1 SG90, 50 Hz không đảo |
| 5 | FAN_EN | J4 quạt 5 V qua Q4 và Q2, mức cao bật |
| 6 | LED | J1.1 LED qua R14 470 Ω, J1.2 GND |
| 10 | BUZZ_EN | BZ1 còi chủ động qua J5, mức cao bật |

BOM.csv và Lap_rap.md cũ chưa có J1 LED. Sơ đồ cập nhật có nhánh LED riêng ở GPIO6 và PCB có net LED. Đối chiếu phiên bản bo trước khi lắp.

## Thử qua HTTP

Chạy từng lệnh cần thử. Công cụ chỉ dùng thư viện chuẩn Python, hỏi khóa khi chạy hoặc đọc biến môi trường HOME_API_KEY và HOME_DOOR_KEY. Chỉ gửi khóa cửa khi gọi door.

```powershell
python tools/home_client.py 192.168.1.101 status
python tools/home_client.py 192.168.1.101 sensors
python tools/home_client.py 192.168.1.101 led ON
python tools/home_client.py 192.168.1.101 led OFF
python tools/home_client.py 192.168.1.101 buzzer TEST
python tools/home_client.py 192.168.1.101 fan ON
python tools/home_client.py 192.168.1.101 fan OFF
python tools/home_client.py 192.168.1.101 door OPEN
python tools/home_client.py 192.168.1.101 door CLOSE
```

Mọi API cần header `X-API-Key`. Riêng cửa cần thêm `X-Door-Key`. POST dùng `Content-Type: application/json`, tối đa 128 byte, duy nhất trường state, phân biệt hoa thường.

| Phương thức | URI | Nội dung |
|---|---|---|
| GET | /api/status | fan, led, door, servo_running, door_verified, buzzer, uptime_s |
| GET | /api/sensors | DHT11, MQ-6 và tuổi mẫu |
| POST | /api/fan | `{"state":"ON"}` hoặc `{"state":"OFF"}` |
| POST | /api/led | `{"state":"ON"}` hoặc `{"state":"OFF"}` |
| POST | /api/door | `{"state":"OPEN"}` hoặc `{"state":"CLOSE"}` |
| POST | /api/buzzer | `{"state":"TEST"}` thử còi 200 ms |

Ví dụ phản hồi quạt `{"device":"fan","state":"ON","success":true}`. HTTP 200 nghĩa là firmware đã nhận và thực hiện lệnh đầu ra. Mã lỗi gồm 400 sai JSON hoặc state, 401 sai khóa chung, 403 thiếu quyền cửa, 408 đọc quá hạn, 409 đang bận, 413 vượt kích thước, 415 sai Content-Type, 500 lỗi thiết bị.

## Hành vi thực tế và hiệu chỉnh

- Quạt, LED và còi tắt khi khởi tạo. Cửa ban đầu UNKNOWN. Mất WiFi sẽ thử kết nối lại, giữ nguyên trạng thái quạt và LED. Task cảm biến và bộ hẹn giờ dừng servo chạy độc lập với WiFi.
- Cửa trả lệnh gần nhất, `door_verified=false` vì bo không có công tắc hành trình. SG90 mặc định CLOSE 1100 µs và OPEN 1900 µs, phát 800 ms rồi ngừng xung, không giữ lực liên tục. Thử khi chưa gắn tay đòn và chỉnh theo cơ cấu trong `idf.py menuconfig` → Home. Không khẳng định cửa đã mở chỉ dựa trên HTTP 200.
- DHT11 đọc mỗi khoảng 3 giây. Nhiệt độ tính bằng °C, độ ẩm theo %RH. Khi chưa đo được hoặc sai checksum, giá trị là null và dht_valid là false. Kiểm tra sample_age_ms trước khi dùng.
- MQ-6 trả gas_raw là trung bình 32 lần đọc, adc_mv là điện áp tại GPIO0, gas_mv là điện áp AO ước tính trước cầu chia, bằng adc_mv × 55/22. Nếu không có hiệu chuẩn ADC, hai điện áp là null. Bo không tự phát hiện được mọi trường hợp rút module.
- gas_ready chỉ cho biết có số đo điện áp và đã qua khoảng chờ cấu hình (mặc định 180 giây). Đây không phải xác nhận cảm biến ổn định hoặc đã hiệu chuẩn theo nồng độ khí. Không suy ra ppm.
- Còi theo ngưỡng mặc định tắt (0 mV). Để trình diễn sau khi đo thực tế, đặt ngưỡng AO trong menu Home. Khi đạt ngưỡng, còi bật. Khi giảm xuống ngưỡng trừ 100 mV, còi tắt. Khi mất mẫu, giữ trạng thái cảnh báo trước đó. Lệnh thử còi không tắt cảnh báo đang có. MQ-6 không tự điều khiển quạt hoặc cửa. Chỉ dùng mô hình học tập, không dùng để bảo vệ người hay tài sản.

## Kiểm tra phần mềm

Trong ESP-IDF PowerShell có gcc cho Windows trong PATH, chạy `./tests/run_tests.ps1`. Bài test chạy mã HTTP và xử lý dữ liệu thật với đối tượng yêu cầu, GPIO và cảm biến mô phỏng. Kiểm tra trên bo riêng cho thời gian xung, ADC, WiFi, USB và cơ khí.

Mã khởi động ở main/main.c, điều phối WiFi ở main/system_manage.c, cấu hình USB và NVS ở main/setup_network.c. Thông số chung ở components/define_parameter. Các module connect_wifi, device_control, sensor và http_home chia theo chức năng.
