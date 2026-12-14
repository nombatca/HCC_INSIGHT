#include "HCCI2CMonitor.hpp"

#ifdef ESP_PLATFORM

#include <stdio.h>
#include <string.h>

#include "HCCSpmiBuffers.hpp"
#include "HCCSpmiSource.hpp"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "hcc_cores.h"

namespace HCCI2CMonitor {

namespace {

const char *TAG = "HCCI2CMon";

constexpr int kDetectEdges = 400;  // số cạnh cần để chắc chắn chiều dây (SCL đổi mức ~2x SDA)

SemaphoreHandle_t s_lock = nullptr;
volatile bool s_running = false;
volatile bool s_stop_req = false;
HCCSpmiSource::Params s_params;
Snapshot s_pub;
HCCSpmiBuffers::RawStore s_dummy_raw;  // nguồn PARLIO trực tiếp không dùng (chỉ file() mới nạp sóng)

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

// Engine = Feed: giải mã I2C theo luồng từ nguồn PARLIO.
class Engine : public HCCSpmiSource::Feed {
public:
    void begin(uint32_t hz)
    {
        _dec[0].reset();
        _dec[1].reset();
        // Cửa sổ ghép dự kiến W→STOP→R: 300 µs quy ra mẫu theo tần số lấy mẫu.
        const uint32_t win = (hz ? hz : 20000000) / 1000000 * 300;
        _dec[0].setMapWindow(win);
        _dec[1].setMapWindow(win);
        _sel = 0;
        _lines_known = false;
        _edges[0] = _edges[1] = 0;
        _prev = -1;
        _det_last = 0x01;
        _hz = hz ? hz : 1;
        _pos = 0;
        _t0 = esp_timer_get_time();
        _last_act = _t0;
        _last_pub = 0;
        _peak_khz = 0;
        _last_rises = 0;
        _last_rise_us = _t0;
        _lost_chunks = 0;
        _msg[0] = '\0';
        _wave_head = 0;
        _wave_count = 0;
    }

    void samples(const uint8_t *d, size_t n) override
    {
        if (n == 0) {
            return;
        }
        if (_lines_known) {
            feedSel(d, n);
        } else {
            detectAndFeed(d, n);
        }
        writeWave(d, n);  // giữ cửa sổ mẫu thô gần nhất cho đồ thị
        _pos += (uint64_t)n * 4;
        afterChunk();
    }

    // Chép cửa sổ mẫu thô gần nhất (cũ -> mới) cho giao diện vẽ. Trả số byte.
    int waveCopy(uint8_t *out, int cap, bool &swapped, bool &known, uint32_t &hz) const
    {
        swapped = (_sel == 1);
        known = _lines_known;
        hz = _hz;
        int cnt = (int)_wave_count;
        if (cnt > cap) {
            cnt = cap;
        }
        const uint32_t start = (_wave_count < (uint32_t)kWaveBytes) ? 0 : _wave_head;
        for (int i = 0; i < cnt; ++i) {
            out[i] = _wave[(start + i) % kWaveBytes];
        }
        return cnt;
    }

    void idle(uint64_t n) override
    {
        if (_lines_known) {
            _dec[_sel].idle(n);
        } else {
            _dec[0].idle(n);
            _dec[1].idle(n);
            _prev = -1;
        }
        _pos += n;
        afterChunk();
    }

    void lost(uint64_t n) override
    {
        ++_lost_chunks;
        if (_lines_known) {
            _dec[_sel].lost(n);
        } else {
            _dec[0].lost(n);
            _dec[1].lost(n);
            _prev = -1;
        }
        _pos += n;
        afterChunk();
    }

    void packet(const HCCSpmiDecode::Txn &) override {}  // nguồn 2-bit, không có gói giải sẵn
    HCCSpmiBuffers::RawStore &rawStore() override { return s_dummy_raw; }
    void setSampleHz(uint32_t hz) override { _hz = hz ? hz : 1; }

    // Nguồn PARLIO có thể tự đoán chiều; nhưng ta tự dò bằng đếm cạnh (ổn định hơn cho I2C) nên bỏ qua gợi ý
    // auto (o==0). Nếu nguồn ép chiều (o!=0) thì theo nguồn.
    void setOrientation(int o) override
    {
        if (o == 0 || _lines_known) {
            return;
        }
        _sel = (o == 2) ? 1 : 0;
        _lines_known = true;
    }

    void setDemo(bool) override {}
    void setFlags(uint32_t, uint32_t lost_chunks, uint32_t) override { _lost_chunks += lost_chunks; }
    bool stopRequested() override { return s_stop_req; }

    void message(const char *m) override
    {
        snprintf(_msg, sizeof(_msg), "%s", m);
        publish(true);
    }

    void finish(void)
    {
        _dec[_sel].flushMap();  // chốt pha ghi treo thành W-only
        publish(true);
    }

private:
    // Giải mã 1 chiều đã chốt: SCL = dây (_sel==1 ? 1 : 0). Dùng feedPacked (inline + bỏ-qua byte nghỉ).
    void feedSel(const uint8_t *d, size_t n) { _dec[_sel].feedPacked(d, n, _sel == 1); }

    // Ghi byte thô vào vòng đệm đồ thị (giữ kWaveBytes byte mới nhất). Rẻ: tối đa 1 memcpy <= 2 KB / chunk.
    void writeWave(const uint8_t *d, size_t n)
    {
        if (n >= (size_t)kWaveBytes) {
            memcpy(_wave, d + (n - kWaveBytes), kWaveBytes);
            _wave_head = 0;
            _wave_count = kWaveBytes;
            return;
        }
        size_t first = (size_t)kWaveBytes - _wave_head;
        if (first > n) {
            first = n;
        }
        memcpy(_wave + _wave_head, d, first);
        if (n > first) {
            memcpy(_wave, d + first, n - first);
        }
        _wave_head = (uint32_t)((_wave_head + n) % kWaveBytes);
        _wave_count += (uint32_t)n;
        if (_wave_count > (uint32_t)kWaveBytes) {
            _wave_count = kWaveBytes;
        }
    }

    // Chưa chốt chiều: giải mã SONG SONG cả hai chiều (không mất giao dịch đầu) + đếm cạnh để chọn.
    // Dùng feedPacked (inline + bỏ-qua byte đồng mức) cho CẢ hai bộ giải mã để theo kịp 20 MHz; đếm cạnh
    // trên đường riêng cũng bỏ-qua byte lặp đồng mức (byte đó không có cạnh nào).
    void detectAndFeed(const uint8_t *d, size_t n)
    {
        _dec[0].feedPacked(d, n, false);  // giả định SCL = dây 0
        _dec[1].feedPacked(d, n, true);   // giả định SCL = dây 1
        for (size_t i = 0; i < n; ++i) {
            const uint8_t v = d[i];
            if (v == _det_last && (v == 0x00 || v == 0x55 || v == 0xAA || v == 0xFF)) {
                continue;  // byte đồng mức lặp -> 0 cạnh
            }
            _det_last = v;
            uint8_t x = v;
            for (int k = 0; k < 4; ++k) {
                const int s = x & 3;
                x >>= 2;
                if (_prev >= 0) {
                    _edges[0] += (s ^ _prev) & 1;
                    _edges[1] += ((s ^ _prev) >> 1) & 1;
                }
                _prev = s;
            }
        }
        if (_edges[0] + _edges[1] > 0) {
            _last_act = esp_timer_get_time();
        }
        if (_edges[0] + _edges[1] >= kDetectEdges) {
            _sel = (_edges[1] > _edges[0]) ? 1 : 0;
            _lines_known = true;
            ESP_LOGI(TAG, "Nhận vai dây: SCL = dây %d (đổi mức %u / %u)", _sel, (unsigned)_edges[0],
                     (unsigned)_edges[1]);
        }
    }

    void afterChunk(void) { publish(false); }

    void publish(bool force)
    {
        const int64_t now = esp_timer_get_time();
        if (!force && now - _last_pub < 100000) {  // tối đa ~10 lần/giây
            return;
        }
        _last_pub = now;

        const HCCI2CStream::Decoder &dec = _dec[_sel];
        // Tần số SCL đỉnh (chỉ tham khảo): số cạnh lên / thời gian giữa 2 lần publish.
        const uint64_t rises = dec.sclRises();
        const int64_t dt = now - _last_rise_us;
        if (dt > 0 && rises > _last_rises) {
            const float khz = (float)((double)(rises - _last_rises) * 1e6 / (double)dt / 1000.0);
            if (khz > _peak_khz) {
                _peak_khz = khz;
            }
        }
        _last_rises = rises;
        _last_rise_us = now;

        lock();
        Snapshot &p = s_pub;
        p.running = s_running;
        p.lines_known = _lines_known;
        p.swapped = (_sel == 1);
        p.sample_hz = _hz;
        p.samples = dec.samples();
        p.lost = dec.lostSamples();
        p.lost_chunks = _lost_chunks;
        p.total_phases = dec.totalPhases();
        p.starts = dec.startCount();
        p.bytes_seen = dec.byteCount();
        p.elapsed_ms = (uint32_t)((now - _t0) / 1000);
        p.scl_khz_peak = _peak_khz;
        if (_msg[0]) {
            snprintf(p.msg, sizeof(p.msg), "%s", _msg);
        }
        if (!_lines_known) {
            p.state = (_edges[0] + _edges[1] > 0) ? State::DETECTING : State::WAIT_SIGNAL;
        } else if (_lost_chunks) {
            p.state = State::OVERFLOW;
        } else {
            p.state = (now - _last_act > 1000000) ? State::WAIT_SIGNAL : State::CAPTURING;
        }
        // Bộ đếm theo địa chỉ.
        p.naddr = dec.addrCount();
        if (p.naddr > HCCI2CStream::kMaxAddr) {
            p.naddr = HCCI2CStream::kMaxAddr;
        }
        for (int i = 0; i < p.naddr; ++i) {
            p.addr[i] = dec.addrStat(i);
        }
        // Pha gần nhất (0 = mới nhất).
        int nr = dec.recentCount();
        if (nr > kSnapRecent) {
            nr = kSnapRecent;
        }
        p.nrecent = nr;
        for (int i = 0; i < nr; ++i) {
            p.recent[i] = dec.recent(i);
        }
        // Bản đồ thanh ghi.
        int nrg = dec.regCount();
        if (nrg > kSnapRegs) {
            nrg = kSnapRegs;
        }
        p.nreg = nrg;
        for (int i = 0; i < nrg; ++i) {
            p.reg[i] = dec.regCell(i);
        }
        // Bảng map giao dịch.
        int nmp = dec.mapCount();
        if (nmp > kSnapMap) {
            nmp = kSnapMap;
        }
        p.nmap = nmp;
        for (int i = 0; i < nmp; ++i) {
            p.map[i] = dec.mapEntry(i);
        }
        unlock();
    }

    HCCI2CStream::Decoder _dec[2];
    int _sel = 0;
    bool _lines_known = false;
    uint32_t _edges[2] = {0, 0};
    int _prev = -1;
    uint8_t _det_last = 0x01;
    uint32_t _hz = 1;
    uint64_t _pos = 0;
    int64_t _t0 = 0, _last_act = 0, _last_pub = 0, _last_rise_us = 0;
    uint64_t _last_rises = 0;
    float _peak_khz = 0;
    uint32_t _lost_chunks = 0;
    char _msg[128];
    uint8_t _wave[kWaveBytes];  // vòng đệm mẫu thô cho đồ thị
    uint32_t _wave_head = 0;    // vị trí ghi kế
    uint32_t _wave_count = 0;   // số byte đã có (<= kWaveBytes)
};

Engine s_eng;

void captureTask(void *)
{
    HCCSpmiSource::Source *src = HCCSpmiSource::parlio();
    char err[200] = "";
    const bool ok = src->run(s_params, s_eng, err, sizeof(err));
    s_eng.finish();
    lock();
    Snapshot &p = s_pub;
    p.running = false;
    if (!ok) {
        snprintf(p.msg, sizeof(p.msg), "%s", err[0] ? err : "Lỗi nguồn PARLIO");
        p.state = State::ERROR;
    } else {
        if (!p.lines_known && p.total_phases == 0) {
            snprintf(p.msg, sizeof(p.msg),
                     "KHÔNG TÍN HIỆU: chưa thấy hoạt động SCL/SDA (dây đo, mạch chuyển mức, main đã cấp nguồn?)");
            p.state = State::STOPPED;
        } else {
            snprintf(p.msg, sizeof(p.msg), "Đã dừng: %u giao dịch, mất %u chunk", (unsigned)p.total_phases,
                     (unsigned)p.lost_chunks);
            p.state = p.lost_chunks ? State::OVERFLOW : State::STOPPED;
        }
    }
    unlock();
    ESP_LOGI(TAG, "Dừng chụp I2C liên tục: %u giao dịch, mất %u chunk", (unsigned)s_pub.total_phases,
             (unsigned)s_pub.lost_chunks);
    s_running = false;
    vTaskDelete(nullptr);
}

}  // namespace

bool start(uint32_t sample_hz, bool hw_confirmed)
{
    if (s_running) {
        return false;
    }
    if (s_lock == nullptr) {
        s_lock = xSemaphoreCreateMutex();
        if (s_lock == nullptr) {
            return false;
        }
    }
    s_params = HCCSpmiSource::Params();
    s_params.sample_hz = sample_hz ? sample_hz : 20000000;
    s_params.hw_confirmed = hw_confirmed;

    char why[160] = "";
    if (!HCCSpmiSource::parlio()->supported(s_params, why, sizeof(why))) {
        lock();
        snprintf(s_pub.msg, sizeof(s_pub.msg), "%s", why[0] ? why : "Nguồn PARLIO chưa sẵn sàng");
        s_pub.state = State::ERROR;
        s_pub.running = false;
        unlock();
        return false;
    }

    lock();
    // KHÔNG dùng "s_pub = Snapshot();" vì tạo bản tạm ~9KB trên stack -> tràn stack task LVGL (treo CPU).
    // Chỉ xoá các bộ đếm cần thiết; mảng sẽ được ghi lại ở publish().
    s_pub.naddr = 0;
    s_pub.nreg = 0;
    s_pub.nmap = 0;
    s_pub.nrecent = 0;
    s_pub.samples = 0;
    s_pub.lost = 0;
    s_pub.lost_chunks = 0;
    s_pub.total_phases = 0;
    s_pub.elapsed_ms = 0;
    s_pub.scl_khz_peak = 0;
    s_pub.lines_known = false;
    s_pub.swapped = false;
    s_pub.sample_hz = s_params.sample_hz;
    s_pub.running = true;
    s_pub.state = State::WAIT_SIGNAL;
    snprintf(s_pub.msg, sizeof(s_pub.msg), "Đang chờ tín hiệu bus I2C...");
    unlock();

    s_eng.begin(s_params.sample_hz);
    s_stop_req = false;
    s_running = true;
    if (xTaskCreatePinnedToCore(captureTask, "hcc_i2c_mon", 8192, nullptr, 6, nullptr, HCC_CORE_WORK) != pdPASS) {
        s_running = false;
        lock();
        snprintf(s_pub.msg, sizeof(s_pub.msg), "Không tạo được task chụp");
        s_pub.state = State::ERROR;
        s_pub.running = false;
        unlock();
        return false;
    }
    return true;
}

void stop(void)
{
    s_stop_req = true;
}

bool running(void)
{
    return s_running;
}

void snapshot(Snapshot &out)
{
    lock();
    out = s_pub;
    unlock();
}

Snapshot s_ui;  // bộ đệm Snapshot dùng chung cho mọi màn UI (1 màn hoạt động tại một thời điểm)

Snapshot &uiSnapshot(void)
{
    lock();
    s_ui = s_pub;
    unlock();
    return s_ui;
}

int waveSnapshot(uint8_t *out, int cap, bool &swapped, bool &known, uint32_t &hz)
{
    if (out == nullptr || cap <= 0) {
        swapped = known = false;
        hz = 0;
        return 0;
    }
    lock();
    const int n = s_eng.waveCopy(out, cap, swapped, known, hz);
    unlock();
    return n;
}

}  // namespace HCCI2CMonitor

#else  // !ESP_PLATFORM (host build: không có phần cứng)

namespace HCCI2CMonitor {
bool start(uint32_t, bool) { return false; }
void stop(void) {}
bool running(void) { return false; }
void snapshot(Snapshot &out) { out = Snapshot(); }
static Snapshot s_ui_host;
Snapshot &uiSnapshot(void) { return s_ui_host; }
int waveSnapshot(uint8_t *, int, bool &swapped, bool &known, uint32_t &hz)
{
    swapped = known = false;
    hz = 0;
    return 0;
}
}  // namespace HCCI2CMonitor

#endif
