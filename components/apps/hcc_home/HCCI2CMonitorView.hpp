/*
 * HCCI2CMonitorView: màn "GIÁM SÁT I2C" - chụp LIÊN TỤC bus I2C baseband bằng PARLIO (DMA) để bắt TRỌN
 * chuỗi khởi tạo, đếm R/W/NACK theo địa chỉ trực tiếp (HCCI2CMonitor). Khác "XEM SÓNG" (chụp 1 cửa sổ ~4ms).
 *
 * Số đếm chỉ là BẰNG CHỨNG HÀNH VI để so main tốt ↔ main lỗi, KHÔNG phải kết luận hỏng IC.
 */
#pragma once

#include "lvgl.h"

namespace HCCI2CMonitorView {

void show(lv_obj_t *screen, lv_event_cb_t back_cb, void *back_user);

}  // namespace HCCI2CMonitorView
