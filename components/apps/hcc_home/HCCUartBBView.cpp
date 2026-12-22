#include "HCCUartBBView.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "HCCEeprom.hpp"   // saveBufferToSd (lưu log ra thẻ SD)
#include "HCCLayout.hpp"
#include "HCCUartBB.hpp"
#include "bsp/esp32_p4_wifi6_touch_lcd_7b.h"  // BSP_SD_MOUNT_POINT

namespace HCCUartBBView {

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

// Baud phổ biến cho log baseband; 115200 mặc định. (Nút DÒ BAUD snap về danh sách này.)
const uint32_t BAUDS[] = {115200, 9600,    19200,   38400,   57600,   230400, 460800,
                          921600, 1000000, 1152000, 1500000, 2000000, 3000000};
constexpr int NBAUD = sizeof(BAUDS) / sizeof(BAUDS[0]);
constexpr int kTailText = 4096;  // số ký tự cuối hiển thị (chế độ TEXT)
constexpr int kHexBytes = 1024;  // số byte cuối hiển thị (chế độ HEX)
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
    lv_obj_t *hex_lbl = nullptr;
    lv_obj_t *diag_dialog = nullptr;  // popup kết quả PHÂN TÍCH
    lv_timer_t *timer = nullptr;
    char *buf = nullptr;  // bộ đệm dựng text hiển thị
    uint32_t seen = 0;
    int baud_sel = 0;
};

View v;
int s_baud_sel = 0;  // nhớ giữa các lần mở
bool s_hex = false;   // chế độ xem HEX (byte thô) thay vì TEXT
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

// Đọc phần log mới nhất, hiện lên (TEXT hoặc HEX) và cuộn xuống đáy.
void refreshLog(void)
{
    if (v.logtxt == nullptr || v.buf == nullptr) {
        return;
    }
    int w = 0;
    if (s_hex) {
        // Chế độ HEX: 16 byte/dòng, byte thô -> dễ thấy khung/mẫu lặp (phân biệt tín hiệu thật với nhiễu).
        static uint8_t raw[kHexBytes];
        const int n = HCCUartBB::readTail((char *)raw, kHexBytes);
        for (int i = 0; i < n && w < kBufSize - 8; ++i) {
            w += snprintf(v.buf + w, kBufSize - w, "%02X ", raw[i]);
            if ((i & 15) == 15) {
                v.buf[w++] = '\n';
            } else if ((i & 7) == 7) {
                v.buf[w++] = ' ';  // cách giữa cho dễ nhìn
            }
        }
    } else {
        // Chế độ TEXT: lọc ký tự in được.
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

void onSend(lv_event_t *)
{
    if (!HCCUartBB::running()) {
        setStatus("Bấm BẮT ĐẦU trước khi gửi", C_WARN);
        return;
    }
    int w = HCCUartBB::sendText("\r");  // gửi Enter (CR) vào AP_UART_RXD
    setStatus(w > 0 ? "Đã gửi Enter (CR) -> RXD" : "Gửi thất bại", w > 0 ? C_GREEN : C_RED);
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

void analyzeLog(const char *log, char *out, int cap, bool truncated)
{
    int n = 0;
    if (!log || !log[0]) {
        snprintf(out, cap, "Chưa có log để phân tích.\nBấm BẮT ĐẦU rồi bật nguồn main để bắt log boot.");
        return;
    }

    const bool hasSbl1 = strstr(log, "SBL1, Start") != nullptr;
    const int boots = countOcc(log, "SBL1, Start");
    const bool pmicOk = strstr(log, "PON success") != nullptr;
    const bool ufsOk = strstr(log, "UFS INQUIRY ID") != nullptr;
    const bool sblEnd = strstr(log, "SBL1, End") != nullptr;
    const bool ddrAbort = strstr(log, "DDR_ABORT") || strstr(log, "ddr_external_api") ||
                          strstr(log, "Error code 84");
    const bool ddrOk = strstr(log, "do_ddr_training") || strstr(log, "DDR Training Restore") ||
                       strstr(log, "ddr_init = 1");
    const bool ufsErr = strstr(log, "UFS") && (strstr(log, "UFS Fail") || strstr(log, "UFS error") ||
                                               strstr(log, "UFS Error") || strstr(log, "ufs_error"));
    const bool authFail = strstr(log, "authentication failed") || strstr(log, "Auth Failed") ||
                          strstr(log, "AUTH FAIL") || strstr(log, "image_verify fail");
    const bool blockUart = strstr(log, "Block Uart log") || strstr(log, "User Binary");

    char fld[64];

    // ---- Log BASEBAND Qualcomm (iPhone 15 Pro Max "Olympic"/X70, hoặc modem Qualcomm khác) ----
    // Modem flashless boot qua PCIe + giao thức Sahara (AP nạp firmware cho modem). Tách S/B/D.
    const bool isBaseband = strstr(log, "Olympic") || strstr(log, "Sahara:") ||
                            strstr(log, "Q6_BOOT") || strstr(log, "BBCFG") ||
                            strstr(log, "Boot Interface: PCIe");
    if (isBaseband) {
        const bool olympic = strstr(log, "Olympic") != nullptr;
        const bool saharaSent = strstr(log, "Sahara: Hello pkt sent") != nullptr;
        const bool saharaResp = strstr(log, "Hello Response Received") != nullptr;
        const bool hdr = strstr(log, "QC_IMAGE_VERSION") || strstr(log, "Format: Log Type");
        const bool cut = truncated || !hdr;  // log bị cắt (vượt buffer / thiếu phần đầu)
        const BlockStat q6 = blockStat(log, "Q6_BOOT");
        char line[128], sz[24];

        n += snprintf(out + n, cap - n, "===== BASEBAND: %s =====\n",
                      olympic ? "iPhone 15 Pro Max (Qualcomm X70 Olympic)" : "Modem Qualcomm");

        if (cut) {
            n += snprintf(out + n, cap - n,
                          "[!] LOG BI CAT (vuot buffer 16384B hoac thieu dau log)\n"
                          "-> Chi phan tich phan CUOI. Khoi 'khong thay' co the do bi cat, KHONG ket luan la "
                          "loi IC. Bat lai tu luc bat nguon de co tron log.\n\n");
        }

        // ---- Kết luận chính (ưu tiên lỗi thật; log cắt thì không kết luận thiếu = lỗi) ----
        if (ddrAbort) {
            n += snprintf(out + n, cap - n, "[LOI] RAM modem (DDR)\n");
            if (copyLineWith(log, "DDR_ABORT", line, sizeof(line)) && line[0])
                n += snprintf(out + n, cap - n, "  goc: %s\n", line);
            n += snprintf(out + n, cap - n, "-> DDR baseband loi khi train. Kiem nguon RAM modem / lam lai chan.\n");
        } else if (authFail) {
            n += snprintf(out + n, cap - n, "[LOI] Xac thuc firmware modem (Auth)\n");
            if (copyLineWith(log, "fail", line, sizeof(line)) && line[0])
                n += snprintf(out + n, cap - n, "  goc: %s\n", line);
            n += snprintf(out + n, cap - n, "-> Image khong qua chu ky: firmware modem hong/sai -> nap lai baseband.\n");
        } else if (saharaSent && !saharaResp) {
            n += snprintf(out + n, cap - n, "[LOI] Link PCIe AP<->modem (Sahara)\n");
            n += snprintf(out + n, cap - n,
                          "-> Modem gui 'Sahara Hello' nhung KHONG co phan hoi: AP khong nap duoc firmware. "
                          "Kiem duong PCIe modem, nguon modem, dau noi B2B. (Hay gap: mat song/no service.)\n");
        } else if (!sblEnd) {
            if (cut) {
                n += snprintf(out + n, cap - n, "[?] Chua thay 'SBL1 End' - nhung LOG BI CAT nen chua ket luan.\n");
            } else {
                n += snprintf(out + n, cap - n, "[LOI] Modem dung giua chung (chua toi SBL1 End)\n");
                n += snprintf(out + n, cap - n, "-> Xem bang KHOI ben duoi: khoi cuoi 'nap' la diem dung -> khoanh tang do.\n");
            }
        } else {
            n += snprintf(out + n, cap - n, "[OK] SBL1 HOAN TAT\n");
            n += snprintf(out + n, cap - n,
                          "-> Chi xac nhan XONG SBL1 (nguon/RAM/PCIe/nap firmware%s dat). "
                          "KHONG khang dinh song tot: song/IMEI phu thuoc tang MPSS runtime + RF/anten sau XBL.\n",
                          q6.loaded ? "+Q6" : "");
        }
        if (boots > 1) {
            n += snprintf(out + n, cap - n,
                          "\n[Lap %d lan] Co the AP re-init modem (binh thuong), hoac modem reset lap.\n", boots);
        }

        // ---- Phân tích từng khối: trạng thái / kích thước / thời gian ----
        n += snprintf(out + n, cap - n, "\n----- KHOI (trang thai / size / thoi gian) -----\n");
        n += snprintf(out + n, cap - n, "PCIe/Sahara: %s\n",
                      saharaResp ? "OK (AP nap duoc)" : (saharaSent ? "LOI (gui, khong phan hoi)" : "chua thay"));
        {
            long t = lineLeadNum(log, "SBL1, Delta");
            if (sblEnd && t > 0)
                n += snprintf(out + n, cap - n, "SBL1       : Start..End, %.2fs\n", t / 1000000.0);
            else
                n += snprintf(out + n, cap - n, "SBL1       : %s\n", hasSbl1 ? "Start (chua End)" : "chua thay");
        }
        if (copyAfter(log, "PMIC A:", '\0', fld, sizeof(fld)) && fld[0]) {
            char pon[32] = "", spmi[24] = "";
            copyAfter(log, "PM: PON by ", '\0', pon, sizeof(pon));
            copyAfter(log, "Device Init # SPMI Transn: ", '\0', spmi, sizeof(spmi));
            n += snprintf(out + n, cap - n, "PMIC/SPMI  : A:%s  PON=%s  SPMI=%s\n", fld, pon[0] ? pon : "?", spmi[0] ? spmi : "?");
        } else {
            n += snprintf(out + n, cap - n, "PMIC/SPMI  : chua thay\n");
        }
        if (ddrAbort) {
            n += snprintf(out + n, cap - n, "DDR modem  : LOI (DDR_ABORT)\n");
        } else if (copyAfter(log, "Rank 0 size = ", ',', fld, sizeof(fld)) && fld[0]) {
            char tr[24] = "";
            copyAfter(log, "Frequency = ", '\0', tr, sizeof(tr));
            n += snprintf(out + n, cap - n, "DDR modem  : Rank0 %s  train %s\n", fld, tr[0] ? tr : "?");
        } else {
            n += snprintf(out + n, cap - n, "DDR modem  : chua thay\n");
        }
        // Các khối image chính
        static const struct {
            const char *key;
            const char *label;
        } kRows[] = {
            {"AOP_BOOT", "AOP"},         {"QSEE_BOOT", "QSEE(TZ)"}, {"QHEE_BOOT", "QHEE"},
            {"EFS1_BOOT", "EFS(IMEI/NV)"}, {"RFCAL", "RFCAL(cal RF)"}, {"BBCFG", "BBCFG(bang tan)"},
            {"RFPAC", "RFPAC"},          {"Q6_BOOT", "Q6(DSP)"},    {"APPS_BOOT", "APPS"},
        };
        for (const auto &r : kRows) {
            BlockStat b = blockStat(log, r.key);
            if (b.loaded) {
                fmtSize(b.size, sz, sizeof(sz));
                if (b.time_us > 0)
                    n += snprintf(out + n, cap - n, "%s: nap %s (%ldms)\n", r.label, sz, b.time_us / 1000);
                else
                    n += snprintf(out + n, cap - n, "%s: nap %s\n", r.label, sz);
            } else if (b.started) {
                n += snprintf(out + n, cap - n, "%s: BAT DAU nhung CHUA xong %s\n", r.label, cut ? "(log cat?)" : "<-DUNG O DAY");
            } else {
                n += snprintf(out + n, cap - n, "%s: khong thay%s\n", r.label, cut ? " (co the do log cat)" : "");
            }
        }

        // ---- Thông tin nhận dạng ----
        n += snprintf(out + n, cap - n, "\n----- THONG TIN -----\n");
        if (copyEqValue(log, "Serial Number", fld, sizeof(fld)) && fld[0])
            n += snprintf(out + n, cap - n, "Serial chip: %s\n", fld);
        if (copyAfter(log, "SBL1 BUILD @ ", '\0', fld, sizeof(fld)) && fld[0])
            n += snprintf(out + n, cap - n, "FW build   : %s\n", fld);
        if (copyAfter(log, "QC_IMAGE_VERSION_STRING=", '\0', fld, sizeof(fld)) && fld[0])
            n += snprintf(out + n, cap - n, "FW ver     : %s\n", fld);
        if (copyAfter(log, "Manufacturer ID = ", ',', fld, sizeof(fld)) && fld[0])
            n += snprintf(out + n, cap - n, "RAM vendor : MID %s (1=Samsung,6=SKHynix,ff=Micron)\n", fld);

        // ---- Gợi ý kiểm tra theo khối lỗi (không kết luận khi log cắt) ----
        n += snprintf(out + n, cap - n, "\n----- GOI Y -----\n");
        if (ddrAbort) {
            n += snprintf(out + n, cap - n, "RAM modem loi: lam lai chan/dong lai PoP vung RAM modem.\n");
        } else if (saharaSent && !saharaResp) {
            n += snprintf(out + n, cap - n, "Link PCIe: do duong PCIe modem, tu dien, nguon modem, dau noi B2B.\n");
        } else if (!q6.loaded && !cut) {
            n += snprintf(out + n, cap - n, "Q6(DSP) chua nap: soi nguon modem + buoc truoc Q6 (ACDB/BBCFG).\n");
        } else if (!blockStat(log, "RFCAL").loaded && !cut) {
            n += snprintf(out + n, cap - n, "RFCAL thieu: cal RF loi -> song yeu. Kiem EFS/RFCAL, QXDM doc QCN.\n");
        } else if (sblEnd) {
            n += snprintf(out + n, cap - n, "XBL du. Neu mat song/IMEI: soi tang MPSS/RF/anten hoac dung QXDM (USB diag).\n");
        } else if (cut) {
            n += snprintf(out + n, cap - n, "Log bi cat: bat lai tron log truoc khi ket luan.\n");
        }
        return;
    }

    // ---- Log AP (Qualcomm Waipio / Samsung... ) ----
    n += snprintf(out + n, cap - n, "===== CHẨN ĐOÁN (AP) =====\n");
    if (truncated) {
        n += snprintf(out + n, cap - n,
                      "[!] Log có thể bị cắt (vượt buffer 16384B) - chỉ phân tích phần cuối.\n\n");
    }
    if (ddrAbort) {
        n += snprintf(out + n, cap - n, "[LỖI] RAM / DDR\n");
        if (copyAfter(log, "CHANNEL=", ',', fld, sizeof(fld)) && fld[0]) {
            n += snprintf(out + n, cap - n, "Bootloader abort khi train RAM, kênh %s.\n", fld);
        } else {
            n += snprintf(out + n, cap - n, "Bootloader abort khi train RAM (DDR_ABORT / Error code 84).\n");
        }
        n += snprintf(out + n, cap - n,
                      "-> LPDDR5 lỗi 1 kênh. RAM là gói PoP trên CPU: làm lại chân/đóng lại PoP CPU-RAM, "
                      "hoặc thay RAM (PoP)/CPU. Nguồn-PMIC-UFS phía trên đều đã qua.\n");
    } else if (ufsErr || (pmicOk && hasSbl1 && !ufsOk && strstr(log, "CDT"))) {
        n += snprintf(out + n, cap - n, "[LỖI] Ổ nhớ UFS\n");
        n += snprintf(out + n, cap - n,
                      "-> Không nhận/ lỗi UFS (không thấy 'UFS INQUIRY ID'). Kiểm tra UFS: chân, nguồn "
                      "VCC/VCCQ, hoặc thay UFS. PMIC đã lên.\n");
    } else if (authFail) {
        n += snprintf(out + n, cap - n, "[LỖI] Xác thực firmware (Auth)\n");
        n += snprintf(out + n, cap - n,
                      "-> Image không qua xác thực chữ ký. Firmware hỏng/sai bản -> nạp lại ROM đúng model "
                      "(Odin). Phần cứng tải được image nên nhiều khả năng lỗi phần mềm.\n");
    } else if (!hasSbl1) {
        n += snprintf(out + n, cap - n, "[LỖI] Nguồn / PMIC / CPU (rất sớm)\n");
        n += snprintf(out + n, cap - n,
                      "-> Chưa tới 'SBL1, Start'. Chết ở PBL/nguồn chính: kiểm tra nguồn cấp, PMIC, "
                      "dao động, chân CPU.\n");
    } else if (blockUart) {
        n += snprintf(out + n, cap - n, "[OK tới UEFI] Phần cứng cơ bản tốt\n");
        n += snprintf(out + n, cap - n,
                      "-> Qua hết bootloader thấp tới UEFI; log sau bị chặn do bản USER (retail) - BÌNH THƯỜNG. "
                      "Nguồn/PMIC/RAM/UFS đều đạt. Lỗi (nếu có) nằm ở tầng phần mềm/kernel sau này.\n");
    } else if (sblEnd) {
        n += snprintf(out + n, cap - n, "[OK] Qua trọn tầng SBL/bootloader thấp\n");
        n += snprintf(out + n, cap - n, "-> Không thấy lỗi phần cứng trong khúc này.\n");
    } else {
        n += snprintf(out + n, cap - n, "[?] Chưa đủ dữ liệu kết luận\n");
        n += snprintf(out + n, cap - n,
                      "-> Log dừng giữa chừng, chưa khớp mẫu lỗi đã biết. Bắt lại từ lúc bật nguồn, hoặc "
                      "LƯU SD gửi để xem kỹ.\n");
    }

    if (boots > 1) {
        n += snprintf(out + n, cap - n, "\n[Bootloop] Máy khởi động lại lặp %d lần (treo/reset liên tục).\n", boots);
    }

    // Tóm tắt từng tầng
    n += snprintf(out + n, cap - n, "\n----- CÁC TẦNG -----\n");
    n += snprintf(out + n, cap - n, "PBL/SBL1 : %s\n", hasSbl1 ? "qua" : "CHƯA tới");
    n += snprintf(out + n, cap - n, "PMIC/nguồn: %s\n", pmicOk ? "OK (PON success)" : "chưa thấy");
    if (ufsOk && copyAfter(log, "UFS INQUIRY ID: ", '\0', fld, sizeof(fld)) && fld[0]) {
        n += snprintf(out + n, cap - n, "UFS/ổ nhớ : OK - %s\n", fld);
    } else {
        n += snprintf(out + n, cap - n, "UFS/ổ nhớ : %s\n", ufsOk ? "OK" : "chưa thấy");
    }
    n += snprintf(out + n, cap - n, "DDR/RAM   : %s\n",
                  ddrAbort ? "LỖI" : (ddrOk || sblEnd || blockUart ? "OK" : "chưa rõ"));
    n += snprintf(out + n, cap - n, "SBL1 End  : %s\n", sblEnd ? "qua" : "chưa");
    n += snprintf(out + n, cap - n, "UEFI      : %s\n",
                  blockUart ? "tới UEFI (log chặn - bản retail)" : "chưa tới/không rõ");
}

void onCloseDiag(lv_event_t *)
{
    if (v.diag_dialog) {
        lv_obj_del(v.diag_dialog);
        v.diag_dialog = nullptr;
    }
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
    lv_obj_set_size(panel, 820, 460);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, C_PANEL, 0);
    lv_obj_set_style_border_color(panel, C_CYAN, 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_set_style_pad_all(panel, 16, 0);
    lv_obj_set_scroll_dir(panel, LV_DIR_VER);

    lv_obj_t *title = label(panel, "PHÂN TÍCH LOG", &lv_font_be_vietnam_20, C_CYAN);
    lv_obj_set_pos(title, 0, 0);

    lv_obj_t *body = label(panel, text, &lv_font_be_vietnam_16, C_TEXT);
    lv_obj_set_width(body, 820 - 2 * 16 - 8);
    lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
    lv_obj_set_pos(body, 0, 36);

    lv_obj_t *luu = button(ov, "LƯU CHUẨN", 190, 50, lv_color_hex(0x1E7A5A), onSaveBaseline);
    lv_obj_align(luu, LV_ALIGN_BOTTOM_MID, -270, -8);
    lv_obj_t *so = button(ov, "SO CHUẨN", 180, 50, lv_color_hex(0x2A6A8A), onCompareBaseline);
    lv_obj_align(so, LV_ALIGN_BOTTOM_MID, -60, -8);
    lv_obj_t *close = button(ov, "ĐÓNG", 150, 50, C_BTN, onCloseDiag);
    lv_obj_align(close, LV_ALIGN_BOTTOM_MID, 150, -8);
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
    static char diag[4096];
    analyzeLog(big, diag, sizeof(diag), truncated);
    free(big);
    openDiag(diag);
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
    FILE *f = fopen(path, "r");
    if (!f) {
        free(big);
        char b[128];
        snprintf(b, sizeof(b), "Chưa có chuẩn cho FW này (/%s) - bấm LƯU CHUẨN khi gặp máy OK", name);
        setStatus(b, C_WARN);
        return;
    }
    static char ref[1024];
    size_t rl = fread(ref, 1, sizeof(ref) - 1, f);
    fclose(f);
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
    // Chọn tên file chưa tồn tại: bblog_NNN.txt ở gốc thẻ SD.
    char name[40] = "";
    for (int k = 0; k < 1000; ++k) {
        char path[80];
        snprintf(path, sizeof(path), "%s/bblog_%03d.txt", BSP_SD_MOUNT_POINT, k);
        struct stat st;
        if (stat(path, &st) != 0) {
            snprintf(name, sizeof(name), "bblog_%03d.txt", k);
            break;
        }
    }
    if (name[0] == '\0') {
        snprintf(name, sizeof(name), "bblog.txt");
    }
    const esp_err_t r = HCCEeprom::saveBufferToSd(name, (const uint8_t *)big, (size_t)n);
    free(big);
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

void updateHexLabel(void)
{
    if (v.hex_lbl) {
        lv_label_set_text(v.hex_lbl, s_hex ? "HEX" : "TEXT");
    }
}

void onHex(lv_event_t *)
{
    s_hex = !s_hex;
    updateHexLabel();
    refreshLog();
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

    lv_obj_t *t = label(root, "UART ANALYZE", &lv_font_be_vietnam_28, C_TEXT);
    lv_obj_set_pos(t, M, 10);

    char sub[200];
    snprintf(sub, sizeof(sub),
             "TXD->SDATA GPIO%d (nhận). RXD->SCLK GPIO2 (gửi, nút GỬI CR). Qua shifter 1,8V + GND chung.",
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

    // Hàng nút dưới (8 nút - thu gọn cho vừa bề ngang).
    const int fy = H - 64, fh = 48, gap = 8;
    int bx = M;
    lv_obj_t *back = button(root, "BACK", 92, fh, C_BTN, onBack);
    lv_obj_set_pos(back, bx, fy);
    bx += 92 + gap;
    lv_obj_t *det = button(root, "DÒ BAUD", 118, fh, lv_color_hex(0xF0A04B), onDetect);
    lv_obj_set_pos(det, bx, fy);
    bx += 118 + gap;
    lv_obj_t *inv = button(root, "ĐẢO: TẮT", 126, fh, lv_color_hex(0x2A6A8A), onInvert);
    lv_obj_set_pos(inv, bx, fy);
    v.inv_lbl = lv_obj_get_child(inv, 0);
    updateInvLabel();
    bx += 126 + gap;
    lv_obj_t *hx = button(root, "TEXT", 92, fh, lv_color_hex(0x2A6A8A), onHex);
    lv_obj_set_pos(hx, bx, fy);
    v.hex_lbl = lv_obj_get_child(hx, 0);
    updateHexLabel();
    bx += 92 + gap;
    lv_obj_t *clr = button(root, "XOÁ", 86, fh, lv_color_hex(0x7A4FD8), onClear);
    lv_obj_set_pos(clr, bx, fy);
    bx += 86 + gap;
    lv_obj_t *sav = button(root, "LƯU SD", 118, fh, lv_color_hex(0x1E7A5A), onSave);
    lv_obj_set_pos(sav, bx, fy);
    bx += 118 + gap;
    lv_obj_t *snd = button(root, "GỬI CR", 100, fh, lv_color_hex(0x2A6A8A), onSend);
    lv_obj_set_pos(snd, bx, fy);
    bx += 100 + gap;
    lv_obj_t *anl = button(root, "PHÂN TÍCH", 132, fh, lv_color_hex(0x1FA36B), onAnalyze);
    lv_obj_set_pos(anl, bx, fy);

    v.seen = HCCUartBB::serial() - 1;  // ép vẽ lần đầu
    v.timer = lv_timer_create(onTimer, 200, nullptr);
    refreshLog();
    if (HCCUartBB::running()) {
        setRunLabel(true);
    }
}

}  // namespace HCCUartBBView
