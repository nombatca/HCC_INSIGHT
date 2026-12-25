/*
 * HCCI2CTxnMap: ghép giao dịch I²C thành BẢNG MAP phục vụ so main tốt ↔ main lỗi.
 *
 * Ghép: START→W→(repeated START)→R cùng địa chỉ 7-bit = ghép CHẮC CHẮN. W rồi STOP rồi R cùng địa chỉ, liền
 * kề, trong CỬA SỔ thời gian = "GHÉP DỰ KIẾN". R không có W = R-only; W không có R theo sau = W-only.
 *
 * Khóa map = (địa chỉ 7-bit + nguyên chuỗi BYTE GHI). Gọi "byte ghi" vì CHƯA xác nhận là offset thanh ghi
 * hay mã lệnh. Payload giữ ở HEX. NACK byte cuối lượt ĐỌC là kết thúc bình thường (không tính lỗi).
 *
 * Không phụ thuộc ESP-IDF -> kiểm thử trên máy tính.
 */
#pragma once

#include <stdint.h>

#include "HCCI2CAnalyze.hpp"

namespace HCCI2CTxnMap {

constexpr int kMaxWrite = 6;     // số byte ghi giữ làm khóa (dài hơn -> cắt + cờ)
constexpr int kMaxRead = 32;     // số byte đọc gần nhất giữ lại (đủ cho lượt đọc 32 byte)
constexpr int kMaxEntries = 72;  // số dòng map tối đa (giảm để bù kMaxRead tăng -> RAM gần như không đổi)

enum Pairing : uint8_t {
    P_WONLY = 0,       // chỉ ghi, không có đọc theo sau
    P_WR_RESTART = 1,  // ghi + đọc qua repeated START (ghép chắc chắn)
    P_WR_STOP = 2,     // ghi + đọc cách nhau STOP, liền kề trong cửa sổ (ghép dự kiến)
    P_RONLY = 3,       // chỉ đọc, không có ghi trước
};

struct MapEntry {
    uint8_t addr = 0;
    uint8_t nwrite = 0;  // số byte ghi làm khóa (0 = R-only)
    uint8_t wbytes[kMaxWrite] = {};
    bool wtrunc = false;  // chuỗi ghi dài hơn kMaxWrite
    uint8_t pairing = P_WONLY;
    uint32_t count = 0;  // số lần thấy

    bool has_read = false;
    uint8_t read_len = 0;  // độ dài đọc (byte) của lần gần nhất
    uint8_t nread = 0;     // số byte đọc lưu (<= kMaxRead)
    uint8_t rbytes[kMaxRead] = {};
    bool rtrunc = false;

    bool addr_nack = false;  // từng thấy NACK ở byte địa chỉ
    uint16_t wnack = 0;      // số NACK ở byte GHI (không tính NACK cuối lượt đọc)

    uint32_t first_t = 0;  // mẫu xuất hiện lần đầu
    uint32_t last_t = 0;
};

// Gom giao dịch theo luồng: nạp từng Phase đã chốt (đúng thứ tự thời gian).
class Mapper {
public:
    void reset(uint32_t window_samples = 0);
    void setWindow(uint32_t window_samples) { _window = window_samples; }
    void addPhase(const HCCI2CAnalyze::Phase &p);
    void flush();  // chốt pha ghi đang treo (nếu có) thành W-only

    int count() const { return _n; }
    const MapEntry &entry(int i) const { return _e[i]; }
    const MapEntry *entries() const { return _e; }

private:
    MapEntry *upsert(uint8_t addr, const uint8_t *wb, uint8_t nwb, bool wtrunc, uint8_t pairing);
    void finalizePendingAsWOnly();
    void recordRead(MapEntry *e, const HCCI2CAnalyze::Phase &r);

    MapEntry _e[kMaxEntries];
    int _n = 0;
    int _last = -1;        // cache chỉ số entry vừa dùng
    uint32_t _window = 0;  // cửa sổ ghép dự kiến (mẫu); 0 = không ghép qua STOP

    // Pha ghi đang treo chờ ghép với đọc.
    bool _have_w = false;
    uint8_t _w_addr = 0;
    uint8_t _w_bytes[kMaxWrite] = {};
    uint8_t _w_n = 0;
    bool _w_trunc = false;
    bool _w_addr_nack = false;
    uint16_t _w_wnack = 0;
    uint32_t _w_t = 0;       // mẫu byte địa chỉ của pha ghi
    uint32_t _w_end_t = 0;   // mẫu kết thúc (ước lượng) của pha ghi
};

// So dữ liệu GHI với lần ĐỌC-LẠI sau trên cùng địa chỉ + cùng byte chọn (offset = wbytes[0]).
struct WRMatch {
    bool found = false;
    uint8_t matched = 0;  // số byte khớp
    uint8_t total = 0;    // số byte đã so (min của dữ liệu ghi và dữ liệu đọc)
    uint32_t dt = 0;      // |Δ mẫu| giữa pha ghi và pha đọc-lại
    int write_idx = -1;   // chỉ số pha ghi khớp (mới nhất)
};

// readback_idx trỏ tới 1 entry ĐỌC-LẠI (có has_read và nwrite>=1 = có byte chọn). Tìm pha GHI gần nhất cùng
// địa chỉ + cùng wbytes[0] CÓ dữ liệu ghi (nwrite>=2), so dữ liệu ghi [1..] với dữ liệu đọc.
WRMatch matchReadback(const MapEntry *e, int n, int readback_idx);

}  // namespace HCCI2CTxnMap
