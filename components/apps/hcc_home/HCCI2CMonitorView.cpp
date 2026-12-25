#include "HCCI2CMonitorView.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "HCCI2CBaseline.hpp"
#include "HCCI2CMonitor.hpp"
#include "HCCLayout.hpp"
#include "HCCRffe.hpp"
#include "HCCSpmiMonitor.hpp"

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

namespace HCCI2CMonitorView {

namespace {

const lv_color_t C_BG = lv_color_hex(0x101820);
const lv_color_t C_PANEL = lv_color_hex(0x0A1016);
const lv_color_t C_TEXT = lv_color_hex(0xFFFFFF);
const lv_color_t C_MUTED = lv_color_hex(0xB8C5CF);
const lv_color_t C_SCL = lv_color_hex(0xF5C542);
const lv_color_t C_SDA = lv_color_hex(0x35C2E0);
const lv_color_t C_OK = lv_color_hex(0x3DDC84);
const lv_color_t C_BAD = lv_color_hex(0xFF5A5A);
const lv_color_t C_WARN = lv_color_hex(0xF0A04B);
const lv_color_t C_BTN = lv_color_hex(0x2A3A48);

const uint32_t RATES[] = {10000000, 5000000, 20000000, 40000000, 80000000};

struct View {
    lv_obj_t *root = nullptr;
    lv_obj_t *rate_dd = nullptr;
    lv_obj_t *run_btn = nullptr;
    lv_obj_t *run_lbl = nullptr;
    lv_obj_t *hw_box = nullptr;
    lv_obj_t *status = nullptr;
    lv_obj_t *head = nullptr;   // dòng trạng thái tổng
    lv_obj_t *addr_tbl = nullptr;
    lv_obj_t *recent = nullptr;
    lv_obj_t *save_btn = nullptr;
    lv_obj_t *cmp_btn = nullptr;
    lv_obj_t *cmp_lbl = nullptr;
    lv_obj_t *lbox_title = nullptr;
    lv_timer_t *timer = nullptr;
    // Khung đồ thị SCL/SDA nhúng trong màn hình
    lv_obj_t *wave_scl = nullptr;
    lv_obj_t *wave_sda = nullptr;
    lv_obj_t *wave_info = nullptr;
    lv_point_t *wave_scl_pts = nullptr;
    lv_point_t *wave_sda_pts = nullptr;
    uint8_t *wave_buf = nullptr;
    int wave_cols = 0;
    int rate_sel = 0;
    bool compare_on = false;
    bool have_baseline = false;
    uint32_t sticky_until = 0;  // giữ thông báo (lưu/so) tới mốc này, không bị refresh ghi đè
    HCCI2CBaseline::Baseline baseline;
};

View v;
int s_rate = 0;  // nhớ giữa các lần mở

// Khai báo trước (định nghĩa ở dưới).
void waveRefresh(void);
lv_obj_t *monoBox(lv_obj_t *parent, int x, int y, int w, int hgt, const char *title);

const char *verdictColor(HCCI2CBaseline::Verdict vd)
{
    switch (vd) {
    case HCCI2CBaseline::V_OK:
        return "3DDC84";
    case HCCI2CBaseline::V_COUNT_DIFF:
        return "F0A04B";
    case HCCI2CBaseline::V_MISSING:
    case HCCI2CBaseline::V_NACK_NOW:
        return "FF5A5A";
    case HCCI2CBaseline::V_NEW:
        return "35C2E0";
    }
    return "FFFFFF";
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

// Tên tham chiếu theo tài liệu baseband (minh hoạ, KHÔNG khẳng định mọi main đều vậy).
const char *refName(uint8_t addr)
{
    switch (addr) {
    case 0x50:
        return "EEPROM";
    case 0x51:
        return "PMIC";
    case 0x52:
        return "PMK";
    case 0x53:
        return "SDR";
    default:
        return "";
    }
}

const char *stateText(HCCI2CMonitor::State st)
{
    switch (st) {
    case HCCI2CMonitor::State::IDLE:
        return "Sẵn sàng";
    case HCCI2CMonitor::State::WAIT_SIGNAL:
        return "Chờ tín hiệu bus";
    case HCCI2CMonitor::State::DETECTING:
        return "Đang nhận vai dây...";
    case HCCI2CMonitor::State::CAPTURING:
        return "Đang chụp";
    case HCCI2CMonitor::State::OVERFLOW:
        return "TRÀN DMA (mất mẫu)";
    case HCCI2CMonitor::State::STOPPED:
        return "Đã dừng";
    case HCCI2CMonitor::State::ERROR:
        return "Lỗi";
    }
    return "";
}

void setRunLabel(bool running)
{
    if (v.run_lbl) {
        lv_label_set_text(v.run_lbl, running ? "DỪNG" : "BẮT ĐẦU");
    }
    if (v.run_btn) {
        lv_obj_set_style_bg_color(v.run_btn, running ? C_BAD : lv_color_hex(0x1FA9D6), 0);
    }
}

void refresh(void)
{
    HCCI2CMonitor::Snapshot &s = HCCI2CMonitor::uiSnapshot();

    const bool running = HCCI2CMonitor::running();
    setRunLabel(running);

    // Dòng trạng thái tổng.
    char h[320];
    int n = snprintf(h, sizeof(h), "%s", stateText(s.state));
    if (s.lines_known) {
        n += snprintf(h + n, sizeof(h) - n, "  |  SCL = dây %d%s", s.swapped ? 1 : 0, s.swapped ? " (đảo)" : "");
    }
    n += snprintf(h + n, sizeof(h) - n, "  |  %.1f ms  |  %u giao dịch", s.elapsed_ms / 1000.0f,
                  (unsigned)s.total_phases);
    if (s.scl_khz_peak > 1) {
        n += snprintf(h + n, sizeof(h) - n, "  |  SCL ~%.0f kHz", s.scl_khz_peak);
    }
    if (s.lost || s.lost_chunks) {
        n += snprintf(h + n, sizeof(h) - n, "  |  MẤT %u chunk", (unsigned)s.lost_chunks);
    }
    lv_label_set_text(v.head, h);
    lv_obj_set_style_text_color(v.head, s.state == HCCI2CMonitor::State::OVERFLOW ? C_BAD : C_TEXT, 0);

    const bool sticky = v.sticky_until != 0 && lv_tick_get() < v.sticky_until;
    if (v.status && !sticky) {
        lv_label_set_text(v.status, s.msg);
        lv_obj_set_style_text_color(v.status,
                                    s.state == HCCI2CMonitor::State::ERROR ? C_BAD
                                    : running                              ? C_WARN
                                                                           : C_MUTED,
                                    0);
    }

    // Bảng đếm theo địa chỉ - hoặc so với chuẩn (nếu bật).
    char t[1200];
    int m = 0;
    if (v.compare_on && v.have_baseline) {
        if (v.lbox_title) {
            lv_label_set_text(v.lbox_title, "So với chuẩn (THIẾU/KHÔNG ĐÁP = đỏ, LỆCH = cam, LẠ = xanh):");
        }
        static HCCI2CBaseline::CmpRow rows[HCCI2CBaseline::kMaxAddr];
        const int nr = HCCI2CBaseline::compare(v.baseline, s.addr, s.naddr, rows, HCCI2CBaseline::kMaxAddr);
        for (int i = 0; i < nr && m < (int)sizeof(t) - 110; ++i) {
            const HCCI2CBaseline::CmpRow &r = rows[i];
            const char *name = refName(r.addr);
            m += snprintf(t + m, sizeof(t) - m, "0x%02X %-7s ", r.addr, name);
            if (r.in_base) {
                m += snprintf(t + m, sizeof(t) - m, "chuẩn R%u/W%u", (unsigned)r.base.reads, (unsigned)r.base.writes);
            } else {
                m += snprintf(t + m, sizeof(t) - m, "chuẩn --");
            }
            if (r.in_cur) {
                m += snprintf(t + m, sizeof(t) - m, " -> nay R%u/W%u", (unsigned)r.cur.reads, (unsigned)r.cur.writes);
                if (r.cur.addr_nacks) {
                    m += snprintf(t + m, sizeof(t) - m, " addrNACK:%u", (unsigned)r.cur.addr_nacks);
                }
            } else {
                m += snprintf(t + m, sizeof(t) - m, " -> nay --");
            }
            m += snprintf(t + m, sizeof(t) - m, "  #%s %s#\n", verdictColor(r.v), HCCI2CBaseline::verdictText(r.v));
        }
        if (nr == 0) {
            snprintf(t, sizeof(t), "Chưa có dữ liệu để so.");
        }
    } else {
        if (v.lbox_title) {
            lv_label_set_text(v.lbox_title, "Theo địa chỉ (R / W / NACK):");
        }
        if (s.naddr == 0) {
            m = snprintf(t, sizeof(t), "Chưa gom được giao dịch nào.");
        } else {
            for (int i = 0; i < s.naddr; ++i) {
                const HCCI2CAnalyze::AddrStat &a = s.addr[i];
                if (m > (int)sizeof(t) - 80) {
                    break;
                }
                const char *name = refName(a.addr);
                m += snprintf(t + m, sizeof(t) - m, "0x%02X %-7s  R:%-4u W:%-4u", a.addr, name, a.reads, a.writes);
                if (a.addr_nacks) {
                    m += snprintf(t + m, sizeof(t) - m, "  addrNACK:%u", a.addr_nacks);
                }
                if (a.data_nacks) {
                    m += snprintf(t + m, sizeof(t) - m, "  dataNACK:%u", a.data_nacks);
                }
                m += snprintf(t + m, sizeof(t) - m, "  (%u byte)\n", a.bytes);
            }
        }
    }
    lv_label_set_text(v.addr_tbl, t);

    // Pha gần nhất (mới nhất trên cùng) - chỉ dựng nếu khung còn tồn tại.
    if (v.recent) {
        char r[900];
        int k = 0;
        for (int i = 0; i < s.nrecent && k < (int)sizeof(r) - 90; ++i) {
            const HCCI2CAnalyze::Phase &p = s.recent[i];
            k += snprintf(r + k, sizeof(r) - k, "0x%02X %s %s", p.addr, p.read ? "R" : "W",
                          p.addr_ack ? "ACK" : "NACK");
            const int nd = p.ndata > 6 ? 6 : p.ndata;
            for (int j = 0; j < nd; ++j) {
                k += snprintf(r + k, sizeof(r) - k, " %02X%s", p.data[j], p.data_ack[j] ? "" : "!");
            }
            if (p.ndata > nd || p.truncated) {
                k += snprintf(r + k, sizeof(r) - k, " ...");
            }
            k += snprintf(r + k, sizeof(r) - k, "\n");
        }
        if (s.nrecent == 0) {
            snprintf(r, sizeof(r), "(chưa có)");
        }
        lv_label_set_text(v.recent, r);
    }

    waveRefresh();  // cập nhật đồ thị SCL/SDA
}

void onTimer(lv_timer_t *)
{
    if (v.root) {
        refresh();
    }
}

void onRun(lv_event_t *)
{
    if (HCCI2CMonitor::running()) {
        HCCI2CMonitor::stop();
        return;
    }
    if (!HCCSpmiMonitor::hwConfirmed()) {
        return;  // phải xác nhận mạch chuyển mức trước
    }
    HCCI2CMonitor::start(RATES[s_rate], true);
}

void onRate(lv_event_t *e)
{
    s_rate = lv_dropdown_get_selected(lv_event_get_target(e));
}

void updateCmpBtn(void)
{
    if (v.cmp_lbl) {
        lv_label_set_text(v.cmp_lbl, v.compare_on ? "TẮT SO" : "SO CHUẨN");
    }
    if (v.cmp_btn) {
        if (v.have_baseline) {
            lv_obj_clear_state(v.cmp_btn, LV_STATE_DISABLED);
        } else {
            lv_obj_add_state(v.cmp_btn, LV_STATE_DISABLED);
        }
    }
}

void onSaveBaseline(lv_event_t *)
{
    HCCI2CMonitor::Snapshot &s = HCCI2CMonitor::uiSnapshot();
    if (s.naddr == 0) {
        if (v.status) {
            lv_label_set_text(v.status, "Chưa có giao dịch để lưu chuẩn.");
            lv_obj_set_style_text_color(v.status, C_WARN, 0);
        }
        v.sticky_until = lv_tick_get() + 4000;
        return;
    }
    char msg[128] = "";
    const bool ok =
        HCCI2CBaseline::save("main_tot", s.addr, s.naddr, s.total_phases, s.reg, s.nreg, msg, sizeof(msg));
    if (ok) {
        v.have_baseline = HCCI2CBaseline::load(v.baseline);
    }
    if (v.status) {
        lv_label_set_text(v.status, msg);
        lv_obj_set_style_text_color(v.status, ok ? C_OK : C_BAD, 0);
    }
    v.sticky_until = lv_tick_get() + 4000;  // giữ thông báo 4s để đọc được
    updateCmpBtn();
}

void onCompareToggle(lv_event_t *)
{
    if (!v.have_baseline) {
        return;
    }
    v.compare_on = !v.compare_on;
    updateCmpBtn();
    refresh();
}

void onHwConfirm(lv_event_t *)
{
    HCCSpmiMonitor::setHwConfirmed(true);
    if (v.hw_box) {
        lv_obj_add_flag(v.hw_box, LV_OBJ_FLAG_HIDDEN);
    }
}

// ==================== Đồ thị SCL/SDA (nhúng trong màn hình) ====================
// Vẽ cửa sổ mẫu thô gần nhất (kWaveBytes = 8192 mẫu). Mỗi vệt là lv_line dạng sóng số: 1 điểm / cột.
// SCL ở băng trên (vàng), SDA ở băng dưới (xanh). Mức logic 1 ở trên, 0 ở dưới.

// Toạ độ (so với vùng trong của hộp đồ thị, đã trừ padding).
const int WAVE_SCL_HI = 4, WAVE_SCL_LO = 32;
const int WAVE_SDA_HI = 38, WAVE_SDA_LO = 66;

// Cấp bộ đệm đồ thị trong PSRAM (chỉ là dữ liệu vẽ, KHÔNG cần RAM nội/DMA) để không lấn RAM nội của vòng DMA.
void *waveAlloc(size_t n)
{
#ifdef ESP_PLATFORM
    void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
    if (p) {
        return p;
    }
#endif
    return malloc(n);  // dự phòng: không có PSRAM
}

void waveRefresh(void)
{
    if (v.wave_scl == nullptr || v.wave_buf == nullptr || v.wave_cols < 2) {
        return;
    }
    const int W = v.wave_cols;
    bool sw = false, kn = false;
    uint32_t hz = 0;
    const int nb = HCCI2CMonitor::waveSnapshot(v.wave_buf, HCCI2CMonitor::kWaveBytes, sw, kn, hz);
    const int nsamp = nb * 4;

    if (nsamp < 2) {
        for (int x = 0; x < W; ++x) {
            v.wave_scl_pts[x].x = (lv_coord_t)x;
            v.wave_scl_pts[x].y = WAVE_SCL_LO;
            v.wave_sda_pts[x].x = (lv_coord_t)x;
            v.wave_sda_pts[x].y = WAVE_SDA_LO;
        }
        lv_line_set_points(v.wave_scl, v.wave_scl_pts, W);
        lv_line_set_points(v.wave_sda, v.wave_sda_pts, W);
        if (v.wave_info) {
            lv_label_set_text(v.wave_info,
                              "(chưa có mẫu)  bấm BẮT ĐẦU rồi cấp nguồn main - SCL = vàng, SDA = xanh");
        }
        return;
    }

    for (int x = 0; x < W; ++x) {
        const long idx = (long)x * (nsamp - 1) / (W - 1);
        const int by = (int)(idx >> 2), k = (int)(idx & 3);
        const int s = (v.wave_buf[by] >> (2 * k)) & 3;
        const int line0 = s & 1, line1 = (s >> 1) & 1;
        const int scl = sw ? line1 : line0;
        const int sda = sw ? line0 : line1;
        v.wave_scl_pts[x].x = (lv_coord_t)x;
        v.wave_scl_pts[x].y = scl ? WAVE_SCL_HI : WAVE_SCL_LO;
        v.wave_sda_pts[x].x = (lv_coord_t)x;
        v.wave_sda_pts[x].y = sda ? WAVE_SDA_HI : WAVE_SDA_LO;
    }
    lv_line_set_points(v.wave_scl, v.wave_scl_pts, W);
    lv_line_set_points(v.wave_sda, v.wave_sda_pts, W);

    if (v.wave_info) {
        const float us = hz ? (float)nsamp * 1e6f / (float)hz : 0.0f;
        char t[160];
        snprintf(t, sizeof(t),
                 "Cửa sổ %.0f us  |  %d mẫu @ %.0f MHz  |  SCL = vàng, SDA = xanh%s", us, nsamp,
                 hz / 1e6f, kn ? (sw ? "  (SCL ở dây 1)" : "") : "  (chưa nhận vai dây)");
        lv_label_set_text(v.wave_info, t);
    }
}

void waveFree(void)
{
    free(v.wave_scl_pts);
    free(v.wave_sda_pts);
    free(v.wave_buf);
    v.wave_scl_pts = v.wave_sda_pts = nullptr;
    v.wave_buf = nullptr;
    v.wave_cols = 0;
    v.wave_scl = v.wave_sda = v.wave_info = nullptr;
}

// Dựng khung đồ thị nhúng tại (x, y) rộng w cao h. Cấp phát bộ đệm điểm theo chiều rộng vẽ.
void waveBuild(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *box = monoBox(parent, x, y, w, h, "");
    v.wave_info = label(box, "Đồ thị SCL/SDA - SCL = vàng, SDA = xanh", &lv_font_be_vietnam_14, C_MUTED);
    lv_obj_set_width(v.wave_info, w - 20);
    lv_label_set_long_mode(v.wave_info, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(v.wave_info, 0, 0);

    lv_obj_t *plot = lv_obj_create(box);
    lv_obj_remove_style_all(plot);
    lv_obj_set_pos(plot, 0, 22);
    lv_obj_set_size(plot, w - 20, h - 20 - 22);
    lv_obj_set_style_bg_color(plot, lv_color_hex(0x05090D), 0);
    lv_obj_set_style_bg_opa(plot, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(plot, 6, 0);
    lv_obj_set_style_pad_all(plot, 8, 0);
    lv_obj_clear_flag(plot, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_update_layout(plot);
    int inner = lv_obj_get_content_width(plot);
    if (inner < 100 || inner > 1400) {
        inner = w - 40;
    }
    v.wave_cols = inner;

    v.wave_scl_pts = (lv_point_t *)waveAlloc(sizeof(lv_point_t) * v.wave_cols);
    v.wave_sda_pts = (lv_point_t *)waveAlloc(sizeof(lv_point_t) * v.wave_cols);
    v.wave_buf = (uint8_t *)waveAlloc(HCCI2CMonitor::kWaveBytes);
    if (!v.wave_scl_pts || !v.wave_sda_pts || !v.wave_buf) {
        waveFree();
        return;
    }

    v.wave_scl = lv_line_create(plot);
    lv_obj_set_style_line_color(v.wave_scl, C_SCL, 0);
    lv_obj_set_style_line_width(v.wave_scl, 2, 0);
    lv_obj_set_style_line_rounded(v.wave_scl, false, 0);
    lv_obj_set_pos(v.wave_scl, 0, 0);

    v.wave_sda = lv_line_create(plot);
    lv_obj_set_style_line_color(v.wave_sda, C_SDA, 0);
    lv_obj_set_style_line_width(v.wave_sda, 2, 0);
    lv_obj_set_style_line_rounded(v.wave_sda, false, 0);
    lv_obj_set_pos(v.wave_sda, 0, 0);
}

void onRootDeleted(lv_event_t *)
{
    waveFree();
    if (HCCI2CMonitor::running()) {
        HCCI2CMonitor::stop();
    }
    if (v.timer) {
        lv_timer_del(v.timer);
    }
    v = View();
}

lv_obj_t *monoBox(lv_obj_t *parent, int x, int y, int w, int hgt, const char *title)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_pos(box, x, y);
    lv_obj_set_size(box, w, hgt);
    lv_obj_set_style_bg_color(box, C_PANEL, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_pad_all(box, 10, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *tt = label(box, title, &lv_font_be_vietnam_16, C_MUTED);
    lv_obj_set_pos(tt, 0, 0);
    return box;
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
    v.rate_sel = s_rate;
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

    const int M = 24;          // lề trái/phải
    const int CW = W - 2 * M;  // bề ngang vùng nội dung

    lv_obj_t *t = label(root, "GIÁM SÁT I2C (LIÊN TỤC)", &lv_font_be_vietnam_28, C_TEXT);
    lv_obj_set_pos(t, M, 10);

    char pins[128];
    snprintf(pins, sizeof(pins), "Qua mạch chuyển mức  -  SCL <-> SCLK GPIO%d  -  SDA <-> SDATA GPIO%d",
             HCCRffe::sclkPin(), HCCRffe::sdataPin());
    lv_obj_t *lp = label(root, pins, &lv_font_be_vietnam_14, C_MUTED);
    lv_obj_set_pos(lp, M, 50);

    // Hàng điều khiển: dropdown + nút chạy + trạng thái (căn thẳng, cùng chiều cao).
    const int cy = 84, ch = 46;
    v.rate_dd = lv_dropdown_create(root);
    lv_dropdown_set_options(v.rate_dd, "10 MHz (I2C)\n5 MHz\n20 MHz\n40 MHz\n80 MHz");
    lv_dropdown_set_selected(v.rate_dd, s_rate);
    lv_obj_set_size(v.rate_dd, 200, ch);
    lv_obj_set_pos(v.rate_dd, M, cy);
    lv_obj_set_style_text_font(v.rate_dd, &lv_font_be_vietnam_18, 0);
    lv_obj_set_style_bg_color(v.rate_dd, C_BTN, 0);
    lv_obj_set_style_text_color(v.rate_dd, C_TEXT, 0);
    lv_obj_set_style_border_width(v.rate_dd, 0, 0);
    lv_obj_add_event_cb(v.rate_dd, onRate, LV_EVENT_VALUE_CHANGED, nullptr);

    const int run_x = M + 200 + 14;
    v.run_btn = lv_btn_create(root);
    lv_obj_set_size(v.run_btn, 150, ch);
    lv_obj_set_pos(v.run_btn, run_x, cy);
    lv_obj_set_style_radius(v.run_btn, 10, 0);
    lv_obj_set_style_shadow_width(v.run_btn, 0, 0);
    lv_obj_add_event_cb(v.run_btn, onRun, LV_EVENT_CLICKED, nullptr);
    v.run_lbl = label(v.run_btn, "BẮT ĐẦU", &lv_font_be_vietnam_18, C_TEXT);
    lv_obj_center(v.run_lbl);
    setRunLabel(false);

    const int st_x = run_x + 150 + 18;
    v.status = label(root, "Sẵn sàng", &lv_font_be_vietnam_16, C_MUTED);
    lv_obj_set_width(v.status, W - M - st_x);
    lv_label_set_long_mode(v.status, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(v.status, st_x, cy + (ch - 20) / 2);

    // Dòng trạng thái tổng.
    v.head = label(root, "", &lv_font_be_vietnam_18, C_TEXT);
    lv_obj_set_width(v.head, CW);
    lv_label_set_long_mode(v.head, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(v.head, M, cy + ch + 14);

    // Khung đồ thị SCL/SDA (nhúng, full chiều ngang).
    const int wy = cy + ch + 46;
    const int wh = 126;
    waveBuild(root, M, wy, CW, wh);

    // Khung đếm theo địa chỉ (full chiều ngang, lấp phần còn lại).
    const int foot_h = 104;  // chừa cho ghi chú + hàng nút
    const int by = wy + wh + 12;
    const int bh = (H - foot_h) - by;
    lv_obj_t *lb = monoBox(root, M, by, CW, bh, "");
    v.lbox_title = label(lb, "Theo địa chỉ (R / W / NACK):", &lv_font_be_vietnam_16, C_MUTED);
    lv_obj_set_width(v.lbox_title, CW - 20);
    lv_label_set_long_mode(v.lbox_title, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(v.lbox_title, 0, 0);
    v.addr_tbl = label(lb, "", &lv_font_be_vietnam_16, C_TEXT);
    lv_obj_set_width(v.addr_tbl, CW - 20);
    lv_label_set_long_mode(v.addr_tbl, LV_LABEL_LONG_WRAP);
    lv_label_set_recolor(v.addr_tbl, true);  // tô màu verdict khi so chuẩn (#RRGGBB ...#)
    lv_obj_set_pos(v.addr_tbl, 0, 30);
    v.recent = nullptr;  // đã bỏ khung "Giao dịch gần nhất"

    // Ghi chú diễn giải (bằng chứng, không kết luận) - 1 dòng cho gọn.
    lv_obj_t *note = label(root,
                           "Số đếm là BẰNG CHỨNG hành vi (so main tốt <-> lỗi). Bật nguồn main SAU khi bấm BẮT ĐẦU "
                           "để bắt trọn chuỗi khởi tạo.",
                           &lv_font_be_vietnam_14, C_MUTED);
    lv_obj_set_width(note, CW);
    lv_label_set_long_mode(note, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(note, M, H - 96);

    // Khối xác nhận mạch chuyển mức (nếu chưa xác nhận) - nguồn PARLIO bị khoá tới khi xác nhận.
    // Phủ cả vùng đồ thị + khung dữ liệu.
    if (!HCCSpmiMonitor::hwConfirmed()) {
        v.hw_box = lv_obj_create(root);
        lv_obj_remove_style_all(v.hw_box);
        lv_obj_set_pos(v.hw_box, M, wy);
        lv_obj_set_size(v.hw_box, CW, (by + bh) - wy);
        lv_obj_set_style_bg_color(v.hw_box, lv_color_hex(0x241A10), 0);
        lv_obj_set_style_bg_opa(v.hw_box, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(v.hw_box, 10, 0);
        lv_obj_set_style_pad_all(v.hw_box, 16, 0);
        lv_obj_t *wl = label(v.hw_box,
                             "Cần mạch CHUYỂN MỨC MỘT CHIỀU (SN74AXC / LVC1T45, VCCA = VIO main) giữa GPIO P4 "
                             "3,3 V và bus I2C 1,8 V của main. Mạch BSS138 hai chiều KHÔNG đủ nhanh.\n"
                             "Tap vào net I2C baseband (BB_EEPROM_I2C_SCL / SDA) theo boardview.",
                             &lv_font_be_vietnam_16, C_WARN);
        lv_obj_set_width(wl, CW - 32);
        lv_label_set_long_mode(wl, LV_LABEL_LONG_WRAP);
        lv_obj_set_pos(wl, 0, 0);
        lv_obj_t *ok = button(v.hw_box, "ĐÃ LẮP MẠCH ĐÚNG - CHO PHÉP", 360, 46, C_WARN, onHwConfirm, nullptr);
        lv_obj_align(ok, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    }

    // Hàng nút dưới (căn đều).
    const int fy = H - 64, fh = 48, gap = 14;
    lv_obj_t *back = button(root, "BACK", 140, fh, C_BTN, back_cb, back_user);
    lv_obj_set_pos(back, M, fy);
    v.save_btn = button(root, "LƯU CHUẨN", 170, fh, lv_color_hex(0x1E7A5A), onSaveBaseline, nullptr);
    lv_obj_set_pos(v.save_btn, M + 140 + gap, fy);
    v.cmp_btn = lv_btn_create(root);
    lv_obj_set_size(v.cmp_btn, 170, fh);
    lv_obj_set_pos(v.cmp_btn, M + 140 + gap + 170 + gap, fy);
    lv_obj_set_style_bg_color(v.cmp_btn, lv_color_hex(0x7A4FD8), 0);
    lv_obj_set_style_radius(v.cmp_btn, 10, 0);
    lv_obj_set_style_shadow_width(v.cmp_btn, 0, 0);
    lv_obj_add_event_cb(v.cmp_btn, onCompareToggle, LV_EVENT_CLICKED, nullptr);
    v.cmp_lbl = label(v.cmp_btn, "SO CHUẨN", &lv_font_be_vietnam_18, C_TEXT);
    lv_obj_center(v.cmp_lbl);

    v.have_baseline = HCCI2CBaseline::exists() && HCCI2CBaseline::load(v.baseline);
    updateCmpBtn();

    v.timer = lv_timer_create(onTimer, 150, nullptr);
    refresh();
}

}  // namespace HCCI2CMonitorView
