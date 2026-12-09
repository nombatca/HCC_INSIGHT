#include "HCCI2CRegView.hpp"

#include <stdio.h>
#include <string.h>

#include "HCCI2CBaseline.hpp"
#include "HCCI2CMonitor.hpp"
#include "HCCLayout.hpp"

namespace HCCI2CRegView {

namespace {

const lv_color_t C_BG = lv_color_hex(0x101820);
const lv_color_t C_PANEL = lv_color_hex(0x0A1016);
const lv_color_t C_TEXT = lv_color_hex(0xFFFFFF);
const lv_color_t C_MUTED = lv_color_hex(0xB8C5CF);
const lv_color_t C_BTN = lv_color_hex(0x2A3A48);
const lv_color_t C_SEL = lv_color_hex(0x1FA9D6);
const lv_color_t C_OK = lv_color_hex(0x3DDC84);
const lv_color_t C_BAD = lv_color_hex(0xFF5A5A);
const lv_color_t C_WARN = lv_color_hex(0xF0A04B);

const uint8_t ADDRS[] = {0x50, 0x51, 0x52, 0x53};
constexpr int NADDR = 4;

struct View {
    lv_obj_t *root = nullptr;
    lv_obj_t *chip[NADDR] = {nullptr};
    lv_obj_t *tbl = nullptr;
    lv_obj_t *head = nullptr;
    lv_obj_t *cmp_lbl = nullptr;
    lv_obj_t *cmp_btn = nullptr;
    lv_timer_t *timer = nullptr;
    uint8_t addr = 0x51;
    bool compare_on = false;
    bool have_baseline = false;
    HCCI2CBaseline::Baseline baseline;
};

View v;

const char *refName(uint8_t a)
{
    switch (a) {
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

void updateChips(void)
{
    for (int i = 0; i < NADDR; ++i) {
        if (v.chip[i]) {
            lv_obj_set_style_bg_color(v.chip[i], ADDRS[i] == v.addr ? C_SEL : C_BTN, 0);
        }
    }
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

// Sắp các ô của địa chỉ đang chọn theo số thanh ghi, chép ra mảng cục bộ.
int collectSorted(const HCCI2CMonitor::Snapshot &s, HCCI2CStream::RegCell *out, int maxo)
{
    int n = 0;
    for (int i = 0; i < s.nreg && n < maxo; ++i) {
        if (s.reg[i].addr == v.addr) {
            out[n++] = s.reg[i];
        }
    }
    for (int a = 0; a < n; ++a) {
        for (int b = a + 1; b < n; ++b) {
            if (out[b].reg < out[a].reg) {
                const HCCI2CStream::RegCell t = out[a];
                out[a] = out[b];
                out[b] = t;
            }
        }
    }
    return n;
}

void refresh(void)
{
    static HCCI2CMonitor::Snapshot s;
    HCCI2CMonitor::snapshot(s);

    static HCCI2CStream::RegCell cells[HCCI2CMonitor::kSnapRegs];
    const int nc = collectSorted(s, cells, HCCI2CMonitor::kSnapRegs);

    char hbuf[160];
    snprintf(hbuf, sizeof(hbuf), "Địa chỉ 0x%02X %s  ·  %d thanh ghi%s", v.addr, refName(v.addr), nc,
             v.compare_on && v.have_baseline ? "  ·  SO VỚI CHUẨN" : "");
    lv_label_set_text(v.head, hbuf);

    char t[2600];
    int m = 0;
    if (v.compare_on && v.have_baseline) {
        static HCCI2CBaseline::RegCmpRow rows[HCCI2CBaseline::kMaxReg];
        const int nr = HCCI2CBaseline::compareReg(v.baseline, v.addr, cells, nc, rows, HCCI2CBaseline::kMaxReg);
        // sắp theo reg
        for (int a = 0; a < nr; ++a) {
            for (int b = a + 1; b < nr; ++b) {
                if (rows[b].reg < rows[a].reg) {
                    const HCCI2CBaseline::RegCmpRow tmp = rows[a];
                    rows[a] = rows[b];
                    rows[b] = tmp;
                }
            }
        }
        for (int i = 0; i < nr && m < (int)sizeof(t) - 90; ++i) {
            const HCCI2CBaseline::RegCmpRow &r = rows[i];
            m += snprintf(t + m, sizeof(t) - m, "reg %02X  ", r.reg);
            if (r.in_base && r.base.has_w) {
                m += snprintf(t + m, sizeof(t) - m, "chuẩn W=%02X", r.base.wval);
            } else if (r.in_base && r.base.has_r) {
                m += snprintf(t + m, sizeof(t) - m, "chuẩn R=%02X", r.base.rval);
            } else {
                m += snprintf(t + m, sizeof(t) - m, "chuẩn --");
            }
            if (r.in_cur && r.cur.has_w) {
                m += snprintf(t + m, sizeof(t) - m, " → nay W=%02X", r.cur.wval);
            } else if (r.in_cur && r.cur.has_r) {
                m += snprintf(t + m, sizeof(t) - m, " → nay R=%02X", r.cur.rval);
            } else {
                m += snprintf(t + m, sizeof(t) - m, " → nay --");
            }
            m += snprintf(t + m, sizeof(t) - m, "  #%s %s#\n", verdictColor(r.v), HCCI2CBaseline::verdictText(r.v));
        }
        if (nr == 0) {
            snprintf(t, sizeof(t), "Chưa có thanh ghi để so ở địa chỉ này.");
        }
    } else {
        if (nc == 0) {
            m = snprintf(t, sizeof(t),
                         "Chưa bắt được thanh ghi nào ở 0x%02X.\nVào GIÁM SÁT, BẮT ĐẦU rồi cấp nguồn main để thu.",
                         v.addr);
        } else {
            for (int i = 0; i < nc && m < (int)sizeof(t) - 70; ++i) {
                const HCCI2CStream::RegCell &c = cells[i];
                m += snprintf(t + m, sizeof(t) - m, "reg %02X  ", c.reg);
                if (c.has_w) {
                    m += snprintf(t + m, sizeof(t) - m, "W=%02X ×%u", c.wval, (unsigned)c.wn);
                } else {
                    m += snprintf(t + m, sizeof(t) - m, "W=--     ");
                }
                if (c.has_r) {
                    m += snprintf(t + m, sizeof(t) - m, "   R=%02X ×%u", c.rval, (unsigned)c.rn);
                }
                m += snprintf(t + m, sizeof(t) - m, "\n");
            }
        }
    }
    lv_label_set_text(v.tbl, t);
}

void onTimer(lv_timer_t *)
{
    if (v.root) {
        refresh();
    }
}

void onAddr(lv_event_t *e)
{
    v.addr = (uint8_t)(intptr_t)lv_event_get_user_data(e);
    updateChips();
    refresh();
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

void onRootDeleted(lv_event_t *)
{
    if (v.timer) {
        lv_timer_del(v.timer);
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

    lv_obj_t *t = label(root, "THANH GHI I2C", &lv_font_be_vietnam_28, C_TEXT);
    lv_obj_set_pos(t, 28, 12);
    lv_obj_t *sub = label(root, "reg ← value (byte đầu pha ghi = offset; tự tăng). Dịch ra tên rail/vôn cần map PMIC.",
                          &lv_font_be_vietnam_14, C_MUTED);
    lv_obj_set_pos(sub, 250, 22);

    // Chip chọn địa chỉ.
    const int y1 = 58;
    for (int i = 0; i < NADDR; ++i) {
        char lab[24];
        snprintf(lab, sizeof(lab), "0x%02X %s", ADDRS[i], refName(ADDRS[i]));
        v.chip[i] = button(root, lab, 150, 48, C_BTN, onAddr, (void *)(intptr_t)ADDRS[i]);
        lv_obj_set_pos(v.chip[i], 28 + i * 158, y1);
    }

    v.head = label(root, "", &lv_font_be_vietnam_18, C_TEXT);
    lv_obj_set_width(v.head, W - 56);
    lv_label_set_long_mode(v.head, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(v.head, 28, 118);

    // Khung bảng (cuộn dọc).
    const int by = 150;
    const int bh = H - by - 90;
    lv_obj_t *box = lv_obj_create(root);
    lv_obj_remove_style_all(box);
    lv_obj_set_pos(box, 28, by);
    lv_obj_set_size(box, W - 56, bh);
    lv_obj_set_style_bg_color(box, C_PANEL, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_pad_all(box, 12, 0);
    lv_obj_set_scroll_dir(box, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_AUTO);
    v.tbl = label(box, "", &lv_font_be_vietnam_16, C_TEXT);
    lv_obj_set_width(v.tbl, W - 56 - 40);
    lv_label_set_long_mode(v.tbl, LV_LABEL_LONG_WRAP);
    lv_label_set_recolor(v.tbl, true);

    // Hàng dưới.
    lv_obj_t *back = button(root, "BACK", 150, 52, C_BTN, back_cb, back_user);
    lv_obj_set_pos(back, 28, H - 70);
    v.cmp_btn = lv_btn_create(root);
    lv_obj_set_size(v.cmp_btn, 180, 52);
    lv_obj_set_pos(v.cmp_btn, 194, H - 70);
    lv_obj_set_style_bg_color(v.cmp_btn, lv_color_hex(0x7A4FD8), 0);
    lv_obj_set_style_radius(v.cmp_btn, 10, 0);
    lv_obj_set_style_shadow_width(v.cmp_btn, 0, 0);
    lv_obj_add_event_cb(v.cmp_btn, onCompareToggle, LV_EVENT_CLICKED, nullptr);
    v.cmp_lbl = label(v.cmp_btn, "SO CHUẨN", &lv_font_be_vietnam_18, C_TEXT);
    lv_obj_center(v.cmp_lbl);
    lv_obj_t *note = label(root, "Đỏ=THIẾU/KHÁC value · Cam=khác · Xanh dương=LẠ · Xanh lá=OK", &lv_font_be_vietnam_14,
                           C_MUTED);
    lv_obj_set_pos(note, 390, H - 56);

    v.have_baseline = HCCI2CBaseline::exists() && HCCI2CBaseline::load(v.baseline);
    v.addr = 0x51;  // mặc định PMIC
    updateChips();
    updateCmpBtn();

    v.timer = lv_timer_create(onTimer, 200, nullptr);
    refresh();
}

}  // namespace HCCI2CRegView
