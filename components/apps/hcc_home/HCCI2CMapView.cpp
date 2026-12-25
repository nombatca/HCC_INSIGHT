#include "HCCI2CMapView.hpp"

#include <stdio.h>
#include <string.h>

#include "HCCI2CMapBaseline.hpp"
#include "HCCI2CMonitor.hpp"
#include "HCCI2CTxnMap.hpp"
#include "HCCLayout.hpp"

#ifdef ESP_PLATFORM
#include <sys/stat.h>
#include "bsp/esp-bsp.h"
#endif

namespace HCCI2CMapView {

namespace {

const lv_color_t C_BG = lv_color_hex(0x101820);
const lv_color_t C_PANEL = lv_color_hex(0x0A1016);
const lv_color_t C_TEXT = lv_color_hex(0xFFFFFF);
const lv_color_t C_MUTED = lv_color_hex(0xB8C5CF);
const lv_color_t C_BTN = lv_color_hex(0x2A3A48);
const lv_color_t C_OK = lv_color_hex(0x3DDC84);
const lv_color_t C_BAD = lv_color_hex(0xFF5A5A);
const lv_color_t C_WARN = lv_color_hex(0xF0A04B);

struct View {
    lv_obj_t *root = nullptr;
    lv_obj_t *head = nullptr;
    lv_obj_t *list = nullptr;
    lv_obj_t *status = nullptr;
    lv_obj_t *cmp_lbl = nullptr;
    lv_obj_t *cmp_btn = nullptr;
    lv_obj_t *modal = nullptr;
    int mode = 0;  // 0 = thường, 1 = so chuẩn, 2 = so ghi<->đọc-lại
    bool have_baseline = false;
    uint32_t sticky_until = 0;
    HCCI2CMapBaseline::Baseline baseline;
};

View v;

// Snapshot + mảng so chuẩn giữ ở static để handler bấm dòng tra theo chỉ số.
HCCI2CMonitor::Snapshot *g_snap = nullptr;  // trỏ tới bộ đệm UI dùng chung (bỏ 9,4KB static)
HCCI2CMapBaseline::MapCmpRow s_cmp[HCCI2CMapBaseline::kMaxEntries];
int s_ncmp = 0;

const char *refName(uint8_t a)
{
    switch (a) {
    case 0x50: return "EEPROM";
    case 0x51: return "PMIC";
    case 0x52: return "PMK";
    case 0x53: return "SDR";
    default: return "";
    }
}

const char *pairText(uint8_t p)
{
    switch (p) {
    case HCCI2CTxnMap::P_WR_RESTART: return "W->Sr->R (chac)";
    case HCCI2CTxnMap::P_WR_STOP: return "W->STOP->R (du kien)";
    case HCCI2CTxnMap::P_WONLY: return "chi ghi";
    case HCCI2CTxnMap::P_RONLY: return "chi doc";
    }
    return "";
}

const char *pairCode(uint8_t p)
{
    switch (p) {
    case HCCI2CTxnMap::P_WR_RESTART: return "WR_SR";
    case HCCI2CTxnMap::P_WR_STOP: return "WR_STOP";
    case HCCI2CTxnMap::P_WONLY: return "WONLY";
    case HCCI2CTxnMap::P_RONLY: return "RONLY";
    }
    return "?";
}

const char *verdictColor(HCCI2CMapBaseline::MapVerdict vd)
{
    switch (vd) {
    case HCCI2CMapBaseline::MV_OK: return "3DDC84";
    case HCCI2CMapBaseline::MV_MISSING:
    case HCCI2CMapBaseline::MV_NACK_ADDR:
    case HCCI2CMapBaseline::MV_BYTE_CHANGED: return "FF5A5A";
    case HCCI2CMapBaseline::MV_LEN_DIFF: return "F0A04B";
    case HCCI2CMapBaseline::MV_NEW: return "35C2E0";
    }
    return "FFFFFF";
}

void hexBytes(char *out, size_t n, const uint8_t *b, int cnt, int maxshow)
{
    int m = 0;
    for (int i = 0; i < cnt && i < maxshow && m < (int)n - 4; ++i) {
        m += snprintf(out + m, n - m, "%02X ", b[i]);
    }
    if (cnt > maxshow && m < (int)n - 2) {
        snprintf(out + m, n - m, "...");
    }
}

uint32_t tToUs(uint32_t t)
{
    const uint32_t hz = (g_snap && g_snap->sample_hz) ? g_snap->sample_hz : 20000000;
    return (uint32_t)((uint64_t)t * 1000000ULL / hz);
}

lv_obj_t *label(lv_obj_t *parent, const char *t, const lv_font_t *f, lv_color_t c)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    return l;
}

lv_obj_t *button(lv_obj_t *parent, const char *t, int w, int h, lv_color_t bg, lv_event_cb_t cb, void *ud)
{
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, bg, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t *l = label(b, t, &lv_font_be_vietnam_18, C_TEXT);
    lv_obj_center(l);
    if (cb) {
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    }
    return b;
}

void setSticky(const char *msg, lv_color_t c)
{
    if (v.status) {
        lv_label_set_text(v.status, msg);
        lv_obj_set_style_text_color(v.status, c, 0);
    }
    v.sticky_until = lv_tick_get() + 4000;
}

// ---- Modal chi tiết ----
void closeModal(lv_event_t *)
{
    if (v.modal) {
        lv_obj_del(v.modal);
        v.modal = nullptr;
    }
}

void showDetail(const char *text)
{
    if (v.modal) {
        lv_obj_del(v.modal);
    }
    v.modal = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(v.modal);
    lv_obj_set_size(v.modal, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(v.modal, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(v.modal, LV_OPA_50, 0);
    lv_obj_clear_flag(v.modal, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(v.modal);
    lv_obj_set_size(panel, 760, 420);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, C_PANEL, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_set_style_pad_all(panel, 16, 0);
    lv_obj_set_scroll_dir(panel, LV_DIR_VER);

    lv_obj_t *l = label(panel, text, &lv_font_be_vietnam_18, C_TEXT);
    lv_obj_set_width(l, 760 - 32 - 16);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(l, 0, 0);

    lv_obj_t *close = button(v.modal, "ĐÓNG", 160, 52, C_BTN, closeModal, nullptr);
    lv_obj_align(close, LV_ALIGN_BOTTOM_MID, 0, -24);
}

void detailForMap(const HCCI2CTxnMap::MapEntry &e, char *out, size_t n)
{
    char wb[40] = "", rb[80] = "";
    hexBytes(wb, sizeof(wb), e.wbytes, e.nwrite, HCCI2CTxnMap::kMaxWrite);
    hexBytes(rb, sizeof(rb), e.rbytes, e.nread, HCCI2CTxnMap::kMaxRead);
    snprintf(out, n,
             "Địa chỉ 0x%02X %s\nKiểu ghép: %s\nByte ghi: %s%s\nSố lần thấy: %u\n"
             "Độ dài đọc: %u byte\nDữ liệu đọc gần nhất: %s%s\n"
             "NACK địa chỉ: %s | NACK byte ghi: %u | NACK cuối lượt đọc = kết thúc bình thường\n"
             "Xuất hiện đầu: %u us | gần nhất: %u us",
             e.addr, refName(e.addr), pairText(e.pairing), wb[0] ? wb : "(không)", e.wtrunc ? "(cắt)" : "",
             (unsigned)e.count, e.read_len, e.has_read ? rb : "(không đọc)", e.rtrunc ? " (cắt)" : "",
             e.addr_nack ? "CÓ" : "không", (unsigned)e.wnack, tToUs(e.first_t), tToUs(e.last_t));
}

void onRowClick(lv_event_t *ev)
{
    g_snap = &HCCI2CMonitor::uiSnapshot();  // bảo đảm có dữ liệu để tra payload
    const int idx = (int)(intptr_t)lv_event_get_user_data(ev);
    char buf[640];
    if (v.mode == 2) {
        if (idx < 0 || idx >= g_snap->nmap) {
            return;
        }
        const HCCI2CTxnMap::MapEntry &e = g_snap->map[idx];
        const HCCI2CTxnMap::WRMatch wr = HCCI2CTxnMap::matchReadback(g_snap->map, g_snap->nmap, idx);
        char rb[100] = "";
        hexBytes(rb, sizeof(rb), e.rbytes, e.nread, HCCI2CTxnMap::kMaxRead);
        if (!wr.found) {
            snprintf(buf, sizeof(buf),
                     "SO GHI<->ĐỌC-LẠI\nĐịa chỉ 0x%02X %s | byte chọn %02X\nĐọc-lại %u byte: %s\n"
                     "Không tìm thấy lần GHI có dữ liệu cùng địa chỉ + byte chọn để so.",
                     e.addr, refName(e.addr), e.wbytes[0], e.read_len, rb);
        } else {
            const HCCI2CTxnMap::MapEntry &w = g_snap->map[wr.write_idx];
            char wd[100] = "";
            hexBytes(wd, sizeof(wd), w.wbytes + 1, w.nwrite - 1, HCCI2CTxnMap::kMaxWrite);
            snprintf(buf, sizeof(buf),
                     "SO GHI<->ĐỌC-LẠI\nĐịa chỉ 0x%02X %s | byte chọn %02X\nDữ liệu GHI gần nhất: %s\n"
                     "Dữ liệu ĐỌC-LẠI: %s\nKhớp: %u/%u byte | dt %u us",
                     e.addr, refName(e.addr), e.wbytes[0], wd, rb, wr.matched, wr.total, tToUs(wr.dt));
        }
        showDetail(buf);
        return;
    }
    if (v.mode == 1 && v.have_baseline) {
        if (idx < 0 || idx >= s_ncmp) {
            return;
        }
        const HCCI2CMapBaseline::MapCmpRow &r = s_cmp[idx];
        char wb[40] = "";
        hexBytes(wb, sizeof(wb), r.wbytes, r.nwrite, HCCI2CMapBaseline::kMaxWrite);
        // Tìm entry hiện tại (nếu có) để hiện payload.
        char cur[200] = "(không có ở main này)";
        for (int i = 0; i < g_snap->nmap; ++i) {
            const HCCI2CTxnMap::MapEntry &e = g_snap->map[i];
            if (e.addr == r.addr && e.nwrite == r.nwrite && memcmp(e.wbytes, r.wbytes, r.nwrite) == 0) {
                char rb[80] = "";
                hexBytes(rb, sizeof(rb), e.rbytes, e.nread, HCCI2CTxnMap::kMaxRead);
                snprintf(cur, sizeof(cur), "đọc %u byte: %s", e.read_len, e.has_read ? rb : "(không)");
                break;
            }
        }
        snprintf(buf, sizeof(buf),
                 "SO CHUẨN\nĐịa chỉ 0x%02X %s | byte ghi %s\nKết luận: %s\n"
                 "Chuẩn: xuất hiện %u/%u lần boot | độ dài đọc %u..%u\nMain này: %s%s\n"
                 "%s",
                 r.addr, refName(r.addr), wb[0] ? wb : "(không)",
                 HCCI2CMapBaseline::verdictText((HCCI2CMapBaseline::MapVerdict)r.verdict), (unsigned)r.seen_in,
                 (unsigned)r.caps, r.base_rlen_min, r.base_rlen_max, cur, r.excluded ? "\n(Dữ liệu bị cắt/tràn - loại khỏi kết luận byte)" : "",
                 r.verdict == HCCI2CMapBaseline::MV_BYTE_CHANGED ? "Byte ổn định bị đổi (xem vị trí tô đỏ)." : "");
    } else {
        if (idx < 0 || idx >= g_snap->nmap) {
            return;
        }
        detailForMap(g_snap->map[idx], buf, sizeof(buf));
    }
    showDetail(buf);
}

// ---- Dựng danh sách ----
void addRow(const char *text, int idx)
{
    lv_obj_t *b = lv_btn_create(v.list);
    lv_obj_set_width(b, LV_PCT(100));
    lv_obj_set_height(b, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(b, C_BTN, 0);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_ver(b, 8, 0);
    lv_obj_add_event_cb(b, onRowClick, LV_EVENT_CLICKED, (void *)(intptr_t)idx);
    lv_obj_t *l = label(b, text, &lv_font_be_vietnam_16, C_TEXT);
    lv_obj_set_width(l, LV_PCT(100));
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_label_set_recolor(l, true);
}

void rebuild(void)
{
    g_snap = &HCCI2CMonitor::uiSnapshot();
    if (v.list) {
        lv_obj_clean(v.list);
    }

    char line[220];
    if (v.mode == 1 && v.have_baseline) {
        s_ncmp = HCCI2CMapBaseline::compare(v.baseline, g_snap->map, g_snap->nmap, g_snap->lost_chunks > 0, s_cmp,
                                            HCCI2CMapBaseline::kMaxEntries);
        for (int i = 0; i < s_ncmp; ++i) {
            const HCCI2CMapBaseline::MapCmpRow &r = s_cmp[i];
            char wb[32] = "";
            hexBytes(wb, sizeof(wb), r.wbytes, r.nwrite, HCCI2CMapBaseline::kMaxWrite);
            snprintf(line, sizeof(line), "0x%02X %-6s ghi %s #%s %s#", r.addr, refName(r.addr),
                     wb[0] ? wb : "(R-only)", verdictColor((HCCI2CMapBaseline::MapVerdict)r.verdict),
                     HCCI2CMapBaseline::verdictText((HCCI2CMapBaseline::MapVerdict)r.verdict));
            addRow(line, i);
        }
        if (s_ncmp == 0) {
            addRow("Chưa có dữ liệu để so.", -1);
        }
    } else if (v.mode == 2) {
        // So dữ liệu GHI với lần ĐỌC-LẠI cùng địa chỉ + cùng byte chọn.
        int shown = 0;
        for (int i = 0; i < g_snap->nmap; ++i) {
            const HCCI2CTxnMap::MapEntry &e = g_snap->map[i];
            if (!e.has_read || e.nwrite < 1) {
                continue;  // chỉ xét entry đọc-lại (có byte chọn)
            }
            const HCCI2CTxnMap::WRMatch wr = HCCI2CTxnMap::matchReadback(g_snap->map, g_snap->nmap, i);
            if (!wr.found) {
                snprintf(line, sizeof(line), "0x%02X %-6s chọn %02X | #B8C5CF không thấy ghi để so#", e.addr,
                         refName(e.addr), e.wbytes[0]);
            } else {
                const char *col = (wr.matched == wr.total && wr.total > 0) ? "3DDC84" : "F0A04B";
                snprintf(line, sizeof(line), "0x%02X %-6s chọn %02X | #%s khớp %u/%u# | dt %uus", e.addr,
                         refName(e.addr), e.wbytes[0], col, wr.matched, wr.total, tToUs(wr.dt));
            }
            addRow(line, i);
            ++shown;
        }
        if (shown == 0) {
            addRow("Không có lượt đọc-lại nào để so ghi<->đọc.", -1);
        }
    } else {
        for (int i = 0; i < g_snap->nmap; ++i) {
            const HCCI2CTxnMap::MapEntry &e = g_snap->map[i];
            char wb[24] = "", rb[40] = "";
            hexBytes(wb, sizeof(wb), e.wbytes, e.nwrite, HCCI2CTxnMap::kMaxWrite);
            hexBytes(rb, sizeof(rb), e.rbytes, e.nread, 5);
            const char *tag = e.addr_nack ? "#FF5A5A NACK#" : "";
            snprintf(line, sizeof(line), "0x%02X %-6s ghi %s x%u | đọc%u: %s %s", e.addr, refName(e.addr),
                     wb[0] ? wb : "-", (unsigned)e.count, e.read_len, e.has_read ? rb : "-", tag);
            addRow(line, i);
        }
        if (g_snap->nmap == 0) {
            addRow("Chưa bắt được giao dịch. Vào GIÁM SÁT, BẮT ĐẦU rồi cấp nguồn main.", -1);
        }
    }

    char h[200];
    snprintf(h, sizeof(h), "%d cặp map  |  chuẩn: %s (%u lần boot)%s", g_snap->nmap,
             v.have_baseline ? v.baseline.name : "chưa có", v.have_baseline ? v.baseline.caps : 0,
             g_snap->lost_chunks ? "  |  CẢNH BÁO: phiên bị tràn" : "");
    lv_label_set_text(v.head, h);
}

void updateCmpBtn(void)
{
    if (v.cmp_lbl) {
        const char *t = v.mode == 1 ? "XEM: SO CHUẨN" : v.mode == 2 ? "XEM: GHI-ĐỌC" : "XEM: THƯỜNG";
        lv_label_set_text(v.cmp_lbl, t);
    }
}

void onMerge(lv_event_t *)
{
    g_snap = &HCCI2CMonitor::uiSnapshot();
    if (g_snap->nmap == 0) {
        setSticky("Chưa có giao dịch để gộp vào chuẩn.", C_WARN);
        return;
    }
    HCCI2CMapBaseline::addCapture(v.baseline, g_snap->map, g_snap->nmap);
    char msg[128] = "";
#ifdef ESP_PLATFORM
    const bool ok = HCCI2CMapBaseline::save(v.baseline, msg, sizeof(msg));
#else
    const bool ok = true;
    snprintf(msg, sizeof(msg), "Đã gộp (host)");
#endif
    v.have_baseline = true;
    setSticky(msg, ok ? C_OK : C_BAD);
    updateCmpBtn();
}

void onCompareToggle(lv_event_t *)
{
    // Vòng chế độ: THƯỜNG -> SO CHUẨN (nếu có chuẩn) -> GHI-ĐỌC -> THƯỜNG.
    if (v.mode == 0) {
        v.mode = v.have_baseline ? 1 : 2;
    } else if (v.mode == 1) {
        v.mode = 2;
    } else {
        v.mode = 0;
    }
    updateCmpBtn();
    rebuild();
}

void onNewBaseline(lv_event_t *)
{
    v.baseline.caps = 0;  // không tạo temp Baseline (~4,6KB) trên stack task LVGL
    v.baseline.n = 0;
    v.baseline.name[0] = '\0';
#ifdef ESP_PLATFORM
    HCCI2CMapBaseline::removeFile();
#endif
    v.have_baseline = false;
    if (v.mode == 1) {
        v.mode = 0;
    }
    updateCmpBtn();
    rebuild();
    setSticky("Đã xoá chuẩn. GỘP CHUẨN từ main tốt để tạo mới.", C_WARN);
}

void onExport(lv_event_t *)
{
    g_snap = &HCCI2CMonitor::uiSnapshot();
    if (g_snap->nmap == 0) {
        setSticky("Chưa có dữ liệu để xuất.", C_WARN);
        return;
    }
#ifdef ESP_PLATFORM
    const esp_err_t mnt = bsp_sdcard_mount();
    if (mnt != ESP_OK && mnt != ESP_ERR_INVALID_STATE) {
        setSticky("Chưa gắn được thẻ SD.", C_BAD);
        return;
    }
    mkdir(BSP_SD_MOUNT_POINT "/i2c", 0775);
    char path[80], tpath[80];
    int slot = 1;
    for (; slot < 1000; ++slot) {
        snprintf(path, sizeof(path), BSP_SD_MOUNT_POINT "/i2c/map_%03d.csv", slot);
        struct stat st;
        if (stat(path, &st) != 0) {
            break;
        }
    }
    snprintf(tpath, sizeof(tpath), BSP_SD_MOUNT_POINT "/i2c/txn_%03d.csv", slot);
    FILE *f = fopen(path, "w");
    if (!f) {
        setSticky("Không mở được file trên SD.", C_BAD);
        return;
    }
    fprintf(f, "addr7,pairing,write_hex,count,read_len,read_hex,first_us,last_us,addr_nack,w_nack\n");
    for (int i = 0; i < g_snap->nmap; ++i) {
        const HCCI2CTxnMap::MapEntry &e = g_snap->map[i];
        fprintf(f, "0x%02X,%s,", e.addr, pairText(e.pairing));
        for (uint8_t k = 0; k < e.nwrite; ++k) {
            fprintf(f, "%02X", e.wbytes[k]);
        }
        fprintf(f, ",%u,%u,", (unsigned)e.count, e.read_len);
        for (uint8_t k = 0; k < e.nread; ++k) {
            fprintf(f, "%02X", e.rbytes[k]);
        }
        fprintf(f, ",%u,%u,%d,%u\n", tToUs(e.first_t), tToUs(e.last_t), e.addr_nack ? 1 : 0, (unsigned)e.wnack);
    }
    fclose(f);

    // CSV GIAO DỊCH GỐC: mỗi cặp 1 dòng, đủ cột gồm captured_read_len + truncated, read_hex tới 32 byte.
    FILE *tf = fopen(tpath, "w");
    if (tf) {
        fprintf(tf, "timestamp_us,addr7,pairing,write_len,write_hex,read_len,captured_read_len,read_hex,"
                    "addr_nack,w_nack,truncated\n");
        for (int i = 0; i < g_snap->nmap; ++i) {
            const HCCI2CTxnMap::MapEntry &e = g_snap->map[i];
            fprintf(tf, "%u,0x%02X,%s,%u,", tToUs(e.first_t), e.addr, pairCode(e.pairing), e.nwrite);
            for (uint8_t k = 0; k < e.nwrite; ++k) {
                fprintf(tf, "%02X", e.wbytes[k]);
            }
            fprintf(tf, ",%u,%u,", e.read_len, e.nread);  // read_len = định dạng thu được; captured = đã lưu
            for (uint8_t k = 0; k < e.nread; ++k) {
                fprintf(tf, "%02X", e.rbytes[k]);
            }
            fprintf(tf, ",%d,%u,%d\n", e.addr_nack ? 1 : 0, (unsigned)e.wnack, e.rtrunc ? 1 : 0);
        }
        fclose(tf);
    }

    char msg[120];
    snprintf(msg, sizeof(msg), "Đã xuất %d cặp -> %s + txn_*.csv", g_snap->nmap,
             path + strlen(BSP_SD_MOUNT_POINT) + 1);
    setSticky(msg, C_OK);
#else
    setSticky("Xuất CSV (host no-op)", C_OK);
#endif
}

void onRefresh(lv_event_t *)
{
    rebuild();
}

void onTimer(lv_timer_t *)
{
    // Chỉ xử lý hết hạn sticky (không dựng lại list để khỏi mất cuộn/chọn).
    if (v.status && v.sticky_until && lv_tick_get() >= v.sticky_until) {
        v.sticky_until = 0;
    }
}

lv_timer_t *s_timer = nullptr;

void onRootDeleted(lv_event_t *)
{
    if (s_timer) {
        lv_timer_del(s_timer);
        s_timer = nullptr;
    }
    v = View();
}

}  // namespace

void show(lv_obj_t *screen, lv_event_cb_t back_cb, void *back_user)
{
    if (v.root) {
        lv_obj_del(v.root);
    }
    lv_obj_set_style_bg_color(screen, C_BG, 0);
    lv_obj_t *root = lv_obj_create(screen);
    v.root = root;
    lv_obj_remove_style_all(root);
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(root, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(root, onRootDeleted, LV_EVENT_DELETE, nullptr);
    lv_obj_update_layout(root);
    lv_coord_t W = lv_obj_get_width(root), H = HCCLayout::usableHeight(root, 520);
    if (W < 600 || W > 1280) {
        W = 1024;
    }
    if (H < 360 || H > 800) {
        H = 520;
    }

    label(root, "BẢNG MAP I2C", &lv_font_be_vietnam_28, C_TEXT);
    lv_obj_t *t = label(root, "Bấm 1 dòng để xem chi tiết payload / ACK-NACK / kiểu ghép. Payload dạng HEX.",
                        &lv_font_be_vietnam_14, C_MUTED);
    lv_obj_set_pos(t, 250, 22);

    v.head = label(root, "", &lv_font_be_vietnam_18, C_TEXT);
    lv_obj_set_width(v.head, W - 56);
    lv_label_set_long_mode(v.head, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(v.head, 28, 52);

    v.status = label(root, "", &lv_font_be_vietnam_16, C_MUTED);
    lv_obj_set_width(v.status, W - 56);
    lv_label_set_long_mode(v.status, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(v.status, 28, 80);

    // Danh sách cuộn dọc (flex cột).
    const int ly = 108;
    v.list = lv_obj_create(root);
    lv_obj_remove_style_all(v.list);
    lv_obj_set_pos(v.list, 28, ly);
    lv_obj_set_size(v.list, W - 56, H - ly - 80);
    lv_obj_set_style_bg_color(v.list, C_PANEL, 0);
    lv_obj_set_style_bg_opa(v.list, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(v.list, 10, 0);
    lv_obj_set_style_pad_all(v.list, 8, 0);
    lv_obj_set_flex_flow(v.list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(v.list, 6, 0);
    lv_obj_set_scroll_dir(v.list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(v.list, LV_SCROLLBAR_MODE_AUTO);

    // Hàng nút dưới.
    const int yb = H - 66;
    lv_obj_t *back = button(root, "BACK", 120, 52, C_BTN, back_cb, back_user);
    lv_obj_set_pos(back, 28, yb);
    lv_obj_t *merge = button(root, "GỘP CHUẨN", 170, 52, lv_color_hex(0x1E7A5A), onMerge, nullptr);
    lv_obj_set_pos(merge, 156, yb);
    v.cmp_btn = lv_btn_create(root);
    lv_obj_set_size(v.cmp_btn, 160, 52);
    lv_obj_set_pos(v.cmp_btn, 334, yb);
    lv_obj_set_style_bg_color(v.cmp_btn, lv_color_hex(0x7A4FD8), 0);
    lv_obj_set_style_radius(v.cmp_btn, 10, 0);
    lv_obj_set_style_shadow_width(v.cmp_btn, 0, 0);
    lv_obj_add_event_cb(v.cmp_btn, onCompareToggle, LV_EVENT_CLICKED, nullptr);
    v.cmp_lbl = label(v.cmp_btn, "SO CHUẨN", &lv_font_be_vietnam_18, C_TEXT);
    lv_obj_center(v.cmp_lbl);
    lv_obj_t *nb = button(root, "CHUẨN MỚI", 160, 52, C_BTN, onNewBaseline, nullptr);
    lv_obj_set_pos(nb, 502, yb);
    lv_obj_t *ex = button(root, "XUẤT CSV", 150, 52, C_BTN, onExport, nullptr);
    lv_obj_set_pos(ex, 670, yb);
    lv_obj_t *rf = button(root, "LÀM MỚI", 140, 52, C_BTN, onRefresh, nullptr);
    lv_obj_set_pos(rf, 828, yb);

    v.have_baseline = false;
#ifdef ESP_PLATFORM
    v.have_baseline = HCCI2CMapBaseline::exists() && HCCI2CMapBaseline::load(v.baseline);
#endif
    updateCmpBtn();
    rebuild();
    s_timer = lv_timer_create(onTimer, 200, nullptr);
}

}  // namespace HCCI2CMapView
