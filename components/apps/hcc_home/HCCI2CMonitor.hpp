/*
 * HCCI2CMonitor: CHỤP LIÊN TỤC bus I2C baseband bằng PARLIO RX (DMA, không tắt ngắt) + giải mã I2C theo
 * luồng (HCCI2CStream) để bắt TRỌN chuỗi khởi tạo (hàng trăm ms). Khác HCCI2CScope (chụp 1 cửa sổ ~4ms
 * bằng polling, tắt ngắt).
 *
 * Dùng chung nguồn PARLIO với SPMI/RFFE MONITOR (HCCSpmiSource::parlio) đi qua mạch chuyển mức. I2C chậm
 * (<=1 MHz) nên lấy mẫu 20 MHz là dư (không gặp trần undersample như RFFE 28,8 MHz).
 *
 * Số đếm R/W/NACK theo địa chỉ chỉ là BẰNG CHỨNG HÀNH VI (so main tốt ↔ lỗi), KHÔNG phải kết luận hỏng IC.
 */
#pragma once

#include <stdint.h>

#include "HCCI2CAnalyze.hpp"
#include "HCCI2CStream.hpp"
#include "HCCI2CTxnMap.hpp"

namespace HCCI2CMonitor {

constexpr int kSnapRecent = 24;  // số pha gần nhất đưa lên giao diện
constexpr int kSnapRegs = 128;   // số ô thanh ghi đưa lên giao diện
constexpr int kSnapMap = 72;     // số dòng bảng map đưa lên giao diện

// Cửa sổ mẫu thô gần nhất để vẽ đồ thị SCL/SDA. 2048 byte = 8192 mẫu 2-bit
// (~410 µs @20 MHz, ~820 µs @10 MHz) - đủ thấy START + vài byte ở 100..400 kHz.
constexpr int kWaveBytes = 2048;

enum class State { IDLE, WAIT_SIGNAL, DETECTING, CAPTURING, OVERFLOW, STOPPED, ERROR };

struct Snapshot {
    State state = State::IDLE;
    bool running = false;
    bool lines_known = false;
    bool swapped = false;  // SCL nằm ở dây 1 (mạch đảo dây)
    uint32_t sample_hz = 0;
    uint64_t samples = 0;  // tổng mẫu đã xử lý
    uint64_t lost = 0;     // mẫu mất (tràn DMA)
    uint32_t lost_chunks = 0;
    uint32_t total_phases = 0;  // tổng giao dịch (pha địa chỉ)
    uint32_t starts = 0;        // số điều kiện START thấy được (chẩn đoán)
    uint32_t bytes_seen = 0;    // số byte đã giải mã (chẩn đoán)
    uint32_t elapsed_ms = 0;
    float scl_khz_peak = 0;  // tần số SCL ước lượng lúc hoạt động (chỉ để tham khảo)
    char msg[128] = "";

    int naddr = 0;
    HCCI2CAnalyze::AddrStat addr[HCCI2CStream::kMaxAddr];

    int nrecent = 0;
    HCCI2CAnalyze::Phase recent[kSnapRecent];  // 0 = mới nhất

    int nreg = 0;
    HCCI2CStream::RegCell reg[kSnapRegs];

    int nmap = 0;
    HCCI2CTxnMap::MapEntry map[kSnapMap];
};

// Bắt đầu chụp liên tục. hw_confirmed = đã xác nhận mạch chuyển mức (nguồn PARLIO bị khoá nếu false).
// sample_hz: 20 / 40 / 80 MHz (nên 20 MHz cho I2C). Trả false nếu đang bận / không tạo được task.
bool start(uint32_t sample_hz, bool hw_confirmed);

// Yêu cầu dừng (không chặn). Task tự kết thúc.
void stop(void);

bool running(void);

// Chép snapshot an toàn luồng cho giao diện.
void snapshot(Snapshot &out);

// Snapshot DÙNG CHUNG cho giao diện: chép s_pub vào 1 bộ đệm tĩnh duy nhất rồi trả tham chiếu. Các màn UI
// không chạy đồng thời nên dùng chung được -> tiết kiệm ~28KB RAM nội (mỗi Snapshot ~9,4KB). KHÔNG dùng trong
// task thu. Trả tham chiếu còn hiệu lực tới lần gọi uiSnapshot() kế.
Snapshot &uiSnapshot(void);

// Chép cửa sổ mẫu thô gần nhất (để vẽ đồ thị SCL/SDA). out chứa được ít nhất kWaveBytes byte.
// Byte xếp theo thời gian (cũ -> mới); mỗi byte = 4 mẫu, mỗi mẫu 2 bit (bit0 = dây 0, bit1 = dây 1).
// swapped = true khi SCL nằm ở dây 1. known = đã nhận vai dây. hz = tần số lấy mẫu. Trả số byte chép được.
int waveSnapshot(uint8_t *out, int cap, bool &swapped, bool &known, uint32_t &hz);

}  // namespace HCCI2CMonitor
