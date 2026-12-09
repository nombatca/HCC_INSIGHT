/*
 * HCCI2CStream: giải mã I2C THEO LUỒNG (streaming) - xử lý từng mẫu 2 bit (SCL, SDA), giữ trạng thái qua
 * các chunk DMA, gom thành giao dịch và đếm R/W/NACK theo địa chỉ TRỰC TIẾP trong lúc thu liên tục.
 *
 * Khác HCCI2CScope::decode (giải mã 1 bộ đệm). Dùng cho chụp liên tục PARLIO để bắt TRỌN chuỗi khởi tạo
 * baseband. Không phụ thuộc ESP-IDF -> kiểm thử được trên máy tính.
 */
#pragma once

#include <stdint.h>

#include "HCCI2CAnalyze.hpp"

namespace HCCI2CStream {

constexpr int kMaxAddr = 32;        // số địa chỉ 7-bit theo dõi (đủ cho bus baseband)
constexpr int kRecentPhases = 128;  // vòng pha gần nhất để hiển thị bảng

class Decoder {
public:
    void reset();

    // Một mẫu: scl, sda = 0/1. Gọi tuần tự theo thời gian.
    void sample(int scl, int sda);
    void idle(uint64_t n);  // n mẫu bus nghỉ (không có cạnh) - chỉ trôi thời gian
    void lost(uint64_t n);  // n mẫu mất (tràn DMA) - bỏ giao dịch đang dở, đồng bộ lại

    // ---- Bộ đếm theo địa chỉ ----
    int addrCount() const { return _nstats; }
    const HCCI2CAnalyze::AddrStat &addrStat(int i) const { return _stats[i]; }
    uint32_t totalPhases() const { return _total_phases; }
    uint64_t lostSamples() const { return _lost; }
    uint64_t samples() const { return _t; }
    uint64_t sclRises() const { return _scl_rises; }  // ước lượng tần số SCL

    // ---- Vòng pha gần nhất (0 = mới nhất) ----
    int recentCount() const { return _rcount; }
    const HCCI2CAnalyze::Phase &recent(int i) const {
        const int idx = (_rhead - 1 - i + 2 * kRecentPhases) % kRecentPhases;
        return _recent[idx];
    }

private:
    void startOrRestart();
    void stop();
    void onByte(uint8_t val, bool is_addr);
    void onAck(bool ack);
    void commitPhase();
    void dropPhase();
    void addStat(const HCCI2CAnalyze::Phase &p);

    // Trạng thái giải mã
    int _prev_scl = -1, _prev_sda = -1;
    bool _in_tx = false, _first = false;
    int _bits = 0;
    uint8_t _byte = 0;
    uint64_t _t = 0;
    uint64_t _lost = 0;
    uint64_t _scl_rises = 0;

    // Pha hiện tại
    HCCI2CAnalyze::Phase _cur;
    bool _have = false;
    int _which_ack = 0;  // 0 không, 1 byte địa chỉ, 2 byte dữ liệu
    uint8_t _pending = 0;

    // Bộ đếm
    HCCI2CAnalyze::AddrStat _stats[kMaxAddr];
    int _nstats = 0;
    uint32_t _total_phases = 0;

    // Vòng pha gần nhất
    HCCI2CAnalyze::Phase _recent[kRecentPhases];
    int _rhead = 0, _rcount = 0;
};

}  // namespace HCCI2CStream
