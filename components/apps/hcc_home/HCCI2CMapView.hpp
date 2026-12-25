/*
 * HCCI2CMapView: màn "BẢNG MAP I2C" - bảng giao dịch đã ghép (địa chỉ + byte ghi -> độ dài/dữ liệu đọc),
 * bấm dòng xem chi tiết payload/ACK/NACK/kiểu ghép; gộp nhiều lần boot main tốt thành chuẩn; so main lỗi;
 * xuất CSV ra thẻ SD. Phục vụ so main tốt ↔ main lỗi (iPhone 15 Pro Max...).
 */
#pragma once

#include "lvgl.h"

namespace HCCI2CMapView {

void show(lv_obj_t *screen, lv_event_cb_t back_cb, void *back_user);

}  // namespace HCCI2CMapView
