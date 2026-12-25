/*
 * HCCI2CBB: I2C bit-bang GIẢ LẬP OPEN-DRAIN qua mạch chuyển mức một chiều LVC1T45 + chân DIR.
 *
 * Mạch RFFE (SCLK/SDATA + DIR) là buffer push-pull một chiều, không làm I2C chủ động được với ngoại vi i2c
 * cứng (ACK của slave không về). Nhưng vì I2C chậm, ta tự bit-bang và điều khiển DIR để giả lập open-drain:
 *   - Kéo 0: DIR = 1 (P4 -> bus), chân dữ liệu xuất mức 0.
 *   - Nhả 1 / đọc: DIR = 0 (bus -> P4), chân dữ liệu thành INPUT; bus do pull-up kéo cao hoặc slave kéo thấp.
 * Nhờ vậy cùng một mạch chạy được cả RFFE (push-pull nhanh) lẫn I2C/EEPROM (open-drain). Cần điện trở kéo
 * lên phía bus (2,2–4,7k) và DIR mức 0 = chiều nhận.
 *
 * Chân lấy từ cấu hình RFFE (SCLK/SDATA + DIR_SCLK/DIR_SDATA). swap: đổi vai SCL<->SDA (nối ngược dây).
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace HCCI2CBB {

void setSpeed(uint32_t hz);  // tốc độ ~ (mặc định 100k; I2C chậm nên 50–100k an toàn với shifter)
void setSwap(bool swap);     // đổi vai SCL<->SDA (và DIR tương ứng)
bool swap(void);

// Cấu hình chân + mượn chân từ RFFE. Trả false + err nếu chân bận/chưa cấu hình.
bool begin(char *err, size_t err_size);
void end(void);  // nhả bus (DIR=0), trả chân cho RFFE

// Bus có rảnh không: nhả cả SCL/SDA, true nếu cả hai lên mức cao (có pull-up, không bị giữ thấp).
// Gọi sau begin(). SDA/SCL kẹt thấp -> mọi địa chỉ sẽ ACK giả.
bool busIdle(void);

// Dò 1 địa chỉ 7-bit: START, addr|W, đọc ACK, STOP. Yêu cầu ACK 2 lần liên tiếp -> lọc ACK giả do nhiễu.
bool probe(uint8_t addr7);

// Ghi: START, addr|W, [prefix...], [data...], STOP. true nếu mọi byte được ACK.
bool writeMem(uint8_t addr7, const uint8_t *prefix, int nprefix, const uint8_t *data, int ndata);

// Đọc: START, addr|W, [prefix...], REPEATED START, addr|R, đọc ndata byte (ACK hết trừ byte cuối NACK), STOP.
bool readMem(uint8_t addr7, const uint8_t *prefix, int nprefix, uint8_t *out, int ndata);

}  // namespace HCCI2CBB
