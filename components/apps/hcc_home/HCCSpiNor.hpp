/*
 * HCCSpiNor: đọc/ghi/xoá SPI NOR flash bằng bit-bang 4 dây.
 * Tên chân theo sơ đồ Apple: CLK (SCK), COPI (MOSI/DI), CIPO (MISO/DO), CS.
 *
 * Chân mặc định: CLK=GPIO28, COPI=GPIO29, CIPO=GPIO30, CS=GPIO31.
 * ⚠️ Chip 1,8V phải qua mạch chuyển mức cho ĐỦ 4 dây; chip 3,3V nối thẳng được.
 * Lệnh chuẩn: 0x9F JEDEC ID, 0x03 read, 0x06 WREN, 0x05 RDSR, 0x02 page program,
 * 0x20 sector erase 4KB, 0xC7 chip erase. Địa chỉ 3 byte (tới 16MB).
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace HCCSpiNor {

struct Info {
    bool ok;            // đọc JEDEC hợp lệ (không phải 0x00/0xFF toàn phần)
    uint8_t mfr;        // 0x1D (manufacturer id)
    uint8_t type;       // memory type
    uint8_t capacity;   // capacity code (size = 1<<capacity)
    uint32_t size;      // byte (0 nếu không suy ra được)
    char mfr_name[20];  // tên hãng (nếu biết)
};

// Cấu hình chân + GPIO. Trả false + err nếu chân bận.
bool begin(char *err, size_t es);
void end(void);
bool running(void);

// JEDEC ID (0x9F) -> Info.
Info identify(void);

// Đọc len byte từ addr. Trả false nếu lỗi tham số.
bool readData(uint32_t addr, uint8_t *buf, uint32_t len);

// Ghi (tự WREN + page program 256B, chờ WIP). KHÔNG tự xoá - phải erase trước.
bool writeData(uint32_t addr, const uint8_t *buf, uint32_t len);

// Xoá 1 sector 4KB chứa addr (0x20) / xoá toàn chip (0xC7). Chờ xong.
bool eraseSector(uint32_t addr);
bool eraseChip(void);

int sckPin(void);
int mosiPin(void);
int misoPin(void);
int csPin(void);

}  // namespace HCCSpiNor
