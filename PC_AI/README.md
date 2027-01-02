# PC AI · Trợ lý tiếng Việt qua HTTP

PC là trung tâm xử lý. Bo [AI Assistant](../FW/AI_Assistant/README.md) thu âm và phát WAV. Bo [Home](../FW/FW_Home/README.md) nhận lệnh và trả số đo. Cả ba dùng LAN, không cần Internet sau khi cài đủ thư viện và model cho chế độ cục bộ.

```text
AI Assistant → POST /api/audio → Whisper Small → xử lý câu tiếng Việt
                                   ├─ FAQ gốc và SQLite
                                   ├─ lệnh HTTP → Home → kiểm tra phản hồi
                                   └─ hỏi Claude nếu đã bật và người dùng yêu cầu
AI Assistant ← WAV 24 kHz     ← VieNeu Nano ← câu trả lời
```

## Chạy trên máy đã cài

Mở PowerShell tại D:\DATN\PC_AI. Không cần kích hoạt môi trường Python toàn máy.

```powershell
Set-Location D:\DATN\PC_AI
.\.venv\Scripts\python.exe manage.py setup
.\run.cmd
```

- Nhập **IP bo AI**, sau đó **IP bo Home**. Xem dòng IP trong monitor của từng bo. Để trống cả hai để thử riêng trên PC. Nếu chỉ có bo AI, nhập IP bo AI và bỏ trống Home.
- Khi có Home, nhập X-API-Key đã đặt qua USB của Home. Nếu chỉ dùng đèn, quạt, còi và cảm biến, để trống HOME_DOOR_KEY ở lần đầu hoặc nhập dấu `-` để xóa quyền cửa cũ. Chương trình tạo khóa quản trị PC riêng. Dữ liệu được lưu ở .env, không đưa tệp này lên Git.
- Đặt **IP của PC** vào phần PC IPv4 trên bo AI. Dùng `ipconfig` để xem IPv4 của card nối cùng LAN. Khi cần đổi cấu hình, giữ TALK lúc reset bo AI. Không nhập cổng vào trường IPv4. Firmware sẽ dùng 8000.
- Đợi dòng Application startup complete. Mở cửa sổ PowerShell thứ hai, chạy `.\.venv\Scripts\python.exe manage.py health`. Trên OLED, READY báo PC đã trả HTTP 200. Nếu CHECK PC, đối chiếu IP, cổng 8000, mạng riêng Windows và chế độ cách ly thiết bị của hotspot. Dừng echo_server.py trước khi chạy server này.
- Nhấn TALK, nói một câu và nhấn lại. Mỗi lượt hỏi, dạy, xác nhận là một bản ghi riêng. Ctrl+C dừng server. Sau khi thay .env, khởi động lại.
- Nếu địa chỉ DHCP thay đổi, cập nhật IP tương ứng hoặc đặt DHCP reservation. Khi điền BOT_IP, tiện ích setup chuyển PC_HOST thành 0.0.0.0 để lắng nghe trên LAN. Khi chưa cấu hình, chỉ lắng nghe 127.0.0.1.

## Điều khiển Home khi không có Internet

Giữ PC chạy server và hai bo trong cùng mạng LAN. Có thể ngắt Internet của router hoặc tắt dữ liệu di động nếu hotspot vẫn cho các máy liên lạc. Bot gửi WAV tới PC trên cổng 8000. PC nhận dạng tiếng Việt bằng Whisper cục bộ, gửi lệnh HTTP tới IP Home trên cổng 80, kiểm tra kết quả rồi đọc phản hồi bằng VieNeu. Không cần khóa Claude. Thao tác TALK trên bo AI giữ nguyên.

30 mẫu trong [home_commands.json](data/home_commands.json) được xử lý trước phần hỏi đáp và học câu mới. Có thể nói thêm “Tiểu Trí ơi”, “Nhà ơi” hoặc “giúp anh nhé”. Dùng hai lệnh sau để xem danh sách và kiểm tra một câu mà không tác động lên phần cứng.

```powershell
.\.venv\Scripts\python.exe manage.py commands
.\.venv\Scripts\python.exe manage.py match "Nhà ơi bật đèn cho anh"
```

| Lời nói | Hành vi |
| --- | --- |
| Xin chào | Trả lời từ câu gốc |
| Bây giờ là mấy giờ | Đọc giờ trên PC |
| Bật quạt giúp anh | POST /api/fan, ON |
| Tắt đèn | POST /api/led, OFF |
| Bật cả đèn và quạt | POST /api/led rồi POST /api/fan, cùng trạng thái ON |
| Tắt cả đèn và quạt | POST /api/led rồi POST /api/fan, cùng trạng thái OFF |
| Đèn đang bật hay tắt | GET /api/status, đọc riêng trạng thái đèn |
| Quạt có đang chạy không | GET /api/status, đọc riêng trạng thái quạt |
| Trạng thái nhà | GET /api/status |
| Nhiệt độ phòng là bao nhiêu | GET /api/sensors |
| Độ ẩm phòng | Đọc độ ẩm khi DHT11 có dữ liệu |
| Kiểm tra khí gas | Đọc trạng thái và điện áp AO khi có mẫu |
| Thử còi | POST /api/buzzer, TEST |

Chỉ lệnh nằm trong danh sách cho phép mới được điều khiển thiết bị. Hai mẫu điều khiển cả đèn và quạt gửi hai yêu cầu tuần tự và báo kết quả riêng. Nếu muốn một thiết bị bật, một thiết bị tắt, hãy nói hai lượt. Không dùng kết quả so khớp gần đúng, câu học thêm hay phản hồi Claude để tạo lệnh. Nếu Home không phản hồi, PC báo chưa xác nhận kết quả và không tự gửi lại POST.

### Cửa mô hình

1. Người quản lý chạy `.\.venv\Scripts\python.exe manage.py allow OPEN` trên PC hoặc thay OPEN bằng CLOSE.
2. Trong 60 giây, nói “Mở cửa giúp anh” hoặc “Đóng cửa giúp anh” đúng quyền đã cấp.
3. Trong 30 giây kể từ yêu cầu và trước khi quyền hết hạn, nói “Tôi đồng ý mở cửa” hoặc “Tôi đồng ý đóng cửa”. Cũng có thể nói “Xác nhận mở cửa” hoặc “Xác nhận đóng cửa”. Nói “Hủy” để bỏ yêu cầu.
4. Quyền được dùng cho một lần gửi lệnh đến Home. Bo không có công tắc hành trình. Phản hồi thành công cho biết lệnh đã được nhận, chưa xác minh vị trí thực tế.

HTTP truyền âm thanh và khóa Home không mã hóa. Chỉ thử trong LAN tin cậy, không chuyển tiếp cổng 8000 hoặc 80 ra Internet. Firmware AI hiện không gửi khóa, nên PC giới hạn nguồn theo IP. Đây không phải nhận dạng người nói. Mô hình MQ-6 chỉ để thử nghiệm, không dùng làm thiết bị báo rò khí. Không suy ra ppm hoặc kết luận an toàn từ điện áp AO.

### So sánh câu hỏi

Bot tìm trong cả câu gốc và câu đã học. Câu trùng sau khi chuẩn hóa được ưu tiên. Với câu khác cách diễn đạt, bot bỏ lời dẫn quen thuộc, xử lý dấu tiếng Việt, so sánh từ và ký tự. Điểm là độ giống theo quy tắc, không phải xác suất câu trả lời đúng.

| Điểm | Xử lý mặc định |
| --- | --- |
| 82–100% | Trả lời nếu hơn ứng viên thứ hai ít nhất 5 điểm |
| 60–81% hoặc hai câu quá sát nhau | Đọc câu gần nhất. Nói “đúng” để nghe đáp án, “không phải” để dạy câu mới hoặc “hủy” |
| Dưới 60% | Đưa vào danh sách câu hỏi chờ dạy và hỏi anh câu trả lời |

Chỉnh MATCH_PERCENT, NEW_QUESTION_PERCENT và MIN_GAP_PERCENT trong config.py rồi khởi động lại. Bot giới hạn điểm khi phát hiện một số thay đổi về số lượng, phủ định hoặc từ quan trọng. Chỉ so sánh gần đúng cho tra cứu kiến thức. Kiểm tra riêng điểm mà không gửi lệnh Home hoặc thay đổi lượt dùng bằng lệnh sau.

```powershell
.\.venv\Scripts\python.exe manage.py match "Việt Nam có thủ đô là thành phố nào?"
```

### Học câu trả lời

Hỏi “Tên con mèo của anh là gì?”. Khi em hỏi lại, nói “Mèo Mướp”. Nghe bot đọc lại rồi nói “Xác nhận” để lưu hoặc “Hủy” để bỏ. Mỗi bước có 90 giây. Bản ghi âm chỉ được xử lý trong RAM.

- Bộ 100 câu gồm 70 câu kiến thức trong data/faq.json và 30 mẫu Home trong data/home_commands.json. Các câu đã thay nằm trong data/faq_extra.json để tham khảo, không được nạp khi chạy. Khởi động lại sau khi chỉnh tệp. Bộ nhớ học không tự xóa các câu gốc.
- Câu học thêm nằm trong data/assistant.db. LEARNED_LIMIT mặc định 100. Khi đầy, ưu tiên loại câu cũ có ít lượt sử dụng nhất, sau đó xét thời điểm sử dụng và thứ tự thêm.
- Bảng new_questions lưu riêng văn bản câu hỏi chờ dạy cùng điểm so khớp, tối đa LEARNED_LIMIT câu gần nhất. “Hủy” dừng lượt học, câu hỏi vẫn nằm trong danh sách chờ. Chỉ sau khi xác nhận hoặc nhập đáp án bằng manage.py learn, câu mới được dùng để trả lời và được bỏ khỏi danh sách chờ.
- Chạy `.\.venv\Scripts\python.exe manage.py knowledge` để xem câu đã học hoặc `.\.venv\Scripts\python.exe manage.py learn` để nhập thủ công. Hai lệnh cần server đang chạy và khóa quản trị do setup tạo.

### Claude tùy chọn

Mở define_parameter.h ngay trong PC_AI, điền khóa giữa dấu ngoặc kép rồi lưu.

```c
#define AKY_Claude ""
```

Server đọc lại tệp mỗi khi anh nói “Hỏi Claude” trước câu hỏi. Không cần khởi động lại khi đổi khóa ở đây. Tệp này được Git bỏ qua. Khi cài mới có thể chép define_parameter.example.h thành define_parameter.h. Không đặt khóa thật vào tệp mẫu hay firmware.

Khi macro trống, server dùng ANTHROPIC_API_KEY từ môi trường nếu có. Để cả hai trống cho chế độ cục bộ. Model mặc định là [Claude Haiku 4.5](https://platform.claude.com/docs/en/models/haiku-4-5/overview). Có thể đổi CLAUDE_MODEL trong .env và khởi động lại. Chỉ nhánh “Hỏi Claude” gửi văn bản đến dịch vụ ngoài, có thể phát sinh phí theo tài khoản. Nếu kết nối lỗi, chương trình thử tìm câu trả lời trong bộ nhớ cục bộ.

## API của PC

| Đường dẫn | Yêu cầu | Kết quả |
| --- | --- | --- |
| GET /api/health | Không cần khóa | ok, device, busy, home_configured |
| POST /api/audio | Body WAV nhị phân, Content-Type audio/wav, IP bo AI hoặc loopback | WAV PCM16 mono 24 kHz |
| GET /api/knowledge | Chỉ loopback và X-Admin-Key | core, home_commands, learned, new_questions, limit |
| POST /api/knowledge/learn | Cùng quyền quản trị, JSON question và answer | success |
| POST /api/door/allow | Cùng quyền quản trị, JSON state OPEN hoặc CLOSE | Cấp quyền một lần, không tự chạy servo |

WAV vào phải là PCM16 mono 16 kHz, tối đa 12 giây và 384044 byte. Không dùng multipart hoặc base64. Giới hạn phản hồi 4 MiB theo FW. Mỗi lần xử lý một bản ghi. Health vẫn hoạt động khi đang nhận dạng. Mã 403 là sai IP hoặc quyền, 409 đang bận hoặc thiếu cấu hình, 413 quá dung lượng, 415 sai Content-Type, 400 WAV lỗi.

## Cài mới và kiểm tra

Dùng Python 3.11 x64 trên Windows với curl.exe. Từ thư mục dự án chạy:

```powershell
.\install.ps1 -Python D:\Espressif\tools\idf-python\3.11.2\python.exe
.\.venv\Scripts\python.exe -m pytest -q
.\.venv\Scripts\python.exe test_voice.py
```

install.ps1 tạo môi trường .venv riêng và tải tệp trong models.json vào models. Nếu mạng bị ngắt, chạy lại download_models.py để tải phần thiếu. Không cần cài lại thư viện để chạy mỗi lần. Bộ kiểm thử pytest dùng mô phỏng cho nhận dạng và Home. Khi có GCC, bài kiểm tra WAV biên dịch luôn mã C của bo AI. test_voice.py chạy model thật qua HTTP loopback bằng câu nói tổng hợp, Home mô phỏng, không gửi lệnh đến bo thật. Chất lượng mic và môi trường thực cần thử thêm.

- STT_DEVICE=auto chọn CUDA khi phát hiện thiết bị và thư viện cần thiết, nếu không thì dùng CPU int8. Có thể đặt cpu hoặc cuda. Bản cài không thay đổi driver máy.
- VieNeu v3 Nano chạy ONNX trên CPU, mặc định giọng Minh Quân. Đổi TTS_VOICE trong .env. Dự án chỉ cài các phụ thuộc cho giọng có sẵn, không cài giao diện Gradio và chức năng nhân bản giọng dùng librosa.
- Mô hình [Whisper Small](https://huggingface.co/Systran/faster-whisper-small) và [VieNeu Nano](https://huggingface.co/pnnbao-ump/VieNeu-TTS-v3-Nano) được khóa theo phiên bản và kiểm tra mã băm. Tệp tải về, SQLite, .env, bộ nhớ đệm và môi trường Python đều được bỏ qua khi commit.
