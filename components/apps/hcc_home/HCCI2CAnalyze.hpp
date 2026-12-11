/*
 * HCCI2CAnalyze: gom luồng Event (HCCI2CScope::decode) thành các GIAO DỊCH I2C và đếm R/W/NACK theo
 * từng địa chỉ 7-bit. Dùng cho chẩn đoán baseband (so bộ đếm main tốt ↔ main lỗi).
 *
 * LƯU Ý: số đếm R/W chỉ là BẰNG CHỨNG HÀNH VI, không phải kết luận hỏng IC. Kết luận cần xem thêm
 * ACK/NACK, dữ liệu, thời điểm và đo thực tế.
 *
 * Không phụ thuộc ESP-IDF -> kiểm thử được trên máy tính.
 */
#pragma once

#include <stdint.h>

#include <vector>

#include "HCCI2CScope.hpp"

namespace HCCI2CAnalyze {

constexpr int kMaxData = 32;  // số byte dữ liệu giữ lại mỗi pha (cắt nếu dài hơn)

// Một "pha địa chỉ": 1 byte địa chỉ (sau START/RESTART) + các byte dữ liệu theo sau tới START/STOP kế.
// Đọc EEPROM theo offset = 1 pha W (ghi offset) + 1 pha R (đọc dữ liệu) -> đếm riêng từng pha.
struct Phase {
    uint8_t addr = 0;             // địa chỉ 7-bit
    bool read = false;            // bit R/W (true = đọc)
    bool addr_ack = false;        // thiết bị ACK byte địa chỉ (false = NACK = không trả lời)
    bool restart = false;         // pha này mở bằng repeated START (không có STOP trước đó)
    int t_sample = 0;             // mẫu tại byte địa chỉ (timestamp)
    uint8_t data[kMaxData] = {};  // byte dữ liệu
    bool data_ack[kMaxData] = {}; // ACK từng byte dữ liệu
    uint8_t ndata = 0;            // số byte dữ liệu đã lưu (<= kMaxData)
    bool truncated = false;       // có byte dữ liệu vượt kMaxData
};

// Bộ đếm theo địa chỉ.
struct AddrStat {
    uint8_t addr = 0;
    uint32_t reads = 0;       // số pha R
    uint32_t writes = 0;      // số pha W
    uint32_t addr_nacks = 0;  // số pha bị NACK ở byte địa chỉ
    uint32_t data_nacks = 0;  // số byte dữ liệu bị NACK
    uint32_t bytes = 0;       // tổng byte dữ liệu
};

// Gom Event -> danh sách pha. Bỏ qua pha dở (bắt đầu chụp giữa giao dịch, không thấy byte địa chỉ).
std::vector<Phase> parse(const std::vector<HCCI2CScope::Event> &ev);

// Đếm R/W/NACK theo địa chỉ (giữ thứ tự xuất hiện lần đầu).
std::vector<AddrStat> stats(const std::vector<Phase> &phases);

}  // namespace HCCI2CAnalyze
