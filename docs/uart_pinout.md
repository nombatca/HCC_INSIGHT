# UART ANALYZE - pinout đọc log UART qua mạch chuyển mức

Thiết bị đọc UART (màn **UART ANALYZE**) dùng chung mạch chuyển mức 1,8V với RFFE:

| Dây rig | GPIO P4 | Vai trò | DIR |
|---|---|---|---|
| SDATA | GPIO3 | **RX** (nhận log từ main) | DIR_SDATA = 0 (chiều nhận) |
| SCLK  | GPIO2 | **TX** (gửi lệnh - nút GỬI CR) | DIR_SCLK = 1 (chiều phát) |

- Điện áp bus: **1,8V**. **GND nối chung** với main.
- Baud mặc định **115200** (sai thì bấm **DÒ BAUD**; Qualcomm đôi khi 1.5M/3M).
- Chiều: TX của main -> SDATA/GPIO3 (RX của rig); RX của main -> SCLK/GPIO2 (TX của rig).

## Điểm đấu theo máy (đã kiểm thực tế)

### iPhone 15 Pro Max - baseband (Qualcomm SDX70 "Olympic")
Đầu nối B2B của khối baseband:

| Nhãn trên main | -> dây rig | GPIO |
|---|---|---|
| `TXD` / `UART_B2B_TO_BB` | SDATA | GPIO3 (RX - nhận log) |
| `RXD` / `UART_B2B_FROM_BB` | SCLK | GPIO2 (TX - gửi, nút GỬI CR) |

- Điều then chốt: **dây SDATA/GPIO3 là chiều NHẬN (đọc log)**, dây SCLK/GPIO2 là chiều gửi.
  Trên board có thể ghi `TXD`/`RXD` hoặc `TO_BB`/`FROM_BB`; cắm chân mang log boot vào SDATA.
- Baud 115200. Log ra là **boot log modem Qualcomm** (flashless, nạp qua PCIe + Sahara từ AP).
- **Cần AP sống + boot** thì modem mới được nạp để có log.
- Ghi chú: 16PM/14PM trước đây "câm" nhiều khả năng do **sai chân**, không phải fuse. Tìm net
  `UART_B2B_FROM_BB` / `UART_B2B_TO_BB` (hoặc tương đương) trên các đời khác.

### Samsung Galaxy S22 Ultra (SM-S908U, Snapdragon 8 Gen 1) - UART hệ thống (AP)
Connector HDC25500:

| Net trên main | pin | -> dây rig | GPIO |
|---|---|---|---|
| `AP_UART_TXD` | HDC25500.10 | SDATA | GPIO3 (RX) |
| `AP_UART_RXD` | HDC25500.12 | SCLK | GPIO2 (TX) |

- Baud 115200. Ra log XBL/SBL của AP (Waipio). Retail chặn log sau UEFI ("Block Uart log /
  User Binary") - bình thường. Modem không có UART rời (tích hợp SoC); gạt sang CP UART bằng
  `*#9900#` nếu cần log modem.

## Nút PHÂN TÍCH
Nút **PHÂN TÍCH** trên màn UART ANALYZE quét log và chẩn đoán tiếng Việt:
- Log **AP** (Qualcomm Waipio / S22U): DDR_ABORT -> RAM, thiếu UFS -> ổ nhớ, auth -> firmware,
  chưa tới SBL1 -> nguồn/PMIC, "Block Uart log" -> phần cứng OK tới UEFI.
- Log **baseband** (iPhone 15 Olympic / modem): lỗi Sahara/PCIe -> link AP<->modem, DDR modem,
  auth firmware modem, dừng giữa chừng, hoặc "Baseband XBL khỏe" (tới SBL1 End + Q6).
