/*
 * HCCSpmiView: màn "SPMI" - quét SID 0..15 trên bus SPMI (dùng chung chân SCLK / SDATA với RFFE).
 * Mỗi SID là một ô: xanh = có phản hồi. Chọn SID để xem 0x00 và 21 cặp LDO
 * 0x7060/7061 ... 0x8460/8461; byte "-" là chưa xác nhận/không đọc, không kết luận nguồn lỗi.
 */
#pragma once

#include "lvgl.h"

namespace HCCSpmiView {

void show(lv_obj_t *screen, lv_event_cb_t back_cb, void *back_user);

}  // namespace HCCSpmiView
