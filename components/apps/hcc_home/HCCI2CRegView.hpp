/*
 * HCCI2CRegView: màn "THANH GHI I2C" - giải mã GIAO TIẾP mức thanh ghi của một địa chỉ (vd 0x51 PMIC):
 * byte đầu của pha GHI = offset thanh ghi, byte sau = giá trị (tự tăng offset); pha ĐỌC dùng con trỏ do pha
 * GHI đặt. Hiển thị reg ← value và số lần; so với chuẩn (main tốt) để tìm reg THIẾU / KHÁC value / LẠ.
 *
 * LƯU Ý: chỉ ra reg←value THÔ. Dịch reg -> tên rail -> điện áp cần register map của ĐÚNG con PMIC (tài liệu
 * riêng) - không có thì không suy ra vôn. Đây là bằng chứng để so sánh, không kết luận hỏng IC.
 */
#pragma once

#include "lvgl.h"

namespace HCCI2CRegView {

void show(lv_obj_t *screen, lv_event_cb_t back_cb, void *back_user);

}  // namespace HCCI2CRegView
