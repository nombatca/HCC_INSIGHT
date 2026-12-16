/*
 * HCCUartBBView: màn "UART BASEBAND" - đọc & hiển thị log UART của baseband (cổng J-DEBUG), chọn baud,
 * lưu log ra thẻ SD. Dùng dây SDATA (GPIO RFFE) qua mạch chuyển mức ở chiều nhận (chỉ RX).
 */
#pragma once

#include "lvgl.h"

namespace HCCUartBBView {

void show(lv_obj_t *screen, lv_event_cb_t back_cb, void *back_user);

}  // namespace HCCUartBBView
