# AI Assistant · ESP32-S3-WROOM-1-N16R8

Firmware cho bo Bot_AI. ESP32 thu và phát giọng nói. PC trong cùng LAN chạy STT, FAQ, học câu trả lời, TTS và xử lý lệnh Home. Không cần Internet để trao đổi WAV với PC. Project này chỉ gồm firmware AI và server thử âm thanh.

## Nạp lần đầu

Mở ESP-IDF 5.4.2 PowerShell, thay COM5 bằng cổng UART0 của bo.

```powershell
Set-Location D:\DATN\FW\AI_Assistant
idf.py build
idf.py -p COM5 flash monitor
```

- Dùng UART0 115200 baud. Khi OLED hiện SET WIFI, nhập lần lượt SSID WiFi 2.4 GHz, mật khẩu (dấu `-` nếu mạng mở) và IPv4 máy tính, ví dụ `192.168.1.20`. Nhấn Enter sau mỗi mục. Không nhập http hoặc cổng vào ô IPv4.
- NVS lưu cấu hình sau khi nhập. Giữ TALK khi reset tới lúc thấy SET WIFI rồi thả để cấu hình lại. Nếu sai mật khẩu, cũng làm theo cách này.
- Có thể đặt sẵn trong `idf.py menuconfig` → AI Assistant khi NVS chưa có cấu hình. URL không có dấu / cuối. Cấu hình UART luôn dùng cổng 8000 và ưu tiên hơn menuconfig.
- Cấu hình mặc định dùng flash 16 MB, PSRAM Octal 80 MHz. Không đưa sdkconfig chứa mật khẩu vào Git. Dùng LAN tin cậy vì HTTP truyền âm thanh không mã hóa và bản mặc định lưu cấu hình NVS không mã hóa.

## Thử mic và loa trước khi nối AI

Chạy trên PC, thay IP bên dưới bằng IPv4 của card mạng LAN. Dừng bằng Ctrl+C trước khi chạy server AI cùng cổng.

```powershell
python tests/echo_server.py --bind 192.168.1.20
```

1. Cho PC và bot vào cùng WiFi, cho phép TCP 8000 trên mạng riêng. Kiểm tra hotspot không chặn kết nối giữa các máy.
2. OLED báo NO WIFI khi chưa có IP, CHECK PC khi chưa nhận HTTP 200 từ health, READY khi PC phản hồi. Bot vẫn cho gửi âm thanh nếu server chỉ có API audio.
3. Nhấn rồi thả TALK, đợi LISTEN và nói. Nhấn lần nữa để dừng. Firmware bỏ bản ghi dưới 200 ms và tự dừng ở 12 giây.
4. THINK là đang chờ PC. SPEAK là đang phát. Server thử trả nguyên giọng vừa thu, không lưu file và không tạo câu trả lời AI.
5. VOL+ và VOL- chỉnh 10% mỗi lần, khởi động ở 40%. TALK trong lúc đợi PC hoặc phát âm thanh không mở lượt thu mới.
6. Nếu hiện ERROR, xem UART để phân biệt lỗi I2S, WiFi, HTTP hoặc file WAV. Thử ngắt WiFi rồi bật lại để kiểm tra tự kết nối.

## Giao tiếp HTTP

| API PC | Yêu cầu | Phản hồi |
| --- | --- | --- |
| GET /api/health | Mỗi 5 giây khi có IP | HTTP 200 |
| POST /api/audio | Body nhị phân audio/wav, PCM signed 16-bit little endian, mono 16000 Hz, tối đa 384044 byte, không multipart | HTTP 200, WAV PCM16 mono 8000–48000 Hz, tối đa 4 MiB |

PC cần hoàn tất kích thước RIFF và data trước khi trả WAV. Thời gian chờ I/O cho audio là 60 giây. Không tự gửi lại POST nếu mất kết nối để tránh lặp lệnh. Mỗi lượt hỏi tiếp theo dùng cùng API.

## Chân theo HW/HW_AI_Assistant/PCB_Project/Bot_AI.SchDoc

| Khối | Tín hiệu | GPIO |
| --- | --- | --- |
| INMP441, I2S0 | BCLK / WS / SD | 4 / 5 / 6 |
| MAX98357A, I2S1 | BCLK / LRCLK / DIN / EN | 7 / 15 / 16 / 14 |
| OLED SSD1306 128×64 | SDA / SCL | 11 / 12 |
| Nút mức thấp | TALK / VOL+ / VOL- | 17 / 18 / 13 |

Mic dùng kênh trái (L/R nối GND). Loa nhận cùng tín hiệu hai kênh. Biểu cảm và thư viện SSD1306 kế thừa FW_AI_Assistant. Thông số audio và chân ở components/define_parameter/include/define_parameter.h, GPIO OLED lấy từ sdkconfig.defaults.

## Kiểm tra trên PC

```powershell
python tests/test_http.py
gcc -std=c11 -Icomponents/http_audio/include tests/test_wav.c components/http_audio/wav.c -o build/test_wav.exe
./build/test_wav.exe
```

Hai bài kiểm tra chạy riêng trên PC, không xác nhận hoạt động điện của bo.
