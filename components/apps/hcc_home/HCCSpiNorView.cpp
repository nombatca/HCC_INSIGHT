#include "HCCSpiNorView.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "HCCLayout.hpp"
#include "HCCSpiNor.hpp"

#ifdef ESP_PLATFORM
#include "bsp/esp32_p4_wifi6_touch_lcd_7b.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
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
const lv_color_t C_PANEL2 = lv_color_hex(0x14202B);
const lv_color_t C_TEXT = lv_color_hex(0xFFFFFF);
const lv_color_t C_MUTED = lv_color_hex(0xB8C5CF);
const lv_color_t C_GREEN = lv_color_hex(0x3DDC84);
const lv_color_t C_RED = lv_color_hex(0xFF5A5A);
const lv_color_t C_WARN = lv_color_hex(0xF0A04B);
const lv_color_t C_CYAN = lv_color_hex(0x35C2E0);
const lv_color_t C_BTN = lv_color_hex(0x2A3A48);

enum Op { OP_NONE, OP_READ, OP_SAVE, OP_WRITE, OP_ERASE };

constexpr int kPageBytes = 256;  // 1 trang hex = 256 byte

struct View {
    lv_obj_t *root = nullptr;
    lv_obj_t *info = nullptr;
    lv_obj_t *status = nullptr;
    lv_obj_t *bar = nullptr;
    lv_obj_t *hex = nullptr;       // nhãn hex
    lv_obj_t *hexbox = nullptr;    // khung cuộn chứa hex
    lv_obj_t *page_lbl = nullptr;  // "trang / tổng"
    lv_obj_t *btn[6] = {};
    lv_timer_t *timer = nullptr;
    uint32_t size = 0;    // dung lượng chip
    uint32_t page = 0;    // trang hex đang xem
    Op confirm_op = OP_NONE;
    uint32_t confirm_tick = 0;
    // hộp đặt tên khi LƯU
    lv_obj_t *save_dlg = nullptr;
    lv_obj_t *save_input = nullptr;
    lv_obj_t *save_kb = nullptr;
};
View v;

uint8_t *s_data = nullptr;   // bộ đệm dump (PSRAM), giữ giữa các lần
uint32_t s_data_len = 0;     // số byte đã đọc vào s_data

volatile bool s_busy = false;
volatile bool s_done = false;
volatile int s_prog = 0;
volatile Op s_op = OP_NONE;
char s_msg[96] = "";
bool s_msg_ok = true;
char s_save_name[64] = "";
bool s_show_hex_done = false;  // worker READ xong -> timer vẽ hex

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

lv_obj_t *mkBtn(lv_obj_t *p, const char *t, int x, int y, int w, int h, lv_color_t bg, lv_event_cb_t cb,
                void *user = nullptr)
{
    lv_obj_t *b = lv_btn_create(p);
    lv_obj_set_size(b, w, h);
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

// Vẽ 1 trang hex (256 byte) từ s_data: offset | 16 byte hex | ASCII.
void renderHex(void)
{
    if (v.hex == nullptr) return;
    if (s_data == nullptr || s_data_len == 0) {
        lv_label_set_text(v.hex, "(chưa đọc chip - bấm ĐỌC)");
        if (v.page_lbl) lv_label_set_text(v.page_lbl, "-");
        return;
    }
    const uint32_t total_pages = (s_data_len + kPageBytes - 1) / kPageBytes;
    if (v.page >= total_pages) v.page = total_pages - 1;
    const uint32_t start = v.page * kPageBytes;
    static char buf[1400];
    int w = 0;
    for (uint32_t off = start; off < start + kPageBytes && off < s_data_len; off += 16) {
        w += snprintf(buf + w, sizeof(buf) - w, "%06lX  ", (unsigned long)off);
        char asc[17];
        int na = 0;
        for (int i = 0; i < 16; ++i) {
            if (off + i < s_data_len) {
                uint8_t b = s_data[off + i];
                w += snprintf(buf + w, sizeof(buf) - w, "%02X ", b);
                asc[na++] = (b >= 0x20 && b <= 0x7E) ? (char)b : '.';
            } else {
                w += snprintf(buf + w, sizeof(buf) - w, "   ");
            }
        }
        asc[na] = '\0';
        w += snprintf(buf + w, sizeof(buf) - w, " %s\n", asc);
        if (w > (int)sizeof(buf) - 90) break;
    }
    buf[w] = '\0';
    lv_label_set_text(v.hex, buf);
    if (v.page_lbl) {
        char pl[48];
        snprintf(pl, sizeof(pl), "0x%06lX  (trang %lu/%lu)", (unsigned long)start, (unsigned long)(v.page + 1),
                 (unsigned long)total_pages);
        lv_label_set_text(v.page_lbl, pl);
    }
    lv_obj_scroll_to_y(v.hexbox, 0, LV_ANIM_OFF);
}

#ifdef ESP_PLATFORM
bool sdMount(bool *owned)
{
    esp_err_t r = bsp_sdcard_mount();
    *owned = (r == ESP_OK);
    return r == ESP_OK || r == ESP_ERR_INVALID_STATE;
}

void workerTask(void *)
{
    const Op op = s_op;

    if (op == OP_READ) {
        const uint32_t size = v.size;
        if (s_data) {
            free(s_data);
            s_data = nullptr;
            s_data_len = 0;
        }
        s_data = (uint8_t *)heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
        if (s_data == nullptr) s_data = (uint8_t *)malloc(size);
        if (s_data == nullptr) {
            snprintf(s_msg, sizeof(s_msg), "Hết RAM cho %u KB", (unsigned)(size / 1024));
            s_msg_ok = false;
        } else {
            uint32_t addr = 0;
            bool okr = true;
            while (addr < size) {
                uint32_t chunk = (size - addr < 4096) ? (size - addr) : 4096;
                if (!HCCSpiNor::readData(addr, s_data + addr, chunk)) {
                    okr = false;
                    break;
                }
                addr += chunk;
                s_prog = (int)((uint64_t)addr * 100 / size);
                vTaskDelay(1);  // nhường CPU nhân 0 (tránh watchdog reset / chớp xanh màn)
            }
            s_data_len = okr ? size : addr;
            snprintf(s_msg, sizeof(s_msg), okr ? "Đã đọc %u KB vào bộ đệm" : "Lỗi đọc SPI ở 0x%lX",
                     okr ? (unsigned)(size / 1024) : 0u);
            if (!okr) snprintf(s_msg, sizeof(s_msg), "Lỗi đọc SPI tại 0x%lX", (unsigned long)addr);
            s_msg_ok = okr;
            s_show_hex_done = true;
        }
    } else if (op == OP_SAVE) {
        bool owned = false;
        bool sd = sdMount(&owned);
        if (!sd || s_data == nullptr || s_data_len == 0) {
            snprintf(s_msg, sizeof(s_msg), sd ? "Chưa có dữ liệu để lưu" : "Không mount được thẻ SD");
            s_msg_ok = false;
        } else {
            mkdir(BSP_SD_MOUNT_POINT "/spinor", 0777);
            char path[128];
            snprintf(path, sizeof(path), "%s/spinor/%s", BSP_SD_MOUNT_POINT, s_save_name);
            FILE *f = fopen(path, "wb");
            if (!f) {
                snprintf(s_msg, sizeof(s_msg), "Mở file lưu lỗi");
                s_msg_ok = false;
            } else {
                size_t wr = fwrite(s_data, 1, s_data_len, f);
                fclose(f);
                s_msg_ok = (wr == s_data_len);
                snprintf(s_msg, sizeof(s_msg), s_msg_ok ? "Đã lưu %u KB -> /spinor/%s" : "Ghi thẻ thiếu byte",
                         (unsigned)(s_data_len / 1024), s_save_name);
            }
        }
        if (owned) bsp_sdcard_unmount();
    } else if (op == OP_WRITE) {
        bool owned = false;
        bool sd = sdMount(&owned);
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
            uint8_t *buf = (uint8_t *)malloc(4096);
            if (fsz <= 0 || (uint32_t)fsz > v.size || buf == nullptr) {
                snprintf(s_msg, sizeof(s_msg), "File %ld byte không hợp lệ", fsz);
                s_msg_ok = false;
            } else {
                uint32_t addr = 0;
                bool okw = true;
                while (addr < (uint32_t)fsz) {
                    uint32_t chunk = ((uint32_t)fsz - addr < 4096) ? ((uint32_t)fsz - addr) : 4096;
                    if (fread(buf, 1, chunk, f) != chunk) { okw = false; break; }
                    if (!HCCSpiNor::eraseSector(addr) || !HCCSpiNor::writeData(addr, buf, chunk)) { okw = false; break; }
                    addr += chunk;
                    s_prog = (int)((uint64_t)addr * 100 / (uint32_t)fsz);
                    vTaskDelay(1);  // nhường CPU (tránh watchdog)
                }
                snprintf(s_msg, sizeof(s_msg), okw ? "Đã ghi %u KB từ write.bin" : "Lỗi khi ghi (SPI)",
                         (unsigned)((uint32_t)fsz / 1024));
                s_msg_ok = okw;
            }
            if (buf) free(buf);
            fclose(f);
        }
        if (owned) bsp_sdcard_unmount();
    } else if (op == OP_ERASE) {
        s_prog = 5;
        bool okw = HCCSpiNor::eraseChip();
        s_prog = 100;
        snprintf(s_msg, sizeof(s_msg), okw ? "Đã xoá toàn chip (FF)" : "Xoá chip thất bại/timeout");
        s_msg_ok = okw;
    }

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
    if (op == OP_SAVE && (s_data == nullptr || s_data_len == 0)) {
        setStatus("Chưa có dữ liệu - bấm ĐỌC trước", C_WARN);
        return false;
    }
    s_op = op;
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
        snprintf(t, sizeof(t), "Không thấy chip (JEDEC %02X %02X %02X). Kiểm dây CLK/COPI/CIPO/CS, nguồn, điện áp.",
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
    setStatus(f.size ? "Đã nhận chip - bấm ĐỌC để nạp + xem HEX" : "Nhận chip nhưng không rõ dung lượng",
              f.size ? C_GREEN : C_WARN);
}

void onRead(lv_event_t *)
{
    v.page = 0;
    if (startJob(OP_READ)) setStatus("Đang đọc chip vào bộ đệm...", C_CYAN);
}

void onPrev(lv_event_t *)
{
    if (v.page > 0) { v.page--; renderHex(); }
}
void onNext(lv_event_t *)
{
    v.page++;
    renderHex();
}
void onPrevBig(lv_event_t *)
{
    v.page = (v.page > 16) ? v.page - 16 : 0;
    renderHex();
}
void onNextBig(lv_event_t *)
{
    v.page += 16;
    renderHex();
}

// ---- Hộp đặt tên khi LƯU ----
void closeSaveDlg(void)
{
    if (v.save_dlg) lv_obj_del(v.save_dlg);
    v.save_dlg = nullptr;
    v.save_input = nullptr;
    v.save_kb = nullptr;
}

bool s_save_pending = false;  // chặn kích hoạt kép (Enter bàn phím + nút LƯU)

// Chạy ngoài ngữ cảnh sự kiện: an toàn khi xoá hộp + bàn phím vừa phát sự kiện.
void doSaveApply(void *)
{
    closeSaveDlg();
    s_save_pending = false;
    if (!v.root) return;                 // view đã đóng
    if (s_save_name[0] == '\0') return;  // HUỶ
    if (startJob(OP_SAVE)) setStatus("Đang lưu ra thẻ SD...", C_CYAN);
}

void onSaveConfirm(lv_event_t *)
{
    if (s_save_pending) return;
    const char *txt = v.save_input ? lv_textarea_get_text(v.save_input) : "";
    char name[64] = "";
    // chuẩn hoá: bỏ ký tự nguy hiểm, rỗng -> mặc định, thêm .bin nếu thiếu
    int j = 0;
    for (int i = 0; txt[i] && j < (int)sizeof(name) - 5; ++i) {
        char c = txt[i];
        if (c == '/' || c == '\\' || c == '\n' || c == '\r') continue;  // bỏ ký tự nguy hiểm
        name[j++] = c;
    }
    name[j] = '\0';
    while (j > 0 && (name[j - 1] == ' ' || name[j - 1] == '\t')) name[--j] = '\0';
    if (name[0] == '\0') snprintf(name, sizeof(name), "nordump");
    size_t ln = strlen(name);
    if (ln < 4 || strcasecmp(name + ln - 4, ".bin") != 0) {
        if (ln < sizeof(name) - 5) strcat(name, ".bin");
    }
    snprintf(s_save_name, sizeof(s_save_name), "%s", name);
    s_save_pending = true;
    lv_async_call(doSaveApply, nullptr);
}

void onSaveCancel(lv_event_t *)
{
    if (s_save_pending) return;
    s_save_pending = true;
    s_save_name[0] = '\0';
    lv_async_call(doSaveApply, nullptr);
}

void onSave(lv_event_t *)
{
    if (s_data == nullptr || s_data_len == 0) {
        setStatus("Chưa có dữ liệu - bấm ĐỌC trước", C_WARN);
        return;
    }
    closeSaveDlg();
    lv_obj_t *ov = lv_obj_create(v.root);
    v.save_dlg = ov;
    lv_obj_remove_style_all(ov);
    lv_obj_set_size(ov, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(ov, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(ov, LV_OPA_60, 0);
    lv_obj_clear_flag(ov, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(ov);
    lv_obj_set_size(panel, 900, 230);
    lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, 30);
    lv_obj_set_style_bg_color(panel, C_PANEL, 0);
    lv_obj_set_style_border_color(panel, C_CYAN, 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *t = mkLabel(panel, "Đặt tên file lưu (vào /spinor, tự thêm .bin)", &lv_font_be_vietnam_18, C_CYAN);
    lv_obj_align(t, LV_ALIGN_TOP_LEFT, 6, 4);

    v.save_input = lv_textarea_create(panel);
    lv_obj_set_size(v.save_input, 860, 60);
    lv_obj_align(v.save_input, LV_ALIGN_TOP_LEFT, 6, 40);
    lv_textarea_set_one_line(v.save_input, true);
    lv_obj_set_style_text_font(v.save_input, &lv_font_be_vietnam_18, 0);
    char sug[48];
    snprintf(sug, sizeof(sug), "nordump");
    lv_textarea_set_text(v.save_input, sug);
    lv_obj_add_event_cb(v.save_input, onSaveConfirm, LV_EVENT_READY, nullptr);

    lv_obj_t *ok = lv_btn_create(panel);
    lv_obj_set_size(ok, 150, 54);
    lv_obj_align(ok, LV_ALIGN_TOP_LEFT, 6, 118);
    lv_obj_set_style_bg_color(ok, C_GREEN, 0);
    lv_obj_add_event_cb(ok, onSaveConfirm, LV_EVENT_CLICKED, nullptr);
    lv_obj_center(mkLabel(ok, "LƯU", &lv_font_be_vietnam_18, C_TEXT));

    lv_obj_t *cc = lv_btn_create(panel);
    lv_obj_set_size(cc, 150, 54);
    lv_obj_align(cc, LV_ALIGN_TOP_LEFT, 170, 118);
    lv_obj_set_style_bg_color(cc, C_BTN, 0);
    lv_obj_add_event_cb(cc, onSaveCancel, LV_EVENT_CLICKED, nullptr);
    lv_obj_center(mkLabel(cc, "HUỶ", &lv_font_be_vietnam_18, C_TEXT));

    v.save_kb = lv_keyboard_create(ov);
    lv_obj_set_size(v.save_kb, LV_PCT(100), 300);
    lv_obj_align(v.save_kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_text_font(v.save_kb, &lv_font_be_vietnam_22, 0);
    lv_keyboard_set_textarea(v.save_kb, v.save_input);
}

void onWrite(lv_event_t *)
{
    if (confirm(OP_WRITE, "GHI") && startJob(OP_WRITE)) setStatus("Đang xoá + ghi từ /spinor/write.bin...", C_CYAN);
}

void onErase(lv_event_t *)
{
    if (confirm(OP_ERASE, "XOÁ CHIP") && startJob(OP_ERASE)) setStatus("Đang xoá toàn chip (có thể lâu)...", C_CYAN);
}

void onTimer(lv_timer_t *)
{
    if (v.root == nullptr) return;
    if (s_busy) lv_bar_set_value(v.bar, s_prog, LV_ANIM_OFF);
    if (s_show_hex_done) {
        s_show_hex_done = false;
        v.page = 0;
        renderHex();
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
    if (v.save_dlg) lv_obj_del(v.save_dlg);
    s_save_pending = false;
    v = View();  // giữ s_data để lần sau quay lại vẫn còn dump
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
    lv_obj_set_pos(title, M, 8);

    char subp[200];
    snprintf(subp, sizeof(subp), "CLK=GPIO%d COPI=GPIO%d CIPO=GPIO%d CS=GPIO%d + VCC/GND. Chip 1,8V cần chuyển mức.",
             HCCSpiNor::sckPin(), HCCSpiNor::mosiPin(), HCCSpiNor::misoPin(), HCCSpiNor::csPin());
    lv_obj_set_pos(mkLabel(root, subp, &lv_font_be_vietnam_14, C_MUTED), M, 44);

    // Thông tin chip
    v.info = mkLabel(root, "Bấm DÒ CHIP để nhận JEDEC ID + dung lượng.", &lv_font_be_vietnam_18, C_CYAN);
    lv_obj_set_width(v.info, W - 2 * M);
    lv_label_set_long_mode(v.info, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(v.info, M, 70);

    // Nhãn trang + nút điều hướng hex
    v.page_lbl = mkLabel(root, "-", &lv_font_be_vietnam_16, C_MUTED);
    lv_obj_set_pos(v.page_lbl, M, 100);
    int nx = W - M - (4 * 56 + 3 * 6);
    mkBtn(root, "<<", nx, 96, 56, 32, C_BTN, onPrevBig);
    nx += 56 + 6;
    mkBtn(root, "<", nx, 96, 56, 32, C_BTN, onPrev);
    nx += 56 + 6;
    mkBtn(root, ">", nx, 96, 56, 32, C_BTN, onNext);
    nx += 56 + 6;
    mkBtn(root, ">>", nx, 96, 56, 32, C_BTN, onNextBig);

    // Khung HEX (cuộn)
    const int hy = 134;
    const int hh = H - 64 - 8 - 30 - hy;  // chừa chỗ cho bar+status+nút
    v.hexbox = lv_obj_create(root);
    lv_obj_set_size(v.hexbox, W - 2 * M, hh);
    lv_obj_set_pos(v.hexbox, M, hy);
    lv_obj_set_style_bg_color(v.hexbox, C_PANEL2, 0);
    lv_obj_set_style_radius(v.hexbox, 8, 0);
    lv_obj_set_style_border_width(v.hexbox, 0, 0);
    lv_obj_set_style_pad_all(v.hexbox, 10, 0);
    lv_obj_set_scroll_dir(v.hexbox, LV_DIR_VER);
    v.hex = mkLabel(v.hexbox, "(chưa đọc chip - bấm ĐỌC)", &lv_font_be_vietnam_16, C_GREEN);

    // Thanh tiến trình + trạng thái
    v.bar = lv_bar_create(root);
    lv_obj_set_size(v.bar, W - 2 * M, 12);
    lv_obj_set_pos(v.bar, M, hy + hh + 6);
    lv_bar_set_range(v.bar, 0, 100);
    lv_bar_set_value(v.bar, 0, LV_ANIM_OFF);
    v.status = mkLabel(root, "Sẵn sàng. ĐỌC -> xem HEX; LƯU -> đặt tên ra thẻ. GHI đọc /spinor/write.bin.",
                       &lv_font_be_vietnam_14, C_MUTED);
    lv_obj_set_width(v.status, W - 2 * M);
    lv_label_set_long_mode(v.status, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(v.status, M, hy + hh + 24);

    // Hàng nút
    const int fy = H - 56, bh = 46, gap = 8;
    int bx = M;
    v.btn[0] = mkBtn(root, "BACK", bx, fy, 96, bh, C_BTN, onBackClicked, s_back_user);
    bx += 96 + gap;
    v.btn[1] = mkBtn(root, "DÒ CHIP", bx, fy, 136, bh, lv_color_hex(0x1E88E5), onDetect);
    bx += 136 + gap;
    v.btn[2] = mkBtn(root, "ĐỌC", bx, fy, 110, bh, lv_color_hex(0x1E7A5A), onRead);
    bx += 110 + gap;
    v.btn[3] = mkBtn(root, "LƯU SD", bx, fy, 130, bh, lv_color_hex(0x7A4FD8), onSave);
    bx += 130 + gap;
    v.btn[4] = mkBtn(root, "GHI <- SD", bx, fy, 150, bh, lv_color_hex(0xD99A14), onWrite);
    bx += 150 + gap;
    v.btn[5] = mkBtn(root, "XOÁ CHIP", bx, fy, 140, bh, lv_color_hex(0xC0392B), onErase);

    v.timer = lv_timer_create(onTimer, 120, nullptr);
    if (s_busy) setBusyUi(true);
    renderHex();  // nếu còn dump cũ thì hiện lại
}

}  // namespace HCCSpiNorView
