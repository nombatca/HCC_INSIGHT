#include "HCCSpiNor.hpp"

#include <string.h>

#ifdef ESP_PLATFORM

#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"

// Chân mặc định = header tool ngoài (trùng chân RFFE/shifter). Chỉnh ở đây nếu rig khác.
#ifndef CONFIG_HCC_RFFE_SCLK_GPIO
#define CONFIG_HCC_RFFE_SCLK_GPIO 2
#endif
#ifndef CONFIG_HCC_RFFE_SDATA_GPIO
#define CONFIG_HCC_RFFE_SDATA_GPIO 3
#endif
#ifndef CONFIG_HCC_RFFE_DIR_SCLK_GPIO
#define CONFIG_HCC_RFFE_DIR_SCLK_GPIO 4
#endif
#ifndef CONFIG_HCC_RFFE_DIR_SDATA_GPIO
#define CONFIG_HCC_RFFE_DIR_SDATA_GPIO 5
#endif

namespace HCCSpiNor {
namespace {

constexpr int PIN_SCK = CONFIG_HCC_RFFE_SCLK_GPIO;    // GPIO2
constexpr int PIN_MOSI = CONFIG_HCC_RFFE_SDATA_GPIO;  // GPIO3
constexpr int PIN_CS = CONFIG_HCC_RFFE_DIR_SCLK_GPIO;   // GPIO4
constexpr int PIN_MISO = CONFIG_HCC_RFFE_DIR_SDATA_GPIO; // GPIO5

bool s_running = false;

inline void sck(int v) { gpio_set_level((gpio_num_t)PIN_SCK, v); }
inline void mosi(int v) { gpio_set_level((gpio_num_t)PIN_MOSI, v); }
inline void cs(int v) { gpio_set_level((gpio_num_t)PIN_CS, v); }
inline int miso(void) { return gpio_get_level((gpio_num_t)PIN_MISO); }
inline void dly(void) { /* ~vài MHz; thêm nop nếu dây dài */ }

// SPI mode 0, MSB first: đặt MOSI khi SCK thấp, nhịp SCK lên lấy mẫu MISO, rồi SCK xuống.
uint8_t xfer(uint8_t out)
{
    uint8_t in = 0;
    for (int i = 7; i >= 0; --i) {
        mosi((out >> i) & 1);
        dly();
        sck(1);
        dly();
        in = (uint8_t)((in << 1) | (miso() & 1));
        sck(0);
    }
    return in;
}

void cmdAddr(uint8_t cmd, uint32_t addr)
{
    xfer(cmd);
    xfer((uint8_t)(addr >> 16));
    xfer((uint8_t)(addr >> 8));
    xfer((uint8_t)(addr));
}

void writeEnable(void)
{
    cs(0);
    xfer(0x06);
    cs(1);
}

uint8_t readStatus(void)
{
    cs(0);
    xfer(0x05);
    uint8_t s = xfer(0x00);
    cs(1);
    return s;
}

// Chờ WIP (bit0 status) = 0, tối đa timeout_ms.
bool waitReady(uint32_t timeout_ms)
{
    const int64_t t0 = esp_timer_get_time();
    while ((readStatus() & 0x01)) {
        if ((esp_timer_get_time() - t0) > (int64_t)timeout_ms * 1000) {
            return false;
        }
    }
    return true;
}

const char *mfrName(uint8_t m)
{
    switch (m) {
    case 0xEF: return "Winbond";
    case 0xC2: return "Macronix";
    case 0x20: return "Micron";
    case 0xC8: return "GigaDevice";
    case 0xBF: return "SST";
    case 0x1F: return "Adesto/Atmel";
    case 0x9D: return "ISSI";
    case 0x01: return "Cypress";
    case 0x8C: return "ESMT";
    default: return "?";
    }
}

}  // namespace

bool begin(char *err, size_t es)
{
    gpio_config_t out = {};
    out.pin_bit_mask = (1ULL << PIN_SCK) | (1ULL << PIN_MOSI) | (1ULL << PIN_CS);
    out.mode = GPIO_MODE_OUTPUT;
    if (gpio_config(&out) != ESP_OK) {
        if (err && es) snprintf(err, es, "Cấu hình chân ra lỗi");
        return false;
    }
    gpio_config_t in = {};
    in.pin_bit_mask = (1ULL << PIN_MISO);
    in.mode = GPIO_MODE_INPUT;
    in.pull_up_en = GPIO_PULLUP_ENABLE;
    gpio_config(&in);

    cs(1);   // CS nghỉ mức cao
    sck(0);  // SPI mode 0: clock nghỉ mức thấp
    mosi(0);
    s_running = true;
    return true;
}

void end(void)
{
    s_running = false;
}

bool running(void) { return s_running; }

Info identify(void)
{
    Info f = {};
    cs(0);
    xfer(0x9F);
    f.mfr = xfer(0x00);
    f.type = xfer(0x00);
    f.capacity = xfer(0x00);
    cs(1);
    // Hợp lệ khi không phải toàn 0x00 / 0xFF (không có chip / bus chết).
    const bool allff = (f.mfr == 0xFF && f.type == 0xFF && f.capacity == 0xFF);
    const bool all00 = (f.mfr == 0x00 && f.type == 0x00 && f.capacity == 0x00);
    f.ok = !allff && !all00;
    f.size = (f.capacity >= 0x10 && f.capacity <= 0x1B) ? (1u << f.capacity) : 0;
    snprintf(f.mfr_name, sizeof(f.mfr_name), "%s", mfrName(f.mfr));
    return f;
}

bool readData(uint32_t addr, uint8_t *buf, uint32_t len)
{
    if (buf == nullptr) return false;
    cs(0);
    cmdAddr(0x03, addr);
    for (uint32_t i = 0; i < len; ++i) {
        buf[i] = xfer(0x00);
    }
    cs(1);
    return true;
}

bool writeData(uint32_t addr, const uint8_t *buf, uint32_t len)
{
    if (buf == nullptr) return false;
    uint32_t done = 0;
    while (done < len) {
        const uint32_t page_off = (addr + done) & 0xFF;
        uint32_t chunk = 256 - page_off;  // không vượt ranh giới trang 256B
        if (chunk > len - done) chunk = len - done;
        writeEnable();
        cs(0);
        cmdAddr(0x02, addr + done);
        for (uint32_t i = 0; i < chunk; ++i) {
            xfer(buf[done + i]);
        }
        cs(1);
        if (!waitReady(50)) return false;  // page program ~vài ms
        done += chunk;
    }
    return true;
}

bool eraseSector(uint32_t addr)
{
    writeEnable();
    cs(0);
    cmdAddr(0x20, addr);
    cs(1);
    return waitReady(1000);  // sector erase ~vài trăm ms
}

bool eraseChip(void)
{
    writeEnable();
    cs(0);
    xfer(0xC7);
    cs(1);
    return waitReady(200000);  // chip erase có thể tới hàng chục giây+
}

int sckPin(void) { return PIN_SCK; }
int mosiPin(void) { return PIN_MOSI; }
int misoPin(void) { return PIN_MISO; }
int csPin(void) { return PIN_CS; }

}  // namespace HCCSpiNor

#else  // host stub

namespace HCCSpiNor {
bool begin(char *, size_t) { return false; }
void end(void) {}
bool running(void) { return false; }
Info identify(void) { return Info{}; }
bool readData(uint32_t, uint8_t *, uint32_t) { return false; }
bool writeData(uint32_t, const uint8_t *, uint32_t) { return false; }
bool eraseSector(uint32_t) { return false; }
bool eraseChip(void) { return false; }
int sckPin(void) { return -1; }
int mosiPin(void) { return -1; }
int misoPin(void) { return -1; }
int csPin(void) { return -1; }
}  // namespace HCCSpiNor

#endif
