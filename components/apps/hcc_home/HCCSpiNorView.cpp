#include "HCCSpiNorView.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "HCCLayout.hpp"
#include "HCCSpiNor.hpp"

#ifdef ESP_PLATFORM
#include "bsp/esp32_p4_wifi6_touch_lcd_7b.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "hcc_cores.h"
#endif

#ifndef BSP_SD_MOUNT_POINT
#define BSP_SD_MOUNT_POINT "/sdcard"
#endif

namespace HCCSpiNorView {
namespace {

const lv_color_t C_BG = lv_color_hex(0x101820);
const lv_color_t C_PANEL = lv_color_hex(0x0A1016);
const lv_color_t C_TEXT = lv_color_hex(0xFFFFFF);
const lv_color_t C_MUTED = lv_color_hex(0xB8C5CF);
const lv_color_t C_GREEN = lv_color_hex(0x3DDC84);
const lv_color_t C_RED = lv_color_hex(0xFF5A5A);
const lv_color_t C_WARN = lv_color_hex(0xF0A04B);
const lv_color_t C_CYAN = lv_color_hex(0x35C2E0);
const lv_color_t C_BTN = lv_color_hex(0x2A3A48);

enum Op { OP_NONE, OP_DUMP, OP_WRITE, OP_ERASE };

struct View {
    lv_obj_t *root = nullptr;
    lv_obj_t *info = nullptr;
    lv_obj_t *status = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *btn[5] = {};
    lv_timer_t *timer = nullptr;
    uint32_t size = 0;      // dung lượng chip (byte) sau khi DÒ
    Op confirm_op = OP_NONE;
    uint32_t confirm_tick = 0;
};
View v;

volatile bool s_busy = false;
volatile bool s_done = false;
volatile int s_prog = 0;
volatile Op s_op = OP_NONE;
char s_msg[96] = "";
bool s_msg_ok = true;
uint32_t s_job_size = 0;

lv_event_cb_t s_back_cb = nullptr;
void *s_back_user = nullptr;

lv_obj_t *mkLabel(lv_obj_t *p, const char *t, const lv_font_t *f, lv_color_t c)
{
    lv_obj_t *l = lv_label_create(p);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    return l;
}

lv_obj_t *mkBtn(lv_obj_t *p, const char *t, int x, int y, int w, lv_color_t bg, lv_event_cb_t cb,
                void *user = nullptr)
{
    lv_obj_t *b = lv_btn_create(p);
    lv_obj_set_size(b, w, 48);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_style_bg_color(b, bg, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x3A4653), LV_STATE_DISABLED);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, user);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0);
    lv_obj_center(l);
    return b;
}

void setStatus(const char *t, lv_color_t c)
{
    if (v.status) {
        lv_label_set_text(v.status, t);
        lv_obj_set_style_text_color(v.status, c, 0);
    }
}

void setBusyUi(bool busy)
{
    for (lv_obj_t *b : v.btn) {
        if (!b) continue;
        if (busy) lv_obj_add_state(b, LV_STATE_DISABLED);
        else lv_obj_clear_state(b, LV_STATE_DISABLED);
    }
}

#ifdef ESP_PLATFORM
// Mount thẻ (ESP_ERR_INVALID_STATE = đã mount). Trả true nếu sẵn sàng; *owned=true nếu ta mount.
bool sdMount(bool *owned)
{
    esp_err_t r = bsp_sdcard_mount();
    *owned = (r == ESP_OK);
    return r == ESP_OK || r == ESP_ERR_INVALID_STATE;
}

void nextDumpName(char *out, size_t n)
{
    for (int k = 0; k < 1000; ++k) {
        snprintf(out, n, "%s/spinor/nordump_%03d.bin", BSP_SD_MOUNT_POINT, k);
        struct stat st;
        if (stat(out, &st) != 0) return;
    }
    snprintf(out, n, "%s/spinor/nordump.bin", BSP_SD_MOUNT_POINT);
}

void workerTask(void *)
{
    const Op op = s_op;
    const uint32_t size = s_job_size;
    uint8_t *buf = (uint8_t *)malloc(4096);
    if (buf == nullptr) {
        snprintf(s_msg, sizeof(s_msg), "Hết RAM bộ đệm");
        s_msg_ok = false;
        s_prog = 0;
        s_done = true;
        s_busy = false;
        vTaskDelete(nullptr);
        return;
    }
    bool owned = false;
    bool sd = sdMount(&owned);

    if (op == OP_DUMP) {
        if (!sd) {
            snprintf(s_msg, sizeof(s_msg), "Không mount được thẻ SD");
            s_msg_ok = false;
        } else {
            mkdir(BSP_SD_MOUNT_POINT "/spinor", 0777);
            char path[96];
            nextDumpName(path, sizeof(path));
            FILE *f = fopen(path, "wb");
            if (!f) {
                snprintf(s_msg, sizeof(s_msg), "Mở file dump lỗi");
                s_msg_ok = false;
            } else {
                uint32_t addr = 0;
                bool okw = true;
                while (addr < size) {
                    uint32_t chunk = (size - addr < 4096) ? (size - addr) : 4096;
                    if (!HCCSpiNor::readData(addr, buf, chunk)) {
                        okw = false;
                        break;
                    }
                    if (fwrite(buf, 1, chunk, f) != chunk) {
                        okw = false;
                        break;
                    }
                    addr += chunk;
                    s_prog = (int)((uint64_t)addr * 100 / size);
                }
                fclose(f);
                const char *base = strrchr(path, '/');
                if (okw) {
                    snprintf(s_msg, sizeof(s_msg), "Đã đọc %u KB -> %s", (unsigned)(size / 1024), base ? base + 1 : path);
                    s_msg_ok = true;
                } else {
                    snprintf(s_msg, sizeof(s_msg), "Lỗi khi đọc/ghi file (SPI hoặc thẻ)");
                    s_msg_ok = false;
                }
            }
        }
    } else if (op == OP_WRITE) {
        char path[96];
        snprintf(path, sizeof(path), "%s/spinor/write.bin", BSP_SD_MOUNT_POINT);
        FILE *f = sd ? fopen(path, "rb") : nullptr;
        if (!f) {
            snprintf(s_msg, sizeof(s_msg), "Chưa có /spinor/write.bin trên thẻ");
            s_msg_ok = false;
        } else {
            fseek(f, 0, SEEK_END);
            long fsz = ftell(f);
            fseek(f, 0, SEEK_SET);
            if (fsz <= 0 || (uint32_t)fsz > size) {
                snprintf(s_msg, sizeof(s_msg), "File %ld byte không hợp lệ (chip %u KB)", fsz, (unsigned)(size / 1024));
                s_msg_ok = false;
            } else {
                uint32_t addr = 0;
                bool okw = true;
                while (addr < (uint32_t)fsz) {
                    uint32_t chunk = ((uint32_t)fsz - addr < 4096) ? ((uint32_t)fsz - addr) : 4096;
                    size_t rd = fread(buf, 1, chunk, f);
                    if (rd != chunk) {
                        okw = false;
                        break;
                    }
                    if (!HCCSpiNor::eraseSector(addr) || !HCCSpiNor::writeData(addr, buf, chunk)) {
                        okw = false;
                        break;
                    }
                    addr += chunk;
                    s_prog = (int)((uint64_t)addr * 100 / (uint32_t)fsz);
                }
                fclose(f);
                snprintf(s_msg, sizeof(s_msg), okw ? "Đã ghi %u KB từ write.bin" : "Lỗi khi ghi (SPI)",
                         (unsigned)((uint32_t)fsz / 1024));
                s_msg_ok = okw;
            }
        }
    } else if (op == OP_ERASE) {
        s_prog = 5;
        bool okw = HCCSpiNor::eraseChip();
        s_prog = 100;
        snprintf(s_msg, sizeof(s_msg), okw ? "Đã xoá toàn chip (FF)" : "Xoá chip thất bại/timeout");
        s_msg_ok = okw;
    }

    if (owned) bsp_sdcard_unmount();
    free(buf);
    s_done = true;
    s_busy = false;
    vTaskDelete(nullptr);
}

bool startJob(Op op)
{
    if (s_busy) {
        setStatus("Đang bận, chờ xong", C_WARN);
        return false;
    }
    if (v.size == 0 && op != OP_ERASE) {
        setStatus("Bấm DÒ CHIP trước (chưa biết dung lượng)", C_WARN);
        return false;
    }
    s_op = op;
    s_job_size = v.size ? v.size : 0;
    s_prog = 0;
    s_done = false;
    s_busy = true;
    if (xTaskCreatePinnedToCore(workerTask, "hcc_spinor", 8192, nullptr, 5, nullptr, HCC_CORE_WORK) != pdPASS) {
        s_busy = false;
        setStatus("Không tạo được task", C_RED);
        return false;
    }
    setBusyUi(true);
    lv_bar_set_value(v.bar, 0, LV_ANIM_OFF);
    return true;
}
#else
bool startJob(Op) { return false; }
#endif

// Xác nhận 2 lần trong 5s cho thao tác nguy hiểm.
bool confirm(Op op, const char *name)
{
    if (v.confirm_op == op && lv_tick_elaps(v.confirm_tick) <= 5000) {
        v.confirm_op = OP_NONE;
        return true;
    }
    v.confirm_op = op;
    v.confirm_tick = lv_tick_get();
    char b[96];
    snprintf(b, sizeof(b), "Bấm %s lần nữa trong 5s để XÁC NHẬN", name);
    setStatus(b, C_WARN);
    return false;
}

void onDetect(lv_event_t *)
{
    char err[64] = "";
    if (!HCCSpiNor::running() && !HCCSpiNor::begin(err, sizeof(err))) {
        setStatus(err[0] ? err : "Khởi tạo SPI lỗi", C_RED);
        return;
    }
    HCCSpiNor::Info f = HCCSpiNor::identify();
    char t[160];
    if (!f.ok) {
        v.size = 0;
        snprintf(t, sizeof(t), "Không thấy chip (JEDEC %02X %02X %02X). Kiểm dây SCK/MOSI/MISO/CS, nguồn, điện áp.",
                 f.mfr, f.type, f.capacity);
        lv_label_set_text(v.info, t);
        setStatus("Không nhận chip", C_RED);
        return;
    }
    v.size = f.size;
    if (f.size)
        snprintf(t, sizeof(t), "%s  JEDEC %02X %02X %02X  -  %u KB (%u MB)", f.mfr_name, f.mfr, f.type, f.capacity,
                 (unsigned)(f.size / 1024), (unsigned)(f.size / 1048576));
    else
        snprintf(t, sizeof(t), "%s  JEDEC %02X %02X %02X  -  dung lượng lạ (cap=0x%02X)", f.mfr_name, f.mfr, f.type,
                 f.capacity, f.capacity);
    lv_label_set_text(v.info, t);
    setStatus(f.size ? "Đã nhận chip" : "Nhận chip nhưng không rõ dung lượng", f.size ? C_GREEN : C_WARN);
}

void onDump(lv_event_t *)
{
    if (startJob(OP_DUMP)) setStatus("Đang đọc dump ra thẻ SD...", C_CYAN);
}

void onWrite(lv_event_t *)
{
    if (confirm(OP_WRITE, "GHI") && startJob(OP_WRITE)) {
        setStatus("Đang xoá + ghi từ /spinor/write.bin...", C_CYAN);
    }
}

void onErase(lv_event_t *)
{
    if (confirm(OP_ERASE, "XOÁ CHIP") && startJob(OP_ERASE)) {
        setStatus("Đang xoá toàn chip (có thể lâu)...", C_CYAN);
    }
}

void onTimer(lv_timer_t *)
{
    if (v.root == nullptr) return;
    if (s_busy) {
        lv_bar_set_value(v.bar, s_prog, LV_ANIM_OFF);
    }
    if (s_done) {
        s_done = false;
        lv_bar_set_value(v.bar, s_prog, LV_ANIM_OFF);
        setBusyUi(false);
        setStatus(s_msg, s_msg_ok ? C_GREEN : C_RED);
    }
}

void onBackClicked(lv_event_t *e)
{
    if (s_busy) {
        setStatus("Đang chạy, chờ xong rồi hãy thoát", C_WARN);
        return;
    }
    HCCSpiNor::end();
    if (s_back_cb) s_back_cb(e);
}

void onRootDeleted(lv_event_t *)
{
    if (v.timer) lv_timer_del(v.timer);
    v = View();
}

}  // namespace

void show(lv_obj_t *screen, lv_event_cb_t back_cb, void *back_user)
{
    s_back_cb = back_cb;
    s_back_user = back_user;
    lv_obj_set_style_bg_color(screen, C_BG, 0);

    lv_obj_t *root = lv_obj_create(screen);
    v.root = root;
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(root, C_BG, 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(root, onRootDeleted, LV_EVENT_DELETE, nullptr);

    lv_coord_t W = lv_obj_get_width(root);
    if (W < 600 || W > 1280) W = 1024;
    const int H = HCCLayout::usableHeight(root, 520);
    const int M = 24;

    lv_obj_t *title = mkLabel(root, "NOR FLASH (SPI)", &lv_font_be_vietnam_28, C_TEXT);
    lv_obj_set_pos(title, M, 10);

    char sub[200];
    snprintf(sub, sizeof(sub),
             "SCK=GPIO%d  MOSI=GPIO%d  MISO=GPIO%d  CS=GPIO%d  + VCC/GND. Chip 1,8V cần chuyển mức đủ 4 dây.",
             HCCSpiNor::sckPin(), HCCSpiNor::mosiPin(), HCCSpiNor::misoPin(), HCCSpiNor::csPin());
    lv_obj_t *lp = mkLabel(root, sub, &lv_font_be_vietnam_14, C_MUTED);
    lv_obj_set_pos(lp, M, 50);

    // Khung thông tin chip
    lv_obj_t *box = lv_obj_create(root);
    lv_obj_set_size(box, W - 2 * M, 70);
    lv_obj_set_pos(box, M, 82);
    lv_obj_set_style_bg_color(box, C_PANEL, 0);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_border_width(box, 0, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    v.info = mkLabel(box, "Bấm DÒ CHIP để nhận JEDEC ID + dung lượng.", &lv_font_be_vietnam_18, C_CYAN);
    lv_obj_set_width(v.info, W - 2 * M - 24);
    lv_label_set_long_mode(v.info, LV_LABEL_LONG_WRAP);
    lv_obj_align(v.info, LV_ALIGN_LEFT_MID, 12, 0);

    // Thanh tiến trình
    v.bar = lv_bar_create(root);
    lv_obj_set_size(v.bar, W - 2 * M, 16);
    lv_obj_set_pos(v.bar, M, 170);
    lv_bar_set_range(v.bar, 0, 100);
    lv_bar_set_value(v.bar, 0, LV_ANIM_OFF);

    // Trạng thái
    v.status = mkLabel(root, "Sẵn sàng. Lưu ý: GHI đọc file /spinor/write.bin trên thẻ SD.", &lv_font_be_vietnam_16,
                       C_MUTED);
    lv_obj_set_width(v.status, W - 2 * M);
    lv_label_set_long_mode(v.status, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(v.status, M, 200);

    // Hàng nút
    const int fy = H - 64, gap = 12;
    int bx = M;
    v.btn[0] = mkBtn(root, "BACK", bx, fy, 110, C_BTN, onBackClicked, s_back_user);
    bx += 110 + gap;
    v.btn[1] = mkBtn(root, "DÒ CHIP", bx, fy, 150, lv_color_hex(0x1E88E5), onDetect);
    bx += 150 + gap;
    v.btn[2] = mkBtn(root, "ĐỌC -> SD", bx, fy, 160, lv_color_hex(0x1E7A5A), onDump);
    bx += 160 + gap;
    v.btn[3] = mkBtn(root, "GHI <- SD", bx, fy, 160, lv_color_hex(0xD99A14), onWrite);
    bx += 160 + gap;
    v.btn[4] = mkBtn(root, "XOÁ CHIP", bx, fy, 150, lv_color_hex(0xC0392B), onErase);

    v.timer = lv_timer_create(onTimer, 120, nullptr);
    if (s_busy) setBusyUi(true);
}

}  // namespace HCCSpiNorView
