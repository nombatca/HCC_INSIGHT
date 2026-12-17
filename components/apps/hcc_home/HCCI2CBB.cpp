#include "HCCI2CBB.hpp"

#ifdef ESP_PLATFORM

#include <stdio.h>

#include "HCCRffe.hpp"
#include "driver/gpio.h"
#include "esp_rom_sys.h"  // esp_rom_delay_us

#ifndef CONFIG_HCC_RFFE_SCLK_GPIO
#define CONFIG_HCC_RFFE_SCLK_GPIO 2
#endif
#ifndef CONFIG_HCC_RFFE_SDATA_GPIO
#define CONFIG_HCC_RFFE_SDATA_GPIO 3
#endif
#ifndef CONFIG_HCC_RFFE_DIR_SCLK_GPIO
#define CONFIG_HCC_RFFE_DIR_SCLK_GPIO -1
#endif
#ifndef CONFIG_HCC_RFFE_DIR_SDATA_GPIO
#define CONFIG_HCC_RFFE_DIR_SDATA_GPIO -1
#endif

namespace HCCI2CBB {

namespace {

// Chân vật lý (A = phía P4, DIR điều khiển chiều buffer).
int s_scl = CONFIG_HCC_RFFE_SCLK_GPIO;
int s_sda = CONFIG_HCC_RFFE_SDATA_GPIO;
int s_dir_scl = CONFIG_HCC_RFFE_DIR_SCLK_GPIO;
int s_dir_sda = CONFIG_HCC_RFFE_DIR_SDATA_GPIO;
bool s_swap = false;
uint32_t s_speed = 100000;
int s_half_us = 5;  // nửa chu kỳ
bool s_begun = false;

inline void delayHalf(void) { esp_rom_delay_us(s_half_us); }

// Kéo một dây xuống 0 (open-drain): DIR=1 (P4->bus) rồi xuất 0.
inline void lineLow(int pin, int dir)
{
    if (dir >= 0) {
        gpio_set_level((gpio_num_t)dir, 1);  // A->B: buffer đẩy ra bus
    }
    gpio_set_level((gpio_num_t)pin, 0);
    gpio_set_direction((gpio_num_t)pin, GPIO_MODE_OUTPUT);
}

// Nhả một dây (open-drain cao): chân thành INPUT trước, rồi DIR=0 (bus->P4) để đọc mức bus.
inline void lineRelease(int pin, int dir)
{
    gpio_set_direction((gpio_num_t)pin, GPIO_MODE_INPUT);
    if (dir >= 0) {
        gpio_set_level((gpio_num_t)dir, 0);  // B->A: buffer đưa mức bus về P4
    }
}

inline int lineRead(int pin) { return gpio_get_level((gpio_num_t)pin); }

inline void sclLow(void) { lineLow(s_scl, s_dir_scl); }
inline void sdaLow(void) { lineLow(s_sda, s_dir_sda); }
inline void sdaRelease(void) { lineRelease(s_sda, s_dir_sda); }
inline int sdaRead(void) { return lineRead(s_sda); }

// Nhả SCL rồi chờ slave nhả (clock stretching), tối đa ~2ms.
inline void sclHighWait(void)
{
    lineRelease(s_scl, s_dir_scl);
    for (int i = 0; i < 2000; ++i) {
        if (lineRead(s_scl)) {
            break;
        }
        esp_rom_delay_us(1);
    }
}

void i2cStart(void)
{
    sdaRelease();
    sclHighWait();
    delayHalf();
    sdaLow();
    delayHalf();
    sclLow();
}

void i2cStop(void)
{
    sdaLow();
    delayHalf();
    sclHighWait();
    delayHalf();
    sdaRelease();
    delayHalf();
}

void writeBit(int bit)
{
    if (bit) {
        sdaRelease();
    } else {
        sdaLow();
    }
    delayHalf();
    sclHighWait();
    delayHalf();
    sclLow();
}

int readBit(void)
{
    sdaRelease();
    delayHalf();
    sclHighWait();
    delayHalf();        // đọc ở CUỐI nhịp SCL cao -> SDA đủ thời gian lên (tránh ACK giả do pull-up chậm)
    const int b = sdaRead();
    sclLow();
    return b;
}

// Ghi 1 byte, trả true nếu nhận được ACK (SDA = 0 ở nhịp thứ 9).
bool writeByte(uint8_t v)
{
    for (int i = 0; i < 8; ++i) {
        writeBit((v & 0x80) ? 1 : 0);
        v <<= 1;
    }
    return readBit() == 0;  // 0 = ACK
}

// Đọc 1 byte; ack=true -> master ACK (còn đọc tiếp), false -> NACK (byte cuối).
uint8_t readByte(bool ack)
{
    uint8_t v = 0;
    for (int i = 0; i < 8; ++i) {
        v = (uint8_t)((v << 1) | (readBit() & 1));
    }
    writeBit(ack ? 0 : 1);  // ACK=0 để đọc tiếp, NACK=1 để kết thúc
    return v;
}

}  // namespace

void setSpeed(uint32_t hz)
{
    s_speed = hz ? hz : 100000;
    int h = (int)(500000u / s_speed);  // nửa chu kỳ (us)
    if (h < 2) {
        h = 2;  // kèm phí chuyển mode GPIO nên thực tế chậm hơn danh định
    }
    s_half_us = h;
}

void setSwap(bool sw) { s_swap = sw; }
bool swap(void) { return s_swap; }

bool begin(char *err, size_t es)
{
    if (s_begun) {
        return true;
    }
    if (!HCCRffe::claimPins()) {
        snprintf(err, es, "Chân đang bận (RFFE/SPMI)");
        return false;
    }
    // Ánh xạ chân theo swap (đổi cả dây dữ liệu lẫn DIR tương ứng).
    if (s_swap) {
        s_scl = CONFIG_HCC_RFFE_SDATA_GPIO;
        s_sda = CONFIG_HCC_RFFE_SCLK_GPIO;
        s_dir_scl = CONFIG_HCC_RFFE_DIR_SDATA_GPIO;
        s_dir_sda = CONFIG_HCC_RFFE_DIR_SCLK_GPIO;
    } else {
        s_scl = CONFIG_HCC_RFFE_SCLK_GPIO;
        s_sda = CONFIG_HCC_RFFE_SDATA_GPIO;
        s_dir_scl = CONFIG_HCC_RFFE_DIR_SCLK_GPIO;
        s_dir_sda = CONFIG_HCC_RFFE_DIR_SDATA_GPIO;
    }
    if (s_scl < 0 || s_sda < 0) {
        HCCRffe::releasePins();
        snprintf(err, es, "Chưa cấu hình chân SCL/SDA");
        return false;
    }
    // DIR là output; dây dữ liệu khởi tạo ở trạng thái nhả (cao).
    uint64_t dmask = 0;
    if (s_dir_scl >= 0) {
        dmask |= (1ULL << (s_dir_scl & 63));
    }
    if (s_dir_sda >= 0) {
        dmask |= (1ULL << (s_dir_sda & 63));
    }
    if (dmask) {
        gpio_config_t dc = {};
        dc.pin_bit_mask = dmask;
        dc.mode = GPIO_MODE_OUTPUT;
        gpio_config(&dc);
    }
    sclHighWait();
    sdaRelease();
    s_begun = true;
    return true;
}

void end(void)
{
    if (!s_begun) {
        return;
    }
    sdaRelease();
    lineRelease(s_scl, s_dir_scl);  // nhả, DIR về 0 (chiều nhận)
    HCCRffe::releasePins();
    s_begun = false;
}

bool busIdle(void)
{
    sdaRelease();
    lineRelease(s_scl, s_dir_scl);
    esp_rom_delay_us(s_half_us * 2);
    return lineRead(s_sda) == 1 && lineRead(s_scl) == 1;
}

bool probe(uint8_t addr7)
{
    // Yêu cầu ACK 2 lần liên tiếp -> lọc ACK giả (nhiễu, pull-up chậm, bus đang có master khác).
    for (int t = 0; t < 2; ++t) {
        i2cStart();
        const bool ack = writeByte((uint8_t)((addr7 << 1) | 0));
        i2cStop();
        if (!ack) {
            return false;
        }
        esp_rom_delay_us(s_half_us);
    }
    return true;
}

bool writeMem(uint8_t addr7, const uint8_t *prefix, int nprefix, const uint8_t *data, int ndata)
{
    i2cStart();
    bool ok = writeByte((uint8_t)((addr7 << 1) | 0));
    for (int i = 0; ok && i < nprefix; ++i) {
        ok = writeByte(prefix[i]);
    }
    for (int i = 0; ok && i < ndata; ++i) {
        ok = writeByte(data[i]);
    }
    i2cStop();
    return ok;
}

bool readMem(uint8_t addr7, const uint8_t *prefix, int nprefix, uint8_t *out, int ndata)
{
    i2cStart();
    bool ok = writeByte((uint8_t)((addr7 << 1) | 0));
    for (int i = 0; ok && i < nprefix; ++i) {
        ok = writeByte(prefix[i]);
    }
    if (ok) {
        i2cStart();  // repeated START
        ok = writeByte((uint8_t)((addr7 << 1) | 1));
    }
    if (ok) {
        for (int i = 0; i < ndata; ++i) {
            out[i] = readByte(i < ndata - 1);  // ACK hết trừ byte cuối
        }
    }
    i2cStop();
    return ok;
}

}  // namespace HCCI2CBB

#else  // host

#include <string.h>

namespace HCCI2CBB {
void setSpeed(uint32_t) {}
void setSwap(bool) {}
bool swap(void) { return false; }
bool begin(char *err, size_t es)
{
    if (err && es) {
        snprintf(err, es, "Chỉ chạy trên phần cứng");
    }
    return false;
}
void end(void) {}
bool busIdle(void) { return false; }
bool probe(uint8_t) { return false; }
bool writeMem(uint8_t, const uint8_t *, int, const uint8_t *, int) { return false; }
bool readMem(uint8_t, const uint8_t *, int, uint8_t *, int) { return false; }
}  // namespace HCCI2CBB

#endif
