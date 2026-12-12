# ESP32-C3 IoT Nodes — 6-node sensor/actuator network

Mã nguồn firmware cho **6 node ESP32-C3** báo trạng thái cảm biến và nhận lệnh điều khiển qua WiFi (HTTP + TLS), kèm sơ đồ chân.

Mỗi node là một sketch Arduino độc lập, có thể nạp riêng cho từng board.

## Danh sách node

| Node | Sketch | Cảm biến / cơ cấu chấp hành | GPIO |
|---|---|---|---|
| 1 | `node1_pir` | PIR AMS312 | PIR = 4 |
| 2 | `node2_relay_bh1750_pir` | Relay + PIR AMS312 + cảm biến ánh sáng BH1750 | Relay = 4, PIR = 3, SDA = 2, SCL = 1 |
| 3 | `node3_reed_pir` | Công tắc từ (reed) + PIR AMS312 | Reed = 4, PIR = 3 |
| 4 | `node4_mq11` | Cảm biến gas MQ-11 (digital + analog) | D0 = 3, A0 = 4 |
| 5 | `node5_lm393_irf520` | Module so sánh LM393 + MOSFET IRF520 (láy tải/bơm) | AO = 4, D0 = 3, Gate = 2 |
| 6 | `node6_relay_ir` | Relay + LED hồng ngoại | Relay = 4, IR = 3 |

File [`Wiring`](Wiring) là bản đồ chân gốc, dùng làm tham chiếu khi đấu dây.

> **Lưu ý node 4 và node 5:** thứ tự D0/A0 trên board thực tế có thể ngược với nhãn module. Node 4 đã được xác định:
> - **GPIO3 = D0** (digital, **LOW khi có gas**)
> - **GPIO4 = A0** (analog, điện áp tăng khi có gas)
>
> Node 5 dùng cùng cặp chân; nếu đọc ngược, đổi `PIN_AO` / `PIN_DO` trong sketch.

## Cấu hình trước khi nạp

Mỗi file `.ino` có 4 hằng số ở đầu file, **bắt buộc sửa** cho môi trường của bạn:

```cpp
#define WIFI_SSID    "YOUR_WIFI_SSID"
#define WIFI_PASS    "YOUR_WIFI_PASSWORD"
#define SERVER_URL   "https://your-server.example.com"
#define DEVICE_TOKEN "YOUR_DEVICE_TOKEN"
```

- `SERVER_URL`: địa chỉ server nhận dữ liệu.
- `DEVICE_TOKEN`: mã dùng chung giữa thiết bị và server (header `X-Dartc-Token`).

## Giao thức với server

Mỗi node định kỳ:

1. `POST {SERVER_URL}/__dartc/wifi/beat` — đăng ký thiết bị + trạng thái hiện tại.
2. `GET  {SERVER_URL}/__dartc/wifi/poll` — lấy lệnh đang chờ.
3. `POST {SERVER_URL}/__dartc/wifi/ack` — xác nhận đã thực thi lệnh.

Lệnh hỗ trợ: `ping`, `off`, `led`, `relay`, `pulse`.

Ví dụ body của beat:

```json
{
  "id": "node4-mq11",
  "firmware": "node4_mq11",
  "version": 1,
  "chip": "ESP32-C3",
  "ip": "192.168.1.50",
  "mac": "AA:BB:CC:DD:EE:FF",
  "rssi": -60,
  "state": { "gasDetected": false, "analog": 2210 }
}
```

## Build & nạp

### Arduino IDE
1. Cài board package **esp32** (Espressif).
2. Chọn board **ESP32C3 Dev Module**, bật **USB CDC On Boot**.
3. Mở sketch tương ứng trong thư mục node, sửa cấu hình, nạp.

### arduino-cli

```bash
# Nạp node 4
arduino-cli compile --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc node4_mq11
arduino-cli upload  --fqbn esp32:esp32:esp32c3:CDCOnBoot=cdc -p /dev/ttyACM0 node4_mq11
```

Nếu nhiều board cắm cùng lúc, dùng `/dev/serial/by-id/...` để chọn đúng cổng.

## Ghi chú kỹ thuật

- **Công suất phát WiFi:** một số board C3 bị méo tín hiệu ở 20 dBm do phối hợp trở kháng ăng-ten trên PCB, dẫn tới `reason=2 AUTH_EXPIRE`. Firmware đặt `WiFi.setTxPower(WIFI_POWER_11dBm)` (hoặc tự dò 11 → 8.5 → 14 → 20 dBm) để kết nối ổn định.
- **Giữ kết nối TLS:** các node dùng `HTTPClient` với `setReuse(true)` để tái sử dụng một kết nối TLS. Nếu mở handshake mới cho mọi request, board sóng yếu có thể mất 5–10 giây mỗi lần và vượt timeout.
- **`analogRead()` trên ESP32-C3** tắt đường digital của chân. Luôn gọi `pinMode(pin, INPUT)` lại trước khi `digitalRead()` nếu đã đọc analog trên cùng chân.
- **Giảm độ trễ:** `WiFi.setSleep(false)`.

## Cấu trúc thư mục

```
esp32-c3-iot-nodes/
├── Wiring                     # bản đồ chân
├── node1_pir/node1_pir.ino
├── node2_relay_bh1750_pir/...
├── node3_reed_pir/...
├── node4_mq11/...
├── node5_lm393_irf520/...
└── node6_relay_ir/...
```

## Giấy phép

MIT — xem [LICENSE](LICENSE).
