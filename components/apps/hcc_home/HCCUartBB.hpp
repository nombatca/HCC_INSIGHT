/*
 * HCCUartBB: đọc log UART của baseband (modem) iPhone qua cổng J-DEBUG.
 *
 * Tái dùng điểm tap mạch chuyển mức của RFFE: UART_BB_TXD nối vào dây SDATA (GPIO của RFFE, mặc định GPIO3),
 * DIR của shifter để mức 0 = chiều nhận (1,8 V -> 3,3 V vào P4). NHẬN (RX) trên SDATA/GPIO3; có thể GỬI (TX)
 * trên SCLK/GPIO2 ở chiều phát (DIR_SCLK=1) để đẩy lệnh vào AP_UART_RXD. Mượn chân qua
 * HCCRffe::claimPins() để không đụng RFFE/SPMI; trả lại khi stop().
 *
 * Byte nhận được đưa vào vòng đệm (PSRAM); giao diện lấy phần log mới nhất để hiển thị và lưu ra thẻ SD.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace HCCUartBB {

// Bắt đầu đọc UART ở tốc độ baud. Trả false + err nếu lỗi (chân bận, hết RAM, không cài được driver).
bool start(uint32_t baud, char *err, size_t err_size);

// Dừng: xoá driver UART, trả chân cho RFFE. An toàn gọi nhiều lần.
void stop(void);

bool running(void);
uint32_t baud(void);
int rxPin(void);  // chân GPIO đang dùng làm RX (-1 nếu chưa cấu hình)

// Tăng mỗi khi có byte mới -> giao diện biết để vẽ lại.
uint32_t serial(void);
uint32_t totalBytes(void);  // tổng số byte đã nhận từ lúc start/clear

// Chép tối đa cap byte MỚI NHẤT (cũ -> mới) vào out. Trả số byte chép được.
int readTail(char *out, int cap);

// Gửi chuỗi ra TX (dây SCLK/GPIO2 -> shifter chiều phát -> AP_UART_RXD). Chỉ khi đang chạy.
// Dùng để đẩy lệnh/Enter vào bootloader (vd gửi "\r"). Trả số byte đã gửi.
int sendText(const char *s);

// Xoá vòng đệm log.
void clear(void);

// Tự dò baud: đo độ rộng xung ngắn nhất trên dây RX (~300ms) -> ước lượng baud (Hz). 0 nếu không đủ tín hiệu.
// Tạm dừng UART nếu đang chạy để đọc chân thô; giao diện tự khởi động lại ở baud dò được.
uint32_t detectBaud(void);

// Đảo cực RX: dùng khi tín hiệu UART bị đảo (idle mức thấp / mạch chuyển mức đảo) -> baud nào cũng ra rác.
// Đặt trước start(); đang chạy thì gọi start() lại để áp dụng.
void setInvert(bool inv);
bool invert(void);

}  // namespace HCCUartBB
