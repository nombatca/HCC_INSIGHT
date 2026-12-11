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
#include "HCCI2CTxnMap.hpp"

namespace HCCI2CStream {

constexpr int kMaxAddr = 32;       // số địa chỉ 7-bit theo dõi (đủ cho bus baseband)
constexpr int kRecentPhases = 24;  // vòng pha gần nhất (giao diện chỉ lấy 24) - nhỏ để tiết kiệm RAM nội
constexpr int kMaxReg = 192;       // số ô (địa chỉ, thanh ghi) theo dõi

// Một thanh ghi của một địa chỉ: giá trị ghi/đọc gần nhất + số lần. Byte đầu của pha GHI là offset thanh ghi,
// các byte sau là giá trị (giả định tự tăng offset - quy ước phổ biến của PMIC). Pha ĐỌC dùng offset do pha
// GHI trước đó đặt (con trỏ thanh ghi).
struct RegCell {
    uint8_t addr = 0;
    uint8_t reg = 0;
    uint8_t wval = 0;
    uint8_t rval = 0;
    uint32_t wn = 0;  // số lần ghi
    uint32_t rn = 0;  // số lần đọc
    bool has_w = false;
    bool has_r = false;
};

class Decoder {
public:
    void reset();

    // Một mẫu: scl, sda = 0/1. Gọi tuần tự theo thời gian. (inline cho đường nóng)
    inline void sample(int scl, int sda) { step(scl ? 1 : 0, sda ? 1 : 0); }

    // Nạp cả khối mẫu đã đóng gói 2 bit (bit0 = dây 0, bit1 = dây 1, 4 mẫu/byte, mẫu đầu ở 2 bit thấp).
    // swap = true: SCL ở dây 1 (mạch đảo dây). CÓ bỏ-qua-nhanh byte đồng mức (bus nghỉ) để theo kịp 20 MHz.
    inline void feedPacked(const uint8_t *d, size_t n, bool swap)
    {
        for (size_t i = 0; i < n; ++i) {
            const uint8_t v = d[i];
            // Byte đồng mức (cả 4 mẫu bằng nhau) và bằng byte trước -> không có cạnh nào -> chỉ trôi thời gian.
            if (v == _last_packed && (v == 0x00 || v == 0x55 || v == 0xAA || v == 0xFF)) {
                _t += 4;
                continue;
            }
            _last_packed = v;
            uint8_t x = v;
            if (!swap) {
                for (int k = 0; k < 4; ++k) {
                    const int s = x & 3;
                    x >>= 2;
                    step(s & 1, (s >> 1) & 1);
                }
            } else {
                for (int k = 0; k < 4; ++k) {
                    const int s = x & 3;
                    x >>= 2;
                    step((s >> 1) & 1, s & 1);
                }
            }
        }
    }

    void idle(uint64_t n);  // n mẫu bus nghỉ (không có cạnh) - chỉ trôi thời gian
    void lost(uint64_t n);  // n mẫu mất (tràn DMA) - bỏ giao dịch đang dở, đồng bộ lại

    // ---- Bộ đếm theo địa chỉ ----
    int addrCount() const { return _nstats; }
    const HCCI2CAnalyze::AddrStat &addrStat(int i) const { return _stats[i]; }
    uint32_t totalPhases() const { return _total_phases; }
    uint64_t lostSamples() const { return _lost; }
    uint64_t samples() const { return _t; }
    uint64_t sclRises() const { return _scl_rises; }  // ước lượng tần số SCL
    uint32_t startCount() const { return _starts; }   // số điều kiện START/repeated START
    uint32_t byteCount() const { return _bytes_seen; }  // số byte đã giải mã (địa chỉ + dữ liệu)

    // ---- Bản đồ thanh ghi ----
    int regCount() const { return _nregs; }
    const RegCell &regCell(int i) const { return _regs[i]; }

    // ---- Bảng map giao dịch (ghép W→R) ----
    void setMapWindow(uint32_t window_samples) { _map.setWindow(window_samples); }
    int mapCount() const { return _map.count(); }
    const HCCI2CTxnMap::MapEntry &mapEntry(int i) const { return _map.entry(i); }
    void flushMap() { _map.flush(); }  // chốt pha ghi treo (gọi khi dừng thu)

    // ---- Vòng pha gần nhất (0 = mới nhất) ----
    int recentCount() const { return _rcount; }
    const HCCI2CAnalyze::Phase &recent(int i) const {
        const int idx = (_rhead - 1 - i + 2 * kRecentPhases) % kRecentPhases;
        return _recent[idx];
    }

private:
    // Lõi 1 mẫu (inline): đường không-cạnh hoàn toàn inline; chỉ khi có sự kiện mới gọi helper rời.
    inline void step(int scl, int sda)
    {
        ++_t;
        if (_prev_scl < 0) {
            _prev_scl = scl;
            _prev_sda = sda;
            return;
        }
        const int scl0 = _prev_scl, scl1 = scl, sda0 = _prev_sda, sda1 = sda;
        _prev_scl = scl;
        _prev_sda = sda;
        if (scl1 && !scl0) {
            ++_scl_rises;
        }
        if (scl0 && scl1 && sda0 != sda1) {  // START / STOP
            if (sda0 && !sda1) {
                startOrRestart();
            } else {
                stop();
            }
            return;
        }
        if (!_in_tx || !(scl1 && !scl0)) {
            return;
        }
        if (_bits < 8) {
            _byte = static_cast<uint8_t>((_byte << 1) | sda1);
            ++_bits;
            if (_bits == 8) {
                onByte(_byte, _first);
            }
        } else {
            onAck(sda1 == 0);
            _bits = 0;
            _byte = 0;
            _first = false;
        }
    }

    void startOrRestart();
    void stop();
    void onByte(uint8_t val, bool is_addr);
    void onAck(bool ack);
    void commitPhase();
    void dropPhase();
    void addStat(const HCCI2CAnalyze::Phase &p);
    void accumReg(const HCCI2CAnalyze::Phase &p);
    RegCell *regSlot(uint8_t addr, uint8_t reg);

    // Trạng thái giải mã
    uint8_t _last_packed = 0x01;  // sentinel không-đồng-mức -> buộc xử lý byte đầu sau reset/idle/lost
    int _prev_scl = -1, _prev_sda = -1;
    bool _in_tx = false, _first = false;
    bool _pending_restart = false;  // pha kế mở bằng repeated START?
    int _bits = 0;
    uint8_t _byte = 0;
    uint64_t _t = 0;
    uint64_t _lost = 0;
    uint64_t _scl_rises = 0;
    uint32_t _starts = 0;
    uint32_t _bytes_seen = 0;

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

    // Bản đồ thanh ghi + con trỏ thanh ghi theo địa chỉ (đặt bởi pha ghi, dùng cho pha đọc).
    RegCell _regs[kMaxReg];
    int _nregs = 0;
    int _reg_last = 0;  // cache chỉ số ô thanh ghi vừa dùng
    int16_t _ptr[128];  // -1 = chưa biết

    // Bảng map giao dịch (ghép W→R), nạp khi commitPhase.
    HCCI2CTxnMap::Mapper _map;
};

}  // namespace HCCI2CStream
