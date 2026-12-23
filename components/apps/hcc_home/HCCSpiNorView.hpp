#pragma once

#include "lvgl.h"

// Màn NOR FLASH: dò JEDEC, đọc dump ra thẻ SD, ghi từ file, xoá chip (SPI bit-bang).
namespace HCCSpiNorView {
void show(lv_obj_t *screen, lv_event_cb_t back_cb, void *back_user);
}
