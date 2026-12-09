/*
 * HCCI2CBaseline: lưu "chuẩn" (bộ đếm R/W/NACK theo địa chỉ của 1 main TỐT) ra thẻ SD và so với phiên đang
 * đo (main nghi lỗi). Bốn trường hợp theo tài liệu:
 *   - THIẾU   : địa chỉ có ở chuẩn nhưng main lỗi không gọi được -> IC nghi không giao tiếp (đỏ).
 *   - KHÔNG ĐÁP: địa chỉ có addrNACK ở main lỗi mà chuẩn không có -> IC không trả lời (đỏ).
 *   - LỆCH    : có ở cả hai nhưng số đếm chênh nhiều -> nghi bất thường (vàng).
 *   - LẠ      : địa chỉ chỉ xuất hiện ở main lỗi (vàng).
 *   - OK      : khớp chuẩn (xanh).
 *
 * LƯU Ý: đây là BẰNG CHỨNG hành vi, không phải kết luận hỏng IC. Phải chụp CÙNG CÁCH (bắt trọn chuỗi init
 * từ lúc cấp nguồn tới khi bus nghỉ) thì số đếm mới so được. Lõi so sánh không phụ thuộc ESP-IDF (host-test).
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

#include "HCCI2CAnalyze.hpp"

namespace HCCI2CBaseline {

constexpr int kMaxAddr = 32;

struct Baseline {
    char name[32] = "";
    uint32_t total_phases = 0;
    int n = 0;
    HCCI2CAnalyze::AddrStat addr[kMaxAddr];
};

enum Verdict { V_OK, V_COUNT_DIFF, V_MISSING, V_NACK_NOW, V_NEW };

struct CmpRow {
    uint8_t addr = 0;
    bool in_base = false;
    bool in_cur = false;
    HCCI2CAnalyze::AddrStat base;
    HCCI2CAnalyze::AddrStat cur;
    Verdict v = V_OK;
};

// Gom địa chỉ (hợp của chuẩn + hiện tại), xếp verdict từng dòng. Trả số dòng (<= maxout).
int compare(const Baseline &b, const HCCI2CAnalyze::AddrStat *cur, int ncur, CmpRow *out, int maxout);

const char *verdictText(Verdict v);

// ---- I/O thẻ SD (chỉ ESP) ----
// Lưu bộ đếm hiện tại làm chuẩn (ghi đè khe đang dùng).
bool save(const char *name, const HCCI2CAnalyze::AddrStat *cur, int ncur, uint32_t total, char *msg, size_t n);
bool load(Baseline &out);  // đọc khe chuẩn đang dùng
bool exists(void);
void remove(void);

}  // namespace HCCI2CBaseline
