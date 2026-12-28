#include "HCCUartBBView.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "HCCEeprom.hpp"   // saveBufferToSd (lưu log ra thẻ SD)
#include "HCCLayout.hpp"
#include "HCCUartBB.hpp"
#include "HCCPanicStorage.hpp"
#include "bsp/esp32_p4_wifi6_touch_lcd_7b.h"  // BSP_SD_MOUNT_POINT
#include "cJSON.h"

#include <string>
#include <unordered_map>

namespace HCCUartBBView {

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

// Baud phổ biến cho log baseband; 115200 mặc định. (Nút DÒ BAUD snap về danh sách này.)
const uint32_t BAUDS[] = {115200, 9600,    19200,   38400,   57600,   230400, 460800,
                          921600, 1000000, 1152000, 1500000, 2000000, 3000000};
constexpr int NBAUD = sizeof(BAUDS) / sizeof(BAUDS[0]);
constexpr int kTailText = 4096;  // số ký tự cuối hiển thị (chế độ TEXT)
constexpr int kBufSize = 6400;   // đệm dựng chuỗi hiển thị (đủ cho hex 1024 byte ~3200 ký tự)

struct View {
    lv_obj_t *root = nullptr;
    lv_obj_t *baud_dd = nullptr;
    lv_obj_t *run_btn = nullptr;
    lv_obj_t *run_lbl = nullptr;
    lv_obj_t *status = nullptr;
    lv_obj_t *logbox = nullptr;
    lv_obj_t *logtxt = nullptr;
    lv_obj_t *inv_lbl = nullptr;
    lv_obj_t *diag_dialog = nullptr;  // popup kết quả PHÂN TÍCH
    lv_obj_t *diag_detail = nullptr;  // ô chi tiết (bấm hàng để xem)
    lv_timer_t *timer = nullptr;
    char *buf = nullptr;  // bộ đệm dựng text hiển thị
    uint32_t seen = 0;
    int baud_sel = 0;
};

View v;
int s_baud_sel = 0;  // nhớ giữa các lần mở
lv_event_cb_t s_back_cb = nullptr;
void *s_back_user = nullptr;
bool s_back_pending = false;

lv_obj_t *label(lv_obj_t *parent, const char *t, const lv_font_t *f, lv_color_t c)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, t);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    return l;
}

lv_obj_t *button(lv_obj_t *parent, const char *t, int w, int h, lv_color_t bg, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_btn_create(parent);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, bg, 0);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_t *l = label(b, t, &lv_font_be_vietnam_18, C_TEXT);
    lv_obj_center(l);
    if (cb) {
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    }
    return b;
}

void setStatus(const char *t, lv_color_t c)
{
    if (v.status) {
        lv_label_set_text(v.status, t);
        lv_obj_set_style_text_color(v.status, c, 0);
    }
}

void setRunLabel(bool running)
{
    if (v.run_lbl) {
        lv_label_set_text(v.run_lbl, running ? "DỪNG" : "BẮT ĐẦU");
    }
    if (v.run_btn) {
        lv_obj_set_style_bg_color(v.run_btn, running ? C_RED : lv_color_hex(0x1FA9D6), 0);
    }
}

// Đọc phần log mới nhất (dạng TEXT), hiện lên và cuộn xuống đáy.
void refreshLog(void)
{
    if (v.logtxt == nullptr || v.buf == nullptr) {
        return;
    }
    int w = 0;
    // Lọc ký tự in được.
    const int n = HCCUartBB::readTail(v.buf, kTailText);
    for (int i = 0; i < n; ++i) {
        const unsigned char ch = (unsigned char)v.buf[i];
        if (ch == '\n') {
            v.buf[w++] = '\n';
        } else if (ch == '\t') {
            v.buf[w++] = ' ';
        } else if (ch == '\r') {
            // bỏ
        } else if (ch >= 0x20 && ch <= 0x7E) {
            v.buf[w++] = (char)ch;
        } else {
            v.buf[w++] = '.';  // byte nhị phân -> chấm
        }
    }
    v.buf[w] = '\0';
    lv_label_set_text(v.logtxt, w ? v.buf : "(chưa có dữ liệu)");
    lv_obj_scroll_to_y(v.logbox, LV_COORD_MAX, LV_ANIM_OFF);  // cuộn xuống đáy (LVGL tự kẹp)
}

void onTimer(lv_timer_t *)
{
    if (v.root == nullptr) {
        return;
    }
    const bool run = HCCUartBB::running();
    setRunLabel(run);
    const uint32_t s = HCCUartBB::serial();
    if (s != v.seen) {
        v.seen = s;
        refreshLog();
    }
    if (run && v.status) {
        char b[64];
        snprintf(b, sizeof(b), "Đang đọc @ %u baud  -  %u byte", (unsigned)HCCUartBB::baud(),
                 (unsigned)HCCUartBB::totalBytes());
        setStatus(b, C_GREEN);
    }
}

void onRun(lv_event_t *)
{
    if (HCCUartBB::running()) {
        HCCUartBB::stop();
        setRunLabel(false);
        setStatus("Đã dừng", C_MUTED);
        return;
    }
    char err[96] = "";
    if (!HCCUartBB::start(BAUDS[s_baud_sel], err, sizeof(err))) {
        setStatus(err[0] ? err : "Không bắt đầu được", C_RED);
        return;
    }
    setRunLabel(true);
    setStatus("Đang đọc...", C_GREEN);
}

void onBaud(lv_event_t *e)
{
    s_baud_sel = (int)lv_dropdown_get_selected(lv_event_get_target(e));
    if (s_baud_sel < 0 || s_baud_sel >= NBAUD) {
        s_baud_sel = 0;
    }
    if (HCCUartBB::running()) {
        // Đổi baud: dừng rồi chạy lại ở baud mới.
        HCCUartBB::stop();
        char err[96] = "";
        if (HCCUartBB::start(BAUDS[s_baud_sel], err, sizeof(err))) {
            setStatus("Đổi baud, đang đọc...", C_GREEN);
        } else {
            setStatus(err, C_RED);
        }
    }
}

void onClear(lv_event_t *)
{
    HCCUartBB::clear();
    refreshLog();
    setStatus("Đã xoá log", C_MUTED);
}

// ---- PHÂN TÍCH LỖI: dò dấu hiệu trong log boot Qualcomm (XBL/SBL) rồi chẩn đoán tiếng Việt ----

int countOcc(const char *hay, const char *needle)
{
    int c = 0;
    const char *p = hay;
    const int nl = (int)strlen(needle);
    while ((p = strstr(p, needle)) != nullptr) {
        ++c;
        p += nl;
    }
    return c;
}

// Chép đoạn sau "key" tới khi gặp ký tự stop / xuống dòng / hết. Trả true nếu tìm thấy key.
bool copyAfter(const char *log, const char *key, char stop, char *dst, int dcap)
{
    const char *p = strstr(log, key);
    if (!p) {
        if (dcap > 0) dst[0] = '\0';
        return false;
    }
    p += strlen(key);
    int i = 0;
    while (*p && *p != stop && *p != '\r' && *p != '\n' && i < dcap - 1) {
        dst[i++] = *p++;
    }
    dst[i] = '\0';
    // bỏ khoảng trắng cuối
    while (i > 0 && (dst[i - 1] == ' ' || dst[i - 1] == '\t')) dst[--i] = '\0';
    return true;
}

// Tìm key, rồi lấy phần sau dấu "= " gần nhất (cùng dòng). Dùng cho "Serial Number @ .. = 0x..".
bool copyEqValue(const char *log, const char *key, char *dst, int dcap)
{
    const char *p = strstr(log, key);
    if (!p || dcap <= 0) {
        if (dcap > 0) dst[0] = '\0';
        return false;
    }
    const char *eq = strstr(p, "= ");
    if (!eq || (eq - p) > 80) {
        dst[0] = '\0';
        return false;
    }
    eq += 2;
    int i = 0;
    while (*eq && *eq != '\r' && *eq != '\n' && i < dcap - 1) {
        dst[i++] = *eq++;
    }
    dst[i] = '\0';
    while (i > 0 && (dst[i - 1] == ' ' || dst[i - 1] == '\t')) dst[--i] = '\0';
    return i > 0;
}

// Chép nguyên dòng log chứa needle (cho "dòng lỗi gốc").
bool copyLineWith(const char *log, const char *needle, char *dst, int dcap)
{
    const char *p = strstr(log, needle);
    if (!p || dcap <= 0) {
        if (dcap > 0) dst[0] = '\0';
        return false;
    }
    const char *s = p;
    while (s > log && s[-1] != '\n' && s[-1] != '\r') --s;  // về đầu dòng
    int i = 0;
    while (s[i] && s[i] != '\r' && s[i] != '\n' && i < dcap - 1) {
        dst[i] = s[i];
        ++i;
    }
    dst[i] = '\0';
    return true;
}

// Trạng thái 1 khối image Qualcomm: "<KEY> -  Image Load, Start" và "... Image Loaded, Delta - (N Bytes)".
// size = số byte (-1 nếu không có); time_us = D-time trên dòng Loaded (-1 nếu không có).
struct BlockStat {
    bool started;
    bool loaded;
    long size;
    long time_us;
};
// ===== Mô hình dữ liệu bảng chẩn đoán trực quan =====
enum DiagState { ST_PASS, ST_FAIL, ST_WARN, ST_GRAY };  // xanh / đỏ / vàng / xám
struct DiagRow {
    char name[36];     // tên khối dễ hiểu (TV có dấu)
    DiagState state;
    char param[48];    // thông số chính (ngắn)
    char detail[320];  // chi tiết kỹ thuật + log gốc + gợi ý (bấm để xem)
};
struct DiagReport {
    char title[72];    // tên máy + chipset
    char verdict[110]; // kết luận ngắn
    DiagState vstate;
    DiagRow rows[32];
    int nrow;
};
DiagReport s_rep;  // báo cáo đang hiển thị (row-click đọc detail từ đây)

void addRow(DiagReport &r, const char *name, DiagState st, const char *param, const char *detail)
{
    if (r.nrow >= (int)(sizeof(r.rows) / sizeof(r.rows[0]))) return;
    DiagRow &d = r.rows[r.nrow++];
    snprintf(d.name, sizeof(d.name), "%s", name);
    d.state = st;
    snprintf(d.param, sizeof(d.param), "%s", param ? param : "");
    snprintf(d.detail, sizeof(d.detail), "%s", detail ? detail : "");
}

uint32_t stateColor(DiagState s)
{
    switch (s) {
    case ST_PASS: return 0x1E7A4D;  // xanh
    case ST_FAIL: return 0x9E2B2B;  // đỏ
    case ST_WARN: return 0x9A6A14;  // vàng
    default: return 0x3A4653;       // xám
    }
}
const char *stateText(DiagState s)
{
    switch (s) {
    case ST_PASS: return "ĐÃ QUA";
    case ST_FAIL: return "LỖI";
    case ST_WARN: return "CHƯA ĐỦ";
    default: return "CHƯA RÕ";
    }
}

BlockStat blockStat(const char *log, const char *key)
{
    BlockStat b = {false, false, -1, -1};
    char buf[96];
    snprintf(buf, sizeof(buf), "%s -  Image Load, Start", key);
    b.started = strstr(log, buf) != nullptr;
    snprintf(buf, sizeof(buf), "%s -  Image Loaded", key);
    const char *p = strstr(log, buf);
    b.loaded = p != nullptr;
    if (p) {
        const char *d = strchr(p, '(');
        if (d) b.size = strtol(d + 1, nullptr, 10);
        // D-time: số đầu tiên trên dòng ("D -   NNNN - KEY - ...")
        const char *s = p;
        while (s > log && s[-1] != '\n' && s[-1] != '\r') --s;
        while (*s && !(*s >= '0' && *s <= '9')) ++s;
        if (*s) b.time_us = strtol(s, nullptr, 10);
    }
    return b;
}

// Số dẫn đầu (timestamp/delta) của dòng chứa needle; -1 nếu không có.
long lineLeadNum(const char *log, const char *needle)
{
    const char *p = strstr(log, needle);
    if (!p) return -1;
    const char *s = p;
    while (s > log && s[-1] != '\n' && s[-1] != '\r') --s;
    while (*s && !(*s >= '0' && *s <= '9')) ++s;
    return *s ? strtol(s, nullptr, 10) : -1;
}

void fmtSize(long b, char *o, int c)
{
    if (b < 0) snprintf(o, c, "?");
    else if (b >= 1048576) snprintf(o, c, "%.1fMB", b / 1048576.0);
    else if (b >= 1024) snprintf(o, c, "%ldKB", b / 1024);
    else snprintf(o, c, "%ldB", b);
}

// Vân tay chuẩn (bền giữa các lần boot - chỉ trạng thái/size, KHÔNG timestamp) để lưu/so chuẩn.
int bbFingerprint(const char *log, char *out, int cap)
{
    int n = 0;
    char fw[64] = "";
    copyAfter(log, "QC_IMAGE_VERSION_STRING=", '\0', fw, sizeof(fw));
    n += snprintf(out + n, cap - n, "FW=%s\n", fw[0] ? fw : "?");
    n += snprintf(out + n, cap - n, "SBL1END=%d\n", strstr(log, "SBL1, End") ? 1 : 0);
    n += snprintf(out + n, cap - n, "SAHARA=%d\n", strstr(log, "Hello Response Received") ? 1 : 0);
    n += snprintf(out + n, cap - n, "DDR=%d\n", strstr(log, "Rank 0 size =") ? 1 : 0);
    static const char *keys[] = {"AOP_BOOT", "QSEE_BOOT", "QHEE_BOOT", "EFS1_BOOT", "RFCAL",
                                 "BBCFG",    "RFPAC",     "Q6_BOOT",   "APPS_BOOT"};
    for (const char *k : keys) {
        BlockStat b = blockStat(log, k);
        n += snprintf(out + n, cap - n, "%s=%ld\n", k, b.loaded ? b.size : (long)-1);
    }
    return n;
}

// Tên file chuẩn trên thẻ, theo firmware: uart_ref_<fw sạch>.txt
void baselineName(const char *log, char *out, int cap)
{
    char fw[64] = "";
    copyAfter(log, "QC_IMAGE_VERSION_STRING=", '\0', fw, sizeof(fw));
    char safe[40];
    int j = 0;
    for (int i = 0; fw[i] && j < (int)sizeof(safe) - 1; ++i) {
        char c = fw[i];
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) safe[j++] = c;
    }
    safe[j] = '\0';
    snprintf(out, cap, "uart_ref_%s.txt", safe[0] ? safe : "default");
}

// ===== Giải mã log AP iBoot (Apple): hash = băm TÊN FILE nguồn, số sau ':' = SỐ DÒNG =====
// Bảng tra hash->hệ thống (nguồn: wiki.ripperdoc - decompile + rò rỉ iBoot). Chỉ phần
// hữu ích cho sửa chữa; tên để người thợ hiểu khối nào đang chạy / chết.
struct ApHash { const char *h; const char *name; };
const ApHash kApHash[] = {
    // Nguồn / SMC / coprocessor
    {"4fbf8fe65e3b7c6", "PMIC Dialog (nguồn)"}, {"b5255f381ca81f9", "SMC nguồn"},
    {"a3ca66f2d546829", "SMC"},                 {"e51893b627f0e6e", "nguồn (power)"},
    {"8d3ff3cd3759614", "coprocessor RTKit"},   {"1a618789140ad84", "RTKit firmware"},
    {"9dd7a41e3b2bbad", "handoff"},             {"89994699affdef", "manifest handoff"},
    {"3974bfd3d441da3", "iBoot main"},          {"7ab90c923dae682", "boot kernel"},
    {"cbc0ab19870954d", "firmware"},            {"dce7b01f6ef60a3", "kernelcache"},
    // Bus / ngắt / GPIO
    {"505938abd6cebd8", "SPMI bus"}, {"6369a885c7def0d", "ngắt AIC"}, {"b2ab4e1701ff796", "GPIO"},
    // NAND / lưu trữ
    {"11a12b6063c71bb", "NAND (ANS2)"}, {"d64e4ac4ef51039", "NVMe"}, {"16fc6bd46eff0a3", "NVMe blockdev"},
    {"cf9b07b0b523013", "storage ASMI"}, {"b1c4237c7bcbc28", "NOR SPI flash"}, {"9646deccc5a07df", "NOR flash"},
    {"622f0e2b53ba400", "APFS io"}, {"9905b4edc794469", "APFS"}, {"3118294eda38cde", "filesystem"},
    // DDR (RAM)
    {"6974d0e64a41c38", "DDR (DCS)"}, {"9d29bff3de2f1d0", "DDR calib"}, {"ec06a4d16c8adb1", "DDR (DCS)"},
    {"f4f3c0599de776b", "MIU bộ nhớ"},
    // Màn hình
    {"29e183cf63ce738", "màn (Summit PMIC)"}, {"45a054fc6ed9cb1", "màn (ADFE)"}, {"128ee05ea06efe3", "màn (ADBE)"},
    {"c3bf8bce75d7900", "MIPI DSI (màn)"}, {"d6ff466fdb426fd", "vẽ logo"}, {"e07221ad418c9d8", "dither (màn)"},
    // USB / DFU / UART
    {"44792db82801d1", "DFU"}, {"a1d0368c9207c1", "USB controller"}, {"337a834f05a86eb", "USB core"},
    {"ea0f64a4253252", "USB"}, {"5fb389c880ed083", "USB OTG"}, {"d712657af467eb2", "USB PHY"},
    {"3dbf4813d23669d", "USB transfer"}, {"8f871f6069439d2", "UART dockchannel"}, {"a3215c29bd45c79", "UART"},
    // SEP / bảo mật / ảnh
    {"62039c63193986a", "SEP firmware"}, {"a623ae368d5800d", "SEP client"}, {"5f1be8907cf85ae", "trustcache"},
    {"5383366e236c433", "AES"}, {"bd8be62280578be", "security"}, {"d321190e9bf4a4", "image"},
    {"a3a3143604d1cbe", "image4"}, {"ad486fa393ec77a", "image4 partial"},
    // NVRAM / cấu hình / mailbox
    {"78faf5021313e82", "NVRAM (xnu)"}, {"19e9cf362ef77c2", "NVRAM"}, {"e2846af5eb52553", "env"},
    {"a60aa294185a059", "syscfg"}, {"ee37000f60f2e6c", "syscfg v2"}, {"305e555c8e4b974", "devicetree"},
    {"9ab7ea948e501dd", "mailbox128"}, {"e4a1138e30a0d9b", "mailbox64"}, {"d50aa58e23f4d4e", "IOP coprocessor"},
    {"7311b67eeb2cb49", "SART"},
    // ===== VERIFIED từ RE iBoot d94 mBoot-20457.62.1 (hay gặp trong log, RipperDoc chưa có) =====
    {"970995cadb21431", "DRAM (DCS)"},       {"382b60ab9c8d005", "DRAM/MCU"},
    {"84495494ba4a5a5", "AOP coprocessor"},  {"d8a4ba2885027aa", "PMIC Apple"},
    {"3d8efc6452c6cc3", "boot/macho"},       {"490dd6a1de0c147", "boot breadcrumbs"},
    {"6e26078e119d4f2", "image4/trust"},     {"af714dbce4d39c3", "nvram/env"},
    {"956d543d057efe0", "helper kiểm size"}, {"cf04bf97efcfb5e", "màn (display/panel)"},
    {"d6d8d5372d7850a", "I2C bus (sớm)"},
    // ===== Mở rộng từ quét toàn bộ iBoot (117 hash) - hash mới có module =====
    {"7d75b065a2383e0", "early-boot"},  {"b1970933b30d49d", "firmware"},   {"d5edb06fba10593", "boot"},
    {"6476b5993bf0843", "boot"},        {"bafd037d2d80564", "early-boot"}, {"3126e7152a6b845", "early-boot"},
    {"ea2ca38ea8bfa82", "màn"},         {"6a6e5b077ed3d6f", "devicetree"}, {"c2809a91e03d368", "boot"},
    {"399f11b199f35cf", "boot"},        {"b347e76762be1ba", "platform"},   {"1933eae562919bd", "USB"},
    {"2d2fa2a9625c0de", "RTKit syslog"},
    // ===== DẤU HIỆU LỖI (đỏ) =====
    {"2fa51a84caa15d9", "!PANIC LOG"}, {"8d1d6480abe33de", "!CRASH LOG"}, {"1fc16f09f731390", "!crashlog decoder"},
    {"4017cc8f697059e", "!HALT"}, {"6ce7fa4a7965371", "!exception handler"},
};

static std::unordered_map<std::string, std::string> sDynamicIbootNames;
static bool sIbootDbFromSd = false;
struct IbootDbEntry {
    const char *name;
    const char *confidence;
};
static std::unordered_map<std::string, IbootDbEntry> sIbootVerifiedFallback;

static void ensureIbootVerifiedFallback()
{
    if (!sIbootVerifiedFallback.empty()) return;
    sIbootVerifiedFallback = {
        {"3974bfd3d441da3", {"iBoot main", "VERIFIED"}},
        {"84495494ba4a5a5", {"AOP mailbox/coprocessor", "VERIFIED"}},
        {"cf04bf97efcfb5e", {"màn/panel init+poll", "VERIFIED"}},
        {"970995cadb21431", {"DCS/DRAM", "VERIFIED"}},
        {"89994699affdef", {"manifest_handoff", "VERIFIED"}},
        {"62039c63193986a", {"SEP firmware", "VERIFIED"}},
        {"7ab90c923dae682", {"boot kernel", "VERIFIED"}},
        {"11a12b6063c71bb", {"NAND ANS2", "VERIFIED"}},
        {"d8a4ba2885027aa", {"PMIC Apple", "VERIFIED"}},
        {"a3ca66f2d546829", {"SMC", "HIGH"}},
        {"8d3ff3cd3759614", {"RTKit coprocessor", "HIGH"}},
        {"382b60ab9c8d005", {"DRAM MCU", "HIGH"}},
        {"4fbf8fe65e3b7c6", {"PMIC Dialog", "HIGH"}},
        {"e51893b627f0e6e", {"power", "HIGH"}},
        {"b5255f381ca81f9", {"SMC nguồn", "HIGH"}},
        {"af714dbce4d39c3", {"nvram/env", "MEDIUM"}},
        {"d6d8d5372d7850a", {"I2C bus", "MEDIUM"}},
        {"6e26078e119d4f2", {"image4/trust", "MEDIUM"}},
        {"3d8efc6452c6cc3", {"kernel/macho", "MEDIUM"}},
        {"490dd6a1de0c147", {"boot breadcrumbs", "MEDIUM"}},
        {"956d543d057efe0", {"helper kiểm size", "MEDIUM"}},
    };
}

static void loadIbootVerifiedDb()
{
    ensureIbootVerifiedFallback();
    sDynamicIbootNames.clear();
    sIbootDbFromSd = false;
    std::string json;
    if (!HCCPanicStorage::readFile("iboot/trace/iboot_verified_db.json", json)) {
        HCCPanicStorage::ensureDir("iboot/trace");
        cJSON *fallback = cJSON_CreateArray();
        for (const auto &entry : sIbootVerifiedFallback) {
            cJSON *item = cJSON_CreateObject();
            cJSON_AddStringToObject(item, "trace_id", entry.first.c_str());
            cJSON_AddStringToObject(item, "description_vi", entry.second.name);
            cJSON_AddStringToObject(item, "confidence", entry.second.confidence);
            cJSON_AddItemToArray(fallback, item);
        }
        char *printed = cJSON_PrintUnformatted(fallback);
        cJSON_Delete(fallback);
        if (printed) {
            HCCPanicStorage::writeFile("iboot/trace/iboot_verified_db.json",
                                      printed, strlen(printed));
            cJSON_free(printed);
        }
        return;
    }
    cJSON *root = cJSON_Parse(json.c_str());
    if (!root) return;
    sIbootDbFromSd = true;

    cJSON *items = cJSON_IsArray(root)
                       ? root
                       : cJSON_GetObjectItemCaseSensitive(root, "traces");
    if (!cJSON_IsArray(items)) {
        cJSON_Delete(root);
        return;
    }

    const cJSON *item = nullptr;
    cJSON_ArrayForEach(item, items) {
        const cJSON *trace = cJSON_GetObjectItemCaseSensitive(item, "trace_id");
        if (!cJSON_IsString(trace) || !trace->valuestring) continue;
        std::string name;
        const cJSON *description = cJSON_GetObjectItemCaseSensitive(item, "description_vi");
        const cJSON *module = cJSON_GetObjectItemCaseSensitive(item, "module");
        if (cJSON_IsString(description) && description->valuestring && description->valuestring[0]) {
            name = description->valuestring;
        } else if (cJSON_IsString(module) && module->valuestring && module->valuestring[0]) {
            name = module->valuestring;
        }
        if (!name.empty()) sDynamicIbootNames[trace->valuestring] = name;
    }
    cJSON_Delete(root);
}

const char *apHashName(const char *h, int len)
{
    if (h && len > 0) {
        std::string key(h, len);
        auto found = sDynamicIbootNames.find(key);
        if (found != sDynamicIbootNames.end()) return found->second.c_str();
        ensureIbootVerifiedFallback();
        auto fallback = sIbootVerifiedFallback.find(key);
        if (fallback != sIbootVerifiedFallback.end()) return fallback->second.name;
    }
    for (const ApHash &e : kApHash)
        if ((int)strlen(e.h) == len && strncmp(e.h, h, len) == 0) return e.name;
    return nullptr;
}

// Nhóm hệ thống iBoot (để dựng tiến trình boot). Giữ thứ tự để lập chỉ số.
enum ApGrp { AG_I2C, AG_SMC, AG_DRAM, AG_NAND, AG_DISP, AG_SEP, AG_AOP, AG_FS, AG_BOOT, AG_FW, AG_N };

// Map tên hash (trong kApHash) -> nhóm, dựa từ khoá. -1 nếu không rõ.
int apGroupOf(const char *n)
{
    if (!n) return -1;
    if (strstr(n, "I2C")) return AG_I2C;
    if (strstr(n, "PMIC") || strstr(n, "SMC") || strstr(n, "nguồn") || strstr(n, "power")) return AG_SMC;
    if (strstr(n, "DRAM") || strstr(n, "DCS") || strstr(n, "MCU") || strstr(n, "AMCC")) return AG_DRAM;
    if (strstr(n, "NAND") || strstr(n, "ANS") || strstr(n, "NVMe") || strstr(n, "flash") || strstr(n, "ASMI"))
        return AG_NAND;
    if (strstr(n, "màn") || strstr(n, "display") || strstr(n, "DCP") || strstr(n, "MIPI") || strstr(n, "ADFE") ||
        strstr(n, "ADBE") || strstr(n, "Summit") || strstr(n, "logo"))
        return AG_DISP;
    if (strstr(n, "SEP")) return AG_SEP;
    if (strstr(n, "RTKit") || strstr(n, "RTbuddy") || strstr(n, "RTBuddy") || strstr(n, "AOP") ||
        strstr(n, "coprocessor") || strstr(n, "mailbox") || strstr(n, "IOP"))
        return AG_AOP;
    if (strstr(n, "APFS") || strstr(n, "NVRAM") || strstr(n, "syscfg") || strstr(n, "env") ||
        strstr(n, "devicetree") || strstr(n, "filesystem"))
        return AG_FS;
    if (strstr(n, "firmware") || strstr(n, "image") || strstr(n, "manifest") || strstr(n, "macho") ||
        strstr(n, "trust") || strstr(n, "secure"))
        return AG_FW;
    if (strstr(n, "boot") || strstr(n, "iBoot") || strstr(n, "early") || strstr(n, "platform")) return AG_BOOT;
    return -1;
}

// Quét log: điểm dừng (hash tra-được cuối + số dòng), top 3 hệ thống, dấu hiệu crash,
// và đếm theo nhóm vào gc[AG_N] (có thể nullptr). Trả tên file crash ('!...') nếu có.
const char *apHashScan(const char *log, char *stopOut, int stopCap, char *topOut, int topCap, int *gc)
{
    const char *names[48];
    int cnt[48], nn = 0;
    const char *crash = nullptr;
    if (gc) for (int i = 0; i < AG_N; ++i) gc[i] = 0;
    stopOut[0] = '\0';
    const char *p = log;
    while (*p) {
        const char *bol = p;  // đầu dòng
        // đếm hex liền
        int hx = 0;
        while (p[hx] && ((p[hx] >= '0' && p[hx] <= '9') || (p[hx] >= 'a' && p[hx] <= 'f'))) ++hx;
        if (hx >= 12 && hx <= 16 && p[hx] == ':') {
            const char *nm = apHashName(bol, hx);
            if (nm) {
                long ln = strtol(p + hx + 1, nullptr, 10);
                snprintf(stopOut, stopCap, "%s (dòng %ld)", nm[0] == '!' ? nm + 1 : nm, ln);
                if (nm[0] == '!' && !crash) crash = nm;
                if (gc) { int g = apGroupOf(nm[0] == '!' ? nm + 1 : nm); if (g >= 0) gc[g]++; }
                int i = 0;
                for (; i < nn; ++i)
                    if (names[i] == nm) { cnt[i]++; break; }
                if (i == nn && nn < 48) { names[nn] = nm; cnt[nn] = 1; nn++; }
            }
        }
        // sang dòng sau
        while (*p && *p != '\n') ++p;
        while (*p == '\n' || *p == '\r') ++p;
        if (p == bol) ++p;  // an toàn
    }
    // top 3
    int n = 0;
    for (int k = 0; k < 3; ++k) {
        int best = -1;
        for (int i = 0; i < nn; ++i)
            if (cnt[i] > 0 && (best < 0 || cnt[i] > cnt[best])) best = i;
        if (best < 0) break;
        const char *bn = names[best][0] == '!' ? names[best] + 1 : names[best];
        n += snprintf(topOut + n, topCap - n, "%s%s x%d", n ? ", " : "", bn, cnt[best]);
        cnt[best] = 0;
        if (n > topCap - 24) break;
    }
    if (nn == 0) snprintf(topOut, topCap, "(không tra được hash nào)");
    return crash;
}

// Dựng bảng chẩn đoán trực quan từ log (baseband Qualcomm hoặc AP). Không kết luận
// sóng tốt từ SBL1 End; không suy IMEI từ EFS. Log cắt -> trạng thái xám, không báo lỗi giả.
void buildReport(const char *log, bool truncated, DiagReport &r)
{
    r.nrow = 0;
    r.title[0] = '\0';
    r.verdict[0] = '\0';
    r.vstate = ST_GRAY;
    if (!log || !log[0]) {
        snprintf(r.title, sizeof(r.title), "Chưa có log");
        snprintf(r.verdict, sizeof(r.verdict), "Bấm BẮT ĐẦU rồi bật nguồn main để bắt log boot.");
        return;
    }

    char fld[64], a[64], b2[64], c2[64], det[320], line[128];
    const bool hasSbl1 = strstr(log, "SBL1, Start") != nullptr;
    const int boots = countOcc(log, "SBL1, Start");
    const bool sblEnd = strstr(log, "SBL1, End") != nullptr;
    const bool ddrAbort = strstr(log, "DDR_ABORT") || strstr(log, "DDR ABORT") ||
                          strstr(log, "ddr_external_api") || strstr(log, "Error code 84");
    const bool authFail = strstr(log, "authentication failed") || strstr(log, "Auth Failed") ||
                          strstr(log, "AUTH FAIL") || strstr(log, "image_verify fail");
    const bool hdr = strstr(log, "QC_IMAGE_VERSION") || strstr(log, "Format: Log Type");
    const bool cut = truncated || !hdr;
    const bool isBaseband = strstr(log, "Olympic") || strstr(log, "Sahara:") ||
                            strstr(log, "Q6_BOOT") || strstr(log, "BBCFG") ||
                            strstr(log, "Boot Interface: PCIe");

    // ================= Log AP iPhone (iBoot - Apple) =================
    const bool isApple = (strstr(log, "iBoot") != nullptr) &&
                         (strstr(log, "serial output") || strstr(log, "iBoot for"));
    if (isApple) {
        char boardFull[16] = "", bcode[16] = "", cpid[12] = "", ecid[24] = "", serial[20] = "", btag[32] = "", batt[12] = "";
        copyAfter(log, "(d", ')', bcode, sizeof(bcode));      // fallback for legacy dXXap logs
        // iPhone 17 boards use VxxAP and V159AP; extract the complete BoardConfig, not only dXXap.
        const char *boardOpen = strchr(log, '(');
        if (boardOpen != nullptr && boardOpen[1] != '\0') {
            char candidate[16];
            copyAfter(log, "(", ')', candidate, sizeof(candidate));
            if (candidate[0] == 'd' || candidate[0] == 'D' ||
                candidate[0] == 'v' || candidate[0] == 'V') {
                copyAfter(log, "(", ')', boardFull, sizeof(boardFull));
                if (boardFull[0] == 'd' || boardFull[0] == 'D' ||
                    boardFull[0] == 'v' || boardFull[0] == 'V') {
                    snprintf(bcode, sizeof(bcode), "%s", boardFull + 1);
                }
            }
        }
        copyAfter(log, "CPID:", ' ', cpid, sizeof(cpid));     // vd "8130"
        copyAfter(log, "ECID:", ' ', ecid, sizeof(ecid));
        copyAfter(log, "SRNM:[", ']', serial, sizeof(serial));
        copyAfter(log, "BUILD_TAG: ", ' ', btag, sizeof(btag));
        copyAfter(log, "battery voltage ", ' ', batt, sizeof(batt));

        // Chip theo CPID
        const char *chip = "?";
        if (strcmp(cpid, "8130") == 0) chip = "A17 Pro";
        else if (strcmp(cpid, "8120") == 0) chip = "A16 Bionic";
        else if (strcmp(cpid, "8110") == 0) chip = "A15 Bionic";
        else if (strcmp(cpid, "8101") == 0) chip = "A14 Bionic";
        else if (strcmp(cpid, "8140") == 0) chip = "A18 Pro";   // d93ap/d94ap (16 Pro/Pro Max)
        else if (strcmp(cpid, "8150") == 0) chip = "A19 family";
        else if (strcmp(cpid, "8160") == 0) chip = "A20 family";
        if (strcmp(boardFull, "d23ap") == 0 || strcmp(boardFull, "D23AP") == 0 ||
            strcmp(boardFull, "v53ap") == 0 || strcmp(boardFull, "V53AP") == 0 ||
            strcmp(boardFull, "v54ap") == 0 || strcmp(boardFull, "V54AP") == 0) {
            chip = "A19 Pro";
        } else if (strcmp(boardFull, "v57ap") == 0 || strcmp(boardFull, "V57AP") == 0 ||
                   strcmp(boardFull, "v159ap") == 0 || strcmp(boardFull, "V159AP") == 0) {
            chip = "A19";
        } else if (strcmp(boardFull, "v63ap") == 0 || strcmp(boardFull, "V63AP") == 0 ||
                   strcmp(boardFull, "v64ap") == 0 || strcmp(boardFull, "V64AP") == 0 ||
                   strcmp(boardFull, "v64sap") == 0 || strcmp(boardFull, "V64sAP") == 0 ||
                   strcmp(boardFull, "v68ap") == 0 || strcmp(boardFull, "V68AP") == 0) {
            chip = "A20 Pro";
        }

        // Model theo mã bo (best-effort; luôn kèm mã gốc để kỹ thuật tự kiểm)
        const char *model = "";
        if (strcmp(bcode, "83ap") == 0) model = "iPhone 15 Pro";
        else if (strcmp(bcode, "84ap") == 0) model = "iPhone 15 Pro Max";
        else if (strcmp(bcode, "37ap") == 0) model = "iPhone 15";
        else if (strcmp(bcode, "38ap") == 0) model = "iPhone 15 Plus";
        else if (strcmp(bcode, "73ap") == 0) model = "iPhone 14 Pro";
        else if (strcmp(bcode, "74ap") == 0) model = "iPhone 14 Pro Max";
        else if (strcmp(bcode, "93ap") == 0) model = "iPhone 16 Pro";
        else if (strcmp(bcode, "94ap") == 0) model = "iPhone 16 Pro Max";
        else if (strcmp(bcode, "23ap") == 0) model = "iPhone Air";
        else if (strcmp(boardFull, "v57ap") == 0 || strcmp(boardFull, "V57AP") == 0) model = "iPhone 17";
        else if (strcmp(boardFull, "v53ap") == 0 || strcmp(boardFull, "V53AP") == 0) model = "iPhone 17 Pro";
        else if (strcmp(boardFull, "v54ap") == 0 || strcmp(boardFull, "V54AP") == 0) model = "iPhone 17 Pro Max";
        else if (strcmp(boardFull, "v159ap") == 0 || strcmp(boardFull, "V159AP") == 0) model = "iPhone 17e";
        else if (strcmp(boardFull, "v63ap") == 0 || strcmp(boardFull, "V63AP") == 0) model = "iPhone 18 Pro";
        else if (strcmp(boardFull, "v64ap") == 0 || strcmp(boardFull, "V64AP") == 0) model = "iPhone 18 Pro Max";
        else if (strcmp(boardFull, "v64sap") == 0 || strcmp(boardFull, "V64sAP") == 0) model = "iPhone 18 Pro Max";
        else if (strcmp(boardFull, "v68ap") == 0 || strcmp(boardFull, "V68AP") == 0) model = "iPhone Duo";
        else if (strstr(log, "iPhone19,1") != nullptr) model = "iPhone 18";
        else if (strstr(log, "iPhone19,5") != nullptr) model = "iPhone 18e";
        else if (strstr(log, "iPhone19,6") != nullptr) model = "iPhone Air 2";
        else if (strcmp(cpid, "8150") == 0) model = "iPhone 17 series";
        else if (strcmp(cpid, "8160") == 0) model = "iPhone 18 series";

        const bool started = strstr(log, "Start of iBoot serial output") || strstr(log, "iBoot for");
        const bool ended = strstr(log, "End of iBoot serial output") != nullptr;
        int iboots = countOcc(log, "iBoot for ");
        if (iboots == 0) iboots = countOcc(log, "Start of iBoot serial output");
        char apStop[64] = "", apTop[160] = "";
        int apGC[AG_N];
        const char *apCrash = apHashScan(log, apStop, sizeof(apStop), apTop, sizeof(apTop), apGC);
        const bool panic = strstr(log, "panic") || strstr(log, "Panic") ||
                           strstr(log, "AppleARMPlatform") || strstr(log, "WDT") ||
                           strstr(log, "watchdog") || (apCrash != nullptr);
        const bool aCut = truncated || !started;

        if (model[0]) snprintf(r.title, sizeof(r.title), "%s - %s (%s)",
                               model, chip,
                               boardFull[0] ? boardFull : (bcode[0] ? bcode : "?"));
        else snprintf(r.title, sizeof(r.title), "iPhone AP %s - %s",
                      boardFull[0] ? boardFull : (bcode[0] ? bcode : "?"), chip);

        if (panic) {
            r.vstate = ST_FAIL;
            if (apCrash) snprintf(r.verdict, sizeof(r.verdict), "iBoot lỗi nghiêm trọng - dừng ở %s", apStop);
            else snprintf(r.verdict, sizeof(r.verdict), "Kernel panic / watchdog - lỗi sau iBoot");
        } else if (iboots > 1) {
            r.vstate = ST_FAIL;
            snprintf(r.verdict, sizeof(r.verdict), "Bootloop - iBoot lặp %d lần", iboots);
        } else if (ended) {
            r.vstate = ST_PASS;
            snprintf(r.verdict, sizeof(r.verdict), "AP qua iBoot, đã bàn giao kernel (AP khoẻ)");
        } else if (started && !aCut) {
            r.vstate = ST_FAIL;
            snprintf(r.verdict, sizeof(r.verdict), "Dừng trong iBoot - chưa bàn giao kernel");
        } else {
            r.vstate = ST_WARN;
            snprintf(r.verdict, sizeof(r.verdict), "Chưa đủ dữ liệu (log ngắn/cắt)");
        }

        // ----- Nhận dạng máy -----
        snprintf(det, sizeof(det),
                 "Model: %s\nMã bo: %s   Chip: %s (CPID %s)\nECID: %s\nSerial: %s\niBoot build: %s",
                 model[0] ? model : "(theo mã bo)",
                 boardFull[0] ? boardFull : (bcode[0] ? bcode : "?"), chip, cpid[0] ? cpid : "?",
                 ecid[0] ? ecid : "?", serial[0] ? serial : "?", btag[0] ? btag : "?");
        addRow(r, "Nhận dạng máy", model[0] ? ST_PASS : ST_GRAY,
               model[0] ? model : (bcode[0] ? bcode : "?"), det);

        // ----- Nguồn / Pin -----
        if (batt[0]) {
            const bool noPwr = strstr(log, "no_battery_power=1") != nullptr;
            snprintf(det, sizeof(det), "Điện áp pin iBoot báo: %s mV%s\n%s", batt,
                     noPwr ? "" : "  (có nguồn pin)",
                     noPwr ? "no_battery_power=1 -> iBoot KHÔNG thấy nguồn pin đủ." :
                             "iBoot đọc được pin -> đường nguồn/pin tới AP OK.");
            addRow(r, "Nguồn / Pin", noPwr ? ST_WARN : ST_PASS, batt, det);
        } else {
            addRow(r, "Nguồn / Pin", ST_GRAY, "không rõ", "Log không có dòng 'battery voltage'.");
        }

        // ----- iBoot -----
        snprintf(det, sizeof(det), "%s\nBuild: %s\n%s", started ? "iBoot đã chạy và in banner." : "Chưa thấy banner iBoot.",
                 btag[0] ? btag : "?",
                 "iBoot = bộ nạp của AP (Apple). Chạy được nghĩa là nguồn CPU/PMIC + NAND đọc iBoot OK.");
        addRow(r, "iBoot (bộ nạp AP)", started ? ST_PASS : (aCut ? ST_GRAY : ST_FAIL),
               started ? "đã chạy" : "chưa thấy", det);

        // ----- Nạp ảnh khởi động -----
        {
            char im[120] = "";
            int k = 0;
            static const char *imgs[] = {"illb", "ibot", "dtre", "logo", "recm", "dcpf", "aubt", "rkrn"};
            static const char *imgn[] = {"LLB",  "iBoot", "DeviceTree", "logo", "recovery", "màn(dcp)", "audio", "kernelcache"};
            for (int i = 0; i < (int)(sizeof(imgs) / sizeof(imgs[0])); ++i) {
                char key[20];
                snprintf(key, sizeof(key), "type %s", imgs[i]);
                if (strstr(log, key)) {
                    k += snprintf(im + k, sizeof(im) - k, "%s%s", k ? ", " : "", imgn[i]);
                    if (k > (int)sizeof(im) - 16) break;
                }
            }
            const bool anyImg = im[0] != '\0';
            snprintf(det, sizeof(det), "Các ảnh iBoot đã nạp: %s\niBoot đọc được chúng từ NAND -> NAND + đọc flash OK.",
                     anyImg ? im : "(không thấy)");
            addRow(r, "Nạp ảnh khởi động", anyImg ? ST_PASS : (aCut ? ST_GRAY : ST_WARN),
                   anyImg ? im : "chưa thấy", det);
        }

        // ----- Bàn giao kernel -----
        if (ended) {
            addRow(r, "Bàn giao kernel", ST_PASS, "End of iBoot",
                   "iBoot in 'End of iBoot serial output' = đã nhảy sang kernel (XNU) thành công.\n"
                   "Trên máy RETAIL, serial kernel bị khoá fuse -> sau dòng này im lặng là BÌNH THƯỜNG, "
                   "KHÔNG phải lỗi hay mất log.");
        } else {
            addRow(r, "Bàn giao kernel", aCut ? ST_GRAY : ST_WARN, "chưa thấy End",
                   "Chưa thấy 'End of iBoot'. Nếu log không bị cắt -> iBoot chưa bàn giao kernel "
                   "(kẹt ở nạp ảnh/xác thực). Nếu bị cắt -> bắt lại từ lúc bật nguồn.");
        }

        // ----- Giải mã hash: điểm dừng + hệ thống hoạt động -----
        {
            snprintf(det, sizeof(det),
                     "Giải mã hash iBoot (hash=tên file nguồn, số=dòng).\n"
                     "Điểm dừng cuối (file tra được cuối cùng): %s\n"
                     "Hệ thống chạy nhiều nhất: %s\n"
                     "%s",
                     apStop[0] ? apStop : "(không rõ)", apTop,
                     ended ? "Boot tới cuối bình thường -> điểm dừng chỉ là chat coprocessor, KHÔNG phải lỗi."
                           : "Nếu máy lỗi: 'điểm dừng cuối' thường là KHỐI CHẾT (vd DDR/NAND/màn/SEP/USB).");
            addRow(r, "Giải mã hash (điểm dừng)", ST_GRAY, apStop[0] ? apStop : "(không rõ)", det);
        }

        // Giao thức/phần cứng được suy trực tiếp từ hash đã map + ký hiệu trong log.
        // Không suy opcode/ACK/NACK/địa chỉ thanh ghi từ log iBoot.
        {
            char proto[192] = "";
            int pn = 0;
            const char *tokens[][2] = {
                {"I2C", "I2C"},
                {"SPMI", "SPMI"},
                {"SMC", "SMC/PMIC"},
                {"PMIC", "PMIC"},
                {"DRAM", "DCS/DRAM"},
                {"DCS", "DCS/DRAM"},
                {"NAND", "NAND/ANS"},
                {"ANS", "ANS/NAND"},
                {"SPI", "SPI-NOR"},
                {"NOR", "SPI-NOR"},
                {"DCP", "DCP/màn"},
                {"MIPI", "MIPI/DCP"},
                {"RTKIT", "RTKit/AOP"},
                {"RTBuddy", "RTBuddy/AOP"},
                {"AOP", "AOP"},
                {"USB", "USB/DFU"},
                {"UART", "UART"},
                {"GPIO", "GPIO"},
            };
            for (int i = 0; i < (int)(sizeof(tokens) / sizeof(tokens[0])); ++i) {
                const bool byGroup =
                    (strcmp(tokens[i][0], "I2C") == 0 && apGC[AG_I2C] > 0) ||
                    (strcmp(tokens[i][0], "SPMI") == 0 && apGC[AG_SMC] > 0) ||
                    (strcmp(tokens[i][0], "SMC") == 0 && apGC[AG_SMC] > 0) ||
                    (strcmp(tokens[i][0], "PMIC") == 0 && apGC[AG_SMC] > 0) ||
                    (strcmp(tokens[i][0], "DRAM") == 0 && apGC[AG_DRAM] > 0) ||
                    (strcmp(tokens[i][0], "DCS") == 0 && apGC[AG_DRAM] > 0) ||
                    (strcmp(tokens[i][0], "NAND") == 0 && apGC[AG_NAND] > 0) ||
                    (strcmp(tokens[i][0], "ANS") == 0 && apGC[AG_NAND] > 0) ||
                    (strcmp(tokens[i][0], "DCP") == 0 && apGC[AG_DISP] > 0) ||
                    (strcmp(tokens[i][0], "MIPI") == 0 && apGC[AG_DISP] > 0) ||
                    (strcmp(tokens[i][0], "RTKIT") == 0 && apGC[AG_AOP] > 0) ||
                    (strcmp(tokens[i][0], "AOP") == 0 && apGC[AG_AOP] > 0);
                bool inLog = strstr(log, tokens[i][0]) != nullptr;
                if (!byGroup && !inLog) continue;
                if (strstr(proto, tokens[i][1])) continue;
                pn += snprintf(proto + pn, sizeof(proto) - pn, "%s%s",
                               pn ? ", " : "", tokens[i][1]);
                if (pn >= (int)sizeof(proto) - 24) break;
            }
            const bool hasProtocol = proto[0] != '\0';
            snprintf(det, sizeof(det),
                     "Giao thức/bus có trace trong iBoot: %s\n"
                     "Nguồn mapping: %s\n"
                     "Mức xác nhận: %s\n"
                     "Chưa có opcode, ACK/NACK, địa chỉ register hoặc giá trị thanh ghi từ log iBoot.",
                     hasProtocol ? proto : "chưa rõ",
                     sIbootDbFromSd ? "SD iboot/trace/iboot_verified_db.json" : "bảng fallback nhúng",
                     hasProtocol ? "Xanh - trace khối liên quan đã được phân loại" : "Xám - chưa có trace giao thức");
            addRow(r, "Giao thức / bus", hasProtocol ? ST_PASS : ST_GRAY,
                   hasProtocol ? proto : "chưa rõ", det);
        }

        // ----- TIẾN TRÌNH BOOT (theo giai đoạn, có thứ tự) -----
        {
            const bool imgIllb = strstr(log, "type illb") || strstr(log, "type dtre") ||
                                 strstr(log, "type dcpf") || strstr(log, "type ansf");
            const bool imgAny = imgIllb || strstr(log, "image <<PTR>>") || strstr(log, " type ");
            const bool banner = strstr(log, "Microkernel iBoot") || strstr(log, "iBoot for ");
            const bool battv = strstr(log, "battery voltage") != nullptr;
            struct Stage { const char *name; bool hit; const char *desc; };
            const Stage st[] = {
                {"1. Early Boot", started || apGC[AG_I2C] || apGC[AG_BOOT],
                 "Khởi tạo I²C và nguồn - bước sớm nhất của iBoot."},
                {"2. SMC / Power", battv || apGC[AG_SMC] > 0,
                 "Truy xuất SMC: quản lý nguồn, đọc điện áp pin."},
                {"3. Memory / Storage", apGC[AG_DRAM] > 0 || apGC[AG_NAND] > 0 || imgAny,
                 "Khởi tạo RAM (DCS/AMCC) + bộ nhớ (ANS2/NVMe), đọc danh sách image."},
                {"4. Firmware Images", imgIllb,
                 "Nạp các ảnh firmware: illb, ansf, dtre, dcpf..."},
                {"5. Microkernel iBoot", banner,
                 "In banner board + phiên bản (d94ap / mBoot...)."},
                {"6. APFS / SEP / DCP", apGC[AG_SEP] > 0 || apGC[AG_DISP] > 0 || apGC[AG_FS] > 0,
                 "Xử lý lưu trữ (APFS), Secure Enclave (SEP), màn hình (DCP)."},
                {"7. KernelCache / RTBuddy", apGC[AG_AOP] > 0 || ended || strstr(log, "kernelcache") != nullptr,
                 "Trace giai đoạn cuối: coprocessor RTBuddy, chuẩn bị kernelcache."},
                {"8. iOS hoàn tất khởi động", false,
                 "KHÔNG xác nhận được chỉ từ log iBoot (kernel retail không in UART)."},
            };
            int nstage = (int)(sizeof(st) / sizeof(st[0]));
            for (int i = 0; i < nstage; ++i) {
                DiagState s = st[i].hit ? ST_PASS : (i == nstage - 1 ? ST_GRAY : (ended ? ST_GRAY : ST_WARN));
                // nếu đã bàn giao kernel thì các bước chưa thấy coi là 'không áp dụng' (xám), không báo vàng
                snprintf(det, sizeof(det), "%s\nTrạng thái: %s", st[i].desc,
                         st[i].hit ? "đã có dấu vết trong log" :
                         (i == nstage - 1 ? "không thể xác nhận qua UART retail" : "chưa thấy dấu vết"));
                addRow(r, st[i].name, s, st[i].hit ? "đã qua" : "chưa thấy", det);
            }
        }

        // ----- Khởi động lặp -----
        if (iboots > 1) {
            char pm[32];
            snprintf(pm, sizeof(pm), "lặp %d lần", iboots);
            snprintf(det, sizeof(det), "Banner iBoot xuất hiện %d lần -> máy khởi động lại liên tục "
                     "(bootloop/kernel panic reboot). Lỗi nằm sau iBoot: kernel/phụ kiện/nguồn phụ.", iboots);
            addRow(r, "Khởi động lặp", ST_FAIL, pm, det);
        }

        // ----- Kernel panic / crash (text hoặc hash crashlog/halt) -----
        if (panic) {
            if (apCrash) {  // bắt từ hash: paniclog/crashlog/halt/exception
                snprintf(det, sizeof(det),
                         "iBoot gọi khối lỗi: %s (%s).\n-> iBoot GẶP LỖI NGHIÊM TRỌNG, không boot bình thường. "
                         "Xem 'điểm dừng cuối' để biết khối chết; đọc panic-log qua USB để rõ chi tiết.",
                         apCrash + 1, apStop[0] ? apStop : "?");
                addRow(r, "Lỗi nghiêm trọng iBoot", ST_FAIL, apCrash + 1, det);
            } else {
                copyLineWith(log, strstr(log, "panic") ? "panic" : "watchdog", line, sizeof(line));
                snprintf(det, sizeof(det), "Thấy dấu hiệu panic/watchdog.\ngốc: %s\n-> Lỗi phần mềm/kernel hoặc "
                         "phần cứng ngoại vi (NAND/PMIC phụ). Cần đọc panic-log qua USB để rõ.", line[0] ? line : "?");
                addRow(r, "Kernel panic", ST_FAIL, "panic/WDT", det);
            }
        }

        // ----- Ghi chú retail -----
        addRow(r, "Ghi chú (retail)", ST_GRAY, "serial kernel bị khoá",
               "Log này là iBoot (AP). Qua đường UART retail KHÔNG lấy được log kernel (fuse khoá) - "
               "trừ khi máy panic. Muốn chẩn sâu sau iBoot: đọc panic-log/analytics qua USB "
               "(Console máy tính), hoặc dựa triệu chứng màn hình.");
        return;
    }

    if (cut) {
        addRow(r, "Chất lượng log", ST_WARN, "BỊ CẮT - chỉ phần cuối",
               "Log vượt bộ đệm 16384B hoặc thiếu phần đầu. Khối 'chưa rõ' có thể do bị cắt, "
               "KHÔNG kết luận là lỗi IC. Bắt lại từ lúc bật nguồn để có trọn log.");
    }

    if (isBaseband) {
        const bool olympic = strstr(log, "Olympic") != nullptr;
        // Codename "Olympic" (Qualcomm X70) dùng cho CẢ iPhone 15 lẫn 16 Pro -> KHÔNG đoán model
        // từ codename. Nhận dạng cụ thể xem JTAG ID / firmware ở hàng Nhận dạng.
        snprintf(r.title, sizeof(r.title), "%s",
                 olympic ? "Baseband Qualcomm Olympic/X70 (iPhone 15/16 Pro)" : "Baseband Qualcomm (modem)");

        const bool saharaSent = strstr(log, "Sahara: Hello pkt sent") != nullptr;
        const bool saharaResp = strstr(log, "Hello Response Received") != nullptr;
        const bool fatalEarly = ddrAbort || authFail || (saharaSent && !saharaResp);
        const BlockStat q6 = blockStat(log, "Q6_BOOT");

        // ----- Kết luận ngắn -----
        if (ddrAbort) {
            r.vstate = ST_FAIL;
            snprintf(r.verdict, sizeof(r.verdict), "LỖI RAM modem (DDR) - không train được");
        } else if (authFail) {
            r.vstate = ST_FAIL;
            snprintf(r.verdict, sizeof(r.verdict), "LỖI xác thực firmware modem");
        } else if (saharaSent && !saharaResp) {
            r.vstate = ST_FAIL;
            snprintf(r.verdict, sizeof(r.verdict), "LỖI giao tiếp CPU<->modem (PCIe/Sahara)");
        } else if (!sblEnd) {
            r.vstate = cut ? ST_WARN : ST_FAIL;
            snprintf(r.verdict, sizeof(r.verdict),
                     cut ? "Chưa thấy SBL1 End - log bị cắt, chưa kết luận" : "Modem dừng giữa chừng (chưa tới SBL1 End)");
        } else {
            r.vstate = ST_PASS;
            snprintf(r.verdict, sizeof(r.verdict), "Hoàn tất SBL1 (CHƯA khẳng định sóng tốt)");
        }

        // ----- Giao tiếp CPU (PCIe) -----
        {
            DiagState st = saharaResp ? ST_PASS : (saharaSent ? ST_FAIL : ST_GRAY);
            snprintf(det, sizeof(det),
                     "Modem flashless: AP nạp firmware qua PCIe (giao thức Sahara).\n"
                     "%s\nLỗi -> kiểm đường PCIe modem, tụ, nguồn modem, đầu nối B2B (hay gặp: mất sóng).",
                     saharaResp ? "Có Hello + phản hồi: link AP<->modem thông."
                                : (saharaSent ? "Gửi Hello nhưng KHÔNG phản hồi: AP không nạp được." : "Chưa thấy Sahara."));
            addRow(r, "Giao tiếp CPU (PCIe)", st,
                   saharaResp ? "Sahara OK" : (saharaSent ? "không phản hồi" : "chưa thấy"), det);
        }

        // ----- Nguồn baseband (PMIC) -----
        if (copyAfter(log, "PMIC A:", '\0', fld, sizeof(fld)) && fld[0]) {
            a[0] = c2[0] = '\0';
            copyAfter(log, "PM: PON by ", '\0', a, sizeof(a));
            copyAfter(log, "Device Init # SPMI Transn: ", '\0', c2, sizeof(c2));
            char pm[140];
            snprintf(pm, sizeof(pm), "A:%s PON=%s", fld, a[0] ? a : "?");
            snprintf(det, sizeof(det), "PMIC modem: A:%s\nLý do bật nguồn (PON): %s\nSố giao dịch SPMI: %s",
                     fld, a[0] ? a : "?", c2[0] ? c2 : "?");
            addRow(r, "Nguồn baseband (PMIC)", ST_PASS, pm, det);
        } else {
            addRow(r, "Nguồn baseband (PMIC)", cut ? ST_GRAY : ST_WARN, "chưa thấy",
                   "Chưa thấy dòng PMIC. Nếu log đủ mà vẫn thiếu -> soi nguồn PMIC modem.");
        }

        // ----- RAM (DDR): đủ rank + tần số train + tần số cuối -----
        if (ddrAbort) {
            // Hỗ trợ cả 2 format: "DDR_ABORT ... CHANNEL=1" (Samsung) và
            // "DDR ABORT: ... Channel = 0, Rank = 1" (iPhone Olympic).
            if (!copyLineWith(log, "DDR_ABORT", line, sizeof(line)) || !line[0])
                copyLineWith(log, "DDR ABORT", line, sizeof(line));
            char ch[16] = "", rk[16] = "";
            if (!(copyAfter(log, "CHANNEL=", ',', ch, sizeof(ch)) && ch[0]))
                copyAfter(log, "Channel = ", ',', ch, sizeof(ch));
            copyAfter(log, "Rank = ", ',', rk, sizeof(rk));
            char pm[64];
            snprintf(pm, sizeof(pm), "DDR ABORT%s%s%s%s", ch[0] ? " kênh " : "", ch, rk[0] ? " rank " : "", rk);
            snprintf(det, sizeof(det),
                     "Lỗi train RAM modem (DDR).\ngốc: %s\n-> RAM modem lỗi (kênh/rank nêu trên): làm lại "
                     "chân/đóng lại vùng RAM modem, hoặc thay. Nguồn-PMIC phía trên đã qua.", line);
            addRow(r, "RAM (DDR)", ST_FAIL, pm, det);
        } else if (copyAfter(log, "Rank 0 size = ", ',', a, sizeof(a)) && a[0]) {
            b2[0] = c2[0] = fld[0] = '\0';
            copyAfter(log, "Rank 1 size = ", '\0', b2, sizeof(b2));  // rank 1
            copyAfter(log, "Frequency = ", '\0', c2, sizeof(c2));    // tần số train
            copyAfter(log, "DDR Frequency, ", '\0', fld, sizeof(fld)); // tần số cuối
            char pm[140];
            snprintf(pm, sizeof(pm), "R0 %s%s%s", a, b2[0] ? " R1 " : "", b2);
            snprintf(det, sizeof(det), "Rank0=%s  Rank1=%s\nTần số train=%s\nTần số cuối=%s",
                     a, b2[0] ? b2 : "?", c2[0] ? c2 : "?", fld[0] ? fld : "?");
            addRow(r, "RAM (DDR)", ST_PASS, pm, det);
        } else {
            addRow(r, "RAM (DDR)", cut ? ST_GRAY : ST_WARN, "chưa thấy",
                   "Chưa thấy thông tin rank DDR (có thể do log cắt).");
        }

        // ----- Bootloader modem (SBL1) -----
        {
            long t = lineLeadNum(log, "SBL1, Delta");
            DiagState st = sblEnd ? ST_PASS : (hasSbl1 ? (cut ? ST_GRAY : ST_FAIL) : ST_GRAY);
            char pm[140];
            if (sblEnd && t > 0) snprintf(pm, sizeof(pm), "Start..End %.2fs", t / 1000000.0);
            else snprintf(pm, sizeof(pm), "%s", hasSbl1 ? "Start (chưa End)" : "chưa thấy");
            snprintf(det, sizeof(det),
                     "SBL1 = bootloader nạp các image modem.\n%s\nLƯU Ý: SBL1 End chỉ xác nhận xong SBL1, "
                     "KHÔNG khẳng định sóng tốt (sóng phụ thuộc MPSS/RF sau XBL).",
                     sblEnd ? "Đã tới SBL1 End." : "Chưa tới SBL1 End -> xem khối cuối nạp được bên dưới.");
            addRow(r, "Bootloader modem (SBL1)", st, pm, det);
        }

        // ----- Firmware modem (QSEE/QHEE/SEC) -----
        {
            bool qsee = blockStat(log, "QSEE_BOOT").loaded;
            bool qhee = blockStat(log, "QHEE_BOOT").loaded;
            bool sec = blockStat(log, "SEC_BOOT").loaded;
            DiagState st = authFail ? ST_FAIL : ((qsee && qhee && sec) ? ST_PASS : ((cut || fatalEarly) ? ST_GRAY : ST_WARN));
            char pm[140];
            snprintf(pm, sizeof(pm), "QSEE %s QHEE %s SEC %s", qsee ? "o" : "x", qhee ? "o" : "x", sec ? "o" : "x");
            if (authFail && copyLineWith(log, "fail", line, sizeof(line)))
                snprintf(det, sizeof(det), "Xác thực firmware modem.\ngốc: %s\n-> Firmware hỏng/sai -> nạp lại baseband.", line);
            else
                snprintf(det, sizeof(det), "QSEE(TrustZone)/QHEE/SEC: bảo mật + xác thực.\nTrạng thái nạp: QSEE=%s QHEE=%s SEC=%s",
                         qsee ? "nạp" : "chưa", qhee ? "nạp" : "chưa", sec ? "nạp" : "chưa");
            addRow(r, "Firmware modem", st, pm, det);
        }

        // ----- Hiệu chuẩn RF (RF_DATA/RFCAL/RFPAC) -----
        {
            BlockStat rf = blockStat(log, "RFCAL");
            BlockStat pac = blockStat(log, "RFPAC");
            BlockStat rfd = blockStat(log, "RF_DATA_BOOT");
            DiagState st = rf.loaded ? ST_PASS : ((cut || fatalEarly) ? ST_GRAY : ST_WARN);
            char s1[24], s2[24], pm[48];
            fmtSize(rf.size, s1, sizeof(s1));
            fmtSize(pac.size, s2, sizeof(s2));
            snprintf(pm, sizeof(pm), "RFCAL %s%s", rf.loaded ? s1 : "chưa", pac.loaded ? " +RFPAC" : "");
            snprintf(det, sizeof(det),
                     "Dữ liệu hiệu chuẩn RF (quyết định thu/phát sóng) - log chỉ cho biết cal CÓ nạp được:\n"
                     "- RF_DATA (dữ liệu RF): %s\n"
                     "- RFCAL (hiệu chuẩn RF/anten theo từng máy): %s\n"
                     "- RFPAC (cấu hình PA khuếch đại): %s\n"
                     "Nạp đủ = cal RF còn nguyên. Thiếu/kích thước lạ -> mất cal -> sóng yếu/mất sóng; "
                     "cứu bằng đọc/ghi QCN qua QXDM. (Mức sóng/dBm/băng tần KHÔNG có trong log boot.)",
                     rfd.started ? "có nạp" : "chưa thấy", rf.loaded ? s1 : "chưa nạp",
                     pac.loaded ? s2 : "chưa nạp");
            addRow(r, "Hiệu chuẩn RF", st, pm, det);
        }

        // ----- Cấu hình băng tần (BBCFG) -----
        {
            BlockStat bb = blockStat(log, "BBCFG");
            DiagState st = bb.loaded ? ST_PASS : ((cut || fatalEarly) ? ST_GRAY : ST_WARN);
            char s1[24];
            fmtSize(bb.size, s1, sizeof(s1));
            snprintf(det, sizeof(det), "BBCFG = cấu hình băng tần modem.\nKích thước: %s\nThiếu -> lỗi băng tần/mạng.",
                     bb.loaded ? s1 : "chưa nạp");
            addRow(r, "Cấu hình băng tần (BBCFG)", st, bb.loaded ? s1 : "chưa", det);
        }

        // ----- EFS (bộ nhớ modem) - KHÔNG suy IMEI -----
        {
            BlockStat ef = blockStat(log, "EFS1_BOOT");
            DiagState st = ef.loaded ? ST_PASS : ((cut || fatalEarly) ? ST_GRAY : ST_WARN);
            char s1[24];
            fmtSize(ef.size, s1, sizeof(s1));
            snprintf(det, sizeof(det),
                     "EFS = hệ file lưu trữ của modem (NV/cân chỉnh nằm trong đây).\nKích thước nạp: %s\n"
                     "CHỈ xác nhận nạp được EFS; KHÔNG kết luận IMEI còn/mất từ log này (phải đọc bằng QXDM).",
                     ef.loaded ? s1 : "chưa nạp");
            addRow(r, "EFS (bộ nhớ modem)", st, ef.loaded ? s1 : "chưa", det);
        }

        // ----- DSP modem (Q6) -----
        {
            DiagState st = q6.loaded ? ST_PASS : ((cut || fatalEarly) ? ST_GRAY : ST_FAIL);
            char s1[24], pm[48];
            fmtSize(q6.size, s1, sizeof(s1));
            if (q6.loaded && q6.time_us > 0) snprintf(pm, sizeof(pm), "%s (%ldms)", s1, q6.time_us / 1000);
            else snprintf(pm, sizeof(pm), "%s", q6.loaded ? s1 : "chưa nạp");
            snprintf(det, sizeof(det), "Q6 = DSP modem (bộ não baseband).\nKích thước: %s\n"
                     "Không nạp -> modem không chạy được (mất sóng). Soi nguồn modem + bước trước Q6.", q6.loaded ? s1 : "chưa");
            addRow(r, "DSP modem (Q6)", st, pm, det);
        }

        // ----- Ứng dụng modem (APPS) -----
        {
            BlockStat ap = blockStat(log, "APPS_BOOT");
            DiagState st = ap.loaded ? ST_PASS : ((cut || fatalEarly) ? ST_GRAY : ST_WARN);
            char s1[24];
            fmtSize(ap.size, s1, sizeof(s1));
            snprintf(det, sizeof(det), "APPS = phần ứng dụng của modem.\nKích thước: %s", ap.loaded ? s1 : "chưa nạp");
            addRow(r, "Ứng dụng modem (APPS)", st, ap.loaded ? s1 : "chưa", det);
        }

        if (boots > 1) {
            snprintf(det, sizeof(det), "Thấy %d lần 'SBL1, Start': có thể AP re-init modem (bình thường) "
                     "hoặc modem reset lặp. Nếu máy lỗi -> nghi bootloop baseband.", boots);
            char pm[32];
            snprintf(pm, sizeof(pm), "lặp %d lần", boots);
            addRow(r, "Khởi động lặp", ST_WARN, pm, det);
        }

        // ----- Hiệu năng / PCIe (hàng xám thông tin) -----
        {
            char ddrf[24] = "", thr[24] = "", pm[64];
            copyAfter(log, "DDR Frequency, ", '\0', ddrf, sizeof(ddrf));
            copyAfter(log, "Flash Throughput, ", ' ', thr, sizeof(thr));
            long md = lineLeadNum(log, "bootable_media_detect_success_timestamp");
            snprintf(pm, sizeof(pm), "PCIe %s%s", thr[0] ? thr : "?", thr[0] ? " KB/s" : "");
            snprintf(det, sizeof(det),
                     "Tốc độ nạp PCIe (AP->modem): %s KB/s\nDDR tần số cuối: %s\nThời gian dò media/PCIe: %.2fs%s",
                     thr[0] ? thr : "?", ddrf[0] ? ddrf : "?", md > 0 ? md / 1000000.0 : 0.0,
                     md > 3000000 ? "  (hơi lâu - AP chậm bắt tay)" : "");
            addRow(r, "Hiệu năng / PCIe", ST_GRAY, pm, det);
        }

        // ----- Nhận dạng (hàng xám thông tin) -----
        if (copyEqValue(log, "Serial Number", fld, sizeof(fld)) && fld[0]) {
            char jt[24] = "", var[40] = "", plat[16] = "";
            copyEqValue(log, "JTAG ID", jt, sizeof(jt));
            copyAfter(log, "IMAGE_VARIANT_STRING=", '\0', var, sizeof(var));
            copyAfter(log, "Platform ID:", ',', plat, sizeof(plat));
            a[0] = '\0';
            copyAfter(log, "QC_IMAGE_VERSION_STRING=", '\0', a, sizeof(a));
            snprintf(det, sizeof(det),
                     "Serial chip modem: %s\nJTAG/silicon ID: %s\nBiến thể SoC: %s   Platform ID: %s\nFirmware: %s",
                     fld, jt[0] ? jt : "?", var[0] ? var : "?", plat[0] ? plat : "?", a[0] ? a : "?");
            addRow(r, "Nhận dạng", ST_GRAY, fld, det);
        }

        // ----- Ghi chú: RFFE / IMEI KHÔNG nằm trong log boot này -----
        addRow(r, "Ghi chú (RFFE/IMEI)", ST_GRAY, "không có trong log boot",
               "Log boot XBL này KHÔNG chứa RFFE hay IMEI.\n"
               "- RFFE: là bus MIPI riêng (PA/tuner) -> dùng mục SCAN RFFE của máy để quét USID.\n"
               "- IMEI: nằm trong EFS/NV của modem, phải đọc bằng QXDM/QPST qua USB DIAG. "
               "Log chỉ xác nhận EFS nạp được, KHÔNG đọc ra IMEI.");
        return;
    }

    // ================= Log AP (Samsung/Waipio...) =================
    const bool waipio = strstr(log, "WAIPIO") != nullptr;
    snprintf(r.title, sizeof(r.title), "%s", waipio ? "AP Snapdragon 8 Gen1 (Waipio)" : "Bộ xử lý chính (AP)");
    const bool pmicOk = strstr(log, "PON success") != nullptr;
    const bool ufsOk = strstr(log, "UFS INQUIRY ID") != nullptr;
    const bool ddrOk = strstr(log, "do_ddr_training") || strstr(log, "DDR Training Restore") || strstr(log, "ddr_init = 1");
    const bool blockUart = strstr(log, "Block Uart log") || strstr(log, "User Binary");

    if (ddrAbort) {
        r.vstate = ST_FAIL;
        fld[0] = '\0';
        copyAfter(log, "CHANNEL=", ',', fld, sizeof(fld));
        snprintf(r.verdict, sizeof(r.verdict), "LỖI RAM (DDR)%s%s", fld[0] ? " - kênh " : "", fld);
    } else if (!hasSbl1) {
        r.vstate = ST_FAIL;
        snprintf(r.verdict, sizeof(r.verdict), "Chết sớm - nguồn/PMIC/CPU (chưa tới SBL1)");
    } else if (blockUart) {
        r.vstate = ST_PASS;
        snprintf(r.verdict, sizeof(r.verdict), "Phần cứng OK tới UEFI (log retail bị chặn)");
    } else if (sblEnd) {
        r.vstate = ST_PASS;
        snprintf(r.verdict, sizeof(r.verdict), "Qua trọn tầng SBL/bootloader thấp");
    } else {
        r.vstate = cut ? ST_WARN : ST_WARN;
        snprintf(r.verdict, sizeof(r.verdict), "Chưa đủ dữ liệu kết luận");
    }

    addRow(r, "Nguồn (PMIC)", pmicOk ? ST_PASS : (cut ? ST_GRAY : ST_WARN),
           pmicOk ? "PON success" : "chưa thấy",
           pmicOk ? "PMIC lên nguồn thành công (PON success)." : "Chưa thấy 'PON success'.");

    if (ufsOk && copyAfter(log, "UFS INQUIRY ID: ", '\0', fld, sizeof(fld)) && fld[0]) {
        snprintf(det, sizeof(det), "Nhận ổ nhớ UFS: %s", fld);
        addRow(r, "Ổ nhớ (UFS)", ST_PASS, fld, det);
    } else {
        addRow(r, "Ổ nhớ (UFS)", cut ? ST_GRAY : ST_FAIL, ufsOk ? "OK" : "không nhận",
               "Không thấy 'UFS INQUIRY ID' -> kiểm UFS: chân, nguồn VCC/VCCQ, hoặc thay UFS.");
    }

    if (ddrAbort) {
        fld[0] = '\0';
        copyAfter(log, "CHANNEL=", ',', fld, sizeof(fld));
        copyLineWith(log, "DDR_ABORT", line, sizeof(line));
        snprintf(det, sizeof(det), "Train DDR lỗi%s%s.\ngốc: %s\n-> RAM (LPDDR5) lỗi: làm lại chân/đóng lại PoP, thay RAM/CPU.",
                 fld[0] ? " kênh " : "", fld, line);
        char pm[96];
        if (fld[0]) snprintf(pm, sizeof(pm), "DDR_ABORT kênh %s", fld);
        else snprintf(pm, sizeof(pm), "DDR_ABORT");
        addRow(r, "RAM (DDR)", ST_FAIL, pm, det);
    } else {
        a[0] = b2[0] = '\0';
        bool rk = copyAfter(log, "Rank 0 size = ", ',', a, sizeof(a)) && a[0];
        if (rk) copyAfter(log, "Rank 1 size = ", '\0', b2, sizeof(b2));
        char pm[140];
        snprintf(pm, sizeof(pm), "%s%s%s", rk ? a : (ddrOk ? "train OK" : "chưa rõ"), (rk && b2[0]) ? " / " : "", b2);
        snprintf(det, sizeof(det), "Rank0=%s Rank1=%s%s", rk ? a : "?", b2[0] ? b2 : "?",
                 ddrOk ? "\nĐã train DDR." : "");
        addRow(r, "RAM (DDR)", (rk || ddrOk) ? ST_PASS : ST_GRAY, pm, det);
    }

    {
        DiagState st = sblEnd ? ST_PASS : (hasSbl1 ? (cut ? ST_GRAY : ST_FAIL) : ST_GRAY);
        addRow(r, "Bootloader (SBL1)", st, sblEnd ? "Start..End" : (hasSbl1 ? "Start (chưa End)" : "chưa thấy"),
               sblEnd ? "Qua trọn SBL1." : "Chưa tới SBL1 End.");
    }
    if (blockUart) {
        addRow(r, "UEFI", ST_PASS, "log retail chặn",
               "Tới UEFI; log sau bị chặn do bản USER (retail) - bình thường. Phần cứng cơ bản OK.");
    }
}

void onCloseDiag(lv_event_t *)
{
    if (v.diag_dialog) {
        lv_obj_del(v.diag_dialog);
        v.diag_dialog = nullptr;
    }
    v.diag_detail = nullptr;
}

void onSaveBaseline(lv_event_t *);     // lưu vân tay log hiện tại làm chuẩn (theo firmware)
void onCompareBaseline(lv_event_t *);  // so log hiện tại với chuẩn -> điểm khác đầu tiên

void openDiag(const char *text)
{
    if (v.diag_dialog) {
        lv_obj_del(v.diag_dialog);
        v.diag_dialog = nullptr;
    }
    lv_obj_t *ov = lv_obj_create(v.root);  // con của root -> tự xoá khi rời màn
    v.diag_dialog = ov;
    lv_obj_remove_style_all(ov);
    lv_obj_set_size(ov, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(ov, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(ov, LV_OPA_70, 0);
    lv_obj_clear_flag(ov, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(ov);
    lv_obj_set_size(panel, 820, 520);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, C_PANEL, 0);
    lv_obj_set_style_border_color(panel, C_CYAN, 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_set_style_pad_all(panel, 16, 0);
    lv_obj_set_scroll_dir(panel, LV_DIR_NONE);

    lv_obj_t *title = label(panel, "PHÂN TÍCH LOG", &lv_font_be_vietnam_20, C_CYAN);
    lv_obj_set_pos(title, 0, 0);

    lv_obj_t *body = lv_obj_create(panel);
    lv_obj_remove_style_all(body);
    lv_obj_set_pos(body, 0, 36);
    lv_obj_set_size(body, 788, 402);
    lv_obj_set_style_bg_color(body, C_PANEL2, 0);
    lv_obj_set_style_bg_opa(body, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(body, 1, 0);
    lv_obj_set_style_border_color(body, lv_color_hex(0x2A6F7C), 0);
    lv_obj_set_style_radius(body, 8, 0);
    lv_obj_set_style_pad_all(body, 12, 0);
    lv_obj_set_scroll_dir(body, LV_DIR_VER);

    lv_obj_t *body_text = label(body, text, &lv_font_be_vietnam_16, C_TEXT);
    lv_obj_set_width(body_text, 764);
    lv_label_set_long_mode(body_text, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(body_text, 0, 0);

    lv_obj_t *luu = button(panel, "LƯU CHUẨN", 190, 46, lv_color_hex(0x1E7A5A), onSaveBaseline);
    lv_obj_align(luu, LV_ALIGN_BOTTOM_LEFT, 40, -10);
    lv_obj_t *so = button(panel, "SO CHUẨN", 180, 46, lv_color_hex(0x2A6A8A), onCompareBaseline);
    lv_obj_align(so, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_t *close = button(panel, "ĐÓNG", 150, 46, C_BTN, onCloseDiag);
    lv_obj_align(close, LV_ALIGN_BOTTOM_RIGHT, -40, -10);
}

// Bấm 1 hàng -> hiện chi tiết kỹ thuật + log gốc + gợi ý của khối đó.
void onDiagRow(lv_event_t *e)
{
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (!v.diag_detail || idx < 0 || idx >= s_rep.nrow) return;
    char t[400];
    snprintf(t, sizeof(t), "%s  [%s]\n%s", s_rep.rows[idx].name, stateText(s_rep.rows[idx].state),
             s_rep.rows[idx].detail);
    lv_label_set_text(v.diag_detail, t);
}

// Bảng chẩn đoán trực quan: tiêu đề + kết luận lớn, mỗi khối 1 hàng màu bấm được.
void openDiagReport(void)
{
    if (v.diag_dialog) {
        lv_obj_del(v.diag_dialog);
        v.diag_dialog = nullptr;
    }
    lv_obj_t *ov = lv_obj_create(v.root);
    v.diag_dialog = ov;
    lv_obj_remove_style_all(ov);
    lv_obj_set_size(ov, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(ov, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(ov, LV_OPA_70, 0);
    lv_obj_clear_flag(ov, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(ov);
    lv_obj_set_size(panel, 968, 520);
    lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, 6);
    lv_obj_set_style_bg_color(panel, C_PANEL, 0);
    lv_obj_set_style_border_color(panel, C_CYAN, 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_set_style_pad_all(panel, 14, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    // Tiêu đề máy + chipset
    lv_obj_t *title = label(panel, s_rep.title[0] ? s_rep.title : "PHÂN TÍCH LOG", &lv_font_be_vietnam_22, C_CYAN);
    lv_obj_set_width(title, 940);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_obj_set_pos(title, 0, 0);
    // Kết luận ngắn (màu theo trạng thái)
    lv_obj_t *verd = label(panel, s_rep.verdict, &lv_font_be_vietnam_18, lv_color_hex(stateColor(s_rep.vstate)));
    lv_obj_set_width(verd, 940);
    lv_obj_set_height(verd, 48);
    lv_label_set_long_mode(verd, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(verd, 0, 28);

    // Danh sách hàng (cuộn)
    lv_obj_t *list = lv_obj_create(panel);
    lv_obj_remove_style_all(list);
    lv_obj_set_size(list, 940, 190);
    lv_obj_set_pos(list, 0, 88);
    lv_obj_set_style_pad_row(list, 6, 0);
    lv_obj_set_style_bg_color(list, C_PANEL2, 0);
    lv_obj_set_style_bg_opa(list, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(list, 1, 0);
    lv_obj_set_style_border_color(list, lv_color_hex(0x2A6F7C), 0);
    lv_obj_set_style_radius(list, 8, 0);
    lv_obj_set_style_pad_all(list, 6, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    for (int i = 0; i < s_rep.nrow; ++i) {
        const DiagRow &d = s_rep.rows[i];
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, 922, 42);
        lv_obj_set_style_bg_color(row, C_PANEL2, 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 8, 0);
        lv_obj_set_style_border_side(row, LV_BORDER_SIDE_LEFT, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(stateColor(d.state)), 0);
        lv_obj_set_style_border_width(row, 7, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(row, onDiagRow, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        lv_obj_t *nm = label(row, d.name, &lv_font_be_vietnam_16, C_TEXT);
        lv_obj_align(nm, LV_ALIGN_LEFT_MID, 14, 0);

        lv_obj_t *stt = label(row, stateText(d.state), &lv_font_be_vietnam_14, C_TEXT);
        lv_obj_set_style_bg_color(stt, lv_color_hex(stateColor(d.state)), 0);
        lv_obj_set_style_bg_opa(stt, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_hor(stt, 10, 0);
        lv_obj_set_style_pad_ver(stt, 3, 0);
        lv_obj_set_style_radius(stt, 6, 0);
        lv_obj_align(stt, LV_ALIGN_LEFT_MID, 300, 0);

        lv_obj_t *pr = label(row, d.param, &lv_font_be_vietnam_14, C_MUTED);
        lv_obj_set_width(pr, 420);
        lv_label_set_long_mode(pr, LV_LABEL_LONG_DOT);
        lv_obj_align(pr, LV_ALIGN_LEFT_MID, 430, 0);
    }

    // Ô chi tiết (bấm hàng để xem)
    lv_obj_t *dbox = lv_obj_create(panel);
    lv_obj_remove_style_all(dbox);
    lv_obj_set_size(dbox, 940, 130);
    lv_obj_set_pos(dbox, 0, 286);
    lv_obj_set_style_bg_color(dbox, C_PANEL2, 0);
    lv_obj_set_style_bg_opa(dbox, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(dbox, 8, 0);
    lv_obj_set_style_pad_all(dbox, 10, 0);
    lv_obj_set_scroll_dir(dbox, LV_DIR_VER);
    v.diag_detail = label(dbox, "Bấm một hàng để xem chi tiết kỹ thuật, log gốc và gợi ý sửa chữa.",
                          &lv_font_be_vietnam_16, C_MUTED);
    lv_obj_set_width(v.diag_detail, 916);
    lv_label_set_long_mode(v.diag_detail, LV_LABEL_LONG_WRAP);

    // Nút: ĐẶT TRONG PANEL (không phải ov) để không bị tụt khỏi vùng nhìn thấy.
    lv_obj_t *luu = button(panel, "LƯU CHUẨN", 190, 46, lv_color_hex(0x1E7A5A), onSaveBaseline);
    lv_obj_align(luu, LV_ALIGN_BOTTOM_LEFT, 120, -2);
    lv_obj_t *so = button(panel, "SO CHUẨN", 180, 46, lv_color_hex(0x2A6A8A), onCompareBaseline);
    lv_obj_align(so, LV_ALIGN_BOTTOM_MID, 0, -2);
    lv_obj_t *close = button(panel, "ĐÓNG", 150, 46, C_BTN, onCloseDiag);
    lv_obj_align(close, LV_ALIGN_BOTTOM_RIGHT, -120, -2);
}

void onAnalyze(lv_event_t *)
{
    const int cap = 16384;
    char *big = (char *)malloc(cap + 1);
    if (big == nullptr) {
        setStatus("Hết RAM để phân tích", C_RED);
        return;
    }
    int nn = HCCUartBB::readTail(big, cap);
    if (nn < 0) nn = 0;
    if (nn > cap) nn = cap;
    // Log UART có thể chứa byte NUL (nhiễu/nhảy baud). Thay NUL -> dấu cách để
    // strstr quét được toàn bộ (strstr dừng ở NUL đầu tiên), và byte đầu không bị coi là rỗng.
    for (int i = 0; i < nn; ++i) {
        if (big[i] == '\0') big[i] = ' ';
    }
    big[nn] = '\0';
    // Log bị cắt: tổng byte đã nhận vượt phần còn giữ trong vòng đệm (16384B) -> mất phần đầu.
    const bool truncated = HCCUartBB::totalBytes() > (uint32_t)nn;
    buildReport(big, truncated, s_rep);
    free(big);
    openDiagReport();
}

// Đọc log hiện tại vào big (đã thay NUL, kết thúc '\0'). Trả số byte (-1 nếu không có/hết RAM).
int readCurLog(char *big, int cap)
{
    int nn = HCCUartBB::readTail(big, cap);
    if (nn <= 0) return nn <= 0 ? 0 : nn;
    if (nn > cap) nn = cap;
    for (int i = 0; i < nn; ++i)
        if (big[i] == '\0') big[i] = ' ';
    big[nn] = '\0';
    return nn;
}

// LƯU CHUẨN: ghi vân tay log hiện tại ra thẻ, tên theo firmware (uart_ref_<fw>.txt).
void onSaveBaseline(lv_event_t *)
{
    const int cap = 16384;
    char *big = (char *)malloc(cap + 1);
    if (!big) {
        setStatus("Hết RAM", C_RED);
        return;
    }
    int nn = readCurLog(big, cap);
    if (nn <= 0) {
        free(big);
        setStatus("Chưa có log để lưu chuẩn", C_WARN);
        return;
    }
    char name[48];
    baselineName(big, name, sizeof(name));
    static char fp[1024];
    int fl = bbFingerprint(big, fp, sizeof(fp));
    free(big);
    esp_err_t r = HCCEeprom::saveBufferToSd(name, (const uint8_t *)fp, (size_t)fl);
    char b[96];
    snprintf(b, sizeof(b), r == ESP_OK ? "Đã lưu chuẩn -> /%s" : "Lưu chuẩn lỗi SD (/%s)", name);
    setStatus(b, r == ESP_OK ? C_GREEN : C_RED);
}

// SO CHUẨN: so vân tay hiện tại với file chuẩn cùng firmware -> điểm khác đầu tiên.
void onCompareBaseline(lv_event_t *)
{
    const int cap = 16384;
    char *big = (char *)malloc(cap + 1);
    if (!big) {
        setStatus("Hết RAM", C_RED);
        return;
    }
    int nn = readCurLog(big, cap);
    if (nn <= 0) {
        free(big);
        setStatus("Chưa có log để so", C_WARN);
        return;
    }
    char name[48];
    baselineName(big, name, sizeof(name));
    char path[96];
    snprintf(path, sizeof(path), "%s/%s", BSP_SD_MOUNT_POINT, name);
    // Mount thẻ để fopen đọc được file chuẩn (saveBufferToSd unmount sau mỗi lần ghi).
    const esp_err_t cmret = bsp_sdcard_mount();
    const bool c_mounted = (cmret == ESP_OK);
    FILE *f = fopen(path, "r");
    if (!f) {
        if (c_mounted) bsp_sdcard_unmount();
        free(big);
        char b[128];
        snprintf(b, sizeof(b), "Chưa có chuẩn cho FW này (/%s) - bấm LƯU CHUẨN khi gặp máy OK", name);
        setStatus(b, C_WARN);
        return;
    }
    static char ref[1024];
    size_t rl = fread(ref, 1, sizeof(ref) - 1, f);
    fclose(f);
    if (c_mounted) bsp_sdcard_unmount();
    ref[rl] = '\0';
    static char cur[1024];
    bbFingerprint(big, cur, sizeof(cur));
    free(big);

    static char res[1200];
    int n = 0;
    n += snprintf(res + n, sizeof(res) - n, "===== SO VỚI CHUẨN (/%s) =====\n", name);
    char *rs = nullptr, *cs = nullptr;
    char *a = strtok_r(ref, "\n", &rs);
    char *b = strtok_r(cur, "\n", &cs);
    bool diff = false;
    while (a && b) {
        if (strcmp(a, b) != 0) {
            n += snprintf(res + n, sizeof(res) - n,
                          "KHAC DAU TIEN:\n  chuan : %s\n  hien  : %s\n", a, b);
            diff = true;
            break;
        }
        a = strtok_r(nullptr, "\n", &rs);
        b = strtok_r(nullptr, "\n", &cs);
    }
    if (!diff) {
        n += snprintf(res + n, sizeof(res) - n, "GIONG CHUAN: moi khoi khop ban OK.\n");
    }
    n += snprintf(res + n, sizeof(res) - n,
                  "\n(So theo van tay: FW, SBL1END, SAHARA, DDR, AOP..Q6..APPS;\n"
                  " gia tri = size byte da nap, -1 = khong nap.)\n");
    openDiag(res);
}

void onSave(lv_event_t *)
{
    const int cap = 16384;
    char *big = (char *)malloc(cap);
    if (big == nullptr) {
        setStatus("Hết RAM để lưu", C_RED);
        return;
    }
    const int n = HCCUartBB::readTail(big, cap);
    if (n <= 0) {
        free(big);
        setStatus("Chưa có log để lưu", C_WARN);
        return;
    }
    // Giữ thẻ mount suốt vòng tìm tên + ghi. (saveBufferToSd tự mount rồi UNMOUNT mỗi
    // lần gọi; nếu không tự giữ mount ở đây, stat() chạy lúc thẻ chưa mount sẽ luôn báo
    // "không tồn tại" -> luôn ra bblog_000.) ESP_ERR_INVALID_STATE = thẻ đã mount sẵn.
    const esp_err_t mret = bsp_sdcard_mount();
    const bool we_mounted = (mret == ESP_OK);
    if (mret != ESP_OK && mret != ESP_ERR_INVALID_STATE) {
        free(big);
        setStatus("Không mount được thẻ SD", C_RED);
        return;
    }

    // Đặt tên tăng dần theo thứ tự: lấy số LỚN NHẤT đang có + 1 (không lấp chỗ trống).
    char name[40] = "";
    int next = 0;
    for (int k = 0; k < 1000; ++k) {
        char path[80];
        snprintf(path, sizeof(path), "%s/bblog_%03d.txt", BSP_SD_MOUNT_POINT, k);
        struct stat st;
        if (stat(path, &st) == 0) {
            next = k + 1;  // file tồn tại -> số kế tiếp phải lớn hơn
        }
    }
    if (next > 999) {
        snprintf(name, sizeof(name), "bblog.txt");  // quá 1000 file: dùng tên chung
    } else {
        snprintf(name, sizeof(name), "bblog_%03d.txt", next);
    }
    // saveBufferToSd sẽ thấy thẻ đã mount (INVALID_STATE) -> không unmount; ta tự unmount sau.
    const esp_err_t r = HCCEeprom::saveBufferToSd(name, (const uint8_t *)big, (size_t)n);
    free(big);
    if (we_mounted) bsp_sdcard_unmount();
    if (r == ESP_OK) {
        char b[80];
        snprintf(b, sizeof(b), "Đã lưu %d byte -> /%s", n, name);
        setStatus(b, C_GREEN);
    } else {
        setStatus("Lưu thẻ SD lỗi", C_RED);
    }
}

void updateInvLabel(void)
{
    if (v.inv_lbl) {
        lv_label_set_text(v.inv_lbl, HCCUartBB::invert() ? "ĐẢO: BẬT" : "ĐẢO: TẮT");
    }
}

void onInvert(lv_event_t *)
{
    HCCUartBB::setInvert(!HCCUartBB::invert());
    updateInvLabel();
    if (HCCUartBB::running()) {
        // áp dụng ngay: chạy lại ở cùng baud với cực mới.
        HCCUartBB::stop();
        char err[96] = "";
        if (HCCUartBB::start(BAUDS[s_baud_sel], err, sizeof(err))) {
            setStatus(HCCUartBB::invert() ? "Đảo cực: BẬT, đang đọc" : "Đảo cực: TẮT, đang đọc", C_GREEN);
            setRunLabel(true);
        } else {
            setStatus(err, C_RED);
        }
    } else {
        setStatus(HCCUartBB::invert() ? "Đảo cực: BẬT (bấm BẮT ĐẦU)" : "Đảo cực: TẮT", C_MUTED);
    }
}

void onDetect(lv_event_t *)
{
    const uint32_t raw = HCCUartBB::detectBaud();
    if (raw == 0) {
        setStatus("Không dò được baud (không đủ tín hiệu - kiểm dây/nguồn main)", C_RED);
        setRunLabel(false);
        return;
    }
    // Snap về baud chuẩn gần nhất trong danh sách (theo tỉ lệ).
    int best = 0;
    double bestr = 1e9;
    for (int i = 0; i < NBAUD; ++i) {
        const double b = (double)BAUDS[i];
        const double r = raw > b ? raw / b : b / raw;
        if (r < bestr) {
            bestr = r;
            best = i;
        }
    }
    s_baud_sel = best;
    if (v.baud_dd) {
        lv_dropdown_set_selected(v.baud_dd, best);
    }
    char err[96] = "";
    if (HCCUartBB::start(BAUDS[best], err, sizeof(err))) {
        char msg[96];
        snprintf(msg, sizeof(msg), "Dò ~%u -> %u baud, đang đọc", (unsigned)raw, (unsigned)BAUDS[best]);
        setStatus(msg, C_GREEN);
        setRunLabel(true);
    } else {
        setStatus(err, C_RED);
    }
}

void doBack(void *)
{
    s_back_pending = false;
    if (s_back_cb == nullptr) {
        return;
    }
    lv_event_t ev = {};
    ev.user_data = s_back_user;
    s_back_cb(&ev);
}

void onBack(lv_event_t *)
{
    if (s_back_pending) {
        return;
    }
    s_back_pending = true;
    lv_indev_t *in = lv_indev_get_act();
    if (in) {
        lv_indev_wait_release(in);
    }
    lv_async_call(doBack, nullptr);
}

void onRootDeleted(lv_event_t *)
{
    HCCUartBB::stop();  // trả chân cho RFFE, xoá driver UART
    if (v.timer) {
        lv_timer_del(v.timer);
    }
    free(v.buf);
    v = View();
}

}  // namespace

void show(lv_obj_t *screen, lv_event_cb_t back_cb, void *back_user)
{
    loadIbootVerifiedDb();
    if (v.root) {
        lv_obj_del(v.root);
    }
    s_back_cb = back_cb;
    s_back_user = back_user;
    s_back_pending = false;

    lv_obj_set_style_bg_color(screen, C_BG, 0);
    lv_obj_t *root = lv_obj_create(screen);
    v.root = root;
    v.baud_sel = s_baud_sel;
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
    const int M = 24;
    const int CW = W - 2 * M;

    v.buf = (char *)malloc(kBufSize);

    lv_obj_t *t = label(root, "AP BB UART DEBUG", &lv_font_be_vietnam_28, C_TEXT);
    lv_obj_set_pos(t, M, 10);

    char sub[220];
    snprintf(sub, sizeof(sub),
             "(TXD, FROM_BB) -> SDATA (GPIO%d, RX nhận log).  (RXD, TO_BB) -> SCLK (GPIO2, TX).  1,8V + GND chung.",
             HCCUartBB::rxPin());
    lv_obj_t *lp = label(root, sub, &lv_font_be_vietnam_14, C_MUTED);
    lv_obj_set_pos(lp, M, 50);

    // Hàng điều khiển.
    const int cy = 84, ch = 46;
    v.baud_dd = lv_dropdown_create(root);
    static char opts[160];
    int m = 0;
    for (int i = 0; i < NBAUD; ++i) {
        m += snprintf(opts + m, sizeof(opts) - m, "%s%u", i ? "\n" : "", (unsigned)BAUDS[i]);
    }
    lv_dropdown_set_options(v.baud_dd, opts);
    lv_dropdown_set_selected(v.baud_dd, s_baud_sel);
    lv_obj_set_size(v.baud_dd, 170, ch);
    lv_obj_set_pos(v.baud_dd, M, cy);
    lv_obj_set_style_text_font(v.baud_dd, &lv_font_be_vietnam_18, 0);
    lv_obj_set_style_bg_color(v.baud_dd, C_BTN, 0);
    lv_obj_set_style_text_color(v.baud_dd, C_TEXT, 0);
    lv_obj_set_style_border_width(v.baud_dd, 0, 0);
    lv_obj_add_event_cb(v.baud_dd, onBaud, LV_EVENT_VALUE_CHANGED, nullptr);

    const int run_x = M + 170 + 14;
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

    // Khung log (cuộn được).
    const int ly = cy + ch + 14;
    const int lh = (H - 78) - ly;
    v.logbox = lv_obj_create(root);
    lv_obj_remove_style_all(v.logbox);
    lv_obj_set_pos(v.logbox, M, ly);
    lv_obj_set_size(v.logbox, CW, lh);
    lv_obj_set_style_bg_color(v.logbox, C_PANEL, 0);
    lv_obj_set_style_bg_opa(v.logbox, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(v.logbox, 10, 0);
    lv_obj_set_style_pad_all(v.logbox, 10, 0);
    lv_obj_set_scroll_dir(v.logbox, LV_DIR_VER);
    v.logtxt = label(v.logbox, "(chưa có dữ liệu)", &lv_font_be_vietnam_16, C_CYAN);
    lv_obj_set_width(v.logtxt, CW - 20);
    lv_label_set_long_mode(v.logtxt, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(v.logtxt, 0, 0);

    // Hàng nút dưới (6 nút).
    const int fy = H - 64, fh = 48, gap = 10;
    int bx = M;
    lv_obj_t *back = button(root, "BACK", 100, fh, C_BTN, onBack);
    lv_obj_set_pos(back, bx, fy);
    bx += 100 + gap;
    lv_obj_t *det = button(root, "DÒ BAUD", 130, fh, lv_color_hex(0xF0A04B), onDetect);
    lv_obj_set_pos(det, bx, fy);
    bx += 130 + gap;
    lv_obj_t *inv = button(root, "ĐẢO: TẮT", 140, fh, lv_color_hex(0x2A6A8A), onInvert);
    lv_obj_set_pos(inv, bx, fy);
    v.inv_lbl = lv_obj_get_child(inv, 0);
    updateInvLabel();
    bx += 140 + gap;
    lv_obj_t *clr = button(root, "XOÁ", 100, fh, lv_color_hex(0x7A4FD8), onClear);
    lv_obj_set_pos(clr, bx, fy);
    bx += 100 + gap;
    lv_obj_t *sav = button(root, "LƯU SD", 130, fh, lv_color_hex(0x1E7A5A), onSave);
    lv_obj_set_pos(sav, bx, fy);
    bx += 130 + gap;
    lv_obj_t *anl = button(root, "PHÂN TÍCH", 150, fh, lv_color_hex(0x1FA36B), onAnalyze);
    lv_obj_set_pos(anl, bx, fy);

    v.seen = HCCUartBB::serial() - 1;  // ép vẽ lần đầu
    v.timer = lv_timer_create(onTimer, 200, nullptr);
    refreshLog();
    if (HCCUartBB::running()) {
        setRunLabel(true);
    }
}

}  // namespace HCCUartBBView
