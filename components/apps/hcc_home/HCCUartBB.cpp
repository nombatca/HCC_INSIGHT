#include "HCCUartBB.hpp"

#ifdef ESP_PLATFORM

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "HCCRffe.hpp"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_cpu.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_private/esp_clk.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "hcc_cores.h"
#include "soc/gpio_reg.h"
#include "soc/soc.h"

#ifndef CONFIG_HCC_RFFE_SDATA_GPIO
#define CONFIG_HCC_RFFE_SDATA_GPIO 3
#endif
#ifndef CONFIG_HCC_RFFE_SCLK_GPIO
#define CONFIG_HCC_RFFE_SCLK_GPIO 2
#endif
#ifndef CONFIG_HCC_RFFE_DIR_SCLK_GPIO
#define CONFIG_HCC_RFFE_DIR_SCLK_GPIO -1
#endif
#ifndef CONFIG_HCC_RFFE_DIR_SDATA_GPIO
#define CONFIG_HCC_RFFE_DIR_SDATA_GPIO -1
#endif

namespace HCCUartBB {

namespace {

const char *TAG = "HCCUartBB";
constexpr uart_port_t PORT = UART_NUM_1;
constexpr int RX_PIN = CONFIG_HCC_RFFE_SDATA_GPIO;  // dùng dây SDATA (mặc định GPIO3) qua mạch chuyển mức
constexpr int TX_PIN = CONFIG_HCC_RFFE_SCLK_GPIO;   // dùng dây SCLK (mặc định GPIO2), chiều phát (DIR_SCLK=1)
constexpr int kRingBytes = 16384;                   // vòng đệm log (PSRAM)

SemaphoreHandle_t s_lock = nullptr;
volatile bool s_running = false;
volatile bool s_stop = false;
uint8_t *s_ring = nullptr;
uint32_t s_head = 0;   // vị trí ghi kế
uint32_t s_count = 0;  // số byte đang có (<= kRingBytes)
volatile uint32_t s_serial = 0;
volatile uint32_t s_total = 0;
uint32_t s_baud = 115200;
bool s_invert = false;

inline void lock(void)
{
    if (s_lock) {
        xSemaphoreTake(s_lock, portMAX_DELAY);
    }
}
inline void unlock(void)
{
    if (s_lock) {
        xSemaphoreGive(s_lock);
    }
}

void pushBytes(const uint8_t *d, int n)
{
    lock();
    for (int i = 0; i < n; ++i) {
        s_ring[s_head] = d[i];
        s_head = (s_head + 1) % kRingBytes;
        if (s_count < (uint32_t)kRingBytes) {
            ++s_count;
        }
    }
    s_total += (uint32_t)n;
    ++s_serial;
    unlock();
}

void readerTask(void *)
{
    uint8_t buf[256];
    while (!s_stop) {
        const int n = uart_read_bytes(PORT, buf, sizeof(buf), pdMS_TO_TICKS(50));
        if (n > 0) {
            pushBytes(buf, n);
        }
    }
    // TỰ DỌN trong chính task đọc (không để stop() ở luồng khác gọi uart_driver_delete đồng thời -> hỏng
    // spinlock/khoá khi hai luồng cùng teardown). stop() chỉ ra lệnh dừng và chờ s_running = false.
    uart_driver_delete(PORT);
    HCCRffe::releasePins();
    ESP_LOGI(TAG, "UART baseband dừng (tổng %u byte)", (unsigned)s_total);
    s_running = false;  // đặt SAU cùng để stop() biết đã dọn xong
    vTaskDelete(nullptr);
}

void setDirReceive(void)
{
    // DIR của mạch chuyển mức = mức 0 -> chiều nhận (1,8 V phía main -> 3,3 V vào P4).
    uint64_t mask = 0;
    if (CONFIG_HCC_RFFE_DIR_SCLK_GPIO >= 0) {
        mask |= (1ULL << (CONFIG_HCC_RFFE_DIR_SCLK_GPIO & 63));
    }
    if (CONFIG_HCC_RFFE_DIR_SDATA_GPIO >= 0) {
        mask |= (1ULL << (CONFIG_HCC_RFFE_DIR_SDATA_GPIO & 63));
    }
    if (mask == 0) {
        return;
    }
    gpio_config_t dc = {};
    dc.pin_bit_mask = mask;
    dc.mode = GPIO_MODE_OUTPUT;
    gpio_config(&dc);
    if (CONFIG_HCC_RFFE_DIR_SCLK_GPIO >= 0) {
        gpio_set_level((gpio_num_t)CONFIG_HCC_RFFE_DIR_SCLK_GPIO, 0);
    }
    if (CONFIG_HCC_RFFE_DIR_SDATA_GPIO >= 0) {
        gpio_set_level((gpio_num_t)CONFIG_HCC_RFFE_DIR_SDATA_GPIO, 0);
    }
}

// Đặt kênh SCLK (TX) sang chiều PHÁT: DIR_SCLK = 1 -> P4 đẩy ra bus (3,3V -> 1,8V tới AP_UART_RXD).
// Gọi SAU khi UART đã nắm chân GPIO2 (idle mức cao) để không tạo xung start giả.
void setTxDrive(void)
{
    if (CONFIG_HCC_RFFE_DIR_SCLK_GPIO >= 0) {
        gpio_set_level((gpio_num_t)CONFIG_HCC_RFFE_DIR_SCLK_GPIO, 1);
    }
}

}  // namespace

bool start(uint32_t baud, char *err, size_t es)
{
    if (s_running) {
        return true;
    }
    if (baud == 0) {
        snprintf(err, es, "Baud không hợp lệ");
        return false;
    }
    if (s_lock == nullptr) {
        s_lock = xSemaphoreCreateMutex();
        if (s_lock == nullptr) {
            snprintf(err, es, "Hết RAM (mutex)");
            return false;
        }
    }
    if (s_ring == nullptr) {
        s_ring = (uint8_t *)heap_caps_malloc(kRingBytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (s_ring == nullptr) {
            s_ring = (uint8_t *)malloc(kRingBytes);
        }
        if (s_ring == nullptr) {
            snprintf(err, es, "Hết RAM cho bộ đệm log");
            return false;
        }
    }
    if (RX_PIN < 0) {
        snprintf(err, es, "Chưa cấu hình chân RX");
        return false;
    }
    if (!HCCRffe::claimPins()) {
        snprintf(err, es, "Chân SDATA đang bận (RFFE/SPMI)");
        return false;
    }

    setDirReceive();

    uart_config_t uc = {};
    uc.baud_rate = (int)baud;
    uc.data_bits = UART_DATA_8_BITS;
    uc.parity = UART_PARITY_DISABLE;
    uc.stop_bits = UART_STOP_BITS_1;
    uc.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    uc.source_clk = UART_SCLK_DEFAULT;

    esp_err_t r = uart_driver_install(PORT, 4096, 0, 0, nullptr, 0);
    if (r != ESP_OK) {
        HCCRffe::releasePins();
        snprintf(err, es, "uart_driver_install: %s", esp_err_to_name(r));
        return false;
    }
    r = uart_param_config(PORT, &uc);
    if (r == ESP_OK) {
        // TX = GPIO2 (kênh SCLK) để gửi lệnh vào AP_UART_RXD; RX = GPIO3 (SDATA).
        r = uart_set_pin(PORT, TX_PIN, RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    }
    if (r == ESP_OK) {
        uart_set_line_inverse(PORT, s_invert ? UART_SIGNAL_RXD_INV : UART_SIGNAL_INV_DISABLE);
    }
    if (r != ESP_OK) {
        uart_driver_delete(PORT);
        HCCRffe::releasePins();
        snprintf(err, es, "Cấu hình UART lỗi: %s", esp_err_to_name(r));
        return false;
    }

    // UART đã giữ GPIO2 ở mức cao (idle); giờ cho shifter đẩy ra bus.
    setTxDrive();

    s_baud = baud;
    s_stop = false;
    s_running = true;
    if (xTaskCreatePinnedToCore(readerTask, "hcc_uartbb", 6144, nullptr, 5, nullptr, HCC_CORE_WORK) != pdPASS) {
        s_running = false;
        uart_driver_delete(PORT);
        HCCRffe::releasePins();
        snprintf(err, es, "Không tạo được task đọc");
        return false;
    }
    ESP_LOGI(TAG, "UART baseband bắt đầu: RX=GPIO%d, baud=%u", RX_PIN, (unsigned)baud);
    return true;
}

void stop(void)
{
    if (!s_running) {
        return;
    }
    s_stop = true;
    // Chờ task đọc tự dọn (xoá driver + trả chân) rồi đặt s_running = false. Không teardown ở đây.
    for (int i = 0; i < 80 && s_running; ++i) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

bool running(void) { return s_running; }
uint32_t baud(void) { return s_baud; }
int rxPin(void) { return RX_PIN; }
void setInvert(bool inv) { s_invert = inv; }
bool invert(void) { return s_invert; }
uint32_t serial(void) { return s_serial; }
uint32_t totalBytes(void) { return s_total; }

int sendText(const char *s)
{
    if (!s_running || s == nullptr || s[0] == '\0') {
        return 0;
    }
    int n = (int)strlen(s);
    int w = uart_write_bytes(PORT, s, n);  // đẩy ra GPIO2 -> shifter -> AP_UART_RXD
    ESP_LOGI(TAG, "Gửi %d byte ra TX", w);
    return w;
}

int readTail(char *out, int cap)
{
    if (out == nullptr || cap <= 0) {
        return 0;
    }
    lock();
    int n = (int)s_count;
    if (n > cap) {
        n = cap;
    }
    // n byte mới nhất kết thúc tại s_head: bắt đầu tại (s_head - n) vòng.
    const uint32_t start = (s_head + (uint32_t)kRingBytes - (uint32_t)n) % kRingBytes;
    for (int i = 0; i < n; ++i) {
        out[i] = (char)s_ring[(start + (uint32_t)i) % kRingBytes];
    }
    unlock();
    return n;
}

void clear(void)
{
    lock();
    s_head = 0;
    s_count = 0;
    s_total = 0;
    ++s_serial;
    unlock();
}

uint32_t detectBaud(void)
{
    if (RX_PIN < 0 || RX_PIN >= 32) {
        return 0;
    }
    if (s_running) {
        stop();  // cần đọc chân thô
    }
    if (!HCCRffe::claimPins()) {
        return 0;
    }
    setDirReceive();
    gpio_config_t ic = {};
    ic.pin_bit_mask = 1ULL << RX_PIN;
    ic.mode = GPIO_MODE_INPUT;
    gpio_config(&ic);

    const uint32_t m = 1u << RX_PIN;
    const int cpu_hz = esp_clk_cpu_freq();
    const uint32_t win = (uint32_t)((uint64_t)cpu_hz * 300 / 1000);  // ~300ms tính theo chu kỳ CPU
    uint32_t min_delta = 0xFFFFFFFFu;
    int edges = 0;
    const uint32_t t0 = esp_cpu_get_cycle_count();
    uint32_t last_edge = t0;
    int last = (REG_READ(GPIO_IN_REG) & m) ? 1 : 0;
    // Đo delta giữa các cạnh; cạnh ngắn nhất ~ 1 bit. Bị ngắt chen chỉ làm delta DÀI hơn nên min vẫn đúng.
    while ((esp_cpu_get_cycle_count() - t0) < win) {
        const int v = (REG_READ(GPIO_IN_REG) & m) ? 1 : 0;
        if (v != last) {
            const uint32_t now = esp_cpu_get_cycle_count();
            const uint32_t d = now - last_edge;
            if (d < min_delta) {
                min_delta = d;
            }
            last_edge = now;
            last = v;
            ++edges;
        }
    }
    HCCRffe::releasePins();

    if (edges < 20 || min_delta == 0xFFFFFFFFu || min_delta < 4) {
        return 0;  // không đủ tín hiệu / nhiễu
    }
    const double baud = (double)cpu_hz / (double)min_delta;  // 1 bit = min_delta chu kỳ
    if (baud < 1200.0 || baud > 4000000.0) {
        return 0;
    }
    return (uint32_t)(baud + 0.5);
}

}  // namespace HCCUartBB

#else  // !ESP_PLATFORM (host)

#include <string.h>

namespace HCCUartBB {
bool start(uint32_t, char *err, size_t es)
{
    if (err && es) {
        snprintf(err, es, "Chỉ chạy trên phần cứng");
    }
    return false;
}
void stop(void) {}
bool running(void) { return false; }
uint32_t baud(void) { return 0; }
int rxPin(void) { return -1; }
uint32_t serial(void) { return 0; }
uint32_t totalBytes(void) { return 0; }
int readTail(char *, int) { return 0; }
int sendText(const char *) { return 0; }
void clear(void) {}
uint32_t detectBaud(void) { return 0; }
void setInvert(bool) {}
bool invert(void) { return false; }
}  // namespace HCCUartBB

#endif
