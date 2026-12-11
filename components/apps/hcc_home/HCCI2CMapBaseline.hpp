/*
 * HCCI2CMapBaseline: bộ CHUẨN cho BẢNG MAP giao dịch - gộp NHIỀU lần boot main tốt (cùng model + phiên bản
 * main) rồi so với main nghi lỗi.
 *
 * Gộp: mỗi key (địa chỉ + chuỗi byte ghi) ghi nhận xuất hiện ở bao nhiêu lần boot, dải độ dài đọc, và vị trí
 * byte đọc ỔN ĐỊNH qua các lần (giống nhau) hay THAY ĐỔI.
 * So: cặp THIẾU, cặp MỚI, NACK địa chỉ, ĐỔI ĐỘ DÀI đọc, và BYTE ổn định bị ĐỔI. Dữ liệu bị cắt/tràn bị loại
 * khỏi kết luận so.
 *
 * Không phụ thuộc ESP-IDF cho phần gộp/so (host-test). I/O thẻ SD ở nhánh ESP.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

#include "HCCI2CTxnMap.hpp"

namespace HCCI2CMapBaseline {

constexpr int kMaxEntries = 96;
constexpr int kMaxWrite = HCCI2CTxnMap::kMaxWrite;
constexpr int kMaxRead = HCCI2CTxnMap::kMaxRead;

struct MapRef {
    uint8_t addr = 0;
    uint8_t nwrite = 0;
    uint8_t wbytes[kMaxWrite] = {};
    uint8_t pairing = 0;
    uint16_t seen_in = 0;  // số lần boot có key này
    uint8_t rlen_min = 0;
    uint8_t rlen_max = 0;
    bool read_seen = false;
    uint8_t nref = 0;             // số byte đọc tham chiếu (<= kMaxRead)
    uint8_t ref[kMaxRead] = {};   // byte đọc tham chiếu (từ lần đầu)
    bool stable[kMaxRead] = {};   // vị trí byte giống nhau qua mọi lần boot có đọc
};

struct Baseline {
    char name[32] = "";
    uint16_t caps = 0;  // số lần boot đã gộp
    int n = 0;
    MapRef e[kMaxEntries];
};

// Gộp 1 lần boot (mảng MapEntry) vào chuẩn.
void addCapture(Baseline &b, const HCCI2CTxnMap::MapEntry *cur, int ncur);

enum MapVerdict : uint8_t {
    MV_OK = 0,
    MV_MISSING = 1,      // cặp có ở chuẩn, main lỗi thiếu
    MV_NEW = 2,          // cặp chỉ ở main lỗi
    MV_NACK_ADDR = 3,    // NACK địa chỉ ở main lỗi
    MV_LEN_DIFF = 4,     // độ dài đọc khác dải chuẩn
    MV_BYTE_CHANGED = 5, // byte ổn định bị đổi
};

struct MapCmpRow {
    uint8_t addr = 0;
    uint8_t nwrite = 0;
    uint8_t wbytes[kMaxWrite] = {};
    bool in_base = false;
    bool in_cur = false;
    uint8_t verdict = MV_OK;
    uint16_t seen_in = 0;   // chuẩn: xuất hiện ở bao nhiêu lần boot
    uint16_t caps = 0;      // tổng lần boot của chuẩn
    uint8_t base_rlen_min = 0, base_rlen_max = 0;
    uint8_t cur_rlen = 0;
    uint16_t changed_mask = 0;  // bit i = vị trí byte ổn định thứ i bị đổi (0..15)
    bool excluded = false;      // dữ liệu bị cắt -> loại khỏi kết luận byte
};

// So main lỗi (mảng MapEntry) với chuẩn. Trả số dòng. capture_overflow: phiên đo bị tràn -> đánh dấu loại trừ.
int compare(const Baseline &b, const HCCI2CTxnMap::MapEntry *cur, int ncur, bool capture_overflow, MapCmpRow *out,
            int maxout);

const char *verdictText(MapVerdict v);

// ---- I/O thẻ SD (chỉ ESP) ----
bool save(const Baseline &b, char *msg, size_t n);  // ghi chuẩn (đã gộp) ra thẻ
bool load(Baseline &out);                           // đọc chuẩn
bool exists(void);
void removeFile(void);

}  // namespace HCCI2CMapBaseline
