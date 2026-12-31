# Home Rev D · Nguồn từ USB-C trên ESP32-C3 SuperMini

Cắm sạc điện thoại 5 V vào cổng USB-C của U1. Bộ sạc 5 V / 3 A là nguồn duy nhất dự kiến. Không cần module nhận nguồn USB-C hoặc jumper cấp điện trên bo Home. J1, JP1, C1 và C2 đã bỏ. Giữ nguyên số hiệu còn lại để tiện đối chiếu Rev B.

**Cần xác nhận hai chi tiết trước khi lắp.** Kiểm tra phiên bản SuperMini có chân 5V nối VBUS và đủ dòng cho tải. Xác định chân E, B, C của 2N2222 trước khi cắm vào J5. Ảnh sản phẩm cho thấy 2N2222 vỏ nhựa TO-92, dấu in “2N / 2222 / -331”. J5 trên Rev D dùng thứ tự chân E–B–C. Ảnh chưa xác nhận được nhà sản xuất và thứ tự chân của linh kiện thực nhận.

## Cấp điện và thử tải

- Theo [sơ đồ SuperMini tham chiếu](https://mischianti.org/wp-content/uploads/2025/07/esp32-c3-supermini-schematics.pdf), VBUS từ USB-C nối tới H2.8 (chân 5V). Diode PD1 nằm trên nhánh vào bộ ổn áp 3,3 V. Trên bo Home, U1.5V cấp cho các nhánh 5 V. U1.3V3 dùng cho phía logic của DHT11 và C3. Tất cả dùng chung GND.
- Khi chưa cấp điện, đối chiếu sơ đồ kit thực tế hoặc đo thông mạch giữa VBUS và chân 5V bằng đầu chuyển USB phù hợp. Kiểm tra này chỉ xác nhận đường nối. Dòng 3 A ghi trên sạc không xác nhận khả năng chịu dòng của cổng, đường đồng hoặc chân cắm trên kit. Nếu không có thông số tải của kit, chưa nên vận hành đồng thời mọi tải.
- Chọn cáp tốt và nguồn cố định 5 V. Không dùng mạch kích 9 V hoặc 12 V. Tháo tải ở J2, J3, J4 trước khi cấp nguồn qua USB máy tính để nạp firmware. Không cấp thêm nguồn vào chân 5V khi đang cắm USB.
- Thử U1 và cảm biến trước. Sau khi xác định giới hạn dòng của kit, thử từng tải, đo dòng tổng và điện áp tại J3, đặc biệt khi servo khởi động. Không cố tình giữ kẹt servo. Nếu có sụt áp, nóng đầu nối hoặc reset, ngắt nguồn và kiểm tra lại đường cấp trước khi tiếp tục.
- C7 100 nF đặt sát J3. C8 470 µF / 16 V là vị trí dự phòng, **DNP nghĩa là không lắp mặc định**. C8 nối thẳng vào đường 5 V nên khi lắp sẽ tăng dòng nạp lúc cắm USB. Chỉ cân nhắc sau khi kiểm tra giới hạn dòng khởi động và sụt áp. [Tài liệu TI về dòng nạp ban đầu](https://www.ti.com/content/dam/videos/external-videos/zh-tw/10/3816841626001/introduction-into-load-switches.mp4/subassets/introduction-into-load-switches-presentation.pdf) giải thích quan hệ giữa điện dung, thời gian tăng áp và dòng nạp.

## Đầu nối và tín hiệu

| Vị trí | Chân theo số pad | GPIO và chức năng |
|---|---|---|
| U2 · DHT11 rời | 1 VDD 5 V, 2 DATA, 3 NC, 4 GND | GPIO3 qua Q1 2N7002 và R1, R2 4,7 kΩ |
| J2 · Đế cái 1×4 | 1 VCC 5 V, 2 GND, 3 DO để trống, 4 AO | GPIO0 / ADC1_CH0 qua R3 33 kΩ, R4 22 kΩ và C6 100 nF |
| J3 · Đầu đực 1×3 | 1 PWM, 2 +5 V, 3 GND | GPIO4 qua Q5 và Q6, PWM 50 Hz không đảo |
| J4 · Đầu đực 1×2 | 1 dương quạt qua Q2, 2 GND | GPIO5 mức cao bật Q4 rồi Q2 AO4435 |
| J5 · Đế cái 1×3 | 1 E, 2 B, 3 C | Cắm 2N2222 để điều khiển còi |
| BZ1 · Còi chủ động 5 V ≤ 30 mA | 1 dương 5 V, 2 âm về J5 chân 3 (C) | GPIO10 mức cao bật còi, mức thấp tắt |

Các đầu cắm J2–J5 đều có bước 2,54 mm. Đối chiếu nhãn trên module trước khi cắm. AO 5 V cho khoảng 2 V tại ADC theo tỷ số danh định 22/55. Dùng mức suy hao lớn nhất và hiệu chuẩn. Đặt DHT11 cách xa bộ gia nhiệt MQ-6. Đây là mô hình thử nghiệm, không dùng làm thiết bị báo rò khí bảo vệ người hoặc tài sản.

## J5, transistor 2N2222 và còi

| Chân J5 | Cực | Điểm nối |
|---|---|---|
| 1 | E · emitter | GND |
| 2 | B · base | GPIO10 qua R9 470 Ω, R10 47 kΩ về GND |
| 3 | C · collector | BZ1 chân 2 và anode D2 chân 1 |

J5 dùng symbol `JP 1x3 2.54 Cai Thang` từ Jump.SchLib và footprint `JP 1x3 CT` từ Jump.PcbLib. Tên vật tư gốc ghi thanh 1×20. Chỉ lắp một đoạn 1×3 bước 2,54 mm, chọn loại tiếp xúc tốt với chân TO-92. Hàn đế cái lên PCB và cắm transistor vào đế khi đã ngắt nguồn. **Không chập các chân J5 bằng mũ jumper.**

Mẫu ghi “2N 2222 331” trong [tài liệu Oregon State](https://sites.science.oregonstate.edu/~grahamat/COURSES/ph411/day5.pdf#page=4) được ghi E–B–C, nhưng [2N2222 của Blue Rocket](https://www.fsbrec.com/pdf/2N2222.pdf#page=1) dùng C–B–E. Trước khi cắm, xác nhận bằng datasheet đúng hãng hoặc máy thử transistor khi linh kiện rời khỏi mạch. Đưa E vào J5.1, B vào J5.2 và C vào J5.3. Nếu B ở giữa và hai chân ngoài ngược thứ tự, xoay thân 180° để E và C vào đúng lỗ. Không dựa riêng vào mặt phẳng trên hình in lụa.

Ở mức 3,3 V, giả sử VBE khoảng 0,8 V, dòng qua R9 xấp xỉ 5,3 mA. R10 giữ 2N2222 tắt khi GPIO10 ở trạng thái trở kháng cao. D2 SS14 mắc ngược song song với còi, đầu vạch cathode (pad 2) về +5 V. D1 SS14 có vạch về J4.1. Còi dùng footprint Coi Chip Speacker, bước chân 7,62 mm. Kiểm tra đường kính vỏ thực tế trước khi đặt PCB.

## Tài liệu và phạm vi

- Home_Sch.SchDoc là sơ đồ chỉnh sửa trong Home.PrjPcb. Home.svg và Home_RevD.pdf là bản xem và in A3. BOM.csv có 33 vị trí, 32 vị trí lắp và một vị trí dự phòng C8. J5 trong BOM là đế cắm. Cần thêm một transistor 2N2222 rời để cắm vào J5. Mua riêng module MQ-6, quạt DC 5 V hai dây và servo SG90 cắm vào các đầu tương ứng.
- Các cặp SchLib và PcbLib nằm tại ../LIB. Thuvien3D.IntLib, CHTLAB_LIB.IntLib và hai IntLib của U1, U2 được tham chiếu từ ../../HW_AI_Assistant/LIB. Home_IO.PcbLib cũ không dùng trong Rev D.
- U1 có hai hàng 1×8 cách nhau 15,24 mm, bước chân 2,54 mm. Lỗ U1 trên PCB Home đã nới từ 0,84 lên 1,02 mm, pad tròn 1,48 mm. Thay đổi cục bộ này không sửa thư viện gốc. Nếu cập nhật lại từ PcbLib, đối chiếu 16 lỗ này trước khi chấp nhận thay đổi.
- Bot trao đổi với Home qua HTTP trên Wi-Fi nội bộ. Các đường dẫn dự kiến gồm POST /api/door, POST /api/fan và GET /api/sensors. Chưa triển khai firmware.
- Sơ đồ cũ nằm trong History/Home_RevC.zip. Bản trước khi chuyển sang PCB nằm trong History/Home_before_PlaceWire.zip.

# PCB Home Rev D · Place + Wire

[Home_PCB.PcbDoc](Home_PCB.PcbDoc) là PCB của dự án. Bản sao [Home_78x46.PcbDoc](Home_78x46.PcbDoc) có cùng bố trí tại thời điểm xuất. [Ảnh bố trí](Home_PlaceWire.png) hiển thị cả hai lớp đồng khi nhìn từ mặt trên. Nếu Altium đang mở bản trống hoặc bản vừa chạy ECO còn dấu *, hãy mở lại bản trên đĩa và tránh ghi đè bằng tab cũ. Bản sao layout nằm trong History/Home_78x46.zip.

## Đọc và lắp bo

- Bo 78 × 46 mm, linh kiện ở mặt trên. Hàn các điện trở, tụ gốm và linh kiện bán dẫn SMD trước khi lắp đế, còi và module. Cổng Type-C trên U1 hướng ra cạnh trên. Đế U1 cần đủ cao để đầu cáp cắm hết hành trình.
- J4 và J3 ở mép trên. Nhìn từ trên với cổng USB ở phía trên, J4 từ trái sang phải là âm và dương quạt. J3 là tín hiệu, +5 V, GND. C8 để trống mặc định.
- J2 sát mép dưới, từ trái sang phải là AO, DO, GND, 5 V. DO để trống. Dùng dây nối nếu module MQ-6 hoặc vỏ cảm biến hướng vào trong gây vướng. Giữ bộ gia nhiệt xa DHT11. Đặt DHT11 đứng ở U2, chân 1 cạnh dấu +.
- J5 từ trái sang phải là C, B, E. Pad vuông bên phải là chân 1 (E). Xác định chân thật của 2N2222 trước khi cắm. Đầu có vạch của D1 và D2 nằm về phía chữ K. BZ1 có cực dương ở bên trái, bước chân 7,62 mm. Khoảng trống kiểm theo còi đường kính 12,4 mm.
- Chỉ dùng nguồn 5 V từ USB-C trên U1. Kiểm tra giới hạn dòng qua kit như phần cấp điện ở trên. Đường 5 V trên PCB không chứng minh kit có thể cấp đủ dòng cho quạt và servo khởi động cùng lúc.

## Kiểm tra trước khi sản xuất

Toàn bộ 18 net đã được đi dây, kể cả GND. Chưa tạo polygon. Khi phủ GND trên hai lớp, giữ trống vùng ANT / NO COPPER. Hai hình chữ nhật Keep-Out theo tọa độ mm từ góc trái dưới bao gồm X 22,7–41,1, Y 7–23,5 và X 29–41, Y 23,5–30. Xác nhận vị trí anten trên kit thật và thử kết nối Wi-Fi sau khi lắp vỏ. Tham khảo [hướng dẫn bố trí anten của Espressif](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c3/pcb-layout-design.html).

| Hạng mục đọc lại từ PcbDoc | Kết quả |
|---|---|
| Footprint, pad, đường đồng và via | 33, 96, 178 đoạn, 11 via xuyên lớp |
| Đối chiếu nhật ký ECO với sơ đồ | 86 pad có net, 10 pad để trống kể cả chân 3 DHT11 |
| Kiểm tra hình học theo hai lớp | 18 nhóm liên thông cho 18 net, không phát hiện chạm khác net hay đứt kết nối |
| Khoảng cách nhỏ nhất giữa hai net | 0,27 mm |
| Khoảng cách nhỏ nhất từ đồng tới mép | 0,91 mm |
| Tín hiệu và nguồn | Tín hiệu thường 0,30 mm, nhánh nguồn chính đến 1,25 mm |
| Via | Pad 0,70 mm, lỗ 0,30 mm |
| Mô hình | 30 thân 3D từ thư viện. Q1, Q5, Q6 dùng footprint 2N7002 có sẵn, không có thân 3D |

Đây là kết quả kiểm tra tệp độc lập. Chưa chạy DRC trong Altium hay thử bo thật. Trước khi đặt mạch, kiểm tra lại liên kết schematic–PCB, lỗ U1, chiều linh kiện, lớp Keep-Out và khoảng trống cho các module. Sau khi phủ đồng, chạy Repour All và Design Rule Check, kiểm tra cả Un-Routed Net, Short-Circuit, Clearance, Solder Mask và Silkscreen.

Trong bản ZIP có các tệp Placement.csv, Wires.csv và Vias.csv để đối chiếu tọa độ. Placement dùng gốc từng footprint trong thư viện, không dùng làm tọa độ máy gắp linh kiện.
