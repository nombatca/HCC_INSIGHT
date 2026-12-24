#include "HCCHome.hpp"
#include "hcc_cores.h"
#include "HCCUsbDisk.hpp"
#include "HCCSdFiles.hpp"
#include "HCCSdFilesView.hpp"
#include "HCCBackupSdSelfTest.hpp"
#include "setting/hcc_clock.h"
#include "bsp/esp32_p4_wifi6_touch_lcd_7b.h"
#include "driver/i2c_master.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <string>
#include <algorithm>
#include "HCCPanicStorage.hpp"
#include "HCCPanicParser.hpp"
#include "HCCPanicKB.hpp"
#include "HCCPanicAI.hpp"
#include "HCCPanicServer.hpp"
#include "HCCPanicKBStore.hpp"
#include "HCCPanicKBView.hpp"

// HCCMemory.cpp: operator new dùng PSRAM cho khối lớn; in RAM còn trống.
void hccMemoryReport(const char *where);
#include "HCCViText.hpp"
#include "HCCRffeView.hpp"
#include "HCCI2CScopeView.hpp"
#include "HCCI2CMonitorView.hpp"
#include "HCCI2CMonitor.hpp"
#include "HCCSpmiMonitor.hpp"
#include "HCCI2CRegView.hpp"
#include "HCCI2CMapView.hpp"
#include "HCCLogicView.hpp"
#include "HCCSpmiView.hpp"
#include "HCCEepromView.hpp"
#include "HCCUartBBView.hpp"
#include "HCCSpiNorView.hpp"
#include "HCCI2CBB.hpp"
LV_IMG_DECLARE(img_app_hcc_insight);
LV_IMG_DECLARE(img_hcc_insight_bg);
// Icon menu tu ve (cyan line-art) cho tung chuc nang
LV_IMG_DECLARE(icon_i2c);
LV_IMG_DECLARE(icon_rffe);
LV_IMG_DECLARE(icon_usb);
LV_IMG_DECLARE(icon_eeprom);
LV_IMG_DECLARE(icon_baseband);
LV_IMG_DECLARE(icon_panic);
LV_IMG_DECLARE(icon_spmi);
LV_IMG_DECLARE(icon_usbdisk);
LV_IMG_DECLARE(icon_logic);

/* ===== Bảng màu HCC INSIGHT ===== */
#define HCC_BG          0x020B16  // nền Dark Navy
#define HCC_CARD_BG     0x06243A  // nền ô chức năng (xanh đen)
#define HCC_STATUS_BG   0x092B42  // nền thanh trạng thái
#define HCC_CYAN        0x00E5F5  // viền / nhấn
#define HCC_BLUE        0x00BFFF
#define HCC_BLUE_DARK   0x005C89  // ô khi nhấn
#define HCC_ICON        0x47EFFF  // icon Cyan sáng
#define HCC_TEXT        0xFFFFFF  // tên chức năng (trắng)
#define HCC_TEXT_SUB    0xB8D4E4
#define HCC_READY       0x27F56B  // trạng thái Ready
#define HCC_WARNING     0xFFD447

// Lockdown ProductType -> marketing name. Unknown identifiers are shown as the raw code.
static const struct {
    const char *product_type;
    const char *name;
} kIPhoneModelNames[] = {
    {"iPhone8,1", "iPhone 6s"},           {"iPhone8,2", "iPhone 6s Plus"},
    {"iPhone8,4", "iPhone SE"},           {"iPhone9,1", "iPhone 7"},
    {"iPhone9,3", "iPhone 7"},            {"iPhone9,2", "iPhone 7 Plus"},
    {"iPhone9,4", "iPhone 7 Plus"},       {"iPhone10,1", "iPhone 8"},
    {"iPhone10,4", "iPhone 8"},           {"iPhone10,2", "iPhone 8 Plus"},
    {"iPhone10,5", "iPhone 8 Plus"},      {"iPhone10,3", "iPhone X"},
    {"iPhone10,6", "iPhone X"},           {"iPhone11,2", "iPhone XS"},
    {"iPhone11,4", "iPhone XS Max"},      {"iPhone11,6", "iPhone XS Max"},
    {"iPhone11,8", "iPhone XR"},          {"iPhone12,1", "iPhone 11"},
    {"iPhone12,3", "iPhone 11 Pro"},      {"iPhone12,5", "iPhone 11 Pro Max"},
    {"iPhone12,8", "iPhone SE (2nd gen)"}, {"iPhone13,1", "iPhone 12 mini"},
    {"iPhone13,2", "iPhone 12"},          {"iPhone13,3", "iPhone 12 Pro"},
    {"iPhone13,4", "iPhone 12 Pro Max"},  {"iPhone14,4", "iPhone 13 mini"},
    {"iPhone14,5", "iPhone 13"},          {"iPhone14,2", "iPhone 13 Pro"},
    {"iPhone14,3", "iPhone 13 Pro Max"},  {"iPhone14,6", "iPhone SE (3rd gen)"},
    {"iPhone14,7", "iPhone 14"},          {"iPhone14,8", "iPhone 14 Plus"},
    {"iPhone15,2", "iPhone 14 Pro"},      {"iPhone15,3", "iPhone 14 Pro Max"},
    {"iPhone15,4", "iPhone 15"},          {"iPhone15,5", "iPhone 15 Plus"},
    {"iPhone16,1", "iPhone 15 Pro"},      {"iPhone16,2", "iPhone 15 Pro Max"},
    {"iPhone17,3", "iPhone 16"},          {"iPhone17,4", "iPhone 16 Plus"},
    {"iPhone17,1", "iPhone 16 Pro"},      {"iPhone17,2", "iPhone 16 Pro Max"},
    {"iPhone17,5", "iPhone 16e"},         {"iPhone18,3", "iPhone 17"},
    {"iPhone18,4", "iPhone Air"},         {"iPhone18,1", "iPhone 17 Pro"},
    {"iPhone18,2", "iPhone 17 Pro Max"},  {"iPhone18,5", "iPhone 17e"},
};

// Lockdown ProductType -> ten thuong mai iPad / iPod. Ma khong co trong bang
// se hien nguyen ma tho.
static const struct {
    const char *product_type;
    const char *name;
} kIPadModelNames[] = {
    // iPad (so thu tu the he)
    {"iPad6,11", "iPad (5th gen)"},        {"iPad6,12", "iPad (5th gen)"},
    {"iPad7,5", "iPad (6th gen)"},         {"iPad7,6", "iPad (6th gen)"},
    {"iPad7,11", "iPad (7th gen)"},        {"iPad7,12", "iPad (7th gen)"},
    {"iPad11,6", "iPad (8th gen)"},        {"iPad11,7", "iPad (8th gen)"},
    {"iPad12,1", "iPad (9th gen)"},        {"iPad12,2", "iPad (9th gen)"},
    {"iPad13,18", "iPad (10th gen)"},      {"iPad13,19", "iPad (10th gen)"},
    {"iPad15,7", "iPad (A16)"},            {"iPad15,8", "iPad (A16)"},
    // iPad mini
    {"iPad5,1", "iPad mini 4"},            {"iPad5,2", "iPad mini 4"},
    {"iPad11,1", "iPad mini (5th gen)"},   {"iPad11,2", "iPad mini (5th gen)"},
    {"iPad14,1", "iPad mini (6th gen)"},   {"iPad14,2", "iPad mini (6th gen)"},
    {"iPad16,1", "iPad mini (A17 Pro)"},   {"iPad16,2", "iPad mini (A17 Pro)"},
    // iPad Air
    {"iPad5,3", "iPad Air 2"},             {"iPad5,4", "iPad Air 2"},
    {"iPad11,3", "iPad Air (3rd gen)"},    {"iPad11,4", "iPad Air (3rd gen)"},
    {"iPad13,1", "iPad Air (4th gen)"},    {"iPad13,2", "iPad Air (4th gen)"},
    {"iPad13,16", "iPad Air (5th gen)"},   {"iPad13,17", "iPad Air (5th gen)"},
    {"iPad14,8", "iPad Air 11\" (M2)"},    {"iPad14,9", "iPad Air 11\" (M2)"},
    {"iPad14,10", "iPad Air 13\" (M2)"},   {"iPad14,11", "iPad Air 13\" (M2)"},
    {"iPad15,3", "iPad Air 11\" (M3)"},    {"iPad15,4", "iPad Air 11\" (M3)"},
    {"iPad15,5", "iPad Air 13\" (M3)"},    {"iPad15,6", "iPad Air 13\" (M3)"},
    // iPad Pro
    {"iPad6,3", "iPad Pro 9.7\""},         {"iPad6,4", "iPad Pro 9.7\""},
    {"iPad6,7", "iPad Pro 12.9\""},        {"iPad6,8", "iPad Pro 12.9\""},
    {"iPad7,1", "iPad Pro 12.9\" (2nd gen)"}, {"iPad7,2", "iPad Pro 12.9\" (2nd gen)"},
    {"iPad7,3", "iPad Pro 10.5\""},        {"iPad7,4", "iPad Pro 10.5\""},
    {"iPad8,1", "iPad Pro 11\""},          {"iPad8,2", "iPad Pro 11\""},
    {"iPad8,3", "iPad Pro 11\""},          {"iPad8,4", "iPad Pro 11\""},
    {"iPad8,5", "iPad Pro 12.9\" (3rd gen)"}, {"iPad8,6", "iPad Pro 12.9\" (3rd gen)"},
    {"iPad8,7", "iPad Pro 12.9\" (3rd gen)"}, {"iPad8,8", "iPad Pro 12.9\" (3rd gen)"},
    {"iPad8,9", "iPad Pro 11\" (2nd gen)"}, {"iPad8,10", "iPad Pro 11\" (2nd gen)"},
    {"iPad8,11", "iPad Pro 12.9\" (4th gen)"}, {"iPad8,12", "iPad Pro 12.9\" (4th gen)"},
    {"iPad13,4", "iPad Pro 11\" (M1)"},    {"iPad13,5", "iPad Pro 11\" (M1)"},
    {"iPad13,6", "iPad Pro 11\" (M1)"},    {"iPad13,7", "iPad Pro 11\" (M1)"},
    {"iPad13,8", "iPad Pro 12.9\" (M1)"},  {"iPad13,9", "iPad Pro 12.9\" (M1)"},
    {"iPad13,10", "iPad Pro 12.9\" (M1)"}, {"iPad13,11", "iPad Pro 12.9\" (M1)"},
    {"iPad14,3", "iPad Pro 11\" (M2)"},    {"iPad14,4", "iPad Pro 11\" (M2)"},
    {"iPad14,5", "iPad Pro 12.9\" (M2)"},  {"iPad14,6", "iPad Pro 12.9\" (M2)"},
    {"iPad16,3", "iPad Pro 11\" (M4)"},    {"iPad16,4", "iPad Pro 11\" (M4)"},
    {"iPad16,5", "iPad Pro 13\" (M4)"},    {"iPad16,6", "iPad Pro 13\" (M4)"},
    // iPad doi cu
    {"iPad4,1", "iPad Air"},               {"iPad4,2", "iPad Air"},
    {"iPad4,3", "iPad Air"},               {"iPad4,4", "iPad mini 2"},
    {"iPad4,5", "iPad mini 2"},            {"iPad4,6", "iPad mini 2"},
    {"iPad4,7", "iPad mini 3"},            {"iPad4,8", "iPad mini 3"},
    {"iPad4,9", "iPad mini 3"},
    // iPod touch
    {"iPod7,1", "iPod touch (6th gen)"},   {"iPod9,1", "iPod touch (7th gen)"},
};

static std::string panicMarketingName(const std::string &code);

static const char *iPhoneModelName(const char *product_type)
{
    for (const auto &entry : kIPhoneModelNames) {
        if (strcmp(entry.product_type, product_type) == 0) return entry.name;
    }
    return nullptr;
}

// Tra ten thuong mai cho moi thiet bi Apple (iPhone, iPad, iPod).
static const char *appleModelName(const char *product_type)
{
    if (product_type == nullptr || product_type[0] == '\0') return nullptr;
    const char *name = iPhoneModelName(product_type);
    if (name != nullptr) return name;
    for (const auto &entry : kIPadModelNames) {
        if (strcmp(entry.product_type, product_type) == 0) return entry.name;
    }
    return nullptr;
}

// Thong so camera theo ten thuong mai (du lieu tham khao de sua chua - doi
// camera dung linh kien). iOS khong xuat thong so camera qua USB, nen tra theo
// model. Model moi la uoc luong, co the sua lai bang. "rear" = camera sau,
// "front" = camera truoc.
static const struct {
    const char *name;
    const char *rear;
    const char *front;
} kAppleCameraSpecs[] = {
    // iPhone
    {"iPhone 6s", "12MP", "5MP"},
    {"iPhone 6s Plus", "12MP (OIS)", "5MP"},
    {"iPhone SE", "12MP", "1.2MP"},
    {"iPhone 7", "12MP f/1.8", "7MP"},
    {"iPhone 7 Plus", "12MP rong + 12MP tele 2x", "7MP"},
    {"iPhone 8", "12MP f/1.8", "7MP"},
    {"iPhone 8 Plus", "12MP rong + 12MP tele 2x", "7MP"},
    {"iPhone X", "12MP rong + 12MP tele 2x", "7MP TrueDepth"},
    {"iPhone XS", "12MP rong + 12MP tele 2x", "7MP TrueDepth"},
    {"iPhone XS Max", "12MP rong + 12MP tele 2x", "7MP TrueDepth"},
    {"iPhone XR", "12MP f/1.8", "7MP TrueDepth"},
    {"iPhone 11", "12MP rong + 12MP sieu rong", "12MP TrueDepth"},
    {"iPhone 11 Pro", "12MP x3 (rong+sieu rong+tele 2x)", "12MP TrueDepth"},
    {"iPhone 11 Pro Max", "12MP x3 (rong+sieu rong+tele 2x)", "12MP TrueDepth"},
    {"iPhone SE (2nd gen)", "12MP f/1.8", "7MP"},
    {"iPhone 12 mini", "12MP rong + 12MP sieu rong", "12MP TrueDepth"},
    {"iPhone 12", "12MP rong + 12MP sieu rong", "12MP TrueDepth"},
    {"iPhone 12 Pro", "12MP x3 (rong+SR+tele 2x) + LiDAR", "12MP TrueDepth"},
    {"iPhone 12 Pro Max", "12MP x3 (rong+SR+tele 2.5x) + LiDAR", "12MP TrueDepth"},
    {"iPhone 13 mini", "12MP rong + 12MP sieu rong", "12MP TrueDepth"},
    {"iPhone 13", "12MP rong + 12MP sieu rong", "12MP TrueDepth"},
    {"iPhone 13 Pro", "12MP x3 (rong+SR+tele 3x) + LiDAR", "12MP TrueDepth"},
    {"iPhone 13 Pro Max", "12MP x3 (rong+SR+tele 3x) + LiDAR", "12MP TrueDepth"},
    {"iPhone SE (3rd gen)", "12MP f/1.8", "7MP"},
    {"iPhone 14", "12MP rong + 12MP sieu rong", "12MP TrueDepth AF"},
    {"iPhone 14 Plus", "12MP rong + 12MP sieu rong", "12MP TrueDepth AF"},
    {"iPhone 14 Pro", "48MP chinh + 12MP SR + 12MP tele 3x + LiDAR", "12MP TrueDepth AF"},
    {"iPhone 14 Pro Max", "48MP chinh + 12MP SR + 12MP tele 3x + LiDAR", "12MP TrueDepth AF"},
    {"iPhone 15", "48MP chinh + 12MP sieu rong", "12MP TrueDepth AF"},
    {"iPhone 15 Plus", "48MP chinh + 12MP sieu rong", "12MP TrueDepth AF"},
    {"iPhone 15 Pro", "48MP chinh + 12MP SR + 12MP tele 3x + LiDAR", "12MP TrueDepth AF"},
    {"iPhone 15 Pro Max", "48MP chinh + 12MP SR + 12MP tele 5x + LiDAR", "12MP TrueDepth AF"},
    {"iPhone 16", "48MP Fusion + 12MP sieu rong", "12MP TrueDepth AF"},
    {"iPhone 16 Plus", "48MP Fusion + 12MP sieu rong", "12MP TrueDepth AF"},
    {"iPhone 16 Pro", "48MP + 48MP SR + 12MP tele 5x + LiDAR", "12MP TrueDepth AF"},
    {"iPhone 16 Pro Max", "48MP + 48MP SR + 12MP tele 5x + LiDAR", "12MP TrueDepth AF"},
    {"iPhone 16e", "48MP Fusion", "12MP TrueDepth"},
    {"iPhone 17", "48MP Fusion + 48MP sieu rong", "18MP Center Stage"},
    {"iPhone Air", "48MP Fusion", "18MP Center Stage"},
    {"iPhone 17 Pro", "48MP x3 (chinh+SR+tele) + LiDAR", "18MP Center Stage"},
    {"iPhone 17 Pro Max", "48MP x3 (chinh+SR+tele) + LiDAR", "18MP Center Stage"},
    {"iPhone 17e", "48MP Fusion", "12MP"},
    // iPad (phan lon 12MP; Pro co sieu rong + LiDAR)
    {"iPad Pro 11\" (M1)", "12MP rong + 10MP SR + LiDAR", "12MP Center Stage"},
    {"iPad Pro 12.9\" (M1)", "12MP rong + 10MP SR + LiDAR", "12MP Center Stage"},
    {"iPad Pro 11\" (M2)", "12MP rong + 10MP SR + LiDAR", "12MP Center Stage"},
    {"iPad Pro 12.9\" (M2)", "12MP rong + 10MP SR + LiDAR", "12MP Center Stage"},
    {"iPad Pro 11\" (M4)", "12MP + LiDAR", "12MP Center Stage"},
    {"iPad Pro 13\" (M4)", "12MP + LiDAR", "12MP Center Stage"},
    {"iPad Air 11\" (M2)", "12MP", "12MP Center Stage"},
    {"iPad Air 13\" (M2)", "12MP", "12MP Center Stage"},
    {"iPad Air 11\" (M3)", "12MP", "12MP Center Stage"},
    {"iPad Air 13\" (M3)", "12MP", "12MP Center Stage"},
    {"iPad (10th gen)", "12MP", "12MP Center Stage"},
    {"iPad (A16)", "12MP", "12MP Center Stage"},
    {"iPad mini (6th gen)", "12MP", "12MP Center Stage"},
    {"iPad mini (A17 Pro)", "12MP", "12MP Center Stage"},
};

// Tra camera sau / truoc theo product_type (qua ten thuong mai). nullptr neu khong co.
static void appleCameraSpec(const char *product_type, const char **rear, const char **front)
{
    *rear = nullptr;
    *front = nullptr;
    const char *name = appleModelName(product_type);
    if (name == nullptr) return;
    for (const auto &e : kAppleCameraSpecs) {
        if (strcmp(e.name, name) == 0) {
            *rear = e.rear;
            *front = e.front;
            return;
        }
    }
}

// Sinh trac (Face ID / Touch ID) theo model - de xac dinh dung linh kien khi sua.
// iPhone X tro len (tru SE) dung Face ID; 6s..8 Plus + SE dung Touch ID nut Home.
// iPad Pro dung Face ID; iPad Air (nut nguon) / iPad 10 / mini moi dung Touch ID nut nguon.
static const char *appleBiometric(const char *product_type)
{
    const char *n = appleModelName(product_type);
    if (n == nullptr) return nullptr;
    static const char *const kTouchIdHome[] = {
        "iPhone 6s", "iPhone 6s Plus", "iPhone SE", "iPhone 7", "iPhone 7 Plus",
        "iPhone 8", "iPhone 8 Plus", "iPhone SE (2nd gen)", "iPhone SE (3rd gen)",
    };
    for (const char *t : kTouchIdHome) {
        if (strcmp(n, t) == 0) return "Touch ID (nút Home)";
    }
    static const char *const kTouchIdButton[] = {
        "iPad Air 11\" (M2)", "iPad Air 13\" (M2)", "iPad Air 11\" (M3)", "iPad Air 13\" (M3)",
        "iPad Air (4th gen)", "iPad Air (5th gen)", "iPad (10th gen)", "iPad (A16)",
        "iPad mini (6th gen)", "iPad mini (A17 Pro)",
    };
    for (const char *t : kTouchIdButton) {
        if (strcmp(n, t) == 0) return "Touch ID (nút nguồn)";
    }
    if (strncmp(n, "iPad Pro", 8) == 0) return "Face ID (TrueDepth)";
    if (strncmp(n, "iPhone", 6) == 0) return "Face ID (TrueDepth)";  // con lai: X tro len
    if (strncmp(n, "iPad", 4) == 0 || strncmp(n, "iPod", 4) == 0) return "Touch ID";
    return nullptr;
}

// Dựng _usb_info từ trạng thái transport hiện tại. Gọi khi session sẵn sàng, và gọi lại khi pin
// (GasGauge) tới (bất đồng bộ) để thêm dòng "Pin". An toàn gọi nhiều lần.
void HCCHome::buildUsbInfoRows(HCCHome *app)
{
    const char *product_type = app->_usb_transport.productType();
    const char *model_name = appleModelName(product_type);
    char model[80];
    if (model_name != nullptr) {
        snprintf(model, sizeof(model), "%s (%s)", model_name, product_type);
    } else {
        snprintf(model, sizeof(model), "%s", product_type);
    }
    const char *cam_rear = nullptr;
    const char *cam_front = nullptr;
    appleCameraSpec(product_type, &cam_rear, &cam_front);
    const char *bio = appleBiometric(product_type);

    // Pin (GasGauge): độ chai = FullChargeCapacity / DesignCapacity. "" nếu chưa có -> hiển thị "-".
    char batt[96];
    batt[0] = '\0';
    if (app->_usb_transport.batteryAvailable()) {
        const int cyc = app->_usb_transport.batteryCycleCount();
        const int des = app->_usb_transport.batteryDesignCapacity();
        const int fcc = app->_usb_transport.batteryFullChargeCapacity();
        // Node AppleSmartBattery cho dung lượng thô (DesignCapacity + AppleRawMaxCapacity, đơn vị gauge
        // ~gấp đôi mAh nên KHÔNG in số, chỉ lấy TỈ LỆ): % dung lượng tối đa = fcc/des (THẬT, khớp Cài
        // đặt > Pin). Nếu chỉ có giá trị bị ghim =100 (GasGauge "All" iOS mới) thì fcc<=100 -> bỏ %.
        const bool have_ratio = (des > 0 && fcc > 200);
        int maxcap = have_ratio ? static_cast<int>((static_cast<int64_t>(fcc) * 100) / des) : -1;
        size_t n = 0;
        if (maxcap >= 0) {
            n += snprintf(batt + n, sizeof(batt) - n, "%d%% dung lượng tối đa", maxcap);
        }
        if (cyc >= 0 && n < sizeof(batt)) {
            n += snprintf(batt + n, sizeof(batt) - n, "%s%d lần sạc", n > 0 ? " · " : "", cyc);
        }
    }

    // Bộ nhớ (byte) -> GB thập phân (1 GB = 1e9, giống Apple). Hiện Tổng + Đã dùng (≈ Settings vì
    // cùng tính purgeable là đã dùng). "Còn trống" chính xác như Settings không đọc được qua USB.
    char disk[56];
    disk[0] = '\0';
    const long long disk_total = app->_usb_transport.diskTotalBytes();
    const long long disk_used = app->_usb_transport.diskUsedBytes();
    if (disk_total > 0) {
        const long long tg = (disk_total + 500000000LL) / 1000000000LL;
        if (disk_used >= 0) {
            const long long ug = (disk_used + 500000000LL) / 1000000000LL;
            snprintf(disk, sizeof(disk), "%lldGB · đã dùng %lldGB", tg, ug);
        } else {
            snprintf(disk, sizeof(disk), "%lldGB", tg);
        }
    }

    const struct {
        const char *label;
        const char *value;
    } rows[] = {
        {"Model", model},
        {"SN", app->_usb_transport.serialNumber()},
        {"IMEI", app->_usb_transport.imei()},
        {"Wi-Fi", app->_usb_transport.wifiAddress()},
        {"Bluetooth", app->_usb_transport.bluetoothAddress()},
        {"Baseband", app->_usb_transport.basebandVersion()},
        {"Bộ nhớ", disk},
        {"Camera sau", cam_rear != nullptr ? cam_rear : ""},
        {"Camera trước", cam_front != nullptr ? cam_front : ""},
        {"Face ID/Touch ID", bio != nullptr ? bio : ""},
        {"Pin", batt},
        {"Serial pin", app->_usb_transport.batterySerial()},
    };
    size_t len = 0;
    app->_usb_info[0] = '\0';
    for (const auto &row : rows) {
        if (len >= sizeof(app->_usb_info)) break;
        len += snprintf(app->_usb_info + len, sizeof(app->_usb_info) - len, "%s%s: %s",
                        len == 0 ? "" : "\n", row.label,
                        row.value[0] != '\0' ? row.value : "-");
    }
}

enum class AppleUdidDecodeResult {
    Ok,
    ActualLength,
    InvalidLength,
    OddLength,
    InvalidType,
    NonAscii,
    NonzeroAfterNul,
    DestinationCapacity,
    Empty,
};

static const char *appleUdidDecodeError(AppleUdidDecodeResult result)
{
    switch (result) {
    case AppleUdidDecodeResult::ActualLength: return "actual length below descriptor header";
    case AppleUdidDecodeResult::InvalidLength: return "invalid bLength";
    case AppleUdidDecodeResult::OddLength: return "odd bLength";
    case AppleUdidDecodeResult::InvalidType: return "invalid descriptor type";
    case AppleUdidDecodeResult::NonAscii: return "non-ASCII code unit";
    case AppleUdidDecodeResult::NonzeroAfterNul: return "nonzero code unit after trailing NUL";
    case AppleUdidDecodeResult::DestinationCapacity: return "destination capacity";
    case AppleUdidDecodeResult::Empty: return "empty serial";
    default: return "unknown";
    }
}

static AppleUdidDecodeResult normalizeAppleUdid(
    const uint8_t *descriptor, size_t actual_length,
    char *output, size_t output_capacity,
    size_t *descriptor_length, size_t *decoded_chars)
{
    if (descriptor_length != nullptr) *descriptor_length = 0;
    if (decoded_chars != nullptr) *decoded_chars = 0;
    if (descriptor == nullptr || output == nullptr || actual_length < 2) {
        return AppleUdidDecodeResult::ActualLength;
    }
    const size_t b_length = descriptor[0];
    if (descriptor_length != nullptr) *descriptor_length = b_length;
    if (b_length < 2 || b_length > actual_length) return AppleUdidDecodeResult::InvalidLength;
    if ((b_length & 1U) != 0) return AppleUdidDecodeResult::OddLength;
    if (descriptor[1] != USB_B_DESCRIPTOR_TYPE_STRING) return AppleUdidDecodeResult::InvalidType;

    const size_t source_chars = (b_length - 2) / 2;
    const size_t normalized_chars = source_chars + ((source_chars == 24) ? 1 : 0);
    if (normalized_chars + 1 > output_capacity) return AppleUdidDecodeResult::DestinationCapacity;
    if (source_chars == 0) return AppleUdidDecodeResult::Empty;

    size_t length = 0;
    bool trailing_nul_padding = false;
    for (size_t offset = 2; offset < b_length; offset += 2) {
        const uint16_t code_unit = static_cast<uint16_t>(descriptor[offset]) |
                                   (static_cast<uint16_t>(descriptor[offset + 1]) << 8);
        if (code_unit == 0) {
            trailing_nul_padding = true;
            continue;
        }
        if (trailing_nul_padding) return AppleUdidDecodeResult::NonzeroAfterNul;
        if (code_unit < 0x20 || code_unit > 0x7E) {
            return AppleUdidDecodeResult::NonAscii;
        }
        output[length++] = static_cast<char>(code_unit);
    }
    if (length == 0) return AppleUdidDecodeResult::Empty;
    if (decoded_chars != nullptr) *decoded_chars = length;
    if (length == 24) {
        memmove(output + 9, output + 8, 16);
        output[8] = '-';
        ++length;
    }
    output[length] = '\0';
    return AppleUdidDecodeResult::Ok;
}
bool HCCHome::claimUSBInterface(HCCHome *app)
{
    if (app == nullptr || app->_usb_client == nullptr || app->_usb_device == nullptr ||
        app->_usb_mux_bulk_out == 0 || app->_usb_mux_bulk_in == 0) {
        return false;
    }

    if (app->_usb_interface_claimed) {
        return true;
    }

    esp_err_t ret = usb_host_interface_claim(
        app->_usb_client,
        app->_usb_device,
        app->_usb_mux_interface,
        0
    );

    if (ret != ESP_OK) {
        printf("[HCC USB] Interface %u claim failed: %s\n", app->_usb_mux_interface, esp_err_to_name(ret));
        return false;
    }

    app->_usb_interface_claimed = true;
    printf("[HCC USB] Interface %u claimed successfully\n", app->_usb_mux_interface);
    return true;
}

bool HCCHome::releaseUSBInterface(HCCHome *app)
{
    if (app == nullptr ||
        app->_usb_client == nullptr ||
        app->_usb_device == nullptr ||
        !app->_usb_interface_claimed) {
        return true;
    }

    esp_err_t ret = usb_host_interface_release(
        app->_usb_client,
        app->_usb_device,
        app->_usb_mux_interface
    );

    if (ret == ESP_OK) {
        app->_usb_interface_claimed = false;
        printf("[HCC USB] Interface %u released\n", app->_usb_mux_interface);
        return true;
    } else {
        printf("[HCC USB] Interface %u release failed: %s\n", app->_usb_mux_interface, esp_err_to_name(ret));
        return false;
    }
}

bool HCCHome::findAppleUSBMuxInterface(HCCHome *app)
{
    if (app == nullptr || app->_usb_device == nullptr) {
        return false;
    }

    app->_usb_mux_interface = 0;
    app->_usb_mux_bulk_out = 0;
    app->_usb_mux_bulk_in = 0;
    app->_usb_mux_bulk_in_mps = 0;

    const usb_config_desc_t *config_desc = nullptr;
    esp_err_t ret = usb_host_get_active_config_descriptor(app->_usb_device, &config_desc);
    if (ret != ESP_OK || config_desc == nullptr) {
        printf("[HCC USB] Active configuration descriptor unavailable: %s\n", esp_err_to_name(ret));
        return false;
    }

    const uint8_t *data = config_desc->val;
    const size_t total_length = config_desc->wTotalLength;
    bool mux_interface_active = false;
    uint8_t mux_interface = 0;
    uint8_t bulk_out = 0;
    uint8_t bulk_in = 0;
    uint16_t bulk_in_mps = 0;

    printf("[HCC USB] Active configuration value=%u length=%u\n",
           config_desc->bConfigurationValue, static_cast<unsigned>(total_length));

    for (size_t offset = 0; offset + 2 <= total_length;) {
        const uint8_t descriptor_length = data[offset];
        const uint8_t descriptor_type = data[offset + 1];
        if (descriptor_length < 2 || offset + descriptor_length > total_length) {
            printf("[HCC USB] Malformed active configuration descriptor at offset=%u\n",
                   static_cast<unsigned>(offset));
            return false;
        }

        if (descriptor_type == USB_B_DESCRIPTOR_TYPE_INTERFACE && descriptor_length >= USB_INTF_DESC_SIZE) {
            const usb_intf_desc_t *interface_desc = reinterpret_cast<const usb_intf_desc_t *>(data + offset);
            mux_interface_active = interface_desc->bInterfaceClass == 0xFF &&
                                   interface_desc->bInterfaceSubClass == 0xFE &&
                                   interface_desc->bInterfaceProtocol == 0x02;
            if (mux_interface_active) {
                mux_interface = interface_desc->bInterfaceNumber;
                bulk_out = 0;
                bulk_in = 0;
                bulk_in_mps = 0;
            }
        } else if (mux_interface_active && descriptor_type == USB_B_DESCRIPTOR_TYPE_ENDPOINT &&
                   descriptor_length >= USB_EP_DESC_SIZE) {
            const usb_ep_desc_t *endpoint_desc = reinterpret_cast<const usb_ep_desc_t *>(data + offset);
            if (USB_EP_DESC_GET_XFERTYPE(endpoint_desc) == USB_TRANSFER_TYPE_BULK) {
                if (USB_EP_DESC_GET_EP_DIR(endpoint_desc)) {
                    bulk_in = endpoint_desc->bEndpointAddress;
                    bulk_in_mps = endpoint_desc->wMaxPacketSize;
                } else {
                    bulk_out = endpoint_desc->bEndpointAddress;
                }
                if (bulk_out != 0 && bulk_in != 0 && bulk_in_mps != 0) {
                    app->_usb_mux_interface = mux_interface;
                    app->_usb_mux_bulk_out = bulk_out;
                    app->_usb_mux_bulk_in = bulk_in;
                    app->_usb_mux_bulk_in_mps = bulk_in_mps;
                    printf("[HCC USB] USBMUX interface found: IF=%u OUT=0x%02X IN=0x%02X MPS=%u\n",
                           mux_interface, bulk_out, bulk_in, bulk_in_mps);
                    return true;
                }
            }
        }

        offset += descriptor_length;
    }

    printf("[HCC USB] USBMUX interface FF/FE/02 with bulk IN/OUT not found\n");
    return false;
}

bool HCCHome::closeUSBDevice(HCCHome *app)
{
    if (app == nullptr || app->_usb_client == nullptr || app->_usb_device == nullptr) {
        return true;
    }

    if (app->_usb_get_mode_pending ||
        app->_usb_get_mode_transfer != nullptr ||
        app->_usb_string_descriptor_pending ||
        app->_usb_string_descriptor_transfer != nullptr ||
        app->_adb.hasPendingTransfers() ||
        app->_fastboot.hasPendingTransfers() ||
        app->_recovery_exit_transfer != nullptr ||
        app->_usb_transport.hasPendingTransfers()) {
        return false;
    }

    if (!HCCHome::releaseUSBInterface(app)) {
        return false;
    }

    esp_err_t ret = usb_host_device_close(app->_usb_client, app->_usb_device);
    if (ret != ESP_OK) {
        printf("[HCC USB] Device close failed: %s\n", esp_err_to_name(ret));
        return false;
    }

    app->_usb_device = nullptr;
    printf("[HCC USB] Device closed\n");
    // Runs in hcc_usb_client: lowest free stack reached so far, including the TLS application phase.
    printf("[HCC USB] client stack_hwm_bytes=%u\n",
           static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
    return true;
}

// USB vendor IDs of common Android phone makers, shown as the brand on USB HUB.
static const struct {
    uint16_t vid;
    const char *name;
} kAndroidVendors[] = {
    {0x18D1, "Google"},   {0x04E8, "Samsung"},  {0x2717, "Xiaomi"},   {0x22B8, "Motorola"},
    {0x12D1, "Huawei"},   {0x22D9, "OPPO/realme"}, {0x2A70, "OnePlus"}, {0x2D95, "vivo"},
    {0x1004, "LG"},       {0x0FCE, "Sony"},     {0x0BB4, "HTC"},      {0x19D2, "ZTE"},
    {0x17EF, "Lenovo"},   {0x0B05, "ASUS"},     {0x2E04, "Nokia (HMD)"}, {0x1949, "Amazon"},
    {0x05C6, "Qualcomm"}, {0x0E8D, "MediaTek"},
};

static const char *androidVendorName(uint16_t vid)
{
    for (const auto &entry : kAndroidVendors) {
        if (entry.vid == vid) {
            return entry.name;
        }
    }
    return nullptr;
}

// Cached USB string descriptor (UTF-16LE) -> printable ASCII; non-ASCII becomes '?'.
static void usbStringToAscii(const usb_str_desc_t *desc, char *out, size_t out_size)
{
    if (out_size == 0) {
        return;
    }
    out[0] = '\0';
    if (desc == nullptr || desc->bLength < 2) {
        return;
    }

    const size_t chars = (desc->bLength - 2) / 2;
    size_t len = 0;
    for (size_t i = 0; i < chars && len + 1 < out_size; ++i) {
        const uint16_t c = desc->wData[i];
        if (c == 0) {
            break;
        }
        out[len++] = (c >= 0x20 && c < 0x7F) ? static_cast<char>(c) : '?';
    }
    out[len] = '\0';
}

void HCCHome::describeNonAppleDevice(HCCHome *app, const usb_config_desc_t *config_desc,
                                     const usb_device_info_t &dev_info)
{
    const uint16_t vid = app->_usb_vid;
    const uint16_t pid = app->_usb_pid;

    // Android function interfaces: ADB FF/42/01, fastboot FF/42/03, MTP/PTP 06/01/01.
    bool has_adb = false;
    bool has_fastboot = false;
    bool has_mtp = false;
    bool in_android_interface = false;
    app->_android_interface = 0;
    app->_android_bulk_out = 0;
    app->_android_bulk_in = 0;
    app->_android_in_mps = 0;
    app->_android_out_mps = 0;
    if (config_desc != nullptr) {
        const uint8_t *data = config_desc->val;
        const size_t total_length = config_desc->wTotalLength;
        for (size_t offset = 0; offset + 2 <= total_length;) {
            const uint8_t descriptor_length = data[offset];
            if (descriptor_length < 2 || offset + descriptor_length > total_length) {
                break;
            }
            if (data[offset + 1] == USB_B_DESCRIPTOR_TYPE_INTERFACE && descriptor_length >= USB_INTF_DESC_SIZE) {
                const usb_intf_desc_t *intf = reinterpret_cast<const usb_intf_desc_t *>(data + offset);
                in_android_interface = false;
                if (intf->bInterfaceClass == 0xFF && intf->bInterfaceSubClass == 0x42) {
                    if (intf->bInterfaceProtocol == 0x01) {
                        has_adb = true;
                        in_android_interface = intf->bAlternateSetting == 0;
                        app->_android_interface = intf->bInterfaceNumber;
                    } else if (intf->bInterfaceProtocol == 0x03) {
                        has_fastboot = true;
                        in_android_interface = intf->bAlternateSetting == 0;
                        app->_android_interface = intf->bInterfaceNumber;
                    }
                } else if (intf->bInterfaceClass == 0x06 && intf->bInterfaceSubClass == 0x01 &&
                           intf->bInterfaceProtocol == 0x01) {
                    has_mtp = true;
                }
            } else if (in_android_interface && data[offset + 1] == USB_B_DESCRIPTOR_TYPE_ENDPOINT &&
                       descriptor_length >= USB_EP_DESC_SIZE) {
                const usb_ep_desc_t *ep = reinterpret_cast<const usb_ep_desc_t *>(data + offset);
                if (USB_EP_DESC_GET_XFERTYPE(ep) == USB_TRANSFER_TYPE_BULK) {
                    if (USB_EP_DESC_GET_EP_DIR(ep)) {
                        app->_android_bulk_in = ep->bEndpointAddress;
                        app->_android_in_mps = ep->wMaxPacketSize & 0x7FF;
                    } else {
                        app->_android_bulk_out = ep->bEndpointAddress;
                        app->_android_out_mps = ep->wMaxPacketSize & 0x7FF;
                    }
                }
            }
            offset += descriptor_length;
        }
    }

    // Low-level flashing modes are recognised by VID:PID, before any Android function check.
    const char *vendor = androidVendorName(vid);
    if (vid == 0x05C6 && pid == 0x9008) {
        app->_usb_mode = USBMode::QUALCOMM_EDL;
    } else if (vid == 0x0E8D && (pid == 0x0003 || pid == 0x2000)) {
        app->_usb_mode = USBMode::MTK_BOOTROM;
    } else if (vid == 0x04E8 && pid == 0x685D) {
        app->_usb_mode = USBMode::ANDROID_DOWNLOAD;
    } else if (has_fastboot) {
        app->_usb_mode = USBMode::ANDROID_FASTBOOT;
    } else if (has_adb || vendor != nullptr) {
        app->_usb_mode = USBMode::ANDROID;
    } else {
        app->_usb_mode = USBMode::UNKNOWN;
    }

    const bool android = app->_usb_mode != USBMode::UNKNOWN;
    snprintf(app->_usb_status, sizeof(app->_usb_status), "%s",
             android ? "ANDROID DEVICE DETECTED" : "NON-APPLE USB DEVICE");

    char manufacturer[48];
    char product[64];
    char serial[48];
    usbStringToAscii(dev_info.str_desc_manufacturer, manufacturer, sizeof(manufacturer));
    usbStringToAscii(dev_info.str_desc_product, product, sizeof(product));
    usbStringToAscii(dev_info.str_desc_serial_num, serial, sizeof(serial));
    snprintf(app->_usb_desc_serial, sizeof(app->_usb_desc_serial), "%s", serial);

    const char *debugging = "-";
    if (app->_usb_mode == USBMode::ANDROID) {
        debugging = has_adb ? "ON" : "OFF (enable in Developer options)";
    }

    char interfaces[48] = "";
    snprintf(interfaces, sizeof(interfaces), "%s%s%s",
             has_mtp ? "MTP " : "", has_adb ? "ADB " : "", has_fastboot ? "FASTBOOT " : "");

    snprintf(app->_usb_info, sizeof(app->_usb_info),
             "Brand: %s\nVID:PID: %04X:%04X\nManufacturer: %s\nProduct: %s\nSerial: %s\n"
             "Interfaces: %s\nUSB debugging: %s",
             vendor != nullptr ? vendor : "Unknown", vid, pid,
             manufacturer[0] != '\0' ? manufacturer : "-",
             product[0] != '\0' ? product : "-",
             serial[0] != '\0' ? serial : "-",
             interfaces[0] != '\0' ? interfaces : "-",
             debugging);

    printf("[HCC USB] Non-Apple device %04X:%04X android=%u adb=%u fastboot=%u mtp=%u\n",
           vid, pid, static_cast<unsigned>(android), static_cast<unsigned>(has_adb),
           static_cast<unsigned>(has_fastboot), static_cast<unsigned>(has_mtp));
}

void HCCHome::startAndroidSession(HCCHome *app)
{
    const bool adb = app->_usb_mode == USBMode::ANDROID;
    const bool fastboot = app->_usb_mode == USBMode::ANDROID_FASTBOOT;
    if ((!adb && !fastboot) || app->_android_bulk_in == 0 || app->_android_bulk_out == 0 ||
        app->_android_in_mps == 0 || app->_android_out_mps == 0) {
        return;
    }

    // Reuse the claimed-interface bookkeeping so closeUSBDevice() releases the interface.
    app->_usb_mux_interface = app->_android_interface;
    app->_usb_mux_bulk_out = app->_android_bulk_out;
    app->_usb_mux_bulk_in = app->_android_bulk_in;
    app->_usb_mux_bulk_in_mps = app->_android_in_mps;
    if (!HCCHome::claimUSBInterface(app)) {
        snprintf(app->_usb_status, sizeof(app->_usb_status), "%s INTERFACE CLAIM FAILED",
                 adb ? "ADB" : "FASTBOOT");
        return;
    }
    if (adb && !app->_adb.start(app->_usb_device, app->_android_bulk_out, app->_android_bulk_in,
                                app->_android_in_mps, app->_android_out_mps)) {
        snprintf(app->_usb_status, sizeof(app->_usb_status), "ADB START FAILED");
    }
    if (fastboot && !app->_fastboot.start(app->_usb_device, app->_android_bulk_out, app->_android_bulk_in,
                                          app->_android_in_mps)) {
        snprintf(app->_usb_status, sizeof(app->_usb_status), "FASTBOOT START FAILED");
    }
}

void HCCHome::applyFastbootState(HCCHome *app)
{
    if (app->_usb_device == nullptr || app->_usb_device_gone_pending) {
        return;
    }

    const HCCFastbootClient &fb = app->_fastboot;
    switch (fb.state()) {
    case HCCFastbootClient::State::Idle:
        return;
    case HCCFastbootClient::State::Reading:
        snprintf(app->_usb_status, sizeof(app->_usb_status), "FASTBOOT - READING INFO...");
        break;
    case HCCFastbootClient::State::Busy:
        snprintf(app->_usb_status, sizeof(app->_usb_status), "FASTBOOT - SENDING COMMAND...");
        break;
    case HCCFastbootClient::State::Failed:
        snprintf(app->_usb_status, sizeof(app->_usb_status), "FASTBOOT FAILED - replug the phone");
        break;
    case HCCFastbootClient::State::Ready:
        if (fb.commandError()[0] != '\0') {
            snprintf(app->_usb_status, sizeof(app->_usb_status), "FAIL: %s", fb.commandError());
        } else if (fb.commandCompleted()) {
            snprintf(app->_usb_status, sizeof(app->_usb_status), "OKAY - máy đang khởi động lại");
        } else {
            snprintf(app->_usb_status, sizeof(app->_usb_status), "FASTBOOT READY");
        }
        break;
    }

    if (fb.state() == HCCFastbootClient::State::Ready) {
        auto value = [&fb](HCCFastbootClient::Var var) {
            return fb.value(var)[0] != '\0' ? fb.value(var) : "-";
        };
        const char *unlocked = fb.value(HCCFastbootClient::VarUnlocked);
        const char *bootloader_state = strcmp(unlocked, "yes") == 0  ? "UNLOCKED"
                                       : strcmp(unlocked, "no") == 0 ? "LOCKED"
                                                                     : "-";
        snprintf(app->_usb_info, sizeof(app->_usb_info),
                 "Product: %s\nSerial: %s\nBootloader: %s (%s)\nBaseband: %s\nSecure boot: %s\n"
                 "Slot: %s\nBattery: %s mV\nMode: %s",
                 value(HCCFastbootClient::VarProduct),
                 fb.value(HCCFastbootClient::VarSerial)[0] != '\0' ? fb.value(HCCFastbootClient::VarSerial)
                                                                   : (app->_usb_desc_serial[0] != '\0'
                                                                          ? app->_usb_desc_serial
                                                                          : "-"),
                 bootloader_state, value(HCCFastbootClient::VarBootloader),
                 value(HCCFastbootClient::VarBaseband), value(HCCFastbootClient::VarSecure),
                 value(HCCFastbootClient::VarSlot), value(HCCFastbootClient::VarBatteryVoltage),
                 strcmp(fb.value(HCCFastbootClient::VarUserspace), "yes") == 0 ? "fastbootd (userspace)"
                                                                              : "bootloader");
    }
    lv_async_call(HCCHome::applyUSBResult, app);
}

void HCCHome::applyAdbState(HCCHome *app)
{
    if (app->_usb_device == nullptr || app->_usb_device_gone_pending) {
        return;
    }

    const char *status = nullptr;
    switch (app->_adb.state()) {
    case HCCAdbClient::State::Idle:
        return;
    case HCCAdbClient::State::Connecting:
        status = "ANDROID - ADB CONNECTING...";
        break;
    case HCCAdbClient::State::WaitingKey:
        status = "ANDROID - ADB AUTH...";
        break;
    case HCCAdbClient::State::WaitingUserAuth:
        status = "ADB: Bấm 'Cho phép' trên điện thoại";
        break;
    case HCCAdbClient::State::ReadingInfo:
        status = "ANDROID - READING INFO...";
        break;
    case HCCAdbClient::State::Ready:
        status = "SESSION READY - Android (ADB)";
        break;
    case HCCAdbClient::State::Failed:
        status = "ADB FAILED - replug the phone";
        break;
    }
    snprintf(app->_usb_status, sizeof(app->_usb_status), "%s", status);

    if (app->_adb.state() == HCCAdbClient::State::Ready) {
        const HCCAdbClient::Info &info = app->_adb.info();
        auto value = [](const char *text) { return text[0] != '\0' ? text : "-"; };
        char model[96];
        snprintf(model, sizeof(model), "%s%s%s%s%s", info.brand, info.brand[0] != '\0' ? " " : "",
                 value(info.model), info.device[0] != '\0' ? " / " : "", info.device);
        snprintf(app->_usb_info, sizeof(app->_usb_info),
                 "Model: %s\nAndroid: %s (SDK %s)\nSerial: %s\nChipset: %s\n"
                 "WiFi: %s\nBluetooth: %s\nIMEI 1: %s\nIMEI 2: %s\n"
                 "RAM: %s\nBộ nhớ: %s\n"
                 "Battery: %s  %s  %s  %s\nCycles: %s",
                 model, value(info.android), value(info.sdk),
                 info.serial[0] != '\0' ? info.serial : value(app->_usb_desc_serial),
                 value(info.chipset), value(info.wifi_mac), value(info.bt_mac),
                 value(info.imei1), value(info.imei2), value(info.ram), value(info.storage),
                 value(info.battery_level), value(info.battery_health),
                 value(info.battery_temp), value(info.battery_voltage), value(info.battery_cycles));
    }
    lv_async_call(HCCHome::applyUSBResult, app);
}

HCCHome::USBMode HCCHome::detectUSBMode(uint16_t vid, uint16_t pid)
{
    if (vid != 0x05AC) {
        return USBMode::UNKNOWN;
    }

    if (pid == 0x1227) {
        return USBMode::DFU;
    }

    if (pid >= 0x1280 && pid <= 0x1283) {
        return USBMode::RECOVERY;
    }

    // Normal/iTunes (usbmux) mode. iPhone thuong dung 0x12A8, nhung iPad / iPod
    // / cac doi iPhone khac dung PID khac trong dai 0x1290-0x12AF. Nhan dien theo
    // dai nay de iPad cung vao NORMAL (truoc day chi 0x12A8 -> iPad bi UNKNOWN).
    if (pid >= 0x1290 && pid <= 0x12AF) {
        return USBMode::NORMAL;
    }

    return USBMode::UNKNOWN;
}

HCCHome::HCCHome()
    : ESP_Brookesia_PhoneApp("HCC INSIGHT", &img_app_hcc_insight, true),
      _external_i2c_bus(nullptr),
      _screen(nullptr),
      _previous_screen(nullptr),
      _scan_status_label(nullptr),
      _scan_result_label(nullptr),
      _scan_button(nullptr),
      _usb_status_label(nullptr),
      _usb_info_label(nullptr),
      _usb_info_label2(nullptr),
      _usb_mode_label(nullptr),
      _usb_client(nullptr),
      _usb_device(nullptr),
      _usb_client_task(nullptr),
      _usb_client_registered(false),
      _usb_interface_claimed(false),
      _usb_mux_interface(0),
      _usb_mux_bulk_out(0),
      _usb_mux_bulk_in(0),
      _usb_mux_bulk_in_mps(0),
      _usb_shutdown_requested(false),
      _usb_device_gone_pending(false),
      _usb_new_device_address(0),
      _usb_new_device_pending(false),
      _usb_session_reported(false),
      _usb_battery_reported(false),
      _usb_close_pending(false),
      _recovery_confirm_pending(false),
      _recovery_confirm_tick(0),
      _recovery_exit_requested(false),
      _recovery_exit_active(false),
      _recovery_exit_step(0),
      _recovery_exit_transfer(nullptr),
      _recovery_button_label(nullptr),
      _usb_get_mode_transfer(nullptr),
      _usb_get_mode_pending(false),
      _usb_string_descriptor_transfer(nullptr),
      _usb_string_descriptor_pending(false),
      _usb_string_descriptor_request(USBStringDescriptorRequest::None),
      _usb_i_serial_number(0),
      _usb_generation(0),
      _usb_udid_generation(0),
      _hw_sensors_status(nullptr),
      _hw_faceid_status(nullptr),
      _hw_baseband_status(nullptr),
      _hw_battery_status(nullptr),
      _hw_dialog(nullptr),
      _hw_has_result(false),
      _usb_mode(USBMode::NO_DEVICE),
      _usb_vid(0),
      _usb_pid(0),
      _scan_scanning(false),
      _eeprom_status_label(nullptr),
      _eeprom_result_label(nullptr),
      _eeprom_button(nullptr),
      _eeprom_program_button(nullptr),
      _eeprom_file_dropdown(nullptr),
      _eeprom_dialog(nullptr),
      _eeprom_view_buf(nullptr),
      _eeprom_view_len(0),
      _panic_file_dropdown(nullptr),
      _panic_status_label(nullptr),
      _panic_url_label(nullptr),
      _panic_analyze_button(nullptr),
      _panic_error_label(nullptr),
      _panic_cause_label(nullptr),
      _panic_repair_label(nullptr),
      _panic_conf_label(nullptr),
      _panic_tier_label(nullptr),
      _panic_apikey_dialog(nullptr),
      _panic_apikey_input(nullptr),
      _panic_keyboard(nullptr),
      _panic_view_dialog(nullptr),
      _repair_dialog(nullptr),
      _repair_kb(nullptr),
      _repair_model(nullptr),
      _repair_sig(nullptr),
      _repair_action(nullptr),
      _repair_note(nullptr),
      _pi_list(nullptr),
      _pi_list_count(nullptr),
      _pi_model(nullptr),
      _pi_ios(nullptr),
      _pi_soc(nullptr),
      _pi_file(nullptr),
      _pi_sev(nullptr),
      _pi_sevsub(nullptr),
      _pi_keystr(nullptr),
      _pi_cause(nullptr),
      _pi_check(nullptr),
      _pi_kb(nullptr),
      _pi_conclusion(nullptr),
      _pi_detail(nullptr),
      _panic_busy(false),
      _eeprom_busy(false),
      _eeprom_program_confirm_pending(false),
      _eeprom_program_confirm_tick(0)
{
    _usb_status[0] = '\0';
    _usb_udid[0] = '\0';
    _usb_info[0] = '\0';
    _scan_result[0] = '\0';
    _scan_status[0] = '\0';
    _eeprom_status[0] = '\0';
    _eeprom_result[0] = '\0';
    snprintf(_eeprom_file, sizeof(_eeprom_file), "eeprom_dump.bin");
    _panic_file[0] = '\0';
    _panic_status[0] = '\0';
}
bool HCCHome::init(void)
{
    // ADB host key: loaded (or generated once, which takes a few seconds) in the background.
    HCCAdbClient::startKeyLoad();

    // Non-fatal: pair record access falls back to lazy initialization.
    if (!HCCUSBTransport::initPairRecordStorage()) {
        printf("[HCC PAIR] early pair record storage init failed; using lazy init\n");
    }
    return _pair_identity.initialize();
}

bool HCCHome::run(void)
{
    _screen = lv_scr_act();

    // Reopened before a deferred close completed: keep the running client alive.
    _usb_close_pending = false;

    showHome();

    return true;
}
void HCCHome::detachScreenObjects()
{
    _usb_status_label = nullptr;
    _usb_info_label = nullptr;
    _usb_info_label2 = nullptr;
    _usb_mode_label = nullptr;
    _recovery_button_label = nullptr;
    _bootloader_button_label = nullptr;
    _restore27_button_label = nullptr;
    _purple_button_label = nullptr;
    _reboot_button_label = nullptr;
    // Detach EEPROM labels before the old screen is cleaned so a pending
    // eepromTask result never writes to freed LVGL objects.
    _eeprom_status_label = nullptr;
    _eeprom_result_label = nullptr;
    // Kết quả I2C SCAN (lv_async_call) cũng không được ghi vào màn đã xoá.
    _scan_status_label = nullptr;
    _scan_result_label = nullptr;
    _scan_button = nullptr;
    _eeprom_button = nullptr;
    _eeprom_program_button = nullptr;
    _eeprom_file_dropdown = nullptr;
    _eeprom_dialog = nullptr;
    _panic_file_dropdown = nullptr;
    _panic_status_label = nullptr;
    _panic_url_label = nullptr;
    _panic_analyze_button = nullptr;
    _panic_error_label = nullptr;
    _panic_cause_label = nullptr;
    _panic_repair_label = nullptr;
    _panic_conf_label = nullptr;
    _panic_tier_label = nullptr;
    _panic_apikey_dialog = nullptr;
    _panic_apikey_input = nullptr;
    _panic_keyboard = nullptr;
    _panic_view_dialog = nullptr;
    _panic_detail_dialog = nullptr;
    _case_dialog = nullptr;
    _case_text = nullptr;
    _case_area = nullptr;
    _case_sel_btn = nullptr;
    _case_confirm = nullptr;
    _pi_conf = nullptr;
    _repair_dialog = nullptr;
    _repair_kb = nullptr;
    _repair_model = nullptr;
    _repair_sig = nullptr;
    _repair_action = nullptr;
    _repair_note = nullptr;
    _pi_list = nullptr;
    _pi_list_count = nullptr;
    _pi_model = nullptr;
    _pi_ios = nullptr;
    _pi_soc = nullptr;
    _pi_file = nullptr;
    _pi_sev = nullptr;
    _pi_sevsub = nullptr;
    _pi_keystr = nullptr;
    _pi_cause = nullptr;
    _pi_check = nullptr;
    _pi_kb = nullptr;
    _pi_conclusion = nullptr;
    _pi_ai = nullptr;
    _pi_detail = nullptr;
    _ud_state = nullptr;
    _ud_info = nullptr;
    _ud_btn = nullptr;
    _ud_btn_label = nullptr;
    _ud_files_btn = nullptr;
}

void HCCHome::showHome()
{
    if (_screen == nullptr) {
        return;
    }

    detachScreenObjects();
    lv_obj_clean(_screen);
    lv_obj_set_style_bg_color(_screen, lv_color_hex(HCC_BG), 0);
    lv_obj_clear_flag(_screen, LV_OBJ_FLAG_SCROLLABLE);

    /* ===== Header: banner mạch điện (ảnh 1024x166); thân tối dùng bg_color ===== */
    lv_obj_t *wp = lv_img_create(_screen);
    lv_img_set_src(wp, &img_hcc_insight_bg);
    lv_obj_set_pos(wp, 0, 0);
    lv_obj_move_background(wp);

    /* ===== Lưới ô chức năng (3 x 3), các ô bằng nhau, lấp đầy màn hình ===== */
    const int COLS = 3, TW = 312, TH = 108, GX = 18, GY = 12, X0 = 26, Y0 = 168;
    // tile: icon ảnh (Cyan sáng) + tên đầy đủ (trắng, chữ to). Hiệu ứng glow + gradient.
    // child 0 = nhãn tên để onModuleClicked đọc đúng tên module.
    auto tile = [&](int idx, const lv_img_dsc_t *icon, const char *name, lv_event_cb_t cb) {
        int col = idx % COLS, row = idx / COLS;
        lv_obj_t *t = lv_btn_create(_screen);
        lv_obj_set_size(t, TW, TH);
        lv_obj_set_pos(t, X0 + col * (TW + GX), Y0 + row * (TH + GY));
        // Soft 3D Neon Industrial: gradient dọc sáng trên -> tối dưới
        lv_obj_set_style_bg_color(t, lv_color_hex(0x103B55), 0);        // #103B55 trên
        lv_obj_set_style_bg_grad_color(t, lv_color_hex(0x041827), 0);   // #041827 dưới
        lv_obj_set_style_bg_grad_dir(t, LV_GRAD_DIR_VER, 0);
        // viền cyan + bo góc
        lv_obj_set_style_border_color(t, lv_color_hex(HCC_CYAN), 0);
        lv_obj_set_style_border_width(t, 2, 0);
        lv_obj_set_style_radius(t, 12, 0);
        lv_obj_set_style_pad_all(t, 0, 0);
        // bóng đổ đen mềm, lệch xuống 3px -> nút nổi nhẹ (soft 3D)
        lv_obj_set_style_shadow_color(t, lv_color_hex(0x000000), 0);
        lv_obj_set_style_shadow_width(t, 8, 0);
        lv_obj_set_style_shadow_spread(t, 0, 0);
        lv_obj_set_style_shadow_ofs_x(t, 0, 0);
        lv_obj_set_style_shadow_ofs_y(t, 3, 0);
        lv_obj_set_style_shadow_opa(t, LV_OPA_30, 0);
        // PRESSED: nền tối hơn, viền sáng hơn, nút lún xuống cho cảm giác nhấn
        lv_obj_set_style_bg_color(t, lv_color_hex(0x02101C), LV_STATE_PRESSED);
        lv_obj_set_style_bg_grad_color(t, lv_color_hex(0x010A12), LV_STATE_PRESSED);
        lv_obj_set_style_border_color(t, lv_color_hex(0x7FF4FF), LV_STATE_PRESSED);
        lv_obj_set_style_border_width(t, 3, LV_STATE_PRESSED);
        lv_obj_set_style_shadow_ofs_y(t, 1, LV_STATE_PRESSED);
        lv_obj_set_style_shadow_opa(t, LV_OPA_50, LV_STATE_PRESSED);
        lv_obj_set_style_translate_y(t, 2, LV_STATE_PRESSED);
        // child 0 = nhãn tên (onModuleClicked đọc child 0)
        lv_obj_t *nm = lv_label_create(t);
        lv_label_set_long_mode(nm, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(nm, TW - 16);
        lv_obj_set_style_text_align(nm, LV_TEXT_ALIGN_CENTER, 0);
        lv_label_set_text(nm, name);
        lv_obj_set_style_text_color(nm, lv_color_hex(HCC_TEXT), 0);
        lv_obj_set_style_text_font(nm, &lv_font_be_vietnam_20, 0);
        lv_obj_align(nm, LV_ALIGN_BOTTOM_MID, 0, -10);
        // icon ảnh Cyan sáng phía trên
        if (icon) {
            lv_obj_t *ic = lv_img_create(t);
            lv_img_set_src(ic, icon);
            lv_obj_align(ic, LV_ALIGN_TOP_MID, 0, 8);
        }
        if (cb) lv_obj_add_event_cb(t, cb, LV_EVENT_CLICKED, this);
        return t;
    };

    tile(0, &icon_i2c,      "I2C",                onI2CClicked);
    tile(1, &icon_rffe,     "RFFE",               onRffeClicked);
    tile(2, &icon_usb,      "USB HUB",            onUSBClicked);
    tile(3, &icon_eeprom,   "EEPROM",             onEepromClicked);
    tile(4, &icon_baseband, "AP BB UART DEBUG",    onUartBBClicked);
    tile(5, &icon_panic,    "PANIC & AI ANALYZE", onPanicClicked);
    tile(6, &icon_spmi,     "SPMI",               onSpmiClicked);
    tile(7, &icon_usbdisk,  "USB DISK",           onUsbDiskClicked);
    tile(8, &icon_logic,    "NOR FLASH",          onNorFlashClicked);

    /* ===== Thanh trạng thái dưới (chỉ Ready, không ESP/PSRAM/Flash) ===== */
    lv_obj_t *bar = lv_obj_create(_screen);
    lv_obj_set_size(bar, 1024, 44);
    lv_obj_set_pos(bar, 0, 556);
    lv_obj_set_style_bg_color(bar, lv_color_hex(HCC_STATUS_BG), 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_pad_all(bar, 0, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *dot = lv_label_create(bar);
    lv_label_set_text(dot, LV_SYMBOL_OK);
    lv_obj_set_style_text_color(dot, lv_color_hex(HCC_READY), 0);
    lv_obj_set_style_text_font(dot, &lv_font_be_vietnam_18, 0);
    lv_obj_align(dot, LV_ALIGN_LEFT_MID, 24, 0);
    lv_obj_t *status = lv_label_create(bar);
    lv_label_set_text(status, "Ready");
    lv_obj_set_style_text_color(status, lv_color_hex(HCC_READY), 0);
    lv_obj_set_style_text_font(status, &lv_font_be_vietnam_18, 0);
    lv_obj_align(status, LV_ALIGN_LEFT_MID, 52, 0);
}

void HCCHome::onModuleClicked(lv_event_t *event)
{
    HCCHome *app =
        static_cast<HCCHome *>(
            lv_event_get_user_data(event)
        );

    if (app == nullptr || app->_screen == nullptr) {
        return;
    }

    lv_obj_t *button = lv_event_get_target(event);

    if (button == nullptr) {
        return;
    }

    lv_obj_t *label = lv_obj_get_child(button, 0);

    if (label == nullptr) {
        return;
    }

    const char *module = lv_label_get_text(label);

    if (module == nullptr) {
        return;
    }

    lv_obj_clean(app->_screen);

    lv_obj_set_style_bg_color(
        app->_screen,
        lv_color_hex(0x101820),
        0
    );

    lv_obj_t *title = lv_label_create(app->_screen);
    lv_label_set_text(title, module);
    lv_obj_align(
        title,
        LV_ALIGN_TOP_LEFT,
        28,
        24
    );
    lv_obj_set_style_text_color(
        title,
        lv_color_hex(0xFFFFFF),
        0
    );
    lv_obj_set_style_text_font(
        title,
        &lv_font_be_vietnam_28,
        0
    );

    lv_obj_t *info = lv_label_create(app->_screen);
    lv_label_set_text(
        info,
        "Module ready"
    );
    lv_obj_align(
        info,
        LV_ALIGN_TOP_LEFT,
        28,
        80
    );
    lv_obj_set_style_text_color(
        info,
        lv_color_hex(0xB8C5CF),
        0
    );
    lv_obj_set_style_text_font(
        info,
        &lv_font_be_vietnam_18,
        0
    );

    lv_obj_t *back_button = lv_btn_create(app->_screen);
    lv_obj_set_size(
        back_button,
        180,
        60
    );
    lv_obj_align(
        back_button,
        LV_ALIGN_BOTTOM_LEFT,
        28,
        -25
    );

    lv_obj_add_event_cb(
        back_button,
        onBackClicked,
        LV_EVENT_CLICKED,
        app
    );

    lv_obj_t *back_label = lv_label_create(back_button);
    lv_label_set_text(
        back_label,
        "BACK"
    );
    lv_obj_center(back_label);
    lv_obj_set_style_text_font(
        back_label,
        &lv_font_be_vietnam_18,
        0
    );
}
void HCCHome::usbClientTask(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app == nullptr) {
        vTaskDelete(nullptr);
        return;
    }

    const usb_host_client_config_t client_config = {
        .is_synchronous = false,
        .max_num_event_msg = 8,
        .async = {
            .client_event_callback = HCCHome::onUSBClientEvent,
            .callback_arg = app,
        },
    };

    esp_err_t ret = usb_host_client_register(&client_config, &app->_usb_client);
    if (ret != ESP_OK) {
        app->_usb_client = nullptr;
        app->_usb_client_registered = false;
        app->_usb_client_task = nullptr;
        vTaskDelete(nullptr);
        return;
    }

    app->_usb_client_registered = true;

    auto last_mdm_state = app->_usb_transport.mdmState();
    auto last_sd_test = HCCBackupSdSelfTest::result();
    auto last_backup_state = app->_usb_transport.mdmBackupState();
    std::uint32_t last_backup_files = 0;
    while (!app->_usb_shutdown_requested) {
        // Submit the deferred SETUP before choosing this iteration's event wait.
        // This guarantees a newly submitted SETUP selects the finite diagnostic
        // wait instead of inheriting a previously selected portMAX_DELAY.
        if (!app->_usb_transport.submitPendingSetup()) {
            printf("[HCC USB] Deferred USBMUX SETUP submit failed\n");
        }
        if (!app->_usb_transport.submitPendingTcp()) {
            printf("[HCC USB] Deferred USBMUX TCP submit failed\n");
        }

        const auto mdm_state = app->_usb_transport.mdmState();
        const auto sd_test = HCCBackupSdSelfTest::result();
        const auto backup_state = app->_usb_transport.mdmBackupState();
        const std::uint32_t backup_files = app->_usb_transport.mdmBackupFiles();
        if (mdm_state != last_mdm_state || sd_test != last_sd_test ||
            backup_state != last_backup_state || backup_files != last_backup_files) {
            last_mdm_state = mdm_state;
            last_sd_test = sd_test;
            last_backup_state = backup_state;
            last_backup_files = backup_files;
            lv_async_call(HCCHome::applyUSBResult, app);
        }
        const bool dwc_delayed_snapshot_pending = app->_usb_transport.needsDwcDelayedSnapshot();
        const bool pair_time_wait = !dwc_delayed_snapshot_pending && app->_usb_transport.preparePairTimeWait();
        const bool credential_work_wait = !dwc_delayed_snapshot_pending && !pair_time_wait &&
                                          (app->_pair_credentials.hasDeferredWork() ||
                                           app->_usb_transport.serviceRetryPending() ||
                                           app->_adb.needsPoll() ||
                                           app->_usb_transport.mdmPollingPending() ||
                                           HCCBackupSdSelfTest::result() == HCCBackupSdSelfTest::Result::running);
        const TickType_t event_timeout = dwc_delayed_snapshot_pending ? pdMS_TO_TICKS(250) :
                                         (pair_time_wait ? pdMS_TO_TICKS(1000) :
                                          (credential_work_wait ? pdMS_TO_TICKS(250) : portMAX_DELAY));
        if (dwc_delayed_snapshot_pending) {
            printf("[DWC FLOW] before handle_events timeout_ticks=%u needed=%u tx_inflight=%u tx_kind=%u pending=%u\\n",
                   static_cast<unsigned>(event_timeout),
                   static_cast<unsigned>(dwc_delayed_snapshot_pending),
                   static_cast<unsigned>(app->_usb_transport.txInFlight()),
                   static_cast<unsigned>(app->_usb_transport.txKindForDiagnostic()),
                   static_cast<unsigned>(app->_usb_transport.hasDwcDelayedSnapshotPending()));
        }
        ret = usb_host_client_handle_events(app->_usb_client, event_timeout);
        if (!((pair_time_wait || credential_work_wait) && ret == ESP_ERR_TIMEOUT)) {
            puts("[USB FLOW] handle_events returned");
        }
        if (dwc_delayed_snapshot_pending) {
            printf("[DWC FLOW] after handle_events ret=%d\\n", static_cast<int>(ret));
        }
        if (ret != ESP_OK &&
            !((dwc_delayed_snapshot_pending || pair_time_wait || credential_work_wait) &&
              ret == ESP_ERR_TIMEOUT)) {
            printf("[HCC USB] Client event handling failed: %s\n", esp_err_to_name(ret));
        }

        const bool dwc_delayed_snapshot_still_needed = app->_usb_transport.needsDwcDelayedSnapshot();
        const TickType_t dwc_delayed_snapshot_now = xTaskGetTickCount();
        const TickType_t dwc_delayed_snapshot_due = app->_usb_transport.dwcDelayedSnapshotDue();
        if (dwc_delayed_snapshot_pending || dwc_delayed_snapshot_still_needed) {
            printf("[DWC FLOW] delayed_needed=%u now=%u due=%u\\n",
                   static_cast<unsigned>(dwc_delayed_snapshot_still_needed),
                   static_cast<unsigned>(dwc_delayed_snapshot_now),
                   static_cast<unsigned>(dwc_delayed_snapshot_due));
        }
        if (app->_usb_transport.isDwcDelayedSnapshotDue()) {
            printf("[DWC FLOW] calling delayed snapshot\\n");
        }
        app->_usb_transport.takeDwcDelayedSnapshotIfDue();

        if (!app->_usb_transport.handoffDevicePublicKey(HCCHome::handoffDevicePublicKeyToCredentials, app)) {
            printf("[HCC PAIR CRYPTO] DevicePublicKey handoff failed\n");
        }
        HCCHome::consumeCompletedCredentialBundle(app);
        app->_usb_transport.persistPendingPairRecord();

        // Once the encrypted session is up and its info queries are done, surface the device
        // as trusted/ready and show the lockdown-derived info. Runs in this task, which owns
        // _usb_info, so the transport strings are read where they are written.
        if (!app->_usb_session_reported && app->_usb_transport.deviceInfoReady()) {
            app->_usb_session_reported = true;
            // Dựng Model/SN/.../Camera/Face ID (Pin lúc này thường chưa có -> hiện "-").
            HCCHome::buildUsbInfoRows(app);
            snprintf(app->_usb_status, sizeof(app->_usb_status), "SESSION READY - iPhone trusted");
            lv_async_call(HCCHome::applyUSBResult, app);
        }
        // Pin (GasGauge) tới sau session: dựng lại _usb_info 1 lần để chèn dòng "Pin" rồi render lại.
        if (app->_usb_session_reported && !app->_usb_battery_reported &&
            app->_usb_transport.batteryAvailable()) {
            app->_usb_battery_reported = true;
            HCCHome::buildUsbInfoRows(app);
            lv_async_call(HCCHome::applyUSBResult, app);
        }

        // Android: sign a pending AUTH token once the host key is ready, and surface ADB progress.
        app->_adb.poll();
        if (app->_adb.stateSerial() != app->_adb_state_seen) {
            app->_adb_state_seen = app->_adb.stateSerial();
            HCCHome::applyAdbState(app);
        }
        if (app->_android_action_requested != AndroidAction::None) {
            const AndroidAction action = app->_android_action_requested;
            app->_android_action_requested = AndroidAction::None;
            HCCHome::performAndroidAction(app, action);
        }
        if (app->_hw_android_requested || app->_cam_job_requested) {
            // Camera test steps run their own command (written by the UI before the flag).
            const bool camera_job = app->_cam_job_requested;
            app->_hw_android_requested = false;
            app->_cam_job_requested = false;
            app->_hw_last_job_camera = camera_job;
            if (!app->_adb.runJob(camera_job ? app->_cam_job_command : HCCAndroidDiagnostics::command())) {
                printf("[HCC ADB] diagnostics job could not start\n");
                app->_hw_android_start_failed = true;
                lv_async_call(HCCHome::applyAndroidDiagnostics, app);
            }
        }
        // Quét app rác / gỡ app (chỉ khi không có job chẩn đoán/camera đang chờ chạy).
        if ((app->_apps_scan_requested || app->_apps_uninstall_requested) &&
            !app->_hw_android_requested && !app->_cam_job_requested) {
            const bool uninstall = app->_apps_uninstall_requested;
            app->_apps_scan_requested = false;
            app->_apps_uninstall_requested = false;
            app->_apps_job = uninstall ? 2 : 1;
            const char *cmd = uninstall ? app->_apps_uninstall_cmd : HCCAndroidApps::scanCommand();
            if (!app->_adb.runJob(cmd)) {
                app->_apps_job = 0;
                app->_apps_error = true;
                lv_async_call(HCCHome::applyAppsResult, app);
            }
        }
        // Đọc log Android (logcat).
        if (app->_log_requested && app->_apps_job == 0 &&
            !app->_hw_android_requested && !app->_cam_job_requested) {
            app->_log_requested = false;
            app->_log_job = 1;
            if (!app->_adb.runJob(app->_log_cmd)) {
                app->_log_job = 0;
                app->_apps_error = true;  // dùng chung cờ lỗi -> applyLogResult báo lỗi
                lv_async_call(HCCHome::applyLogResult, app);
            }
        }
        if (app->_adb.jobSerial() != app->_adb_job_seen) {
            app->_adb_job_seen = app->_adb.jobSerial();
            if (app->_adb.jobState() == HCCAdbClient::JobState::Done ||
                app->_adb.jobState() == HCCAdbClient::JobState::TimedOut) {
                if (app->_apps_job != 0) {
                    lv_async_call(HCCHome::applyAppsResult, app);
                } else if (app->_log_job != 0) {
                    lv_async_call(HCCHome::applyLogResult, app);
                } else {
                    lv_async_call(HCCHome::applyAndroidDiagnostics, app);
                }
            }
        }
        if (app->_fastboot.stateSerial() != app->_fastboot_state_seen) {
            app->_fastboot_state_seen = app->_fastboot.stateSerial();
            HCCHome::applyFastbootState(app);
        }

        // UI-requested recovery-mode exit: start the iBoot command sequence from this task.
        if (app->_recovery_exit_requested && !app->_recovery_exit_active &&
            app->_usb_device != nullptr) {
            app->_recovery_exit_requested = false;
            app->_recovery_exit_active = true;
            app->_recovery_exit_step = 0;
            HCCHome::submitRecoveryExitCommand(app);
        }

        // Close a removed device before opening a new one, so a quick unplug/replug
        // does not overwrite the handle that is still waiting to be closed.
        if (app->_usb_device_gone_pending &&
            !app->_usb_get_mode_pending &&
            app->_usb_get_mode_transfer == nullptr &&
            !app->_usb_string_descriptor_pending &&
            app->_usb_string_descriptor_transfer == nullptr &&
            !app->_usb_transport.hasPendingTransfers() &&
            !app->_adb.hasPendingTransfers() &&
            !app->_fastboot.hasPendingTransfers()) {
            if (HCCHome::closeUSBDevice(app)) {
                app->_usb_device_gone_pending = false;
            }
        }

        if (app->_usb_new_device_pending) {
            HCCHome::processUSBNewDevice(app);
        }

        // Deferred shutdown: the app was closed while a device was attached; now that
        // it is gone, stop the client cleanly (no present device for the host to free).
        if (app->_usb_close_pending && app->_usb_device == nullptr &&
            !app->_usb_device_gone_pending) {
            app->_usb_close_pending = false;
            app->requestUSBClientShutdown();
        }
    }

    /*
     * A deliberate client shutdown must first retire a live bulk transfer. This
     * path is only for shutdown while the device is still connected; DEV_GONE is
     * handled by ESP-IDF, which already halts and flushes endpoints before it
     * dispatches the device-gone event.
     */
    ++app->_usb_generation;
    if (app->_usb_generation == 0) {
        ++app->_usb_generation;
    }
    app->_pair_credentials.setActiveGeneration(app->_usb_generation);
    app->_usb_transport.stopForShutdown();
    app->_adb.stopForShutdown();
    app->_fastboot.stopForShutdown();
    while (app->_usb_transport.hasPendingTransfers() || app->_adb.hasPendingTransfers() ||
           app->_fastboot.hasPendingTransfers()) {
        ret = usb_host_client_handle_events(app->_usb_client, portMAX_DELAY);
        if (ret != ESP_OK) {
            printf("[HCC USB] Client event handling during shutdown failed: %s\n", esp_err_to_name(ret));
        }
    }

    while (app->_usb_get_mode_pending ||
           app->_usb_get_mode_transfer != nullptr) {
        ret = usb_host_client_handle_events(app->_usb_client, portMAX_DELAY);
        if (ret != ESP_OK) {
            printf("[HCC USB] Client event handling during GET_MODE shutdown failed: %s\n",
                   esp_err_to_name(ret));
        }
    }

    while (app->_usb_string_descriptor_pending ||
           app->_usb_string_descriptor_transfer != nullptr) {
        ret = usb_host_client_handle_events(app->_usb_client, portMAX_DELAY);
        if (ret != ESP_OK) {
            printf("[HCC USB] Client event handling during string-descriptor shutdown failed: %s\n",
                   esp_err_to_name(ret));
        }
    }

    while (!HCCHome::closeUSBDevice(app)) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }

    do {
        ret = usb_host_client_deregister(app->_usb_client);
        if (ret != ESP_OK) {
            printf("[HCC USB] Client deregister failed: %s\n", esp_err_to_name(ret));
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    } while (ret != ESP_OK);

    app->_usb_client = nullptr;
    app->_usb_client_registered = false;
    app->_usb_client_task = nullptr;
    app->_usb_shutdown_requested = false;
    app->_usb_device_gone_pending = false;
    printf("[HCC USB] Client stopped\n");
    vTaskDelete(nullptr);
}

bool HCCHome::handoffDevicePublicKeyToCredentials(void *context, const uint8_t *data, size_t length)
{
    HCCHome *app = static_cast<HCCHome *>(context);
    return app != nullptr &&
           app->_pair_credentials.queueDevicePublicKey(data, length, app->_usb_generation);
}

void HCCHome::consumeCompletedCredentialBundle(HCCHome *app)
{
    if (app == nullptr) {
        return;
    }
    HCCPairCredentialBundle *bundle = app->_pair_credentials.takeCompletedBundle(app->_usb_generation);
    if (bundle == nullptr) {
        return;
    }
    if (HCCPairCredentials::validateBundle(bundle)) {
        printf("[HCC PAIR] CREDENTIAL BUNDLE READY\n");
        printf("[HCC PAIR] generation=%u\n", static_cast<unsigned>(bundle->generation));
        printf("[HCC PAIR] root_key_bytes=%u\n",
               static_cast<unsigned>(bundle->root_private_key.length));
        printf("[HCC PAIR] host_key_bytes=%u\n",
               static_cast<unsigned>(bundle->host_private_key.length));
        printf("[HCC PAIR] root_cert_bytes=%u\n",
               static_cast<unsigned>(bundle->root_certificate.length));
        printf("[HCC PAIR] host_cert_bytes=%u\n",
               static_cast<unsigned>(bundle->host_certificate.length));
        printf("[HCC PAIR] device_cert_bytes=%u\n",
               static_cast<unsigned>(bundle->device_certificate.length));
        printf("[HCC PAIR] CREDENTIAL BUNDLE PHASE1 PASS\n");
        if (app->_usb_udid_generation != app->_usb_generation || app->_usb_udid[0] == '\0') {
            HCCPairCredentials::destroyBundle(bundle);
            printf("[HCC PAIR] Pair preparation failed\n");
        } else if (!app->_usb_transport.beginPair(bundle, app->_usb_generation,
                                                  app->_pair_identity.hostId(),
                                                  app->_pair_identity.systemBuid(), app->_usb_udid)) {
            printf("[HCC PAIR] Pair preparation failed\n");
        }
        return;
    } else {
        printf("[HCC PAIR] credential bundle validation failed\n");
    }
    HCCPairCredentials::destroyBundle(bundle);
}

void HCCHome::applyUSBResult(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app == nullptr) {
        return;
    }

    if (app->_usb_status_label != nullptr) {
        const bool apple = app->_usb_mode == USBMode::NORMAL || app->_usb_mode == USBMode::NO_DEVICE;
        const char *status = app->_usb_status;
        if (apple && app->_usb_transport.mdmState() != HCCUSBTransport::MdmState::Idle)
            status = app->_usb_transport.mdmStatusText();
        if (apple && HCCBackupSdSelfTest::result() != HCCBackupSdSelfTest::Result::idle)
            status = HCCBackupSdSelfTest::statusText();
        // A running/finished backup supersedes the generic MDM/self-test line.
        if (apple && app->_usb_transport.mdmBackupState() != HCCUSBTransport::MdmBackupState::none)
            status = app->_usb_transport.mdmBackupStatusText();
        lv_label_set_text(app->_usb_status_label, status);
    }

    if (app->_usb_mode_label != nullptr) {
        const char *mode = "UNKNOWN";

        switch (app->_usb_mode) {
        case USBMode::NO_DEVICE:
            mode = "NO DEVICE";
            break;
        case USBMode::NORMAL:
            mode = "NORMAL";
            break;
        case USBMode::RECOVERY:
            mode = "RECOVERY";
            break;
        case USBMode::DFU:
            mode = "DFU";
            break;
        case USBMode::PURPLE:
            mode = "PURPLE";
            break;
        case USBMode::ANDROID:
            mode = "ANDROID";
            break;
        case USBMode::ANDROID_FASTBOOT:
            mode = "FASTBOOT";
            break;
        case USBMode::ANDROID_DOWNLOAD:
            mode = "DOWNLOAD (ODIN)";
            break;
        case USBMode::QUALCOMM_EDL:
            mode = "EDL 9008";
            break;
        case USBMode::MTK_BOOTROM:
            mode = "MTK BROM";
            break;
        case USBMode::UNKNOWN:
            mode = "UNKNOWN";
            break;
        }

        char mode_text[32];
        snprintf(mode_text, sizeof(mode_text), "MODE: %s", mode);
        lv_label_set_text(app->_usb_mode_label, mode_text);
    }

    if (app->_usb_info_label != nullptr) {
        if (app->_usb_info_label2 != nullptr) {
            // Chia các dòng _usb_info thành 2 cột (nửa đầu trái, nửa sau phải).
            int lines = 1;
            for (const char *p = app->_usb_info; *p; ++p) if (*p == '\n') ++lines;
            int half = (lines + 1) / 2;
            const char *split = app->_usb_info;
            int seen = 0;
            for (const char *p = app->_usb_info; *p; ++p) {
                if (*p == '\n' && ++seen == half) { split = p + 1; break; }
            }
            std::string left(app->_usb_info, split == app->_usb_info ? strlen(app->_usb_info)
                                                                      : (size_t)(split - app->_usb_info));
            // bỏ '\n' cuối cột trái cho gọn
            while (!left.empty() && (left.back() == '\n' || left.back() == ' ')) left.pop_back();
            lv_label_set_text(app->_usb_info_label, left.c_str());
            lv_label_set_text(app->_usb_info_label2, (split != app->_usb_info) ? split : "");
        } else {
            lv_label_set_text(app->_usb_info_label, app->_usb_info);
        }
    }

    HCCHome::updateActionLabels(app);
}

void HCCHome::updateActionLabels(HCCHome *app)
{
    // The RECOVERY button enters recovery in normal mode and exits it in recovery mode.
    if (app->_recovery_button_label != nullptr) {
        lv_label_set_text(app->_recovery_button_label,
                          app->_usb_mode == USBMode::RECOVERY ? "EXIT REC" : "RECOVERY");
    }

    // Android repurposes the MDM slot as "reboot to bootloader"; PURPLE has no Android meaning.
    const bool android = app->_usb_mode == USBMode::ANDROID || app->_usb_mode == USBMode::ANDROID_FASTBOOT;
    if (app->_bootloader_button_label != nullptr) {
        const auto mdm=app->_usb_transport.mdmState();
        const auto operation=app->_usb_transport.mdmBackupState();
        const bool ready=app->_usb_mode==USBMode::NORMAL &&
            mdm==HCCUSBTransport::MdmState::Ready &&
            app->_usb_transport.deviceInfoReady() &&
            operation==HCCUSBTransport::MdmBackupState::none &&
            app->_usb_transport.serialNumber()[0];
        // Bind the ACTIVE MDM action to the Serial shown with this ready state.
        // The transport rechecks it when clicked, so a replaced device is refused.
        if(ready&&!app->_restore_dialog)snprintf(app->_restore_serial,sizeof(app->_restore_serial),"%s",app->_usb_transport.serialNumber());
        else if(!app->_restore_dialog)app->_restore_serial[0]=0;
        const char* label="MDM";bool disabled=false;
        if(android)label=app->_usb_mode==USBMode::ANDROID?"FASTBOOT":"-";
        else if(operation==HCCUSBTransport::MdmBackupState::running){
            label=app->_usb_transport.mdmRestoreMode()?"ACTIVE MDM\nĐang chạy":"BACKUP\nĐang nhận";disabled=true;
        }else if(mdm==HCCUSBTransport::MdmState::Armed){label="MDM\nChờ kết nối";disabled=true;}
        else if(mdm==HCCUSBTransport::MdmState::Opening||mdm==HCCUSBTransport::MdmState::Negotiating){label="MDM\nĐang kiểm tra";disabled=true;}
        else if(mdm==HCCUSBTransport::MdmState::Ready){
            if(operation==HCCUSBTransport::MdmBackupState::done){label=app->_usb_transport.mdmRestoreMode()?"RESTORE\nHoàn tất":"BACKUP\nHoàn tất";disabled=true;}
            else if(ready)label="ACTIVE MDM";
            else{label="MDM\nChờ thông tin";disabled=true;}
        }
        lv_label_set_text(app->_bootloader_button_label,label);
        auto* button=lv_obj_get_parent(app->_bootloader_button_label);
        if(disabled)lv_obj_add_state(button,LV_STATE_DISABLED);
        else lv_obj_clear_state(button,LV_STATE_DISABLED);
    }
    if(app->_restore27_button_label){
        const bool ready=app->_usb_mode==USBMode::NORMAL && app->_usb_transport.mdmState()==HCCUSBTransport::MdmState::Ready &&
            app->_usb_transport.deviceInfoReady() && app->_usb_transport.serialNumber()[0] &&
            app->_usb_transport.mdmBackupState()==HCCUSBTransport::MdmBackupState::none;
        lv_label_set_text(app->_restore27_button_label,app->_usb_transport.mdmRestoreSample17()&&app->_usb_transport.mdmBackupState()==HCCUSBTransport::MdmBackupState::running?"RESTORE iOS27\nĐang chạy":"RESTORE iOS27\nTHỬ (bộ 17)");
        auto* button=lv_obj_get_parent(app->_restore27_button_label);
        if(ready)lv_obj_clear_state(button,LV_STATE_DISABLED);else lv_obj_add_state(button,LV_STATE_DISABLED);
    }
    if (app->_purple_button_label != nullptr) {
        lv_label_set_text(app->_purple_button_label, android ? "-" : "PURPLE");
    }
}

void HCCHome::continueUSBMuxStartup(HCCHome *app)
{
    if (app == nullptr ||
        app->_usb_client == nullptr ||
        app->_usb_device == nullptr ||
        app->_usb_shutdown_requested ||
        app->_usb_device_gone_pending ||
        app->_usb_string_descriptor_pending) {
        return;
    }

    if (!HCCHome::findAppleUSBMuxInterface(app)) {
        snprintf(
            app->_usb_status,
            sizeof(app->_usb_status),
            "USBMUX INTERFACE NOT FOUND"
        );
    } else if (HCCHome::claimUSBInterface(app)) {
        snprintf(
            app->_usb_status,
            sizeof(app->_usb_status),
            "USB INTERFACE READY"
        );

        if (app->_usb_i_serial_number == 0) {
            HCCHome::failUSBStringDescriptorStartup(app, "iSerialNumber is zero");
        } else if (!HCCHome::submitUSBStringDescriptor(
                       app,
                       USBStringDescriptorRequest::LangId,
                       0,
                       0)) {
            HCCHome::failUSBStringDescriptorStartup(app, "LANGID submit failed");
        }
    } else {
        snprintf(
            app->_usb_status,
            sizeof(app->_usb_status),
            "USB INTERFACE CLAIM FAILED"
        );
    }

    lv_async_call(HCCHome::applyUSBResult, app);
}

void HCCHome::failUSBStringDescriptorStartup(HCCHome *app, const char *reason)
{
    if (app == nullptr) {
        return;
    }

    printf("[HCC USB] USB string descriptor startup failed: %s\n", reason);
    snprintf(app->_usb_status, sizeof(app->_usb_status), "USB STRING DESCRIPTOR FAILED");
    lv_async_call(HCCHome::applyUSBResult, app);
}

bool HCCHome::submitUSBStringDescriptor(HCCHome *app, USBStringDescriptorRequest request,
                                         uint8_t string_index, uint16_t lang_id)
{
    static constexpr uint16_t kStringRequestLength = 1024 + sizeof(usb_setup_packet_t);

    if (app == nullptr ||
        app->_usb_client == nullptr ||
        app->_usb_device == nullptr ||
        app->_usb_string_descriptor_pending ||
        app->_usb_string_descriptor_transfer != nullptr ||
        request == USBStringDescriptorRequest::None) {
        return false;
    }

    usb_transfer_t *transfer = nullptr;
    esp_err_t ret = usb_host_transfer_alloc(
        sizeof(usb_setup_packet_t) + kStringRequestLength,
        0,
        &transfer
    );
    if (ret != ESP_OK || transfer == nullptr) {
        printf("[HCC USB] %s descriptor alloc failed: %s\n",
               (request == USBStringDescriptorRequest::LangId) ? "LANGID" : "SERIAL",
               esp_err_to_name(ret));
        return false;
    }

    usb_setup_packet_t *setup = reinterpret_cast<usb_setup_packet_t *>(transfer->data_buffer);
    setup->bmRequestType = 0x80;
    setup->bRequest = 0x06;
    setup->wValue = static_cast<uint16_t>(0x0300 | string_index);
    setup->wIndex = lang_id;
    setup->wLength = kStringRequestLength;

    transfer->device_handle = app->_usb_device;
    transfer->bEndpointAddress = 0x80;
    transfer->num_bytes = sizeof(usb_setup_packet_t) + kStringRequestLength;
    transfer->callback = HCCHome::onUSBStringDescriptorComplete;
    transfer->context = app;

    app->_usb_string_descriptor_transfer = transfer;
    app->_usb_string_descriptor_pending = true;
    app->_usb_string_descriptor_request = request;

    ret = usb_host_transfer_submit_control(app->_usb_client, transfer);
    printf("[HCC USB] %s descriptor submit: %s (wValue=0x%04X wIndex=0x%04X wLength=%u)\n",
           (request == USBStringDescriptorRequest::LangId) ? "LANGID" : "SERIAL",
           esp_err_to_name(ret),
           setup->wValue,
           setup->wIndex,
           static_cast<unsigned>(setup->wLength));
    if (ret != ESP_OK) {
        app->_usb_string_descriptor_pending = false;
        app->_usb_string_descriptor_transfer = nullptr;
        app->_usb_string_descriptor_request = USBStringDescriptorRequest::None;
        usb_host_transfer_free(transfer);
        return false;
    }

    return true;
}

void HCCHome::onUSBStringDescriptorComplete(usb_transfer_t *transfer)
{
    if (transfer == nullptr) {
        return;
    }

    HCCHome *app = static_cast<HCCHome *>(transfer->context);
    if (app == nullptr) {
        usb_host_transfer_free(transfer);
        return;
    }

    const USBStringDescriptorRequest request = app->_usb_string_descriptor_request;
    app->_usb_string_descriptor_pending = false;
    app->_usb_string_descriptor_transfer = nullptr;
    app->_usb_string_descriptor_request = USBStringDescriptorRequest::None;

    const char *request_name = (request == USBStringDescriptorRequest::LangId) ? "LANGID" : "SERIAL";
    const size_t setup_size = sizeof(usb_setup_packet_t);
    const bool completed = transfer->status == USB_TRANSFER_STATUS_COMPLETED;
    const bool has_descriptor_header = transfer->actual_num_bytes >= static_cast<int>(setup_size + 2);
    const uint8_t *descriptor = has_descriptor_header ? transfer->data_buffer + setup_size : nullptr;
    const size_t payload_length = has_descriptor_header
                                      ? static_cast<size_t>(transfer->actual_num_bytes) - setup_size
                                      : 0;
    const bool descriptor_valid = descriptor != nullptr &&
                                  descriptor[0] >= 2 &&
                                  descriptor[0] <= payload_length &&
                                  descriptor[1] == USB_B_DESCRIPTOR_TYPE_STRING;

    printf("[HCC USB] %s descriptor complete: status=%d actual=%u\n",
           request_name,
           static_cast<int>(transfer->status),
           static_cast<unsigned>(transfer->actual_num_bytes));

    if (!completed) {
        usb_host_transfer_free(transfer);
        HCCHome::failUSBStringDescriptorStartup(app, "control transfer failed");
        return;
    }

    if (request == USBStringDescriptorRequest::LangId) {
        if (!descriptor_valid || descriptor[0] < 4 || (descriptor[0] & 1U) != 0) {
            usb_host_transfer_free(transfer);
            HCCHome::failUSBStringDescriptorStartup(app, "LANGID descriptor has no language ID");
            return;
        }

        const uint16_t lang_id = static_cast<uint16_t>(descriptor[2]) |
                                 (static_cast<uint16_t>(descriptor[3]) << 8);
        printf("[HCC USB] LANGID descriptor: lang=0x%04X\n", lang_id);
        usb_host_transfer_free(transfer);

        if (!HCCHome::submitUSBStringDescriptor(
                app,
                USBStringDescriptorRequest::Serial,
                app->_usb_i_serial_number,
                lang_id)) {
            HCCHome::failUSBStringDescriptorStartup(app, "SERIAL submit failed");
        }
        return;
    }

    if (request == USBStringDescriptorRequest::Serial) {
        size_t b_length = 0;
        size_t decoded_chars = 0;
        const AppleUdidDecodeResult decode_result = normalizeAppleUdid(
            descriptor, payload_length, app->_usb_udid, sizeof(app->_usb_udid),
            &b_length, &decoded_chars);
        if (decode_result != AppleUdidDecodeResult::Ok) {
            printf("[HCC USB] SERIAL descriptor parse failed: %s\n",
                   appleUdidDecodeError(decode_result));
            usb_host_transfer_free(transfer);
            HCCHome::failUSBStringDescriptorStartup(app, "SERIAL descriptor cannot form UDID");
            return;
        }
        app->_usb_udid_generation = app->_usb_generation;
        printf("[HCC USB] SERIAL descriptor parsed: bLength=%u chars=%u\n",
               static_cast<unsigned>(b_length), static_cast<unsigned>(decoded_chars));
        printf("[HCC PAIR] UDID READY length=%u\n",
               static_cast<unsigned>(strlen(app->_usb_udid)));
        usb_host_transfer_free(transfer);

        if (!app->_usb_shutdown_requested &&
            !app->_usb_device_gone_pending &&
            app->_usb_device != nullptr) {
            if (!app->_usb_transport.start(
                    app->_usb_device,
                    app->_usb_mux_bulk_out,
                    app->_usb_mux_bulk_in,
                    app->_usb_mux_bulk_in_mps)) {
                snprintf(app->_usb_status, sizeof(app->_usb_status), "USB MUX START FAILED");
                lv_async_call(HCCHome::applyUSBResult, app);
            } else {
                app->_usb_transport.loadPairRecordForReuse(app->_usb_udid, app->_usb_generation);
            }
        }
        return;
    }

    usb_host_transfer_free(transfer);
    HCCHome::failUSBStringDescriptorStartup(app, "unknown string descriptor request");
}

void HCCHome::onUSBGetModeComplete(usb_transfer_t *transfer)
{
    if (transfer == nullptr) {
        return;
    }

    HCCHome *app = static_cast<HCCHome *>(transfer->context);

    if (app == nullptr) {
        usb_host_transfer_free(transfer);
        return;
    }

    app->_usb_get_mode_pending = false;

    if (transfer->status == USB_TRANSFER_STATUS_COMPLETED &&
        transfer->actual_num_bytes >= 4) {
        const uint8_t *data =
            transfer->data_buffer + sizeof(usb_setup_packet_t);

        printf(
            "[HCC USB] GET_MODE complete: status=%d actual=%u data=%02X %02X %02X %02X\n",
            static_cast<int>(transfer->status),
            static_cast<unsigned>(transfer->actual_num_bytes),
            data[0], data[1], data[2], data[3]
        );
    } else {
        printf(
            "[HCC USB] GET_MODE complete: status=%d actual=%u\n",
            static_cast<int>(transfer->status),
            static_cast<unsigned>(transfer->actual_num_bytes)
        );
    }

    app->_usb_get_mode_transfer = nullptr;
    usb_host_transfer_free(transfer);

    if (!app->_usb_shutdown_requested &&
        !app->_usb_device_gone_pending &&
        app->_usb_device != nullptr) {
        HCCHome::continueUSBMuxStartup(app);
    }
}

bool HCCHome::submitUSBGetMode(HCCHome *app)
{
    if (app == nullptr ||
        app->_usb_client == nullptr ||
        app->_usb_device == nullptr ||
        app->_usb_get_mode_pending) {
        return false;
    }

    usb_transfer_t *transfer = nullptr;

    esp_err_t ret = usb_host_transfer_alloc(
        sizeof(usb_setup_packet_t) + 4,
        0,
        &transfer
    );

    if (ret != ESP_OK || transfer == nullptr) {
        printf(
            "[HCC USB] GET_MODE alloc failed: %s\n",
            esp_err_to_name(ret)
        );
        return false;
    }

    usb_setup_packet_t *setup =
        reinterpret_cast<usb_setup_packet_t *>(transfer->data_buffer);

    setup->bmRequestType = 0xC0;
    setup->bRequest = 0x45;
    setup->wValue = 0;
    setup->wIndex = 0;
    setup->wLength = 4;

    transfer->device_handle = app->_usb_device;
    transfer->bEndpointAddress = 0x80;
    transfer->num_bytes = sizeof(usb_setup_packet_t) + 4;
    transfer->callback = HCCHome::onUSBGetModeComplete;
    transfer->context = app;

    app->_usb_get_mode_transfer = transfer;
    app->_usb_get_mode_pending = true;

    ret = usb_host_transfer_submit_control(
        app->_usb_client,
        transfer
    );

    printf(
        "[HCC USB] GET_MODE submit: %s\n",
        esp_err_to_name(ret)
    );

    if (ret != ESP_OK) {
        app->_usb_get_mode_pending = false;
        app->_usb_get_mode_transfer = nullptr;
        usb_host_transfer_free(transfer);
        return false;
    }

    return true;
}

void HCCHome::processUSBNewDevice(HCCHome *app)
{
    if (app == nullptr || app->_usb_client == nullptr || app->_usb_shutdown_requested) {
        return;
    }

    if (!app->_usb_new_device_pending) {
        return;
    }

    // The previous device is still being closed; retry once its handle is released.
    if (app->_usb_device != nullptr) {
        return;
    }

    const uint8_t address = app->_usb_new_device_address;
    app->_usb_new_device_pending = false;
    app->_usb_i_serial_number = 0;

    usb_device_handle_t dev_hdl = nullptr;
    esp_err_t ret = usb_host_device_open(
        app->_usb_client,
        address,
        &dev_hdl
    );

    if (ret == ESP_OK) {
        const usb_device_desc_t *dev_desc = nullptr;
        usb_device_info_t dev_info = {};
        const usb_config_desc_t *config_desc = nullptr;
        bool non_apple = false;

        ret = usb_host_get_device_descriptor(dev_hdl, &dev_desc);
        if (ret == ESP_OK && dev_desc != nullptr) {
            usb_host_device_info(dev_hdl, &dev_info);

            if (usb_host_get_active_config_descriptor(dev_hdl, &config_desc) == ESP_OK && config_desc != nullptr) {
                usb_print_config_descriptor(config_desc, nullptr);
            }

            app->_usb_vid = dev_desc->idVendor;
            app->_usb_pid = dev_desc->idProduct;
            app->_usb_i_serial_number = dev_desc->iSerialNumber;
            app->_usb_mode = HCCHome::detectUSBMode(
                app->_usb_vid,
                app->_usb_pid
            );
            non_apple = app->_usb_vid != 0x05AC;
            if (non_apple) {
                HCCHome::describeNonAppleDevice(app, config_desc, dev_info);
            }
        }

        if (non_apple) {
            // Nothing to claim: the handle stays open only so DEV_GONE closes it.
        } else if (ret == ESP_OK && dev_desc != nullptr) {
            snprintf(
                app->_usb_status,
                sizeof(app->_usb_status),
                "USB DEVICE DETECTED"
            );

            // Device info (Model, SN, IMEI, ...) replaces this once the encrypted session is up.
            snprintf(
                app->_usb_info,
                sizeof(app->_usb_info),
                "%s",
                app->_usb_mode == USBMode::NORMAL ? "Reading device info..." : ""
            );
        } else {
            snprintf(
                app->_usb_status,
                sizeof(app->_usb_status),
                "USB DEVICE OPENED"
            );
            snprintf(
                app->_usb_info,
                sizeof(app->_usb_info),
                "Address: %u\nDescriptor read failed",
                address
            );
        }

        app->_usb_device = dev_hdl;

        if (non_apple) {
            HCCHome::startAndroidSession(app);
            lv_async_call(HCCHome::applyUSBResult, app);
        } else if (app->_usb_vid == 0x05AC) {
            if (!HCCHome::submitUSBGetMode(app)) {
                printf("[HCC USB] GET_MODE submit failed - continuing USBMUX startup\n");
                HCCHome::continueUSBMuxStartup(app);
            }
        } else {
            HCCHome::continueUSBMuxStartup(app);
        }
    } else {
        snprintf(
            app->_usb_status,
            sizeof(app->_usb_status),
            "USB OPEN FAILED"
        );
        snprintf(
            app->_usb_info,
            sizeof(app->_usb_info),
            "Address: %u\nError: %s",
            address,
            esp_err_to_name(ret)
        );
        lv_async_call(HCCHome::applyUSBResult, app);
    }
}

void HCCHome::onUSBClientEvent(const usb_host_client_event_msg_t *event_msg, void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app == nullptr || event_msg == nullptr) {
        return;
    }

    if (event_msg->event == USB_HOST_CLIENT_EVENT_NEW_DEV) {
        if (app->_usb_shutdown_requested) {
            return;
        }

        // One device at a time: a second device (e.g. through a hub) must not reset the
        // active device's session state or replace its handle. It is left unopened.
        if (app->_usb_device != nullptr && !app->_usb_device_gone_pending) {
            printf("[HCC USB] Ignoring new device at address %u: another device is active\n",
                   event_msg->new_dev.address);
            return;
        }

        ++app->_usb_generation;
        if (app->_usb_generation == 0) {
            ++app->_usb_generation;
        }
        app->_pair_credentials.setActiveGeneration(app->_usb_generation);
        app->_usb_udid_generation = 0;
        memset(app->_usb_udid, 0, sizeof(app->_usb_udid));
        app->_usb_new_device_address = event_msg->new_dev.address;
        app->_usb_new_device_pending = true;
        app->_usb_session_reported = false;
        app->_usb_battery_reported = false;
        app->_recovery_exit_requested = false;
        app->_recovery_exit_active = false;
        app->_recovery_exit_step = 0;
    } else if (event_msg->event == USB_HOST_CLIENT_EVENT_DEV_GONE) {
        // Only the device this client opened; anything else must not clear its state.
        if (event_msg->dev_gone.dev_hdl != app->_usb_device) {
            return;
        }

        ++app->_usb_generation;
        if (app->_usb_generation == 0) {
            ++app->_usb_generation;
        }
        app->_pair_credentials.setActiveGeneration(app->_usb_generation);
        app->_usb_udid_generation = 0;
        memset(app->_usb_udid, 0, sizeof(app->_usb_udid));
        app->_usb_transport.stopForDeviceGone();
        app->_adb.stopForDeviceGone();
        app->_fastboot.stopForDeviceGone();
        app->_android_action_requested = AndroidAction::None;
        app->_usb_device_gone_pending = true;
        app->_usb_mode = USBMode::NO_DEVICE;
        app->_usb_vid = 0;
        app->_usb_pid = 0;
        app->_usb_session_reported = false;
        app->_usb_battery_reported = false;

        snprintf(
            app->_usb_status,
            sizeof(app->_usb_status),
            "USB DEVICE REMOVED"
        );
        snprintf(
            app->_usb_info,
            sizeof(app->_usb_info),
            "No USB device detected"
        );
        lv_async_call(HCCHome::applyUSBResult, app);
    }
}

void HCCHome::onUSBClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) {
        return;
    }
    app->showUSB();
    if (!app->_usb_client_registered && app->_usb_client_task == nullptr) {
        app->_usb_shutdown_requested = false;
        BaseType_t task_created = xTaskCreatePinnedToCore(
            HCCHome::usbClientTask,
            "hcc_usb_client",
            6144,
            app,
            5,
            &app->_usb_client_task,
            HCC_CORE_WORK
        );
        if (task_created != pdPASS) {
            app->_usb_client_task = nullptr;
            printf("[HCC USB] Client task creation failed\n");
        }
    }
}

void HCCHome::onI2CClicked(lv_event_t *event)
{
    HCCHome *app =
        static_cast<HCCHome *>(
            lv_event_get_user_data(event)
        );

    if (app == nullptr) {
        return;
    }

    app->showI2C();
}

void HCCHome::onRffeClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr) {
        return;
    }
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCRffeView::show(app->_screen, onBackClicked, app);
}

void HCCHome::onSpmiClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr) {
        return;
    }
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCSpmiView::show(app->_screen, onBackClicked, app);
}

void HCCHome::onLogicClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr) {
        return;
    }
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCLogicView::show(app->_screen, onBackClicked, app);
}

void HCCHome::onI2CScopeClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr) {
        return;
    }
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCI2CScopeView::show(app->_screen, onI2CScopeBack, app, i2cBusForScope, app);
}

void HCCHome::onI2CScopeBack(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app != nullptr) {
        app->showI2C();
    }
}

void HCCHome::onI2CMonitorClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr) {
        return;
    }
    // GIÁM SÁT dùng PARLIO trên GPIO2/3; giải phóng bus i2c master (SCAN) đang giữ 2/3 để tránh xung đột chân.
    if (app->_external_i2c_bus != nullptr) {
        i2c_master_bus_reset(app->_external_i2c_bus);  // dọn ngắt/giao dịch treo trước khi gỡ (tránh panic hw=0)
        i2c_del_master_bus(app->_external_i2c_bus);
        app->_external_i2c_bus = nullptr;
    }
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCI2CMonitorView::show(app->_screen, onI2CMonitorBack, app);
}

void HCCHome::onI2CMonitorBack(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app != nullptr) {
        app->showI2C();
    }
}

void HCCHome::onI2CRegClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr) {
        return;
    }
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCI2CRegView::show(app->_screen, onI2CRegBack, app);
}

void HCCHome::onI2CRegBack(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app != nullptr) {
        app->showI2C();
    }
}

void HCCHome::onI2CMapClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr) {
        return;
    }
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCI2CMapView::show(app->_screen, onI2CMapBack, app);
}

void HCCHome::onI2CMapBack(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app != nullptr) {
        app->showI2C();
    }
}

// Gọi từ task chụp sóng (nhân 0): dùng chung bus GPIO2/3 với I2C SCANNER / EEPROM.
void *HCCHome::i2cBusForScope(void *user)
{
    HCCHome *app = static_cast<HCCHome *>(user);
    return app != nullptr ? static_cast<void *>(app->ensureI2CBus()) : nullptr;
}

// UART BASEBAND: đọc log UART modem qua cổng J-DEBUG (dùng tile BASEBAND).
void HCCHome::onUartBBClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr) {
        return;
    }
    // UART dùng dây SDATA (GPIO3); giải phóng bus i2c master (SCAN/EEPROM) nếu đang giữ 2/3 để tránh xung đột chân.
    if (app->_external_i2c_bus != nullptr) {
        i2c_master_bus_reset(app->_external_i2c_bus);
        i2c_del_master_bus(app->_external_i2c_bus);
        app->_external_i2c_bus = nullptr;
    }
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCUartBBView::show(app->_screen, onBackClicked, app);
}

void HCCHome::onNorFlashClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr) {
        return;
    }
    // NOR FLASH (SPI bit-bang) dùng GPIO2/3/4/5 - giải phóng bus i2c cứng nếu đang giữ (tránh xung đột chân).
    if (app->_external_i2c_bus != nullptr) {
        i2c_master_bus_reset(app->_external_i2c_bus);
        i2c_del_master_bus(app->_external_i2c_bus);
        app->_external_i2c_bus = nullptr;
    }
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCSpiNorView::show(app->_screen, onBackClicked, app);
}

// EEPROM: trả bus theo hướng SCL/SDA yêu cầu (tự đảo khi dò không thấy chip).
void *HCCHome::i2cBusForEeprom(void *user, bool swap)
{
    HCCHome *app = static_cast<HCCHome *>(user);
    return app != nullptr ? static_cast<void *>(app->ensureI2CBus(swap)) : nullptr;
}

void HCCHome::onEepromClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr) {
        return;
    }
    // EEPROM TOOL (HCCEepromView): I2C bit-bang qua mạch chuyển mức RFFE (GPIO2/3 + DIR). Giải phóng bus
    // i2c cứng nếu màn trước đang giữ GPIO2/3 (tránh xung đột với bit-bang).
    if (app->_external_i2c_bus != nullptr) {
        i2c_master_bus_reset(app->_external_i2c_bus);
        i2c_del_master_bus(app->_external_i2c_bus);
        app->_external_i2c_bus = nullptr;
    }
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCEepromView::show(app->_screen, onBackClicked, app, i2cBusForEeprom, app);
}

// Shared setup for both EEPROM operations: mark busy, show status, disable both buttons.
void HCCHome::beginEepromOp(const char *status)
{
    _eeprom_busy = true;
    snprintf(_eeprom_status, sizeof(_eeprom_status), "%s", status);
    if (_eeprom_status_label != nullptr) {
        lv_label_set_text(_eeprom_status_label, _eeprom_status);
    }
    if (_eeprom_result_label != nullptr) {
        lv_label_set_text(_eeprom_result_label, "Vui lòng chờ...");
    }
    if (_eeprom_button != nullptr) {
        lv_obj_add_state(_eeprom_button, LV_STATE_DISABLED);
    }
    if (_eeprom_program_button != nullptr) {
        lv_obj_add_state(_eeprom_program_button, LV_STATE_DISABLED);
    }
}

void HCCHome::onEepromDumpClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_eeprom_busy) {
        return;
    }
    // Reading cancels any pending write confirmation.
    app->_eeprom_program_confirm_pending = false;
    app->beginEepromOp("Đang đọc EEPROM...");
    xTaskCreatePinnedToCore(eepromTask, "hcc_eeprom", 6144, app, 5, nullptr, HCC_CORE_WORK);
}

void HCCHome::onEepromProgramClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_eeprom_busy) {
        return;
    }

    // First tap arms a 5s confirmation window; a second tap within it starts the write.
    if (!app->_eeprom_program_confirm_pending ||
        lv_tick_elaps(app->_eeprom_program_confirm_tick) > 5000) {
        app->_eeprom_program_confirm_pending = true;
        app->_eeprom_program_confirm_tick = lv_tick_get();
        snprintf(app->_eeprom_status, sizeof(app->_eeprom_status),
                 "Bấm lần nữa để xác nhận GHI");
        if (app->_eeprom_status_label != nullptr) {
            lv_label_set_text(app->_eeprom_status_label, app->_eeprom_status);
        }
        return;
    }

    app->_eeprom_program_confirm_pending = false;
    app->beginEepromOp("Đang ghi EEPROM...");
    xTaskCreatePinnedToCore(eepromProgramTask, "hcc_eeprom_wr", 6144, app, 5, nullptr, HCC_CORE_WORK);
}

void HCCHome::onBackClicked(lv_event_t *event)
{
    HCCHome *app =
        static_cast<HCCHome *>(
            lv_event_get_user_data(event)
        );

    if (app == nullptr) {
        return;
    }

    app->showHome();
}

// UI task. Arms a 5 s confirmation on the first tap and hands the action to the USB task on
// the second. Returns false when the connected device is not an Android phone.
bool HCCHome::requestAndroidAction(HCCHome *app, AndroidAction action)
{
    const bool adb_mode = app->_usb_mode == USBMode::ANDROID;
    const bool fastboot_mode = app->_usb_mode == USBMode::ANDROID_FASTBOOT;
    if (!adb_mode && !fastboot_mode) {
        return false;
    }

    const char *name = action == AndroidAction::Reboot     ? "REBOOT"
                       : action == AndroidAction::Recovery ? "RECOVERY"
                                                           : "FASTBOOT";
    char text[96];
    auto show = [app](const char *message) {
        if (app->_usb_status_label != nullptr) {
            lv_label_set_text(app->_usb_status_label, message);
        }
    };

    if (fastboot_mode && action == AndroidAction::Bootloader) {
        show("Máy đang ở chế độ FASTBOOT");
        return true;
    }

    const HCCAdbClient::State adb_state = app->_adb.state();
    const HCCFastbootClient::State fastboot_state = app->_fastboot.state();
    const bool ready = adb_mode ? (adb_state == HCCAdbClient::State::ReadingInfo ||
                                   adb_state == HCCAdbClient::State::Ready)
                                : (fastboot_state == HCCFastbootClient::State::Reading ||
                                   fastboot_state == HCCFastbootClient::State::Ready);
    if (!ready) {
        app->_android_confirm_action = AndroidAction::None;
        snprintf(text, sizeof(text), adb_mode ? "%s: cần bật gỡ lỗi USB và bấm Cho phép" : "%s: chưa sẵn sàng",
                 name);
        show(text);
        return true;
    }

    if (app->_android_confirm_action != action || lv_tick_elaps(app->_recovery_confirm_tick) > 5000) {
        app->_android_confirm_action = action;
        app->_recovery_confirm_tick = lv_tick_get();
        snprintf(text, sizeof(text), "Bấm %s lần nữa để xác nhận", name);
        show(text);
        return true;
    }

    app->_android_confirm_action = AndroidAction::None;
    app->_android_action_requested = action;
    if (app->_usb_client_registered && app->_usb_client != nullptr) {
        usb_host_client_unblock(app->_usb_client);
    }
    snprintf(text, sizeof(text), "ĐANG GỬI LỆNH %s...", name);
    show(text);
    return true;
}

// USB client task: sends the reboot request over ADB or fastboot.
void HCCHome::performAndroidAction(HCCHome *app, AndroidAction action)
{
    bool sent = false;
    if (app->_usb_mode == USBMode::ANDROID) {
        const char *service = action == AndroidAction::Reboot     ? "reboot:"
                              : action == AndroidAction::Recovery ? "reboot:recovery"
                                                                  : "reboot:bootloader";
        sent = app->_adb.runService(service);
    } else if (app->_usb_mode == USBMode::ANDROID_FASTBOOT) {
        const char *command = action == AndroidAction::Reboot     ? "reboot"
                              : action == AndroidAction::Recovery ? "reboot-recovery"
                                                                  : "reboot-bootloader";
        sent = app->_fastboot.sendCommand(command);
    }
    snprintf(app->_usb_status, sizeof(app->_usb_status), "%s",
             sent ? "ĐÃ GỬI LỆNH - chờ máy khởi động lại" : "KHÔNG GỬI ĐƯỢC LỆNH");
    lv_async_call(HCCHome::applyUSBResult, app);
}

void HCCHome::onBootloaderClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app != nullptr) {
        if (lv_event_get_code(event) == LV_EVENT_LONG_PRESSED) {
            if (app->_usb_mode == USBMode::NORMAL && app->_usb_transport.mdmState() == HCCUSBTransport::MdmState::Ready) {
                app->showRestoreConfirm();
                if (app->_usb_client_registered && app->_usb_client) usb_host_client_unblock(app->_usb_client);
            }
            return;
        }
        if (!HCCHome::requestAndroidAction(app, AndroidAction::Bootloader)) {
            HCCHome::onMdmClicked(event);
        }
    }
}

void HCCHome::onRebootClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app != nullptr) {
        HCCHome::requestAndroidAction(app, AndroidAction::Reboot);
    }
}

void HCCHome::onRestoreDialogDeleted(lv_event_t* event){
    auto* app=static_cast<HCCHome*>(lv_event_get_user_data(event));
    if(app&&app->_restore_dialog==lv_event_get_target(event))app->_restore_dialog=nullptr;
}
void HCCHome::onRestoreCancel(lv_event_t* event){
    auto* app=static_cast<HCCHome*>(lv_event_get_user_data(event));
    if(app&&app->_restore_dialog)lv_obj_del(app->_restore_dialog);
}
void HCCHome::onRestoreConfirm(lv_event_t* event){
    auto* app=static_cast<HCCHome*>(lv_event_get_user_data(event));if(!app)return;
    const bool sent=app->_usb_mode==USBMode::NORMAL&&app->_usb_transport.requestMdmRestore(app->_restore_serial);
    if(app->_restore_dialog)lv_obj_del(app->_restore_dialog);
    if(app->_usb_status_label)lv_label_set_text(app->_usb_status_label,sent?app->_usb_transport.mdmBackupStatusText():"Không chạy Restore: thiết bị/phiên đã thay đổi");
    HCCHome::updateActionLabels(app);
    if(sent&&app->_usb_client_registered&&app->_usb_client)usb_host_client_unblock(app->_usb_client);
}
void HCCHome::onRestore27Clicked(lv_event_t* event){
    auto* app=static_cast<HCCHome*>(lv_event_get_user_data(event));if(!app)return;
    const bool sent=app->_usb_mode==USBMode::NORMAL && app->_usb_transport.deviceInfoReady() &&
        app->_usb_transport.requestMdmRestore(app->_restore_serial,true);
    if(app->_usb_status_label)lv_label_set_text(app->_usb_status_label,sent?"Restore thử: bộ restoremdm17 (chưa xác nhận iOS 27)":"Không chạy Restore: thiết bị/phiên chưa sẵn sàng");
    HCCHome::updateActionLabels(app);
    if(sent&&app->_usb_client_registered&&app->_usb_client)usb_host_client_unblock(app->_usb_client);
}
void HCCHome::onCaptureConfirm(lv_event_t* event){
    auto* app=static_cast<HCCHome*>(lv_event_get_user_data(event));if(!app)return;
    const bool sent=app->_usb_mode==USBMode::NORMAL&&app->_usb_transport.requestMdmBackup();
    if(app->_restore_dialog)lv_obj_del(app->_restore_dialog);
    if(app->_usb_status_label)lv_label_set_text(app->_usb_status_label,sent?app->_usb_transport.mdmBackupStatusText():"Không chạy Backup: phiên không sẵn sàng");
    if(sent&&app->_usb_client_registered&&app->_usb_client)usb_host_client_unblock(app->_usb_client);
}
void HCCHome::showRestoreConfirm(){
    if(_restore_dialog||!_screen||_usb_transport.mdmBackupState()!=HCCUSBTransport::MdmBackupState::none)return;
    snprintf(_restore_serial,sizeof(_restore_serial),"%s",_usb_transport.serialNumber());
    _restore_dialog=lv_obj_create(_screen);lv_obj_set_size(_restore_dialog,LV_PCT(100),LV_PCT(100));lv_obj_center(_restore_dialog);
    lv_obj_set_style_bg_color(_restore_dialog,lv_color_hex(HCC_BG),0);lv_obj_clear_flag(_restore_dialog,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(_restore_dialog,onRestoreDialogDeleted,LV_EVENT_DELETE,this);
    auto* title=lv_label_create(_restore_dialog);lv_obj_set_style_text_font(title,&lv_font_be_vietnam_22,0);
    lv_label_set_text(title,"RESTORE THỬ TỪ BACKUP MẪU");lv_obj_align(title,LV_ALIGN_TOP_MID,0,15);
    auto* text=lv_label_create(_restore_dialog);lv_obj_set_width(text,LV_PCT(92));lv_obj_set_style_text_font(text,&lv_font_be_vietnam_18,0);
    char details[850];snprintf(details,sizeof(details),
        "Thiết bị: %s\nNguồn SD: /hcc_restore/restoremdm\n\nRestore có thể thay đổi hoặc ghi đè dữ liệu/cài đặt iPad.\nChỉ thử trên máy đã sao lưu riêng. Chưa xác nhận tương thích.\n\nHCC gửi ngay, kiểm tra tệp khi iPad yêu cầu.\nMáy có thể tự khởi động lại. Không đồng nghĩa đã gỡ MDM.\n\nChọn NHẬN BACKUP để lưu dữ liệu vào SD như trước.",_restore_serial[0]?_restore_serial:"chưa có Serial - không thể Restore");
    lv_label_set_text(text,details);lv_obj_align(text,LV_ALIGN_TOP_LEFT,20,60);
    auto make=[this](const char* name,lv_event_cb_t callback,int x,int width){
        auto* button=lv_btn_create(_restore_dialog);lv_obj_set_size(button,width,58);lv_obj_align(button,LV_ALIGN_BOTTOM_LEFT,x,-12);
        lv_obj_add_event_cb(button,callback,LV_EVENT_CLICKED,this);auto* label=lv_label_create(button);
        lv_obj_set_style_text_font(label,&lv_font_be_vietnam_18,0);lv_label_set_text(label,name);lv_obj_center(label);return button;
    };
    make("HỦY",onRestoreCancel,20,140);make("NHẬN BACKUP",onCaptureConfirm,190,240);
    auto* confirm=make("TÔI ĐỒNG Ý RESTORE THỬ",onRestoreConfirm,460,460);
    lv_obj_set_style_bg_color(confirm,lv_color_hex(0xB03A2E),0);
    if(!_restore_serial[0])lv_obj_add_state(confirm,LV_STATE_DISABLED);
}

void HCCHome::onMdmClicked(lv_event_t *event)
{
    auto *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    if(app->_usb_mode!=USBMode::NORMAL&&app->_usb_mode!=USBMode::NO_DEVICE)return;
    const auto operation=app->_usb_transport.mdmBackupState();
    if(operation==HCCUSBTransport::MdmBackupState::running){
        if(app->_usb_status_label)lv_label_set_text(app->_usb_status_label,app->_usb_transport.mdmBackupStatusText());
        return;
    }
    if(app->_usb_transport.mdmState()==HCCUSBTransport::MdmState::Ready){
        if(operation==HCCUSBTransport::MdmBackupState::none&&app->_usb_transport.deviceInfoReady()&&app->_restore_serial[0]){
            // The second short press is the user's explicit Restore action.
            HCCHome::onRestoreConfirm(event);
        }
        HCCHome::updateActionLabels(app);
        return;
    }
    if (HCCBackupSdSelfTest::result() == HCCBackupSdSelfTest::Result::running) {
        if (app->_usb_status_label) lv_label_set_text(app->_usb_status_label, HCCBackupSdSelfTest::statusText());
        return;
    }
    HCCBackupSdSelfTest::clear();
    app->_usb_transport.requestMdmProbe();
    HCCHome::updateActionLabels(app);
    if (app->_usb_status_label != nullptr) {
        lv_label_set_text(app->_usb_status_label, app->_usb_transport.mdmStatusText());
    }
    if (app->_usb_client_registered && app->_usb_client != nullptr) {
        usb_host_client_unblock(app->_usb_client);
    }
}

void HCCHome::onRecoveryClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) {
        return;
    }

    if (HCCHome::requestAndroidAction(app, AndroidAction::Recovery)) {
        return;
    }

    // Exit (recovery mode) uses iBoot control commands and needs no session; only the
    // enter path requires the encrypted session to be up.
    const bool in_recovery = (app->_usb_mode == USBMode::RECOVERY);
    if (!in_recovery && !app->_usb_transport.sessionEstablished()) {
        app->_recovery_confirm_pending = false;
        if (app->_usb_status_label != nullptr) {
            lv_label_set_text(app->_usb_status_label, "RECOVERY: chưa sẵn sàng");
        }
        return;
    }

    // First tap arms a 5s confirmation window; a second tap within it sends the request.
    if (!app->_recovery_confirm_pending || lv_tick_elaps(app->_recovery_confirm_tick) > 5000) {
        app->_recovery_confirm_pending = true;
        app->_recovery_confirm_tick = lv_tick_get();
        if (app->_usb_status_label != nullptr) {
            lv_label_set_text(app->_usb_status_label, "Bấm RECOVERY lần nữa để xác nhận");
        }
        return;
    }

    app->_recovery_confirm_pending = false;

    // In recovery mode the same button exits recovery via iBoot commands.
    if (in_recovery) {
        app->_recovery_exit_requested = true;
        if (app->_usb_client_registered && app->_usb_client != nullptr) {
            usb_host_client_unblock(app->_usb_client);
        }
        if (app->_usb_status_label != nullptr) {
            lv_label_set_text(app->_usb_status_label, "ĐANG THOÁT RECOVERY...");
        }
        return;
    }

    if (app->_usb_transport.requestEnterRecovery()) {
        // Wake the USB client so the queued request is flushed over the session.
        if (app->_usb_client_registered && app->_usb_client != nullptr) {
            usb_host_client_unblock(app->_usb_client);
        }
        if (app->_usb_status_label != nullptr) {
            lv_label_set_text(app->_usb_status_label, "ĐANG VÀO RECOVERY...");
        }
    } else if (app->_usb_status_label != nullptr) {
        lv_label_set_text(app->_usb_status_label, "RECOVERY: chưa sẵn sàng");
    }
}

bool HCCHome::submitRecoveryExitCommand(HCCHome *app)
{
    static const char *const kExitCommands[] = {"setenv auto-boot true", "saveenv", "reboot"};
    if (app == nullptr || app->_usb_client == nullptr || app->_usb_device == nullptr) {
        if (app != nullptr) app->_recovery_exit_active = false;
        return false;
    }
    if (app->_recovery_exit_step >= 3) {
        app->_recovery_exit_active = false;
        return true;
    }

    const char *command = kExitCommands[app->_recovery_exit_step];
    const size_t command_length = strlen(command) + 1;  // include the NUL iBoot expects

    usb_transfer_t *transfer = nullptr;
    esp_err_t ret = usb_host_transfer_alloc(sizeof(usb_setup_packet_t) + command_length, 0, &transfer);
    if (ret != ESP_OK || transfer == nullptr) {
        printf("[HCC RECOVERY] exit cmd alloc failed: %s\n", esp_err_to_name(ret));
        app->_recovery_exit_active = false;
        return false;
    }

    usb_setup_packet_t *setup = reinterpret_cast<usb_setup_packet_t *>(transfer->data_buffer);
    setup->bmRequestType = 0x40;  // host-to-device, vendor, device
    setup->bRequest = 0;
    setup->wValue = 0;
    setup->wIndex = 0;
    setup->wLength = static_cast<uint16_t>(command_length);
    memcpy(transfer->data_buffer + sizeof(usb_setup_packet_t), command, command_length);

    transfer->device_handle = app->_usb_device;
    transfer->bEndpointAddress = 0x00;  // control OUT
    transfer->num_bytes = sizeof(usb_setup_packet_t) + command_length;
    transfer->callback = HCCHome::onRecoveryExitComplete;
    transfer->context = app;

    app->_recovery_exit_transfer = transfer;
    ret = usb_host_transfer_submit_control(app->_usb_client, transfer);
    if (ret != ESP_OK) {
        printf("[HCC RECOVERY] exit cmd submit failed: %s\n", esp_err_to_name(ret));
        usb_host_transfer_free(transfer);
        app->_recovery_exit_transfer = nullptr;
        app->_recovery_exit_active = false;
        return false;
    }
    printf("[HCC RECOVERY] exit cmd: %s\n", command);
    return true;
}

void HCCHome::onRecoveryExitComplete(usb_transfer_t *transfer)
{
    if (transfer == nullptr) {
        return;
    }
    HCCHome *app = static_cast<HCCHome *>(transfer->context);
    printf("[HCC RECOVERY] exit cmd complete: status=%d\n", static_cast<int>(transfer->status));
    usb_host_transfer_free(transfer);
    if (app == nullptr) {
        return;
    }
    app->_recovery_exit_transfer = nullptr;
    // Advance regardless of status so 'reboot' still runs even if an earlier command stalls.
    app->_recovery_exit_step++;
    if (app->_recovery_exit_step < 3 && !app->_usb_shutdown_requested && app->_usb_device != nullptr) {
        HCCHome::submitRecoveryExitCommand(app);
    } else {
        app->_recovery_exit_active = false;
        printf("[HCC RECOVERY] exit sequence done\n");
    }
}

bool HCCHome::back(void)
{
    notifyCoreClosed();
    return true;
}

bool HCCHome::close(void)
{
    // Brookesia cleans the app's LVGL objects after this returns; detach the label
    // pointers so the background USB client task never writes to freed objects.
    _usb_status_label = nullptr;
    _usb_info_label = nullptr;
    _usb_info_label2 = nullptr;
    _usb_mode_label = nullptr;
    _recovery_button_label = nullptr;
    _bootloader_button_label = nullptr;
    _restore27_button_label = nullptr;
    _purple_button_label = nullptr;
    _reboot_button_label = nullptr;
    _scan_status_label = nullptr;
    _scan_result_label = nullptr;
    _scan_button = nullptr;
    _hw_sensors_status = nullptr;
    _hw_faceid_status = nullptr;
    _hw_baseband_status = nullptr;
    _hw_battery_status = nullptr;
    _hw_camera_status = nullptr;
    _hw_session_label = nullptr;
    _hw_dialog = nullptr;
    _panic_file_dropdown = nullptr;
    _panic_status_label = nullptr;
    _panic_url_label = nullptr;
    _panic_analyze_button = nullptr;
    _panic_error_label = nullptr;
    _panic_cause_label = nullptr;
    _panic_repair_label = nullptr;
    _panic_conf_label = nullptr;
    _panic_tier_label = nullptr;
    _panic_apikey_dialog = nullptr;
    _panic_apikey_input = nullptr;
    _panic_keyboard = nullptr;
    _panic_view_dialog = nullptr;
    _panic_detail_dialog = nullptr;
    _case_dialog = nullptr;
    _case_text = nullptr;
    _case_area = nullptr;
    _case_sel_btn = nullptr;
    _case_confirm = nullptr;
    _pi_conf = nullptr;
    _repair_dialog = nullptr;
    _repair_kb = nullptr;
    _repair_model = nullptr;
    _repair_sig = nullptr;
    _repair_action = nullptr;
    _repair_note = nullptr;
    _pi_list = nullptr;
    _pi_list_count = nullptr;
    _pi_model = nullptr;
    _pi_ios = nullptr;
    _pi_soc = nullptr;
    _pi_file = nullptr;
    _pi_sev = nullptr;
    _pi_sevsub = nullptr;
    _pi_keystr = nullptr;
    _pi_cause = nullptr;
    _pi_check = nullptr;
    _pi_kb = nullptr;
    _pi_conclusion = nullptr;
    _pi_ai = nullptr;
    _pi_detail = nullptr;

    // Dừng HTTP server nhận panic khi đóng app.
    HCCPanicServer::stop();

    if (_usb_device == nullptr) {
        // No device attached: stopping the client now is safe.
        _usb_close_pending = false;
        requestUSBClientShutdown();
    } else {
        // A device is still attached. Deregistering the client now would make the
        // USB host free a present device and later abort in the hub driver, so keep
        // the client running and shut it down once the device is removed.
        _usb_close_pending = true;
    }
    return true;
}

void HCCHome::requestUSBClientShutdown()
{
    _usb_shutdown_requested = true;

    if (_usb_client_registered && _usb_client != nullptr) {
        esp_err_t ret = usb_host_client_unblock(_usb_client);
        if (ret != ESP_OK) {
            printf("[HCC USB] Client unblock failed: %s\n", esp_err_to_name(ret));
        }
    }
}
void HCCHome::showUSB()
{
    if (_screen == nullptr) {
        return;
    }

    _usb_status_label = nullptr;
    _usb_info_label = nullptr;
    _usb_info_label2 = nullptr;
    _usb_mode_label = nullptr;
    _recovery_button_label = nullptr;
    _bootloader_button_label = nullptr;
    _restore27_button_label = nullptr;
    _purple_button_label = nullptr;
    _reboot_button_label = nullptr;

    lv_obj_clean(_screen);

    lv_obj_set_style_bg_color(
        _screen,
        lv_color_hex(0x101820),
        0
    );

    /* Header */
    lv_obj_t *title = lv_label_create(_screen);
    lv_label_set_text(title, "USB HUB");
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 28, 18);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(title, &lv_font_be_vietnam_28, 0);

    lv_obj_t *subtitle = lv_label_create(_screen);
    lv_label_set_text(subtitle, "APPLE DEVICE REPAIR");
    lv_obj_align(subtitle, LV_ALIGN_TOP_LEFT, 30, 55);
    lv_obj_set_style_text_color(subtitle, lv_color_hex(0x7F96A8), 0);
    lv_obj_set_style_text_font(subtitle, &lv_font_be_vietnam_18, 0);

    _usb_status_label = lv_label_create(_screen);
    lv_label_set_text(_usb_status_label, "USB HOST READY");
    lv_obj_align(_usb_status_label, LV_ALIGN_TOP_RIGHT, -30, 24);
    lv_obj_set_style_text_color(_usb_status_label, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(_usb_status_label, &lv_font_be_vietnam_18, 0);

    /* Device information panel: full chiều ngang, hiển thị 2 cột (bỏ panel MODE) */
    lv_obj_t *device_panel = lv_obj_create(_screen);
    lv_obj_set_size(device_panel, 968, 258);
    lv_obj_align(device_panel, LV_ALIGN_TOP_LEFT, 28, 95);
    lv_obj_set_style_bg_color(device_panel, lv_color_hex(0x182630), 0);
    lv_obj_set_style_border_width(device_panel, 1, 0);
    lv_obj_set_style_border_color(device_panel, lv_color_hex(0x304553), 0);
    lv_obj_set_style_radius(device_panel, 12, 0);
    lv_obj_clear_flag(device_panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *device_title = lv_label_create(device_panel);
    lv_label_set_text(device_title, "DEVICE");
    lv_obj_align(device_title, LV_ALIGN_TOP_LEFT, 18, 14);
    lv_obj_set_style_text_color(device_title, lv_color_hex(0x7F96A8), 0);
    lv_obj_set_style_text_font(device_title, &lv_font_be_vietnam_18, 0);

    // Cột 1 (trái)
    _usb_info_label = lv_label_create(device_panel);
    lv_label_set_text(_usb_info_label, "No USB device detected");
    lv_obj_align(_usb_info_label, LV_ALIGN_TOP_LEFT, 18, 46);
    lv_obj_set_width(_usb_info_label, 460);
    lv_obj_set_style_text_color(_usb_info_label, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(_usb_info_label, &lv_font_be_vietnam_16, 0);
    lv_obj_set_style_text_line_space(_usb_info_label, 2, 0);

    // Cột 2 (phải)
    _usb_info_label2 = lv_label_create(device_panel);
    lv_label_set_text(_usb_info_label2, "");
    lv_obj_align(_usb_info_label2, LV_ALIGN_TOP_LEFT, 500, 46);
    lv_obj_set_width(_usb_info_label2, 448);
    lv_obj_set_style_text_color(_usb_info_label2, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(_usb_info_label2, &lv_font_be_vietnam_16, 0);
    lv_obj_set_style_text_line_space(_usb_info_label2, 2, 0);

    _usb_mode_label = nullptr;  // đã bỏ panel CURRENT MODE

    /* Repair action area */
    lv_obj_t *action_title = lv_label_create(_screen);
    lv_label_set_text(action_title, "REPAIR ACTIONS");
    lv_obj_align(action_title, LV_ALIGN_TOP_LEFT, 28, 362);
    lv_obj_set_style_text_color(action_title, lv_color_hex(0x7F96A8), 0);
    lv_obj_set_style_text_font(action_title, &lv_font_be_vietnam_18, 0);

    const char *action_names[] = {
        "RECOVERY",
        "MDM",
        "PURPLE",
        "REBOOT",
        "RESTORE iOS27\nTHỬ (bộ 17)"
    };

    const int action_x[] = {
        28, 224, 420, 616, 812
    };

    for (int i = 0; i < 5; ++i) {
        lv_obj_t *button = lv_btn_create(_screen);
        lv_obj_set_size(button, 174, 72);
        lv_obj_align(
            button,
            LV_ALIGN_TOP_LEFT,
            action_x[i],
            395
        );

        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, action_names[i]);
        lv_obj_center(label);
        lv_obj_set_style_text_font(label, &lv_font_be_vietnam_16, 0);

        // MDM: first short press arms the probe; Ready + device info shows
        // ACTIVE MDM, whose next short press starts Restore. Long press keeps
        // the advanced capture/Restore dialog. Android retains FASTBOOT.
        if (i == 0) {
            _recovery_button_label = label;
            lv_obj_add_event_cb(button, onRecoveryClicked, LV_EVENT_CLICKED, this);
        } else if (i == 1) {
            _bootloader_button_label = label;
            lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
            lv_obj_add_event_cb(button, onBootloaderClicked, LV_EVENT_SHORT_CLICKED, this);
            lv_obj_add_event_cb(button, onBootloaderClicked, LV_EVENT_LONG_PRESSED, this);
        } else if (i == 2) {
            _purple_button_label = label;
        } else if(i==3) {
            _reboot_button_label = label;
            lv_obj_add_event_cb(button, onRebootClicked, LV_EVENT_CLICKED, this);
        } else {
            _restore27_button_label=label;
            lv_obj_set_style_text_align(label,LV_TEXT_ALIGN_CENTER,0);
            lv_obj_add_event_cb(button,onRestore27Clicked,LV_EVENT_SHORT_CLICKED,this);
        }
    }
    _recovery_confirm_pending = false;
    _android_confirm_action = AndroidAction::None;
    HCCHome::updateActionLabels(this);

    /* HARDWARE CHECK (kiểm tra phần cứng iPhone qua phiên Lockdown) */
    lv_obj_t *hw_button = lv_btn_create(_screen);
    lv_obj_set_size(hw_button, 260, 52);
    lv_obj_align(hw_button, LV_ALIGN_BOTTOM_LEFT, 28, -22);
    lv_obj_set_style_bg_color(hw_button, lv_color_hex(0x2478D0), 0);
    lv_obj_add_event_cb(hw_button, onHardwareCheckClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *hw_label = lv_label_create(hw_button);
    lv_label_set_text(hw_label, "HARDWARE CHECK");
    lv_obj_center(hw_label);
    lv_obj_set_style_text_font(hw_label, &lv_font_be_vietnam_18, 0);

    /* QUÉT APP RÁC (Android) */
    lv_obj_t *apps_button = lv_btn_create(_screen);
    lv_obj_set_size(apps_button, 240, 52);
    lv_obj_align(apps_button, LV_ALIGN_BOTTOM_LEFT, 300, -22);
    lv_obj_set_style_bg_color(apps_button, lv_color_hex(0x1C7A4E), 0);
    lv_obj_add_event_cb(apps_button, onAppScanClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *apps_label = lv_label_create(apps_button);
    lv_label_set_text(apps_label, "QUET APP RAC");
    lv_obj_center(apps_label);
    lv_obj_set_style_text_font(apps_label, &lv_font_be_vietnam_18, 0);

    /* XEM LOG LỖI (Android logcat) */
    lv_obj_t *log_button = lv_btn_create(_screen);
    lv_obj_set_size(log_button, 180, 52);
    lv_obj_align(log_button, LV_ALIGN_BOTTOM_LEFT, 552, -22);
    lv_obj_set_style_bg_color(log_button, lv_color_hex(0x7A5AD8), 0);
    lv_obj_add_event_cb(log_button, onAndroidLogClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *log_label = lv_label_create(log_button);
    lv_label_set_text(log_label, "XEM LOG");
    lv_obj_center(log_label);
    lv_obj_set_style_text_font(log_label, &lv_font_be_vietnam_18, 0);

    /* Back */
    lv_obj_t *back_button = lv_btn_create(_screen);
    lv_obj_set_size(back_button, 160, 52);
    lv_obj_align(back_button, LV_ALIGN_BOTTOM_RIGHT, -28, -22);
    lv_obj_add_event_cb(back_button, onBackClicked, LV_EVENT_CLICKED, this);

    lv_obj_t *back_label = lv_label_create(back_button);
    lv_label_set_text(back_label, "BACK");
    lv_obj_center(back_label);
    lv_obj_set_style_text_font(back_label, &lv_font_be_vietnam_18, 0);
}

void HCCHome::showI2C()
{
    if (_screen == nullptr) {
        return;
    }

    detachUsbLabels();

    lv_obj_clean(_screen);

    lv_obj_set_style_bg_color(
        _screen,
        lv_color_hex(0x101820),
        0
    );

    _scan_scanning = false;
    _scan_result[0] = '\0';
    snprintf(
        _scan_status,
        sizeof(_scan_status),
        "Ready to scan"
    );

    lv_obj_t *title = lv_label_create(_screen);
    lv_label_set_text(title, "I2C SCANNER");
    lv_obj_align(
        title,
        LV_ALIGN_TOP_LEFT,
        28,
        20
    );
    lv_obj_set_style_text_color(
        title,
        lv_color_hex(0xFFFFFF),
        0
    );
    lv_obj_set_style_text_font(
        title,
        &lv_font_be_vietnam_28,
        0
    );

    lv_obj_t *bus_info = lv_label_create(_screen);
    lv_label_set_text(
        bus_info,
        "SDA: GPIO 3    SCL: GPIO 2"
    );
    lv_obj_align(
        bus_info,
        LV_ALIGN_TOP_LEFT,
        28,
        62
    );
    lv_obj_set_style_text_color(
        bus_info,
        lv_color_hex(0xB8C5CF),
        0
    );
    lv_obj_set_style_text_font(
        bus_info,
        &lv_font_be_vietnam_18,
        0
    );

    _scan_button = lv_btn_create(_screen);
    lv_obj_set_size(
        _scan_button,
        150,
        60
    );
    lv_obj_align(
        _scan_button,
        LV_ALIGN_TOP_LEFT,
        28,
        105
    );

    lv_obj_add_event_cb(
        _scan_button,
        onScanClicked,
        LV_EVENT_CLICKED,
        this
    );

    lv_obj_t *scan_label = lv_label_create(_scan_button);
    lv_label_set_text(
        scan_label,
        "SCAN"
    );
    lv_obj_center(scan_label);
    lv_obj_set_style_text_font(
        scan_label,
        &lv_font_be_vietnam_18,
        0
    );

    lv_obj_t *scope_button = lv_btn_create(_screen);
    lv_obj_set_size(scope_button, 150, 60);
    lv_obj_align(scope_button, LV_ALIGN_TOP_LEFT, 186, 105);
    lv_obj_set_style_bg_color(scope_button, lv_color_hex(0x7A4FD8), 0);
    lv_obj_add_event_cb(scope_button, onI2CScopeClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *scope_label = lv_label_create(scope_button);
    lv_label_set_text(scope_label, "XEM SÓNG");
    lv_obj_center(scope_label);
    lv_obj_set_style_text_font(scope_label, &lv_font_be_vietnam_18, 0);

    lv_obj_t *mon_button = lv_btn_create(_screen);
    lv_obj_set_size(mon_button, 150, 60);
    lv_obj_align(mon_button, LV_ALIGN_TOP_LEFT, 344, 105);
    lv_obj_set_style_bg_color(mon_button, lv_color_hex(0x1E7A5A), 0);
    lv_obj_add_event_cb(mon_button, onI2CMonitorClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *mon_label = lv_label_create(mon_button);
    lv_label_set_text(mon_label, "GIÁM SÁT");
    lv_obj_center(mon_label);
    lv_obj_set_style_text_font(mon_label, &lv_font_be_vietnam_18, 0);

    lv_obj_t *reg_button = lv_btn_create(_screen);
    lv_obj_set_size(reg_button, 150, 60);
    lv_obj_align(reg_button, LV_ALIGN_TOP_LEFT, 502, 105);
    lv_obj_set_style_bg_color(reg_button, lv_color_hex(0x7A4FD8), 0);
    lv_obj_add_event_cb(reg_button, onI2CRegClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *reg_label = lv_label_create(reg_button);
    lv_label_set_text(reg_label, "THANH GHI");
    lv_obj_center(reg_label);
    lv_obj_set_style_text_font(reg_label, &lv_font_be_vietnam_18, 0);

    lv_obj_t *map_button = lv_btn_create(_screen);
    lv_obj_set_size(map_button, 150, 60);
    lv_obj_align(map_button, LV_ALIGN_TOP_LEFT, 660, 105);
    lv_obj_set_style_bg_color(map_button, lv_color_hex(0x1E7A5A), 0);
    lv_obj_add_event_cb(map_button, onI2CMapClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *map_label = lv_label_create(map_button);
    lv_label_set_text(map_label, "BẢNG MAP");
    lv_obj_center(map_label);
    lv_obj_set_style_text_font(map_label, &lv_font_be_vietnam_18, 0);

    _scan_status_label = lv_label_create(_screen);
    lv_label_set_text(
        _scan_status_label,
        _scan_status
    );
    lv_obj_align(
        _scan_status_label,
        LV_ALIGN_TOP_LEFT,
        822,
        122
    );
    lv_obj_set_style_text_color(
        _scan_status_label,
        lv_color_hex(0xB8C5CF),
        0
    );
    lv_obj_set_style_text_font(
        _scan_status_label,
        &lv_font_be_vietnam_18,
        0
    );

    lv_obj_t *result_title = lv_label_create(_screen);
    lv_label_set_text(
        result_title,
        "Detected devices:"
    );
    lv_obj_align(
        result_title,
        LV_ALIGN_TOP_LEFT,
        28,
        190
    );
    lv_obj_set_style_text_color(
        result_title,
        lv_color_hex(0xFFFFFF),
        0
    );
    lv_obj_set_style_text_font(
        result_title,
        &lv_font_be_vietnam_18,
        0
    );

    _scan_result_label = lv_label_create(_screen);
    lv_label_set_text(
        _scan_result_label,
        "No scan performed"
    );
    lv_obj_align(
        _scan_result_label,
        LV_ALIGN_TOP_LEFT,
        28,
        230
    );
    lv_obj_set_style_text_color(
        _scan_result_label,
        lv_color_hex(0xB8C5CF),
        0
    );
    lv_obj_set_style_text_font(
        _scan_result_label,
        &lv_font_be_vietnam_18,
        0
    );

    lv_obj_t *back_button = lv_btn_create(_screen);
    lv_obj_set_size(
        back_button,
        180,
        60
    );
    lv_obj_align(
        back_button,
        LV_ALIGN_BOTTOM_LEFT,
        28,
        -25
    );

    lv_obj_add_event_cb(
        back_button,
        onBackClicked,
        LV_EVENT_CLICKED,
        this
    );

    lv_obj_t *back_label = lv_label_create(back_button);
    lv_label_set_text(
        back_label,
        "BACK"
    );
    lv_obj_center(back_label);
    lv_obj_set_style_text_font(
        back_label,
        &lv_font_be_vietnam_18,
        0
    );
}
void HCCHome::onScanClicked(lv_event_t *event)
{
    HCCHome *app =
        static_cast<HCCHome *>(
            lv_event_get_user_data(event)
        );

    if (app == nullptr) {
        return;
    }

    if (app->_scan_scanning) {
        return;
    }

    app->_scan_scanning = true;

    snprintf(
        app->_scan_status,
        sizeof(app->_scan_status),
        "Scanning..."
    );

    if (app->_scan_status_label != nullptr) {
        lv_label_set_text(
            app->_scan_status_label,
            app->_scan_status
        );
    }

    if (app->_scan_result_label != nullptr) {
        lv_label_set_text(
            app->_scan_result_label,
            "Đang dò địa chỉ (chủ động)..."
        );
    }

    if (app->_scan_button != nullptr) {
        lv_obj_add_state(
            app->_scan_button,
            LV_STATE_DISABLED
        );
    }

    xTaskCreatePinnedToCore(
        scanTask,
        "hcc_i2c_scan",
        4096,
        app,
        5,
        nullptr,
        HCC_CORE_WORK
    );
}


void HCCHome::scanTask(void *arg)
{
    HCCHome *app =
        static_cast<HCCHome *>(arg);

    if (app != nullptr) {
        app->performScan();

        lv_async_call(
            applyScanResult,
            app
        );
    }

    vTaskDelete(nullptr);
}


void HCCHome::applyScanResult(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);

    if (app == nullptr) {
        return;
    }

    if (app->_scan_status_label != nullptr) {
        lv_label_set_text(
            app->_scan_status_label,
            app->_scan_status
        );
    }

    if (app->_scan_result_label != nullptr) {
        lv_label_set_text(
            app->_scan_result_label,
            app->_scan_result
        );
    }

    app->_scan_scanning = false;

    if (app->_scan_button != nullptr) {
        lv_obj_clear_state(
            app->_scan_button,
            LV_STATE_DISABLED
        );
    }
} 
void HCCHome::performScan()
{
    // SCAN CHỦ ĐỘNG bằng I2C BIT-BANG qua mạch chuyển mức RFFE (LVC1T45 + DIR), giả lập open-drain nên ACK
    // của IC về được P4 (mạch một chiều vẫn quét được). Tự thử cả 2 chiều SCL/SDA. probe 0x08..0x77.
    _scan_result[0] = '\0';

    // Giải phóng bus i2c cứng nếu màn trước (XEM SÓNG...) đang giữ GPIO2/3 -> tránh xung đột với bit-bang.
    if (_external_i2c_bus != nullptr) {
        i2c_master_bus_reset(_external_i2c_bus);
        i2c_del_master_bus(_external_i2c_bus);
        _external_i2c_bus = nullptr;
    }

    HCCI2CBB::setSpeed(50000);
    char err[32] = "";
    int found = 0;
    bool bus_ok = false;
    bool idle_ok = false;
    for (int sw = 0; sw < 2 && found == 0; ++sw) {
        HCCI2CBB::setSwap(sw != 0);
        if (!HCCI2CBB::begin(err, sizeof(err))) {
            continue;
        }
        bus_ok = true;
        if (!HCCI2CBB::busIdle()) {
            HCCI2CBB::end();  // SDA/SCL bị giữ thấp -> scan sẽ toàn ACK giả; thử hướng kia
            continue;
        }
        idle_ok = true;
        found = 0;
        size_t len = 0;
        _scan_result[0] = '\0';
        for (uint16_t addr = 0x08; addr <= 0x77; ++addr) {
            if (HCCI2CBB::probe((uint8_t)addr)) {
                if (len < sizeof(_scan_result)) {
                    len += snprintf(_scan_result + len, sizeof(_scan_result) - len, "%s0x%02X",
                                    found == 0 ? "" : (found % 8 == 0 ? "\n" : "   "), addr);
                }
                ++found;
            }
        }
        HCCI2CBB::end();
        if (found > 0) {
            snprintf(_scan_status, sizeof(_scan_status), "Chủ động%s: tìm thấy %d IC", sw ? " (đảo)" : "", found);
        }
    }

    if (!bus_ok) {
        snprintf(_scan_status, sizeof(_scan_status), "Chân I2C đang bận (RFFE/SPMI)");
        return;
    }
    if (!idle_ok) {
        snprintf(_scan_result, sizeof(_scan_result),
                 "SDA/SCL bị GIỮ MỨC THẤP ở cả 2 chiều.\nNguyên nhân: thiếu/yếu điện trở kéo lên phía bus, VCCB "
                 "sai áp, hoặc có master khác đang chiếm bus. Kết quả scan sẽ toàn ACK giả nên đã bỏ qua.");
        snprintf(_scan_status, sizeof(_scan_status), "Bus bị giữ thấp - không scan");
        return;
    }
    if (found == 0) {
        snprintf(_scan_result, sizeof(_scan_result),
                 "Không có IC nào trả ACK (0x08-0x77, đã thử cả 2 chiều).\nKiểm tra: main đã cấp nguồn, que đo, "
                 "điện trở kéo lên 2,2-4,7k phía bus, VCCB đúng áp bus.");
        snprintf(_scan_status, sizeof(_scan_status), "Bus OK - 0 IC");
    }
}

// Lazily bring up the shared external I2C bus (same pins as the scanner).
// swap = true: đảo SCL/SDA (SCL=GPIO3, SDA=GPIO2) cho trường hợp cắm chéo dây EEPROM.
// Nếu bus đang ở hướng khác thì gỡ rồi tạo lại.
i2c_master_bus_handle_t HCCHome::ensureI2CBus(bool swap)
{
    if (_external_i2c_bus != nullptr) {
        if (_i2c_swapped == swap) {
            return _external_i2c_bus;
        }
        // Đổi hướng -> gỡ & tạo lại. Reset bus trước (dọn giao dịch/ngắt còn treo sau probe timeout) rồi
        // mới gỡ: gỡ bus khi ngắt còn treo -> ngắt bắn vào vùng đã giải phóng -> panic (hw=0x0).
        i2c_master_bus_reset(_external_i2c_bus);
        vTaskDelay(pdMS_TO_TICKS(10));
        i2c_del_master_bus(_external_i2c_bus);
        _external_i2c_bus = nullptr;
        vTaskDelay(pdMS_TO_TICKS(10));  // để chân/ngoại vi I2C ổn định trước khi tạo lại
    }

    i2c_master_bus_config_t bus_config = {};
    bus_config.i2c_port = I2C_NUM_0;
    // Mặc định: SCL=GPIO2, SDA=GPIO3 (GPIO4/5 nay là chân DIR của RFFE). Đảo khi swap.
    bus_config.scl_io_num = swap ? GPIO_NUM_3 : GPIO_NUM_2;
    bus_config.sda_io_num = swap ? GPIO_NUM_2 : GPIO_NUM_3;
    bus_config.clk_source = I2C_CLK_SRC_DEFAULT;
    bus_config.glitch_ignore_cnt = 7;
    bus_config.trans_queue_depth = 0;
    bus_config.flags.enable_internal_pullup = true;

    esp_err_t ret = i2c_new_master_bus(&bus_config, &_external_i2c_bus);
    if (ret != ESP_OK) {
        printf("[HCC EEPROM] I2C init failed: %s\n", esp_err_to_name(ret));
        _external_i2c_bus = nullptr;
    } else {
        _i2c_swapped = swap;
    }
    return _external_i2c_bus;
}

void HCCHome::performEepromDump()
{
    i2c_master_bus_handle_t bus = ensureI2CBus();
    if (bus == nullptr) {
        snprintf(_eeprom_status, sizeof(_eeprom_status), "Lỗi khởi tạo I2C");
        _eeprom_result[0] = '\0';
        return;
    }

    char filename[64];
    snprintf(filename, sizeof(filename), "%s", _eeprom_file);
    esp_err_t ret = HCCEeprom::dumpToSd(bus, _eeprom_config, filename);

    if (ret == ESP_OK) {
        snprintf(_eeprom_status, sizeof(_eeprom_status), "Đã lưu thẻ SD");
        snprintf(_eeprom_result, sizeof(_eeprom_result),
                 "%u byte @0x%02X\n-> %s/%s",
                 static_cast<unsigned>(_eeprom_config.total_size),
                 _eeprom_config.device_address,
                 BSP_SD_MOUNT_POINT, filename);
    } else {
        snprintf(_eeprom_status, sizeof(_eeprom_status), "Thất bại");
        snprintf(_eeprom_result, sizeof(_eeprom_result), "%s", esp_err_to_name(ret));
    }
}

void HCCHome::performEepromProgram()
{
    i2c_master_bus_handle_t bus = ensureI2CBus();
    if (bus == nullptr) {
        snprintf(_eeprom_status, sizeof(_eeprom_status), "Lỗi khởi tạo I2C");
        _eeprom_result[0] = '\0';
        return;
    }

    char filename[64];
    snprintf(filename, sizeof(filename), "%s", _eeprom_file);
    esp_err_t ret = HCCEeprom::programFromSd(bus, _eeprom_config, filename);
    if (ret != ESP_OK) {
        snprintf(_eeprom_status, sizeof(_eeprom_status), "Ghi thất bại");
        snprintf(_eeprom_result, sizeof(_eeprom_result), "%s", esp_err_to_name(ret));
        return;
    }

    // Verify: đọc lại EEPROM và so với file vừa ghi.
    size_t mismatch = 0;
    esp_err_t vret = HCCEeprom::verifyAgainstSd(bus, _eeprom_config, filename, &mismatch);
    if (vret == ESP_OK) {
        snprintf(_eeprom_status, sizeof(_eeprom_status), "Ghi & verify OK");
        snprintf(_eeprom_result, sizeof(_eeprom_result),
                 "Ghi từ %s/%s @0x%02X, verify khớp",
                 BSP_SD_MOUNT_POINT, filename, _eeprom_config.device_address);
    } else if (vret == ESP_ERR_INVALID_CRC) {
        snprintf(_eeprom_status, sizeof(_eeprom_status), "Verify LỆCH");
        snprintf(_eeprom_result, sizeof(_eeprom_result),
                 "Đã ghi nhưng verify lệch tại offset 0x%04X",
                 static_cast<unsigned>(mismatch));
    } else {
        snprintf(_eeprom_status, sizeof(_eeprom_status), "Verify lỗi");
        snprintf(_eeprom_result, sizeof(_eeprom_result),
                 "Đã ghi, verify lỗi: %s", esp_err_to_name(vret));
    }
}

void HCCHome::eepromTask(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app != nullptr) {
        app->performEepromDump();
        lv_async_call(applyEepromResult, app);
    }
    vTaskDelete(nullptr);
}

void HCCHome::eepromProgramTask(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app != nullptr) {
        app->performEepromProgram();
        lv_async_call(applyEepromResult, app);
    }
    vTaskDelete(nullptr);
}

void HCCHome::applyEepromResult(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app == nullptr) {
        return;
    }

    if (app->_eeprom_status_label != nullptr) {
        lv_label_set_text(app->_eeprom_status_label, app->_eeprom_status);
    }
    if (app->_eeprom_result_label != nullptr) {
        lv_label_set_text(app->_eeprom_result_label, app->_eeprom_result);
    }
    if (app->_eeprom_button != nullptr) {
        lv_obj_clear_state(app->_eeprom_button, LV_STATE_DISABLED);
    }
    if (app->_eeprom_program_button != nullptr) {
        lv_obj_clear_state(app->_eeprom_program_button, LV_STATE_DISABLED);
    }
    app->_eeprom_busy = false;
}

void HCCHome::populateEepromFileList()
{
    if (_eeprom_file_dropdown == nullptr) {
        return;
    }

    char list[512];
    int count = HCCEeprom::listFiles(list, sizeof(list), ".bin");
    if (count <= 0) {
        // Chưa có file .bin (hoặc lỗi thẻ): giữ tên mặc định để ĐỌC có thể tạo file mới.
        snprintf(list, sizeof(list), "eeprom_dump.bin");
    }

    lv_dropdown_set_options(_eeprom_file_dropdown, list);
    // set_options đưa lựa chọn về mục đầu: đồng bộ _eeprom_file theo mục đang chọn.
    lv_dropdown_get_selected_str(_eeprom_file_dropdown, _eeprom_file, sizeof(_eeprom_file));
}

void HCCHome::onEepromFileChanged(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_eeprom_file_dropdown == nullptr) {
        return;
    }
    lv_dropdown_get_selected_str(app->_eeprom_file_dropdown,
                                 app->_eeprom_file, sizeof(app->_eeprom_file));
    // Đổi file thì hủy xác nhận ghi đang chờ.
    app->_eeprom_program_confirm_pending = false;
}

void HCCHome::onEepromRefreshClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_eeprom_busy) {
        return;
    }
    app->populateEepromFileList();
    snprintf(app->_eeprom_status, sizeof(app->_eeprom_status), "Đã làm mới danh sách");
    if (app->_eeprom_status_label != nullptr) {
        lv_label_set_text(app->_eeprom_status_label, app->_eeprom_status);
    }
}

void HCCHome::onEepromViewClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_eeprom_busy || app->_eeprom_file[0] == '\0') {
        return;
    }
    app->beginEepromOp("Đang đọc file...");
    xTaskCreatePinnedToCore(eepromViewTask, "hcc_eeprom_vw", 6144, app, 5, nullptr, HCC_CORE_WORK);
}

void HCCHome::onEepromDialogCloseClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_eeprom_dialog == nullptr) {
        return;
    }
    lv_obj_del(app->_eeprom_dialog);
    app->_eeprom_dialog = nullptr;
}

void HCCHome::performEepromView()
{
    free(_eeprom_view_buf);
    _eeprom_view_buf = nullptr;
    _eeprom_view_len = 0;

    uint8_t *buf = static_cast<uint8_t *>(malloc(_eeprom_config.total_size));
    if (buf == nullptr) {
        snprintf(_eeprom_status, sizeof(_eeprom_status), "Hết bộ nhớ");
        snprintf(_eeprom_result, sizeof(_eeprom_result),
                 "Không cấp phát được %u byte",
                 static_cast<unsigned>(_eeprom_config.total_size));
        return;
    }

    char filename[64];
    snprintf(filename, sizeof(filename), "%s", _eeprom_file);
    size_t len = 0;
    esp_err_t ret = HCCEeprom::loadBufferFromSd(filename, buf,
                                                _eeprom_config.total_size, &len);
    if (ret != ESP_OK || len == 0) {
        free(buf);
        snprintf(_eeprom_status, sizeof(_eeprom_status), "Đọc file lỗi");
        snprintf(_eeprom_result, sizeof(_eeprom_result), "%s: %s", filename,
                 (ret == ESP_OK) ? "file rỗng" : esp_err_to_name(ret));
        return;
    }

    _eeprom_view_buf = buf;
    _eeprom_view_len = len;
    snprintf(_eeprom_status, sizeof(_eeprom_status), "Đã nạp %u byte",
             static_cast<unsigned>(len));
    snprintf(_eeprom_result, sizeof(_eeprom_result), "Xem HEX: %s (%u byte)",
             filename, static_cast<unsigned>(len));
}

void HCCHome::eepromViewTask(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app != nullptr) {
        app->performEepromView();
        lv_async_call(applyEepromView, app);
    }
    vTaskDelete(nullptr);
}

void HCCHome::applyEepromView(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app == nullptr) {
        return;
    }

    if (app->_eeprom_status_label != nullptr) {
        lv_label_set_text(app->_eeprom_status_label, app->_eeprom_status);
    }
    if (app->_eeprom_result_label != nullptr) {
        lv_label_set_text(app->_eeprom_result_label, app->_eeprom_result);
    }
    if (app->_eeprom_button != nullptr) {
        lv_obj_clear_state(app->_eeprom_button, LV_STATE_DISABLED);
    }
    if (app->_eeprom_program_button != nullptr) {
        lv_obj_clear_state(app->_eeprom_program_button, LV_STATE_DISABLED);
    }
    app->_eeprom_busy = false;

    // Chỉ mở hộp thoại nếu vẫn ở màn hình EEPROM và có dữ liệu.
    if (app->_eeprom_button != nullptr && app->_eeprom_view_buf != nullptr) {
        app->showBinaryDialog(app->_eeprom_view_buf, app->_eeprom_view_len);
    }
    free(app->_eeprom_view_buf);
    app->_eeprom_view_buf = nullptr;
    app->_eeprom_view_len = 0;
}

void HCCHome::showBinaryDialog(const uint8_t *data, size_t len)
{
    if (_screen == nullptr || data == nullptr || len == 0) {
        return;
    }
    if (_eeprom_dialog != nullptr) {
        lv_obj_del(_eeprom_dialog);
        _eeprom_dialog = nullptr;
    }

    /* Lớp phủ mờ toàn màn hình */
    _eeprom_dialog = lv_obj_create(_screen);
    lv_obj_set_size(_eeprom_dialog, LV_PCT(100), LV_PCT(100));
    lv_obj_center(_eeprom_dialog);
    lv_obj_set_style_bg_color(_eeprom_dialog, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(_eeprom_dialog, LV_OPA_60, 0);
    lv_obj_set_style_border_width(_eeprom_dialog, 0, 0);
    lv_obj_set_style_radius(_eeprom_dialog, 0, 0);
    lv_obj_clear_flag(_eeprom_dialog, LV_OBJ_FLAG_SCROLLABLE);

    /* Bảng nội dung */
    lv_obj_t *panel = lv_obj_create(_eeprom_dialog);
    lv_obj_set_size(panel, 880, 540);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x0B141C), 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x304553), 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    char title_text[96];
    snprintf(title_text, sizeof(title_text), "HEX: %s (%u byte)",
             _eeprom_file, static_cast<unsigned>(len));
    lv_obj_t *dlg_title = lv_label_create(panel);
    lv_label_set_text(dlg_title, title_text);
    lv_obj_align(dlg_title, LV_ALIGN_TOP_LEFT, 4, 2);
    lv_obj_set_style_text_color(dlg_title, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(dlg_title, &lv_font_be_vietnam_18, 0);

    lv_obj_t *close_button = lv_btn_create(panel);
    lv_obj_set_size(close_button, 110, 42);
    lv_obj_align(close_button, LV_ALIGN_TOP_RIGHT, 0, -6);
    lv_obj_add_event_cb(close_button, onEepromDialogCloseClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *close_label = lv_label_create(close_button);
    lv_label_set_text(close_label, "ĐÓNG");
    lv_obj_center(close_label);
    lv_obj_set_style_text_font(close_label, &lv_font_be_vietnam_16, 0);

    /* Vùng cuộn chứa hex dump */
    lv_obj_t *content = lv_obj_create(panel);
    lv_obj_set_size(content, 840, 450);
    lv_obj_align(content, LV_ALIGN_TOP_LEFT, 0, 52);
    lv_obj_set_style_bg_color(content, lv_color_hex(0x05090D), 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_pad_all(content, 6, 0);

    lv_obj_t *hex_label = lv_label_create(content);
    lv_obj_set_style_text_color(hex_label, lv_color_hex(0xCFE3EF), 0);
    lv_obj_set_style_text_font(hex_label, &lv_font_be_vietnam_16, 0);

    const size_t bytes_per_line = 16;
    const size_t lines = (len + bytes_per_line - 1) / bytes_per_line;
    const size_t cap = lines * 80 + 64;
    char *text = static_cast<char *>(malloc(cap));
    if (text == nullptr) {
        lv_label_set_text(hex_label, "Hết bộ nhớ khi dựng hex");
        return;
    }

    size_t p = 0;
    for (size_t off = 0; off < len && p < cap - 1; off += bytes_per_line) {
        p += snprintf(text + p, cap - p, "%04X  ", static_cast<unsigned>(off));
        const size_t n = (len - off < bytes_per_line) ? (len - off) : bytes_per_line;
        for (size_t i = 0; i < bytes_per_line; ++i) {
            if (i < n) {
                p += snprintf(text + p, cap - p, "%02X ", data[off + i]);
            } else {
                p += snprintf(text + p, cap - p, "   ");
            }
        }
        p += snprintf(text + p, cap - p, " |");
        for (size_t i = 0; i < n && p < cap - 1; ++i) {
            const uint8_t c = data[off + i];
            text[p++] = (c >= 32 && c < 127) ? static_cast<char>(c) : '.';
        }
        p += snprintf(text + p, cap - p, "|\n");
    }
    text[(p < cap) ? p : cap - 1] = '\0';
    lv_label_set_text(hex_label, text);
    free(text);
}

void HCCHome::showEeprom()
{
    if (_screen == nullptr) {
        return;
    }

    _usb_status_label = nullptr;
    _usb_info_label = nullptr;
    _usb_info_label2 = nullptr;
    _usb_mode_label = nullptr;
    _recovery_button_label = nullptr;
    _bootloader_button_label = nullptr;
    _restore27_button_label = nullptr;
    _purple_button_label = nullptr;
    _reboot_button_label = nullptr;
    _eeprom_status_label = nullptr;
    _eeprom_result_label = nullptr;
    _eeprom_button = nullptr;
    _eeprom_program_button = nullptr;
    _eeprom_file_dropdown = nullptr;
    _eeprom_dialog = nullptr;

    lv_obj_clean(_screen);
    lv_obj_set_style_bg_color(_screen, lv_color_hex(0x101820), 0);

    _eeprom_busy = false;
    _eeprom_program_confirm_pending = false;
    snprintf(_eeprom_status, sizeof(_eeprom_status), "Sẵn sàng");
    _eeprom_result[0] = '\0';

    /* Header */
    lv_obj_t *title = lv_label_create(_screen);
    lv_label_set_text(title, "EEPROM");
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 28, 20);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(title, &lv_font_be_vietnam_28, 0);

    char cfg_text[96];
    snprintf(cfg_text, sizeof(cfg_text),
             "Addr 0x%02X   %u byte   addr %u byte   SDA4/SCL5",
             _eeprom_config.device_address,
             static_cast<unsigned>(_eeprom_config.total_size),
             _eeprom_config.address_width);
    lv_obj_t *cfg = lv_label_create(_screen);
    lv_label_set_text(cfg, cfg_text);
    lv_obj_align(cfg, LV_ALIGN_TOP_LEFT, 28, 62);
    lv_obj_set_style_text_color(cfg, lv_color_hex(0xB8C5CF), 0);
    lv_obj_set_style_text_font(cfg, &lv_font_be_vietnam_18, 0);

    /* File selector row: nhãn + dropdown chọn file + nút làm mới danh sách */
    lv_obj_t *file_title = lv_label_create(_screen);
    lv_label_set_text(file_title, "File:");
    lv_obj_align(file_title, LV_ALIGN_TOP_LEFT, 28, 118);
    lv_obj_set_style_text_color(file_title, lv_color_hex(0xB8C5CF), 0);
    lv_obj_set_style_text_font(file_title, &lv_font_be_vietnam_16, 0);

    _eeprom_file_dropdown = lv_dropdown_create(_screen);
    lv_obj_set_size(_eeprom_file_dropdown, 300, 40);
    lv_obj_align(_eeprom_file_dropdown, LV_ALIGN_TOP_LEFT, 86, 110);
    lv_obj_set_style_text_font(_eeprom_file_dropdown, &lv_font_be_vietnam_16, 0);
    lv_obj_add_event_cb(_eeprom_file_dropdown, onEepromFileChanged, LV_EVENT_VALUE_CHANGED, this);
    populateEepromFileList();

    lv_obj_t *refresh_button = lv_btn_create(_screen);
    lv_obj_set_size(refresh_button, 110, 40);
    lv_obj_align(refresh_button, LV_ALIGN_TOP_LEFT, 398, 110);
    lv_obj_add_event_cb(refresh_button, onEepromRefreshClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *refresh_label = lv_label_create(refresh_button);
    lv_label_set_text(refresh_label, "LÀM MỚI");
    lv_obj_center(refresh_label);
    lv_obj_set_style_text_font(refresh_label, &lv_font_be_vietnam_16, 0);

    /* Hàng nút thao tác (nhỏ gọn) */
    const lv_coord_t btn_w = 168;
    const lv_coord_t btn_h = 46;
    const lv_coord_t btn_y = 164;

    /* ĐỌC EEPROM -> file trên SD */
    _eeprom_button = lv_btn_create(_screen);
    lv_obj_set_size(_eeprom_button, btn_w, btn_h);
    lv_obj_align(_eeprom_button, LV_ALIGN_TOP_LEFT, 28, btn_y);
    lv_obj_add_event_cb(_eeprom_button, onEepromDumpClicked, LV_EVENT_CLICKED, this);

    lv_obj_t *dump_label = lv_label_create(_eeprom_button);
    lv_label_set_text(dump_label, "ĐỌC -> SD");
    lv_obj_center(dump_label);
    lv_obj_set_style_text_font(dump_label, &lv_font_be_vietnam_16, 0);

    /* GHI file trên SD -> EEPROM */
    _eeprom_program_button = lv_btn_create(_screen);
    lv_obj_set_size(_eeprom_program_button, btn_w, btn_h);
    lv_obj_align(_eeprom_program_button, LV_ALIGN_TOP_LEFT, 208, btn_y);
    lv_obj_add_event_cb(_eeprom_program_button, onEepromProgramClicked, LV_EVENT_CLICKED, this);

    lv_obj_t *program_label = lv_label_create(_eeprom_program_button);
    lv_label_set_text(program_label, "GHI <- SD");
    lv_obj_center(program_label);
    lv_obj_set_style_text_font(program_label, &lv_font_be_vietnam_16, 0);

    /* XEM HEX: mở hộp thoại hiển thị binary của file đang chọn */
    lv_obj_t *view_button = lv_btn_create(_screen);
    lv_obj_set_size(view_button, btn_w, btn_h);
    lv_obj_align(view_button, LV_ALIGN_TOP_LEFT, 388, btn_y);
    lv_obj_add_event_cb(view_button, onEepromViewClicked, LV_EVENT_CLICKED, this);

    lv_obj_t *view_label = lv_label_create(view_button);
    lv_label_set_text(view_label, "XEM HEX");
    lv_obj_center(view_label);
    lv_obj_set_style_text_font(view_label, &lv_font_be_vietnam_16, 0);

    _eeprom_status_label = lv_label_create(_screen);
    lv_label_set_text(_eeprom_status_label, _eeprom_status);
    lv_obj_align(_eeprom_status_label, LV_ALIGN_TOP_LEFT, 572, btn_y + 12);
    lv_obj_set_style_text_color(_eeprom_status_label, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(_eeprom_status_label, &lv_font_be_vietnam_16, 0);

    lv_obj_t *result_title = lv_label_create(_screen);
    lv_label_set_text(result_title, "Kết quả:");
    lv_obj_align(result_title, LV_ALIGN_TOP_LEFT, 28, 232);
    lv_obj_set_style_text_color(result_title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(result_title, &lv_font_be_vietnam_16, 0);

    _eeprom_result_label = lv_label_create(_screen);
    lv_label_set_text(_eeprom_result_label, "Chưa có thao tác");
    lv_obj_align(_eeprom_result_label, LV_ALIGN_TOP_LEFT, 28, 264);
    lv_obj_set_width(_eeprom_result_label, 900);
    lv_obj_set_style_text_color(_eeprom_result_label, lv_color_hex(0xB8C5CF), 0);
    lv_obj_set_style_text_font(_eeprom_result_label, &lv_font_be_vietnam_16, 0);

    /* Back */
    lv_obj_t *back_button = lv_btn_create(_screen);
    lv_obj_set_size(back_button, 130, 46);
    lv_obj_align(back_button, LV_ALIGN_BOTTOM_LEFT, 28, -25);
    lv_obj_add_event_cb(back_button, onBackClicked, LV_EVENT_CLICKED, this);

    lv_obj_t *back_label = lv_label_create(back_button);
    lv_label_set_text(back_label, "BACK");
    lv_obj_center(back_label);
    lv_obj_set_style_text_font(back_label, &lv_font_be_vietnam_16, 0);
}

// ==================== PANIC & AI ANALYZE ====================

void HCCHome::onPanicClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) {
        return;
    }
    app->showPanic();
}

void HCCHome::onPanicFileChanged(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_panic_file_dropdown == nullptr) {
        return;
    }
    lv_dropdown_get_selected_str(app->_panic_file_dropdown, app->_panic_file, sizeof(app->_panic_file));
    app->refreshPanicDetail();
}

void HCCHome::onPanicListItemClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_pi_list == nullptr) {
        return;
    }
    lv_obj_t *btn = lv_event_get_target(event);
    const char *key = static_cast<const char *>(lv_obj_get_user_data(btn));
    if (key && key[0]) {
        snprintf(app->_panic_file, sizeof(app->_panic_file), "%s", key);
        app->refreshPanicDetail();
    }
}

void HCCHome::onPanicListItemDeleted(lv_event_t *event)
{
    lv_obj_t *btn = lv_event_get_target(event);
    if (btn) {
        void *key = lv_obj_get_user_data(btn);
        if (key) {
            free(key);
            lv_obj_set_user_data(btn, nullptr);
        }
    }
}

void HCCHome::updatePanicUrlLabel()
{
    if (_panic_url_label == nullptr) {
        return;
    }
    char host[64], ip[64], txt[160];
    HCCPanicServer::hostUrl(host, sizeof(host));
    _panic_url_has_ip = HCCPanicServer::deviceUrl(ip, sizeof(ip));
    if (_panic_url_has_ip) {
        snprintf(txt, sizeof(txt), "Gửi panic: %s  (hoặc %s)", host, ip);
    } else {
        snprintf(txt, sizeof(txt), "Gửi panic: %s  (WiFi chưa kết nối)", host);
    }
    lv_label_set_text(_panic_url_label, txt);
}

void HCCHome::onPanicPollTimer(lv_timer_t *timer)
{
    HCCHome *app = static_cast<HCCHome *>(timer->user_data);
    if (app == nullptr || app->_pi_detail == nullptr) {
        return;
    }
    // Wi-Fi vừa có / mất IP: cập nhật địa chỉ gửi panic.
    char ip[64];
    if (HCCPanicServer::deviceUrl(ip, sizeof(ip)) != app->_panic_url_has_ip) {
        app->updatePanicUrlLabel();
    }
    // Panic mới từ iPhone: làm mới danh sách và chọn nó (mục [RAM] đứng đầu).
    // Đang ANALYZE thì chờ xong mới làm mới, để kết quả không bị gán nhầm file.
    const uint32_t serial = HCCPanicServer::receivedSerial();
    if (serial == app->_panic_seen_serial || app->_panic_busy) {
        return;
    }
    app->_panic_seen_serial = serial;
    app->_panic_result = PanicResult();
    app->populatePanicFileList();
    if (app->_panic_status_label) {
        lv_label_set_text(app->_panic_status_label, "Đã nhận panic mới");
    }
}

void HCCHome::onPanicListDeleted(lv_event_t *event)
{
    // Vùng kết quả bị xoá = rời màn PANIC: dừng timer.
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) {
        return;
    }
    if (app->_panic_poll_timer) {
        lv_timer_del(app->_panic_poll_timer);
        app->_panic_poll_timer = nullptr;
    }
    app->_pi_list = nullptr;
    app->_pi_detail = nullptr;
}

void HCCHome::onPanicAnalyzeClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_panic_busy) {
        return;
    }
    if (app->_panic_file[0] == '\0' || app->_panic_file[0] == '(') {
        if (app->_panic_status_label != nullptr) {
            lv_label_set_text(app->_panic_status_label, "Chưa chọn file panic");
        }
        return;
    }

    app->_panic_busy = true;
    snprintf(app->_panic_status, sizeof(app->_panic_status), "Đang phân tích...");
    if (app->_panic_status_label != nullptr) {
        lv_label_set_text(app->_panic_status_label, app->_panic_status);
    }
    if (app->_panic_analyze_button != nullptr) {
        lv_obj_add_state(app->_panic_analyze_button, LV_STATE_DISABLED);
    }
    // Task lớn: đọc SD + parse + (KB / TLS gọi AI) + cJSON.
    xTaskCreatePinnedToCore(panicAnalyzeTask, "hcc_panic", 16384, app, 4, nullptr, HCC_CORE_WORK);
}

void HCCHome::panicAnalyzeTask(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app != nullptr) {
        hccMemoryReport("ANALYZE bắt đầu");
        app->performPanicAnalyze();
        hccMemoryReport("ANALYZE xong");
        lv_async_call(applyPanicResult, app);
    }
    vTaskDelete(nullptr);
}

void HCCHome::performPanicAnalyze()
{
    // ẢNH panic (RAM): AI chỉ chép lại chữ log trong ảnh, rồi phân tích chữ đó
    // như file .ips (parser -> KB -> AI) bên dưới.
    std::string img_mime;
    bool is_img = (strncmp(_panic_file, "[RAM] ", 6) == 0) &&
                  HCCPanicServer::receivedIsImage(&img_mime);
    std::string raw;
    if (is_img) {
        std::string name, bytes;
        if (!HCCPanicServer::getReceived(name, bytes) || bytes.empty()) {
            _panic_result = PanicResult();
            _panic_result.ok = false;
            _panic_result.message = "Không lấy được ảnh panic";
            _kv_ai = _panic_result.message;
            snprintf(_panic_status, sizeof(_panic_status), "Lỗi đọc ảnh");
            return;
        }
        std::string err;
        if (!HCCPanicAI::transcribeImage(bytes, img_mime, raw, err)) {
            _panic_result = PanicResult();
            _panic_result.ok = false;
            _panic_result.message = err;
            _kv_ai = "#FF6B6B AI đọc ảnh lỗi:# " + HCCKB::noRecolor(err);
            snprintf(_panic_status, sizeof(_panic_status), "AI đọc ảnh lỗi: %s", err.c_str());
            return;
        }
    } else if (!loadSelectedRaw(raw)) {
        _panic_result = PanicResult();
        _panic_result.ok = false;
        _panic_result.message = "Không đọc được panic đang chọn";
        _kv_ai = _panic_result.message;
        snprintf(_panic_status, sizeof(_panic_status), "Lỗi đọc panic");
        return;
    }

    ParsedPanic parsed = HCCPanicParser::parse(raw);
    if (is_img) {
        // Ảnh: model/iOS chỉ biết sau khi AI chép chữ; applyPanicResult hiện lên ô thiết bị.
        _panic_img_parsed = parsed;
        _panic_img_parsed_ready = true;
        _panic_img_parsed_file = _panic_file;
    }

    // 1) KB V1: chuỗi phân tích + đối chiếu case (VERIFIED cùng model + signature ưu tiên cao nhất).
    //    Case cũ (kb/verified, kb/repair_confirmed) đã được migrate khi nạp KB.
    PanicResult cr;
    if (computeKbView(parsed, &cr)) {
        _panic_result = cr;
        _kv_ai = "#8A97A3 Không gọi AI: đã có case " + cr.source_tier + " khớp (độ tin cậy " + cr.confidence + ").#";
        snprintf(_panic_status, sizeof(_panic_status), "Khớp case %s%s", cr.source_tier.c_str(),
                 is_img ? " (từ ảnh)" : "");
        return;
    }

    // 2) Chưa có case đủ tin cậy -> AI (module AI không đổi), hiện riêng ở ô AI.
    PanicResult ai = HCCPanicAI::analyze(parsed);
    _panic_result = ai;
    if (ai.ok) {
        // Lưu cache vào tầng AI_INFERENCE (không bao giờ tự thành VERIFIED).
        HCCPanicKB::saveAiResult(parsed, ai);
        _kv_ai = "#B48CFF [AI_INFERENCE - chưa kiểm chứng]#\nLỖI: " + HCCKB::noRecolor(ai.error) + "\n\n" +
                 HCCKB::noRecolor(ai.cause) + "\n\nKIỂM TRA:\n" + HCCKB::noRecolor(ai.repair) +
                 "\n\nAI tự đánh giá: " + HCCKB::noRecolor(ai.confidence);
        snprintf(_panic_status, sizeof(_panic_status), is_img ? "Phân tích AI xong (từ ảnh)" : "Phân tích AI xong");
    } else {
        _kv_ai = "#FF6B6B AI lỗi:# " + HCCKB::noRecolor(ai.message);
        snprintf(_panic_status, sizeof(_panic_status), "KB xong; AI lỗi");
    }
}

void HCCHome::applyPanicResult(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app == nullptr) {
        return;
    }

    if (app->_panic_status_label != nullptr) {
        lv_label_set_text(app->_panic_status_label, app->_panic_status);
    }

    if (app->_panic_img_parsed_ready) {
        app->_panic_img_parsed_ready = false;
        app->showPanicDeviceInfo(app->_panic_img_parsed);
    }
    // KB V1 (chuỗi phân tích, đo kiểm, đối chiếu case, kết luận) + ô AI riêng.
    app->showKbView();

    if (app->_panic_analyze_button != nullptr) {
        lv_obj_clear_state(app->_panic_analyze_button, LV_STATE_DISABLED);
    }
    app->_panic_busy = false;
}

static std::string dateFromName(const std::string &n);  // định nghĩa bên dưới

void HCCHome::populatePanicFileList()
{
    if (_panic_file_dropdown == nullptr) {
        return;
    }
    std::vector<std::string> items;
    std::string rname, rraw;
    if (HCCPanicServer::getReceived(rname, rraw)) {
        items.push_back("[RAM] " + rname);
    }
    std::vector<std::string> files = HCCPanicStorage::listDir(HCCPanicServer::rawDir(), nullptr);
    for (const auto &f : files) items.push_back(f);

    // Dropdown chọn nhanh.
    std::string opts;
    if (items.empty()) {
        opts = "(chưa có panic)";
    } else {
        for (size_t i = 0; i < items.size(); ++i) {
            if (i) opts += "\n";
            opts += items[i];
        }
    }
    lv_dropdown_set_options(_panic_file_dropdown, opts.c_str());
    lv_dropdown_get_selected_str(_panic_file_dropdown, _panic_file, sizeof(_panic_file));

    // Danh sách bên trái: mỗi mục 2 dòng (tên + model/ngày), key lưu ở user_data.
    if (_pi_list) {
        lv_obj_clean(_pi_list);
        for (const auto &it : items) {
            std::string model, raw;
            if (it.rfind("[RAM] ", 0) == 0) {
                std::string n, r;
                if (HCCPanicServer::getReceived(n, r)) raw = r;
            } else {
                HCCPanicStorage::readFile(std::string(HCCPanicServer::rawDir()) + "/" + it, raw);
            }
            if (!raw.empty()) {
                model = HCCPanicParser::parse(raw).model;
                const std::string mn = panicMarketingName(model);
                if (!mn.empty()) model = mn;
            }
            std::string date = dateFromName(it);
            std::string sub = model;
            if (!date.empty()) sub += (sub.empty() ? "" : "   ") + date;

            lv_obj_t *b = lv_btn_create(_pi_list);
            lv_obj_set_width(b, lv_pct(100));
            lv_obj_set_height(b, LV_SIZE_CONTENT);
            lv_obj_set_style_bg_color(b, lv_color_hex(0x18293A), 0);
            lv_obj_set_style_bg_color(b, lv_color_hex(0x1E5AA8), LV_STATE_PRESSED);
            lv_obj_set_style_radius(b, 8, 0);
            lv_obj_set_style_pad_all(b, 8, 0);

            lv_obj_t *l = lv_label_create(b);
            lv_label_set_recolor(l, true);
            lv_obj_set_width(l, lv_pct(100));
            std::string txt = it;
            if (!sub.empty()) txt += "\n#7F96A8 " + sub + "#";
            lv_label_set_text(l, txt.c_str());
            lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
            lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0);

            char *keycopy = strdup(it.c_str());
            lv_obj_set_user_data(b, keycopy);
            lv_obj_add_event_cb(b, onPanicListItemClicked, LV_EVENT_CLICKED, this);
            lv_obj_add_event_cb(b, onPanicListItemDeleted, LV_EVENT_DELETE, this);
        }
    }
    if (_pi_list_count) {
        char c[16];
        snprintf(c, sizeof(c), "(%u)", (unsigned)items.size());
        lv_label_set_text(_pi_list_count, c);
    }
    refreshPanicDetail();
}

bool HCCHome::loadSelectedRaw(std::string &raw)
{
    if (_panic_file[0] == '\0' || _panic_file[0] == '(') {
        return false;
    }
    const char *ram_prefix = "[RAM] ";
    if (strncmp(_panic_file, ram_prefix, strlen(ram_prefix)) == 0) {
        std::string name;
        if (!HCCPanicServer::getReceived(name, raw)) return false;
        return !raw.empty();
    }
    std::string rel = std::string(HCCPanicServer::rawDir()) + "/" + _panic_file;
    return HCCPanicStorage::readFile(rel, raw) && !raw.empty();
}

// Tên thương mại từ mã model:
//  1) panic/models.txt trên thẻ SD (kỹ thuật viên tự thêm máy mới), mỗi dòng
//     "iPhone19,7=iPhone 18 Pro Max";
//  2) bảng có sẵn (chỉ mapping chắc chắn);
//  3) mã mới hơn bảng: chỉ nêu dòng máy, vd iPhone19,x -> "iPhone 18 series".
// "" nếu không biết.
static std::string panicMarketingName(const std::string &code)
{
    if (code.empty()) return std::string();
    std::string user;
    if (HCCPanicStorage::readFile("panic/models.txt", user)) {
        size_t start = 0;
        while (start < user.size()) {
            size_t nl = user.find('\n', start);
            std::string line = user.substr(start, (nl == std::string::npos ? user.size() : nl) - start);
            start = (nl == std::string::npos) ? user.size() : nl + 1;
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = line.substr(0, eq), v = line.substr(eq + 1);
            auto trim = [](std::string &x) {
                while (!x.empty() && isspace((unsigned char)x.back())) x.pop_back();
                while (!x.empty() && isspace((unsigned char)x.front())) x.erase(0, 1);
            };
            trim(k);
            trim(v);
            if (k == code && !v.empty()) return v;
        }
    }
    int newest = 0;
    for (const auto &e : kIPhoneModelNames) {
        if (code == e.product_type) return e.name;
        newest = std::max(newest, atoi(e.product_type + 6));
    }
    // iPhoneN,M với N lớn hơn mọi mã trong bảng: từ iPhone 12 trở đi dòng máy = N - 1.
    if (code.rfind("iPhone", 0) == 0) {
        int major = atoi(code.c_str() + 6);
        if (major > newest) return "iPhone " + std::to_string(major - 1) + " series";
    }
    return std::string();
}

// SoC suy từ họ model (A13..A19); nullptr nếu không rõ.
static const char *panicSocForModel(const std::string &code)
{
    if (code.rfind("iPhone", 0) != 0) return nullptr;
    const char *p = code.c_str() + 6;
    int major = atoi(p);
    const char *comma = strchr(p, ',');
    int minor = comma ? atoi(comma + 1) : 0;
    switch (major) {
        case 8: return "A9";
        case 9: return "A10 Fusion";
        case 10: return "A11 Bionic";
        case 11: return "A12 Bionic";
        case 12: return "A13";
        case 13: return "A14";
        case 14: return "A15";
        case 15: return "A16";
        case 16: return "A17 Pro";
        case 17: return (minor <= 2) ? "A18 Pro" : "A18";
        case 18: return (minor == 3 || minor == 5) ? "A19" : "A19 Pro";  // 18,4 = iPhone Air (A19 Pro)
        case 19: return "A20 Pro";  // iPhone 18 Pro / Pro Max
        default: return nullptr;
    }
}

// "20260926_174030.ips" -> "2026-09-26 17:40"
static std::string dateFromName(const std::string &n)
{
    std::string s = n;
    if (s.rfind("[RAM] ", 0) == 0) s = s.substr(6);
    size_t i = 0;
    while (i < s.size() && !isdigit((unsigned char)s[i])) i++;
    std::string d = s.substr(i);
    if (d.size() < 15 || d[8] != '_') return std::string();
    char buf[24];
    snprintf(buf, sizeof(buf), "%.4s-%.2s-%.2s %.2s:%.2s",
             d.c_str(), d.c_str() + 4, d.c_str() + 6, d.c_str() + 9, d.c_str() + 11);
    return buf;
}

void HCCHome::showPanic()
{
    if (_screen == nullptr) {
        return;
    }

    detachUsbLabels();
    _panic_file_dropdown = nullptr;
    _panic_status_label = nullptr;
    _panic_url_label = nullptr;
    _panic_analyze_button = nullptr;
    _panic_error_label = nullptr;
    _panic_cause_label = nullptr;
    _panic_repair_label = nullptr;
    _panic_conf_label = nullptr;
    _panic_tier_label = nullptr;
    _panic_apikey_dialog = nullptr;
    _panic_apikey_input = nullptr;
    _panic_keyboard = nullptr;
    _panic_view_dialog = nullptr;
    _panic_detail_dialog = nullptr;
    _case_dialog = nullptr;
    _case_text = nullptr;
    _case_area = nullptr;
    _case_sel_btn = nullptr;
    _case_confirm = nullptr;
    _pi_conf = nullptr;
    _repair_dialog = nullptr;
    _repair_kb = nullptr;
    _repair_model = nullptr;
    _repair_sig = nullptr;
    _repair_action = nullptr;
    _repair_note = nullptr;
    _pi_list = nullptr;
    _pi_list_count = nullptr;
    _pi_model = nullptr;
    _pi_ios = nullptr;
    _pi_soc = nullptr;
    _pi_file = nullptr;
    _pi_sev = nullptr;
    _pi_sevsub = nullptr;
    _pi_keystr = nullptr;
    _pi_cause = nullptr;
    _pi_check = nullptr;
    _pi_kb = nullptr;
    _pi_conclusion = nullptr;
    _pi_ai = nullptr;
    _pi_detail = nullptr;
    _pi_ident = _pi_board = _pi_tag = _pi_time = nullptr;
    _pi_errtitle = _pi_errsub = _pi_target = _pi_info = nullptr;
    _pi_sensor_lbl[0] = _pi_sensor_lbl[1] = nullptr;
    _pi_sensor_val[0] = _pi_sensor_val[1] = nullptr;
    _pi_steps[0] = _pi_steps[1] = _pi_steps[2] = _pi_steps[3] = nullptr;
    _panic_busy = false;

    lv_obj_clean(_screen);
    lv_obj_set_style_bg_color(_screen, lv_color_hex(0x0B1420), 0);
    lv_obj_clear_flag(_screen, LV_OBJ_FLAG_SCROLLABLE);  // không cho màn cuộn (tránh thanh cuộn đè nút)
    HCCPanicServer::start();
    HCCPanicStorage::ensureMounted();

    // Nút thép xanh có chuyển sắc nhẹ + viền sáng (giống bản mẫu). Tham số bg là màu đỉnh.
    auto styleBtn = [](lv_obj_t *b, const char *txt, lv_event_cb_t cb, void *u,
                       lv_color_t bg, const lv_font_t *f) {
        lv_obj_set_style_bg_color(b, bg, 0);
        lv_obj_set_style_bg_grad_color(b, lv_color_hex(0x213A5B), 0);
        lv_obj_set_style_bg_grad_dir(b, LV_GRAD_DIR_VER, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(0x4A6B90), 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_radius(b, 10, 0);
        lv_obj_set_style_text_color(b, lv_color_hex(0xEAF2FA), 0);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, u);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, txt);
        lv_obj_center(l);
        lv_obj_set_style_text_font(l, f, 0);
    };
    const lv_color_t kBtnTop = lv_color_hex(0x32547A);  // màu đỉnh thống nhất cho mọi nút

    /* ===== Header: HCC INSIGHT | PANIC ANALYZER ===== */
    {
        lv_obj_t *h1 = lv_label_create(_screen);
        lv_label_set_text(h1, "HCC ");
        lv_obj_set_style_text_font(h1, &lv_font_be_vietnam_22, 0);
        lv_obj_set_style_text_color(h1, lv_color_hex(0xFFFFFF), 0);
        lv_obj_align(h1, LV_ALIGN_TOP_LEFT, 24, 8);
        lv_obj_t *h2 = lv_label_create(_screen);
        lv_label_set_text(h2, "INSIGHT");
        lv_obj_set_style_text_font(h2, &lv_font_be_vietnam_22, 0);
        lv_obj_set_style_text_color(h2, lv_color_hex(0x2E9BE6), 0);
        lv_obj_align_to(h2, h1, LV_ALIGN_OUT_RIGHT_MID, 0, 0);
        lv_obj_t *h3 = lv_label_create(_screen);
        lv_label_set_text(h3, "|  PANIC ANALYZER");
        lv_obj_set_style_text_font(h3, &lv_font_be_vietnam_18, 0);
        lv_obj_set_style_text_color(h3, lv_color_hex(0x7F96A8), 0);
        lv_obj_align_to(h3, h2, LV_ALIGN_OUT_RIGHT_MID, 14, 1);
    }

    /* ===== Toolbar ===== */
    lv_obj_t *ftitle = lv_label_create(_screen);
    lv_label_set_text(ftitle, LV_SYMBOL_FILE "  File panic:");
    lv_obj_align(ftitle, LV_ALIGN_TOP_LEFT, 24, 54);
    lv_obj_set_style_text_color(ftitle, lv_color_hex(0x9FB2C4), 0);
    lv_obj_set_style_text_font(ftitle, &lv_font_be_vietnam_16, 0);

    _panic_file_dropdown = lv_dropdown_create(_screen);
    lv_obj_set_size(_panic_file_dropdown, 452, 44);
    lv_obj_align(_panic_file_dropdown, LV_ALIGN_TOP_LEFT, 160, 44);
    lv_obj_set_style_text_font(_panic_file_dropdown, &lv_font_be_vietnam_16, 0);
    lv_obj_add_event_cb(_panic_file_dropdown, onPanicFileChanged, LV_EVENT_VALUE_CHANGED, this);

    _panic_analyze_button = lv_btn_create(_screen);
    lv_obj_set_size(_panic_analyze_button, 168, 44);
    lv_obj_align(_panic_analyze_button, LV_ALIGN_TOP_LEFT, 624, 44);
    styleBtn(_panic_analyze_button, LV_SYMBOL_EYE_OPEN "  ANALYZE", onPanicAnalyzeClicked, this, kBtnTop, &lv_font_be_vietnam_18);

    lv_obj_t *view_btn = lv_btn_create(_screen);
    lv_obj_set_size(view_btn, 188, 44);
    lv_obj_align(view_btn, LV_ALIGN_TOP_LEFT, 802, 44);
    styleBtn(view_btn, LV_SYMBOL_LIST "  XEM PANIC", onPanicViewClicked, this, kBtnTop, &lv_font_be_vietnam_18);

    /* Địa chỉ gửi panic + trạng thái (dòng mảnh) */
    _panic_url_label = lv_label_create(_screen);
    updatePanicUrlLabel();
    lv_obj_align(_panic_url_label, LV_ALIGN_TOP_LEFT, 24, 94);
    lv_obj_set_style_text_color(_panic_url_label, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(_panic_url_label, &lv_font_be_vietnam_14, 0);

    _panic_status_label = lv_label_create(_screen);
    lv_label_set_text(_panic_status_label, "Sẵn sàng");
    lv_label_set_long_mode(_panic_status_label, LV_LABEL_LONG_DOT);
    lv_obj_set_width(_panic_status_label, 420);
    lv_obj_set_height(_panic_status_label, 20);
    lv_obj_set_style_text_align(_panic_status_label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(_panic_status_label, LV_ALIGN_TOP_RIGHT, -24, 94);
    lv_obj_set_style_text_color(_panic_status_label, lv_color_hex(0x69E0C0), 0);
    lv_obj_set_style_text_font(_panic_status_label, &lv_font_be_vietnam_14, 0);

    _pi_list = nullptr;
    _pi_list_count = nullptr;

    /* ===== Kết quả: 3 cột (THÔNG TIN MÁY / KẾT LUẬN CHẨN ĐOÁN / KHUYẾN NGHỊ + CA SỬA) ===== */
    const lv_font_t *f14 = &lv_font_be_vietnam_14;
    const lv_font_t *f16 = &lv_font_be_vietnam_16;
    const lv_font_t *f18 = &lv_font_be_vietnam_18;
    const lv_font_t *f20 = &lv_font_be_vietnam_20;
    const lv_font_t *f22 = &lv_font_be_vietnam_22;
    const uint32_t CARD_BG = 0x122537, CARD_BD = 0x25405A, BOX_BG = 0x0E2033, ACC = 0x2E9BE6;
    const uint32_t WHITE = 0xFFFFFF, MUTED = 0x8DA2B5, YEL = 0xF5C83D;
    const lv_coord_t cy = 116, colH = 348;

    auto mkCard = [&](int x, int y, int w, int h, const char *icon, const char *title) -> lv_obj_t * {
        lv_obj_t *card = lv_obj_create(_screen);
        lv_obj_set_size(card, w, h);
        lv_obj_set_pos(card, x, y);
        lv_obj_set_style_bg_color(card, lv_color_hex(CARD_BG), 0);
        lv_obj_set_style_border_color(card, lv_color_hex(CARD_BD), 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_radius(card, 12, 0);
        lv_obj_set_style_pad_all(card, 0, 0);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *ic = lv_label_create(card);
        lv_label_set_text(ic, icon);
        lv_obj_set_style_text_font(ic, f20, 0);
        lv_obj_set_style_text_color(ic, lv_color_hex(ACC), 0);
        lv_obj_set_pos(ic, 14, 13);
        lv_obj_t *t = lv_label_create(card);
        lv_label_set_text(t, title);
        lv_obj_set_style_text_font(t, f18, 0);
        lv_obj_set_style_text_color(t, lv_color_hex(WHITE), 0);
        lv_obj_set_pos(t, 46, 14);
        return card;
    };
    auto rowVal = [&](lv_obj_t *card, int y, const char *lbl) -> lv_obj_t * {
        lv_obj_t *l = lv_label_create(card);
        lv_label_set_text(l, lbl);
        lv_obj_set_style_text_font(l, f14, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(MUTED), 0);
        lv_obj_set_pos(l, 16, y + 2);
        lv_obj_t *v = lv_label_create(card);
        lv_label_set_text(v, "-");
        lv_label_set_long_mode(v, LV_LABEL_LONG_DOT);
        lv_obj_set_width(v, 186);
        lv_obj_set_style_text_font(v, f16, 0);
        lv_obj_set_style_text_color(v, lv_color_hex(WHITE), 0);
        lv_obj_set_pos(v, 112, y);
        return v;
    };

    // --- Cột 1: THÔNG TIN MÁY ---
    lv_obj_t *c1 = mkCard(16, cy, 312, colH, LV_SYMBOL_HOME, "THÔNG TIN MÁY");
    int ry = 44;
    _pi_model = rowVal(c1, ry, "Model");     ry += 31;
    _pi_ident = rowVal(c1, ry, "Mã máy");    ry += 31;
    _pi_ios   = rowVal(c1, ry, "iOS");       ry += 31;
    _pi_soc   = rowVal(c1, ry, "SoC");       ry += 31;
    _pi_board = rowVal(c1, ry, "Board");     ry += 31;
    _pi_tag   = rowVal(c1, ry, "Tag");       ry += 31;
    _pi_time  = rowVal(c1, ry, "Thời gian"); ry += 37;
    {
        lv_obj_t *stb = lv_obj_create(c1);
        lv_obj_set_size(stb, 282, 66); lv_obj_set_pos(stb, 14, ry);
        lv_obj_set_style_bg_color(stb, lv_color_hex(0x3A1518), 0);
        lv_obj_set_style_border_color(stb, lv_color_hex(0x7A2A2A), 0);
        lv_obj_set_style_border_width(stb, 1, 0);
        lv_obj_set_style_radius(stb, 10, 0);
        lv_obj_set_style_pad_all(stb, 0, 0);
        lv_obj_clear_flag(stb, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *sti = lv_label_create(stb); lv_label_set_text(sti, LV_SYMBOL_WARNING);
        lv_obj_set_style_text_font(sti, &lv_font_be_vietnam_28, 0);
        lv_obj_set_style_text_color(sti, lv_color_hex(0xF24444), 0); lv_obj_set_pos(sti, 16, 18);
        lv_obj_t *stt = lv_label_create(stb); lv_label_set_text(stt, "TÌNH TRẠNG");
        lv_obj_set_style_text_font(stt, f14, 0);
        lv_obj_set_style_text_color(stt, lv_color_hex(0xFF8A8A), 0); lv_obj_set_pos(stt, 60, 10);
        _pi_sev = lv_label_create(stb); lv_label_set_text(_pi_sev, "-");
        lv_label_set_long_mode(_pi_sev, LV_LABEL_LONG_DOT); lv_obj_set_width(_pi_sev, 208);
        lv_obj_set_style_text_font(_pi_sev, f20, 0);
        lv_obj_set_style_text_color(_pi_sev, lv_color_hex(0xFF4444), 0); lv_obj_set_pos(_pi_sev, 60, 32);
    }
    _pi_sevsub = nullptr; _pi_file = nullptr;

    // --- Cột 2: KẾT LUẬN CHẨN ĐOÁN ---
    lv_obj_t *c2 = mkCard(340, cy, 392, colH, LV_SYMBOL_LIST, "KẾT LUẬN CHẨN ĐOÁN");
    {
        lv_obj_t *wn = lv_label_create(c2); lv_label_set_text(wn, LV_SYMBOL_WARNING);
        lv_obj_set_style_text_font(wn, &lv_font_be_vietnam_28, 0);
        lv_obj_set_style_text_color(wn, lv_color_hex(0xF23030), 0); lv_obj_set_pos(wn, 26, 48);
    }
    _pi_errtitle = lv_label_create(c2); lv_label_set_text(_pi_errtitle, "-");
    lv_label_set_long_mode(_pi_errtitle, LV_LABEL_LONG_DOT); lv_obj_set_width(_pi_errtitle, 306);
    lv_obj_set_style_text_font(_pi_errtitle, f22, 0);
    lv_obj_set_style_text_color(_pi_errtitle, lv_color_hex(0xF23030), 0); lv_obj_set_pos(_pi_errtitle, 68, 49);
    _pi_errsub = lv_label_create(c2); lv_label_set_text(_pi_errsub, "-");
    lv_label_set_long_mode(_pi_errsub, LV_LABEL_LONG_DOT); lv_obj_set_width(_pi_errsub, 356);
    lv_obj_set_style_text_font(_pi_errsub, f16, 0);
    lv_obj_set_style_text_color(_pi_errsub, lv_color_hex(WHITE), 0); lv_obj_set_pos(_pi_errsub, 18, 86);
    {
        lv_obj_t *sb = lv_obj_create(c2); lv_obj_set_size(sb, 356, 80); lv_obj_set_pos(sb, 18, 116);
        lv_obj_set_style_bg_color(sb, lv_color_hex(BOX_BG), 0); lv_obj_set_style_border_color(sb, lv_color_hex(CARD_BD), 0);
        lv_obj_set_style_border_width(sb, 1, 0); lv_obj_set_style_radius(sb, 10, 0); lv_obj_set_style_pad_all(sb, 0, 0); lv_obj_clear_flag(sb, LV_OBJ_FLAG_SCROLLABLE);
        for (int i = 0; i < 2; ++i) {
            _pi_sensor_lbl[i] = lv_label_create(sb); lv_label_set_text(_pi_sensor_lbl[i], "-");
            lv_obj_set_style_text_font(_pi_sensor_lbl[i], f16, 0);
            lv_obj_set_style_text_color(_pi_sensor_lbl[i], lv_color_hex(0xE8C14A), 0);
            lv_obj_set_pos(_pi_sensor_lbl[i], i ? 206 : 26, 12);
            _pi_sensor_val[i] = lv_label_create(sb); lv_label_set_text(_pi_sensor_val[i], "-");
            lv_label_set_long_mode(_pi_sensor_val[i], LV_LABEL_LONG_DOT);
            lv_obj_set_width(_pi_sensor_val[i], 152);
            lv_obj_set_style_text_font(_pi_sensor_val[i], f22, 0);
            lv_obj_set_style_text_color(_pi_sensor_val[i], lv_color_hex(YEL), 0);
            lv_obj_set_pos(_pi_sensor_val[i], i ? 200 : 22, 40);
        }
        lv_obj_t *sdiv = lv_obj_create(sb); lv_obj_set_size(sdiv, 1, 56); lv_obj_set_pos(sdiv, 178, 12);
        lv_obj_set_style_bg_color(sdiv, lv_color_hex(0x2E4A63), 0); lv_obj_set_style_border_width(sdiv, 0, 0);
    }
    {
        lv_obj_t *mt = lv_obj_create(c2); lv_obj_set_size(mt, 210, 54); lv_obj_set_pos(mt, 18, 206);
        lv_obj_set_style_bg_color(mt, lv_color_hex(BOX_BG), 0); lv_obj_set_style_border_color(mt, lv_color_hex(CARD_BD), 0);
        lv_obj_set_style_border_width(mt, 1, 0); lv_obj_set_style_radius(mt, 8, 0); lv_obj_set_style_pad_all(mt, 0, 0); lv_obj_clear_flag(mt, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *mtl = lv_label_create(mt); lv_label_set_text(mtl, "Model target");
        lv_obj_set_style_text_font(mtl, f14, 0); lv_obj_set_style_text_color(mtl, lv_color_hex(MUTED), 0); lv_obj_set_pos(mtl, 12, 7);
        _pi_target = lv_label_create(mt); lv_label_set_text(_pi_target, "-");
        lv_label_set_long_mode(_pi_target, LV_LABEL_LONG_DOT); lv_obj_set_width(_pi_target, 186);
        lv_obj_set_style_text_font(_pi_target, f16, 0); lv_obj_set_style_text_color(_pi_target, lv_color_hex(WHITE), 0); lv_obj_set_pos(_pi_target, 12, 27);
        lv_obj_t *cfb = lv_obj_create(c2); lv_obj_set_size(cfb, 146, 54); lv_obj_set_pos(cfb, 234, 206);
        lv_obj_set_style_bg_color(cfb, lv_color_hex(BOX_BG), 0); lv_obj_set_style_border_color(cfb, lv_color_hex(CARD_BD), 0);
        lv_obj_set_style_border_width(cfb, 1, 0); lv_obj_set_style_radius(cfb, 8, 0); lv_obj_set_style_pad_all(cfb, 0, 0); lv_obj_clear_flag(cfb, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *cfl = lv_label_create(cfb); lv_label_set_text(cfl, "Độ tin cậy");
        lv_obj_set_style_text_font(cfl, f14, 0); lv_obj_set_style_text_color(cfl, lv_color_hex(MUTED), 0); lv_obj_set_pos(cfl, 12, 7);
        _pi_conf = lv_label_create(cfb); lv_label_set_recolor(_pi_conf, true); lv_label_set_text(_pi_conf, "-");
        lv_obj_set_style_text_font(_pi_conf, f16, 0); lv_obj_set_style_text_color(_pi_conf, lv_color_hex(YEL), 0); lv_obj_set_pos(_pi_conf, 12, 27);
    }
    {
        lv_obj_t *ib = lv_obj_create(c2); lv_obj_set_size(ib, 356, 62); lv_obj_set_pos(ib, 18, 268);
        lv_obj_set_style_bg_color(ib, lv_color_hex(0x10263A), 0); lv_obj_set_style_border_color(ib, lv_color_hex(0x2E4A63), 0);
        lv_obj_set_style_border_width(ib, 1, 0); lv_obj_set_style_radius(ib, 10, 0); lv_obj_set_style_pad_all(ib, 0, 0); lv_obj_clear_flag(ib, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *ii = lv_label_create(ib); lv_label_set_text(ii, LV_SYMBOL_WARNING);
        lv_obj_set_style_text_font(ii, f18, 0); lv_obj_set_style_text_color(ii, lv_color_hex(0xE8C14A), 0); lv_obj_set_pos(ii, 12, 11);
        _pi_info = lv_label_create(ib); lv_label_set_text(_pi_info, "-");
        lv_label_set_long_mode(_pi_info, LV_LABEL_LONG_WRAP); lv_obj_set_width(_pi_info, 304);
        lv_obj_set_style_text_font(_pi_info, f14, 0); lv_obj_set_style_text_color(_pi_info, lv_color_hex(0xC6D3DF), 0); lv_obj_set_pos(_pi_info, 42, 9);
    }

    // --- Cột 3a: KHUYẾN NGHỊ ---
    lv_obj_t *c3 = mkCard(744, cy, 264, 228, LV_SYMBOL_SETTINGS, "KHUYẾN NGHỊ");
    {
        int sy = 44;
        for (int i = 0; i < 3; ++i) {
            lv_obj_t *rb = lv_obj_create(c3); lv_obj_set_size(rb, 236, 50); lv_obj_set_pos(rb, 14, sy);
            lv_obj_set_style_bg_color(rb, lv_color_hex(BOX_BG), 0); lv_obj_set_style_border_color(rb, lv_color_hex(CARD_BD), 0);
            lv_obj_set_style_border_width(rb, 1, 0); lv_obj_set_style_radius(rb, 8, 0); lv_obj_set_style_pad_all(rb, 0, 0); lv_obj_clear_flag(rb, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t *nb = lv_obj_create(rb); lv_obj_set_size(nb, 26, 26); lv_obj_set_pos(nb, 8, 12);
            lv_obj_set_style_bg_color(nb, lv_color_hex(0x1E6FD0), 0); lv_obj_set_style_border_width(nb, 0, 0);
            lv_obj_set_style_radius(nb, 7, 0); lv_obj_set_style_pad_all(nb, 0, 0); lv_obj_clear_flag(nb, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_t *nn = lv_label_create(nb); char nnum[2] = {(char)('1' + i), 0}; lv_label_set_text(nn, nnum);
            lv_obj_set_style_text_font(nn, f16, 0); lv_obj_set_style_text_color(nn, lv_color_hex(WHITE), 0); lv_obj_center(nn);
            _pi_steps[i] = lv_label_create(rb); lv_label_set_text(_pi_steps[i], "-");
            lv_label_set_long_mode(_pi_steps[i], LV_LABEL_LONG_DOT);
            lv_obj_set_size(_pi_steps[i], 184, 38);  // tối đa 2 dòng, DOT cắt gọn khi dài
            lv_obj_set_style_text_font(_pi_steps[i], f14, 0); lv_obj_set_style_text_color(_pi_steps[i], lv_color_hex(0xD6E0EA), 0);
            lv_obj_set_pos(_pi_steps[i], 44, 6);
            sy += 56;
        }
    }
    _pi_steps[3] = nullptr;
    _pi_check = nullptr;  // khuyến nghị dùng _pi_steps[]

    // --- Cột 3b: CA SỬA TƯƠNG TỰ ---
    lv_obj_t *c4 = mkCard(744, cy + 236, 264, colH - 236, LV_SYMBOL_COPY, "CA SỬA");
    {
        lv_obj_t *dbi = lv_label_create(c4); lv_label_set_text(dbi, LV_SYMBOL_DRIVE);
        lv_obj_set_style_text_font(dbi, &lv_font_be_vietnam_28, 0);
        lv_obj_set_style_text_color(dbi, lv_color_hex(0x3A5368), 0); lv_obj_set_pos(dbi, 18, 50);
    }
    _pi_kb = lv_label_create(c4); lv_label_set_text(_pi_kb, "-");
    lv_label_set_long_mode(_pi_kb, LV_LABEL_LONG_WRAP); lv_obj_set_width(_pi_kb, 180);
    lv_obj_set_style_text_font(_pi_kb, f14, 0); lv_obj_set_style_text_color(_pi_kb, lv_color_hex(0xC6D3DF), 0);
    lv_obj_set_pos(_pi_kb, 60, 48);

    _pi_conclusion = nullptr; _pi_keystr = nullptr; _pi_cause = nullptr;
    _pi_detail = c3;
    _pi_ai = nullptr;

    /* ===== Danh sách + chi tiết ban đầu ===== */
    ensureKbLoaded();
    hccMemoryReport("PANIC sau khi nạp KB");
    _panic_seen_serial = HCCPanicServer::receivedSerial();
    populatePanicFileList();

    // Tự làm mới khi iPhone gửi panic mới (thay nút LÀM MỚI). Timer dừng khi rời màn này.
    if (_panic_poll_timer) {
        lv_timer_del(_panic_poll_timer);
    }
    _panic_poll_timer = lv_timer_create(onPanicPollTimer, 1000, this);
    lv_obj_add_event_cb(_pi_detail, onPanicListDeleted, LV_EVENT_DELETE, this);

    /* ===== Thanh nút dưới cùng (đồng màu theo layout) ===== */
    const lv_coord_t by = 470;
    const lv_color_t btnCol = kBtnTop;
    const lv_font_t *bf = &lv_font_be_vietnam_16;

    lv_obj_t *back_btn = lv_btn_create(_screen);
    lv_obj_set_size(back_btn, 190, 50);
    lv_obj_align(back_btn, LV_ALIGN_TOP_LEFT, 16, by);
    styleBtn(back_btn, LV_SYMBOL_LEFT "  QUAY LẠI", onBackClicked, this, btnCol, bf);

    lv_obj_t *detail_btn = lv_btn_create(_screen);
    lv_obj_set_size(detail_btn, 270, 50);
    lv_obj_align(detail_btn, LV_ALIGN_TOP_LEFT, 216, by);
    styleBtn(detail_btn, LV_SYMBOL_EYE_OPEN "  PHÂN TÍCH CHI TIẾT", onPanicDetailClicked, this, btnCol, bf);

    lv_obj_t *cases_btn = lv_btn_create(_screen);
    lv_obj_set_size(cases_btn, 250, 50);
    lv_obj_align(cases_btn, LV_ALIGN_TOP_LEFT, 496, by);
    styleBtn(cases_btn, LV_SYMBOL_SAVE "  CASE ĐÃ LƯU", onSavedCasesClicked, this, btnCol, bf);

    lv_obj_t *verify_btn = lv_btn_create(_screen);
    lv_obj_set_size(verify_btn, 252, 50);
    lv_obj_align(verify_btn, LV_ALIGN_TOP_LEFT, 756, by);
    styleBtn(verify_btn, LV_SYMBOL_OK "  XÁC NHẬN ĐÃ SỬA", onConfirmRepairClicked, this, btnCol, bf);
}

void HCCHome::showPanicDeviceInfo(const ParsedPanic &parsed)
{
    auto setL = [](lv_obj_t *o, const std::string &s) {
        if (o) lv_label_set_text(o, s.empty() ? "-" : s.c_str());
    };
    const PanicFacts &f = parsed.facts;

    // --- Cột 1: thông tin máy (chỉ giá trị, nhãn nằm bên trái sẵn) ---
    const std::string &mk = parsed.model;             // "iPhone16,2"
    const std::string mn = panicMarketingName(mk);    // "iPhone 15 Pro Max"...
    setL(_pi_model, mn.empty() ? (mk.empty() ? std::string("-") : mk) : mn);
    setL(_pi_ident, mk);                              // mã máy (identifier)
    std::string os = parsed.os_version;
    if (os.rfind("iPhone OS ", 0) == 0) os = os.substr(10);
    setL(_pi_ios, os);
    const char *soc = panicSocForModel(mk);
    if (soc == nullptr && !f.kernel_target.empty()) setL(_pi_soc, f.kernel_target);
    else setL(_pi_soc, soc ? std::string(soc) : std::string("-"));
    setL(_pi_board, f.smc_target);                   // board target (vd d84_esim)
    // Tag: các mã 4 ký tự quan sát trong thông điệp SMC (vd TAOJ).
    std::string tags;
    for (const auto &t : f.assert_tags) { if (!tags.empty()) tags += ", "; tags += t; }
    setL(_pi_tag, tags);
    setL(_pi_time, f.timestamp);

    // --- Cột 2: kết luận ---
    // Tiêu đề lỗi lớn: ưu tiên assert_text ngắn ("SMC BSC failure"); nếu không có thì
    // dùng tên loại panic ngắn gọn (KHÔNG đổ nguyên message dài để tránh tràn/cắt chữ).
    std::string errtitle = f.assert_text;
    if (errtitle.empty()) {
        switch (f.primary_kind) {
            case PanicKind::SmcPanic:          errtitle = "SMC PANIC"; break;
            case PanicKind::AopPanic:          errtitle = "AOP PANIC"; break;
            case PanicKind::SepPanic:          errtitle = "SEP PANIC"; break;
            case PanicKind::AnsNvme:           errtitle = "ANS / NVMe"; break;
            case PanicKind::Baseband:          errtitle = "BASEBAND"; break;
            case PanicKind::Pmu:               errtitle = "PMU PANIC"; break;
            case PanicKind::I2c:               errtitle = "I2C PANIC"; break;
            case PanicKind::UsbPhy:            errtitle = "USB PHY"; break;
            case PanicKind::KernelException:   errtitle = "KERNEL PANIC"; break;
            case PanicKind::KernelGeneric:     errtitle = "KERNEL PANIC"; break;
            case PanicKind::BusyTimeout:       errtitle = "BUSY TIMEOUT"; break;
            case PanicKind::IOKitDaemonStall:  errtitle = "IOKIT STALL"; break;
            case PanicKind::UserspaceWatchdog: errtitle = "WATCHDOG"; break;
            case PanicKind::WatchdogTimeout:   errtitle = "WATCHDOG"; break;
            default:                           errtitle = "PANIC"; break;
        }
    }
    setL(_pi_errtitle, errtitle);
    // Phụ đề: mô tả nguồn lỗi theo dữ liệu đã trích (showKbView sẽ ghi đè bằng kết luận KB).
    std::string sub;
    if (!f.assert_tags.empty()) sub = "SMC báo lỗi tại tag " + tags;
    else if (!f.smc_target.empty()) sub = "ASSERT trong target " + f.smc_target;
    else if (!f.source_location.empty()) sub = f.source_location;
    if (_pi_errsub) lv_label_set_text(_pi_errsub, sub.c_str());  // rỗng thì để trống (không hiện "-")
    // Model target.
    setL(_pi_target, f.smc_target);
    // Hai ô sensor (nếu có): "s.sensor[1]" = 0x......
    for (int i = 0; i < 2; ++i) {
        if (!_pi_sensor_lbl[i] || !_pi_sensor_val[i]) continue;
        if (i < (int)f.sensor_arrays.size() && !f.sensor_arrays[i].values.empty()) {
            const PanicSensorArrayFact &sa = f.sensor_arrays[i];
            // Phần tử có giá trị khác 0 đầu tiên là phần tử đáng chú ý (quan sát).
            size_t idx = 0; uint64_t val = sa.values[0];
            for (size_t k = 0; k < sa.values.size(); ++k) {
                if (sa.values[k] != 0) { idx = k; val = sa.values[k]; break; }
            }
            std::string nm = sa.name;
            for (auto &c : nm) c = (char)tolower((unsigned char)c);
            char lbl[48]; snprintf(lbl, sizeof(lbl), "%s[%d]", nm.c_str(), (int)(sa.first_index + idx));
            char hex[24]; snprintf(hex, sizeof(hex), "0x%llX", (unsigned long long)val);
            lv_label_set_text(_pi_sensor_lbl[i], lbl);
            lv_label_set_text(_pi_sensor_val[i], hex);
        } else {
            lv_label_set_text(_pi_sensor_lbl[i], "-");
            lv_label_set_text(_pi_sensor_val[i], "-");
        }
    }
}

// ---- Knowledge Base V1 ----

void HCCHome::ensureKbLoaded(bool force)
{
    if (_kb_loaded && !force) return;
    HCCPanicKBStore::LoadReport rep;
    _kb_loaded = HCCPanicKBStore::load(_kb, _kb_cases, rep);
    for (const auto &m : rep.messages) printf("[HCC KB] %s\n", m.c_str());
}

bool HCCHome::computeKbView(const ParsedPanic &parsed, PanicResult *case_result)
{
    if (!_kb_loaded) {
        setKbPlaceholder("KB chưa nạp được (firmware/SD)");
        return false;
    }
    const HCCKB::Analysis a = HCCKB::analyze(parsed.facts, _kb, _kb_cases);
    const HCCKB::BasicView b = HCCKB::renderBasic(parsed.facts, a);
    _kv_error = b.error;
    _kv_sig = b.signature;
    _kv_hw = b.hardware;
    _kv_hw_confirmed = b.hardware_confirmed;
    _kv_hw_known = b.hardware_known;
    _kv_conf = b.confidence_text;
    _kv_conf_level = b.confidence;
    _kv_steps = b.steps;
    _kv_case = b.case_match;
    _kv_detail = HCCKB::renderDetail(parsed.facts, a);
    if (a.cases.empty() || a.cases[0].confidence < HCCKB::Confidence::Medium) return false;
    if (case_result) {
        const HCCKB::CaseRecord &c = *a.cases[0].rec;
        PanicResult r;
        r.ok = true;
        r.source_tier = c.status;
        r.confidence = HCCKB::confidenceName(a.cases[0].confidence);
        r.error = c.hardware_area;
        r.cause = a.cases[0].reason;
        r.repair = c.repair_action;
        *case_result = r;
    }
    return true;
}

void HCCHome::showKbView()
{
    auto set = [](lv_obj_t *o, const std::string &s) {
        if (o) lv_label_set_text(o, s.empty() ? "-" : s.c_str());
    };
    // (giữ tương thích nếu các nhãn cũ còn tồn tại)
    set(_pi_keystr, _kv_error);
    set(_pi_cause, _kv_sig);
    set(_pi_check, _kv_steps);
    set(_pi_conclusion, _kv_hw);

    // --- Các bước khuyến nghị: tách _kv_steps ("1. ...\n2. ...") vào 3 ô đánh số ---
    const bool matched = !_kv_case.empty() && _kv_case.rfind("Chưa có", 0) != 0;
    {
        std::vector<std::string> items;
        std::string cur;
        for (char c : _kv_steps) {
            if (c == '\n') { if (!cur.empty()) items.push_back(cur); cur.clear(); }
            else cur += c;
        }
        if (!cur.empty()) items.push_back(cur);
        for (int i = 0; i < 3; ++i) {
            if (!_pi_steps[i]) continue;
            if (i < (int)items.size()) {
                std::string s = items[i];
                // Bỏ tiền tố "N. " vì ô đã có số riêng.
                size_t dot = s.find(". ");
                if (dot != std::string::npos && dot <= 2) s = s.substr(dot + 2);
                lv_label_set_text(_pi_steps[i], s.c_str());
            } else {
                lv_label_set_text(_pi_steps[i], i == 0 ? "Chưa có khuyến nghị cụ thể." : "");
            }
        }
    }

    // --- Ca sửa tương tự ---
    set(_pi_kb, _kv_case);
    if (_pi_kb) {
        lv_obj_set_style_text_color(_pi_kb, lv_color_hex(matched ? 0xF2C94C : 0xC6D3DF), 0);
    }

    // --- Badge độ tin cậy ---
    if (_pi_conf) {
        const char *col = "#8A97A3 ";
        std::string txt = _kv_conf;
        if (_kv_conf_level == HCCKB::Confidence::High) { col = "#3DD66E "; if (txt.empty()) txt = "CAO"; }
        else if (_kv_conf_level == HCCKB::Confidence::Medium) { col = "#F2C94C "; if (txt.empty()) txt = "TRUNG BÌNH"; }
        else if (_kv_conf_level == HCCKB::Confidence::Low) { col = "#FF9F43 "; if (txt.empty()) txt = "THẤP"; }
        else if (txt.empty()) txt = "-";
        const std::string t = std::string(col) + txt + "#";
        lv_label_set_text(_pi_conf, t.c_str());
    }

    // --- Phụ đề (dưới tiêu đề lỗi) = kết luận phần cứng từ KB, nếu có ---
    if (_pi_errsub) {
        const bool hwOk = !_kv_hw.empty() && _kv_hw != "-" &&
                          _kv_hw.rfind("Chọn panic", 0) != 0 && _kv_hw.rfind("KB chưa", 0) != 0 &&
                          _kv_hw.rfind("Ảnh panic", 0) != 0;
        const char *cur = lv_label_get_text(_pi_errsub);
        if (hwOk) lv_label_set_text(_pi_errsub, _kv_hw.c_str());
        else if (cur == nullptr || cur[0] == '\0') lv_label_set_text(_pi_errsub, "");
    }

    // --- Ô ghi chú: chỉ nói trạng thái case VERIFIED ---
    if (_pi_info) {
        std::string note;
        if (matched && _kv_hw_confirmed) note = "Đã khớp case VERIFIED phù hợp.";
        else note = "Chưa có case VERIFIED phù hợp. Cần đo kiểm trước khi thay linh kiện.";
        lv_label_set_text(_pi_info, note.c_str());
    }
}

void HCCHome::setKbPlaceholder(const char *text)
{
    _kv_error = _kv_sig = _kv_steps = _kv_case = "-";
    _kv_hw = text;
    _kv_detail = text;
    _kv_conf = "-";
    _kv_conf_level = HCCKB::Confidence::None;
    _kv_hw_confirmed = _kv_hw_known = false;
}

void HCCHome::refreshPanicDetail()
{
    auto setL = [](lv_obj_t *o, const std::string &s) {
        if (o) lv_label_set_text(o, s.empty() ? "-" : s.c_str());
    };

    std::string fileshown = _panic_file;
    if (fileshown.rfind("[RAM] ", 0) == 0) fileshown = fileshown.substr(6);
    setL(_pi_file, "File: " + fileshown);

    auto clearNew = [&]() {
        setL(_pi_ident, ""); setL(_pi_board, ""); setL(_pi_tag, ""); setL(_pi_time, "");
        setL(_pi_errtitle, ""); setL(_pi_errsub, ""); setL(_pi_target, "");
        for (int i = 0; i < 2; ++i) { setL(_pi_sensor_lbl[i], ""); setL(_pi_sensor_val[i], ""); }
    };

    // Ảnh panic?
    std::string mime;
    if (strncmp(_panic_file, "[RAM] ", 6) == 0 && HCCPanicServer::receivedIsImage(&mime)) {
        setL(_pi_model, "(ảnh panic)");
        setL(_pi_ios, "-");
        setL(_pi_soc, "-");
        clearNew();
        if (_pi_sev) { lv_label_set_text(_pi_sev, "ẢNH"); lv_obj_set_style_text_color(_pi_sev, lv_color_hex(0x00D9FF), 0); }
        setL(_pi_sevsub, "Ảnh chụp panic - dùng ANALYZE để AI đọc");
        setL(_pi_keystr, "(Ảnh panic)");
        if (!_panic_busy) {
            setKbPlaceholder("Ảnh panic: bấm ANALYZE để AI chép chữ rồi phân tích");
            _kv_error = "(Ảnh panic)";
            _kv_ai = "-";
            showKbView();
        }
        if (_pi_detail) lv_obj_scroll_to_y(_pi_detail, 0, LV_ANIM_OFF);
        return;
    }

    std::string raw;
    if (!loadSelectedRaw(raw)) {
        setL(_pi_model, "-");
        setL(_pi_ios, "-");
        setL(_pi_soc, "-");
        clearNew();
        if (_pi_sev) { lv_label_set_text(_pi_sev, "-"); lv_obj_set_style_text_color(_pi_sev, lv_color_hex(0xB8C5CF), 0); }
        setL(_pi_sevsub, "-");
        setL(_pi_keystr, "(chọn panic để xem)");
        if (!_panic_busy) {
            setKbPlaceholder("Chọn panic để xem kết quả");
            _kv_ai = "-";
            showKbView();
        }
        if (_pi_detail) lv_obj_scroll_to_y(_pi_detail, 0, LV_ANIM_OFF);
        return;
    }

    _pi_parsed = HCCPanicParser::parse(raw);
    showPanicDeviceInfo(_pi_parsed);

    // Mức độ lỗi.
    std::string low = _pi_parsed.panic_type + " " + _pi_parsed.panic_string;
    for (auto &c : low) c = (char)tolower((unsigned char)c);
    bool severe = low.find("panic-full") != std::string::npos ||
                  low.find("kernel") != std::string::npos ||
                  low.find("panic(") != std::string::npos ||
                  low.find("busy timeout") != std::string::npos ||
                  _pi_parsed.panic_type == "210";
    if (_pi_sev) {
        lv_label_set_text(_pi_sev, severe ? "NGHIÊM TRỌNG" : "PANIC");
        lv_obj_set_style_text_color(_pi_sev, severe ? lv_color_hex(0xFF5252) : lv_color_hex(0xF2C94C), 0);
    }
    setL(_pi_sevsub, severe ? "Kernel Panic (Panic Full) - tự động khởi động lại"
                            : "Panic - kiểm tra chi tiết");

    // KB V1 hiện ngay khi chọn panic (không cần mạng); AI chỉ chạy khi bấm ANALYZE.
    // Đang ANALYZE thì không dựng lại (task đang ghi các chuỗi _kv_*).
    if (!_panic_busy) {
        computeKbView(_pi_parsed);
        _kv_ai = "#8A97A3 Chưa gọi AI - bấm ANALYZE nếu chưa có case khớp.#";
        showKbView();
    }

    // Dòng LỖI (khung kết luận) do showKbView() điền từ Basic Result.
    if (_pi_detail) lv_obj_scroll_to_y(_pi_detail, 0, LV_ANIM_OFF);
}

void HCCHome::onPanicApiKeyClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr || app->_panic_apikey_dialog != nullptr) {
        return;
    }

    // Lớp phủ mờ toàn màn hình.
    app->_panic_apikey_dialog = lv_obj_create(app->_screen);
    lv_obj_set_size(app->_panic_apikey_dialog, LV_PCT(100), LV_PCT(100));
    lv_obj_center(app->_panic_apikey_dialog);
    lv_obj_set_style_bg_color(app->_panic_apikey_dialog, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(app->_panic_apikey_dialog, LV_OPA_60, 0);
    lv_obj_set_style_border_width(app->_panic_apikey_dialog, 0, 0);
    lv_obj_clear_flag(app->_panic_apikey_dialog, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(app->_panic_apikey_dialog);
    lv_obj_set_size(panel, 860, 260);
    lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, 24);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x0B141C), 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x304553), 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *t = lv_label_create(panel);
    lv_label_set_text(t, "Nhập API key AI (OpenAI sk-... hoặc Claude sk-ant-...)");
    lv_obj_align(t, LV_ALIGN_TOP_LEFT, 4, 2);
    lv_obj_set_style_text_color(t, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(t, &lv_font_be_vietnam_18, 0);

    app->_panic_apikey_input = lv_textarea_create(panel);
    lv_obj_set_size(app->_panic_apikey_input, 820, 60);
    lv_obj_align(app->_panic_apikey_input, LV_ALIGN_TOP_LEFT, 4, 40);
    lv_textarea_set_one_line(app->_panic_apikey_input, true);
    lv_textarea_set_placeholder_text(app->_panic_apikey_input, "sk-... (OpenAI) hoặc sk-ant-... (Claude)");
    lv_obj_set_style_text_font(app->_panic_apikey_input, &lv_font_be_vietnam_18, 0);

    lv_obj_t *save_btn = lv_btn_create(panel);
    lv_obj_set_size(save_btn, 140, 50);
    lv_obj_align(save_btn, LV_ALIGN_TOP_LEFT, 4, 120);
    lv_obj_add_event_cb(save_btn, onPanicApiKeySaveClicked, LV_EVENT_CLICKED, app);
    lv_obj_t *save_lbl = lv_label_create(save_btn);
    lv_label_set_text(save_lbl, "LƯU");
    lv_obj_center(save_lbl);
    lv_obj_set_style_text_font(save_lbl, &lv_font_be_vietnam_18, 0);

    lv_obj_t *close_btn = lv_btn_create(panel);
    lv_obj_set_size(close_btn, 140, 50);
    lv_obj_align(close_btn, LV_ALIGN_TOP_LEFT, 160, 120);
    lv_obj_add_event_cb(close_btn, onPanicApiKeyCloseClicked, LV_EVENT_CLICKED, app);
    lv_obj_t *close_lbl = lv_label_create(close_btn);
    lv_label_set_text(close_lbl, "ĐÓNG");
    lv_obj_center(close_lbl);
    lv_obj_set_style_text_font(close_lbl, &lv_font_be_vietnam_18, 0);

    // Bàn phím lớn (API key là ASCII nên KHÔNG bật Telex).
    app->_panic_keyboard = lv_keyboard_create(app->_panic_apikey_dialog);
    lv_obj_set_size(app->_panic_keyboard, LV_PCT(100), 320);
    lv_obj_align(app->_panic_keyboard, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_text_font(app->_panic_keyboard, &lv_font_be_vietnam_22, 0);
    lv_keyboard_set_textarea(app->_panic_keyboard, app->_panic_apikey_input);
}

void HCCHome::onPanicApiKeySaveClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_panic_apikey_input == nullptr) {
        return;
    }
    const char *key = lv_textarea_get_text(app->_panic_apikey_input);
    bool ok = false;
    if (key && key[0]) {
        ok = HCCPanicAI::saveApiKey(std::string(key));
    }
    if (app->_panic_status_label != nullptr) {
        lv_label_set_text(app->_panic_status_label,
                          ok ? "Đã lưu API key" : "Lưu API key thất bại (thẻ SD?)");
    }
    if (app->_panic_apikey_dialog != nullptr) {
        lv_obj_del(app->_panic_apikey_dialog);
        app->_panic_apikey_dialog = nullptr;
        app->_panic_apikey_input = nullptr;
        app->_panic_keyboard = nullptr;
    }
}

void HCCHome::onPanicApiKeyCloseClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_panic_apikey_dialog == nullptr) {
        return;
    }
    lv_obj_del(app->_panic_apikey_dialog);
    app->_panic_apikey_dialog = nullptr;
    app->_panic_apikey_input = nullptr;
    app->_panic_keyboard = nullptr;
}

// ==================== CONFIRM REPAIR / VERIFY ====================

// Tạo 1 ô nhập có nhãn trong container; gắn sự kiện focus để bật bàn phím.
static lv_obj_t *repairField(lv_obj_t *parent, const char *label, const char *prefill,
                             lv_event_cb_t focus_cb, void *user)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, label);
    lv_obj_set_style_text_color(l, lv_color_hex(0x7F96A8), 0);
    lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0);

    lv_obj_t *ta = lv_textarea_create(parent);
    lv_obj_set_width(ta, lv_pct(100));
    lv_textarea_set_one_line(ta, true);
    if (prefill && prefill[0]) lv_textarea_set_text(ta, prefill);
    lv_obj_set_style_text_font(ta, &lv_font_be_vietnam_16, 0);
    lv_obj_add_event_cb(ta, focus_cb, LV_EVENT_FOCUSED, user);
    return ta;
}

static const char *kRepairActions[] = {"replaced", "repaired", "reworked", "cleaned", "other"};
static const char *kMeasureTypes[] = {"voltage", "diode", "resistance", "current", "other"};

void HCCHome::onConfirmRepairClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_repair_dialog != nullptr) {
        return;
    }
    if (app->_panic_busy) {
        if (app->_panic_status_label) lv_label_set_text(app->_panic_status_label, "Đang phân tích, chờ xong");
        return;
    }
    if (app->_panic_file[0] == '\0' || app->_panic_file[0] == '(') {
        if (app->_panic_status_label) lv_label_set_text(app->_panic_status_label, "Chưa chọn file panic");
        return;
    }
    if (strncmp(app->_panic_file, "[RAM] ", 6) == 0 && HCCPanicServer::receivedIsImage(nullptr) &&
        app->_panic_img_parsed_file != app->_panic_file) {
        if (app->_panic_status_label)
            lv_label_set_text(app->_panic_status_label, "Ảnh panic: bấm ANALYZE trước để AI chép chữ");
        return;
    }
    app->openConfirmRepair();
}

void HCCHome::onRepairFieldFocused(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_repair_kb == nullptr) return;
    lv_obj_t *ta = lv_event_get_target(event);
    lv_keyboard_set_textarea(app->_repair_kb, ta);
    lv_obj_clear_flag(app->_repair_kb, LV_OBJ_FLAG_HIDDEN);
}

void HCCHome::openConfirmRepair()
{
    // Panic đang chọn (RAM/SD), hoặc chữ AI đã chép từ ảnh panic.
    if (strncmp(_panic_file, "[RAM] ", 6) == 0 && HCCPanicServer::receivedIsImage(nullptr)) {
        _repair_parsed = _panic_img_parsed;
    } else {
        std::string raw;
        if (!loadSelectedRaw(raw)) {
            if (_panic_status_label) lv_label_set_text(_panic_status_label, "Không đọc được panic đang chọn");
            return;
        }
        _repair_parsed = HCCPanicParser::parse(raw);
    }
    const PanicFacts &f = _repair_parsed.facts;

    // Overlay mờ.
    _repair_dialog = lv_obj_create(_screen);
    lv_obj_set_size(_repair_dialog, LV_PCT(100), LV_PCT(100));
    lv_obj_center(_repair_dialog);
    lv_obj_set_style_bg_color(_repair_dialog, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(_repair_dialog, LV_OPA_70, 0);
    lv_obj_set_style_border_width(_repair_dialog, 0, 0);
    lv_obj_clear_flag(_repair_dialog, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(_repair_dialog);
    lv_obj_set_size(panel, 940, 300);
    lv_obj_align(panel, LV_ALIGN_TOP_MID, 0, 12);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x0B141C), 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x304553), 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    auto button = [&](const char *txt, lv_coord_t x, lv_coord_t w, uint32_t bg, lv_event_cb_t cb, bool dark) {
        lv_obj_t *b = lv_btn_create(panel);
        lv_obj_set_size(b, w, 44);
        lv_obj_align(b, x >= 0 ? LV_ALIGN_TOP_LEFT : LV_ALIGN_TOP_RIGHT, x >= 0 ? x : 0, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(bg), 0);
        lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, this);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_text(l, txt);
        lv_obj_center(l);
        if (dark) lv_obj_set_style_text_color(l, lv_color_hex(0x0B141C), 0);
        lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0);
    };
    button("XÁC NHẬN SỬA CHỮA", 0, 300, 0x3DD66E, onRepairVerifyClicked, true);
    button("ĐÓNG", -1, 120, 0x1F3242, onRepairCloseClicked, false);

    // Vùng cuộn chứa các trường.
    lv_obj_t *form = lv_obj_create(panel);
    lv_obj_set_size(form, 900, 230);
    lv_obj_align(form, LV_ALIGN_TOP_LEFT, 0, 54);
    lv_obj_set_style_bg_opa(form, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(form, 0, 0);
    lv_obj_set_style_pad_row(form, 4, 0);
    lv_obj_set_flex_flow(form, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(form, LV_DIR_VER);

    // Dữ kiện tự lấy từ panic (Parser v2) - không sửa tay để signature luôn khớp.
    std::string info = "Loại: " + std::string(panicKindName(f.primary_kind)) + "   bug_type: " +
                       (f.bug_type.empty() ? "-" : f.bug_type) + "   iOS: " +
                       (f.os_version.empty() ? (f.build.empty() ? "-" : f.build) : f.os_version) +
                       "\nSignature: " + f.signature;
    HCCKB::CaseRecord pre = HCCKB::caseFromFacts(f);
    auto joinv = [](const std::vector<std::string> &v) {
        std::string o;
        for (size_t i = 0; i < v.size() && i < 8; ++i) o += (i ? ", " : "") + v[i];
        return o.empty() ? std::string("-") : o;
    };
    info += "\nDriver: " + joinv(pre.drivers) + "\nSensor: " + joinv(pre.sensors) + "\nMã: " + joinv(pre.codes);
    _repair_sig = lv_label_create(form);
    lv_label_set_long_mode(_repair_sig, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(_repair_sig, lv_pct(100));
    lv_label_set_text(_repair_sig, info.c_str());
    lv_obj_set_style_text_color(_repair_sig, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(_repair_sig, &lv_font_be_vietnam_16, 0);

    // Rút gọn: chỉ 2 mục. Model + signature tự lấy từ log (không nhập tay) nên ca luôn khớp.
    _repair_model = nullptr;
    _rp_hw = nullptr;
    _rp_comp = nullptr;
    _rp_ref = nullptr;
    _rp_comp_action = nullptr;
    _rp_busrail = nullptr;
    _rp_m_type = nullptr;
    _rp_m_before = nullptr;
    _rp_m_after = nullptr;
    _rp_m_unit = nullptr;
    _rp_resolved = nullptr;
    _rp_days = nullptr;
    _repair_note = nullptr;

    _repair_action = repairField(form, "ĐÃ SỬA / THAY THẾ GÌ", "", onRepairFieldFocused, this);
    lv_obj_set_style_text_color(_repair_action, lv_color_hex(0xF2C94C), 0);  // chữ màu vàng
    _rp_m_point = repairField(form, "ĐO ĐẠC / KIỂM TRA (điểm đo, giá trị trước/sau)", "",
                              onRepairFieldFocused, this);

    // Gõ tiếng Việt cho cả 2 ô.
    for (lv_obj_t *ta : {_repair_action, _rp_m_point}) HCCViText::markVietnamese(ta);

    // Bàn phím lớn + Telex (ẩn cho tới khi focus 1 ô).
    _repair_kb = HCCViText::createKeyboard(_repair_dialog, nullptr);
    lv_obj_add_flag(_repair_kb, LV_OBJ_FLAG_HIDDEN);
}

bool HCCHome::submitRepairCase(bool verified)
{
    // Form rút gọn: ô bắt buộc còn lại là _repair_action (đã bỏ ô MODEL).
    if (_repair_action == nullptr) return false;
    const PanicFacts &f = _repair_parsed.facts;
    auto txt = [](lv_obj_t *ta) { return std::string(ta ? lv_textarea_get_text(ta) : ""); };
    auto setStatus = [&](const char *m) {
        if (_panic_status_label) lv_label_set_text(_panic_status_label, m);
    };

    HCCKB::CaseRecord c = HCCKB::caseFromFacts(f);
    if (_repair_model) {
        // (Chỉ khi còn ô nhập model tay) log không có / sai -> dựng lại signature cho model đó.
        const std::string model = txt(_repair_model);
        if (model != f.product) {
            c.model = model;
            c.signature = model.empty() ? std::string() : "v1|" + model + f.signature_generic.substr(4);
        }
    }
    c.hardware_area = txt(_rp_hw);
    if (!txt(_rp_comp).empty() || !txt(_rp_ref).empty()) {
        HCCKB::Component cp;
        cp.name = txt(_rp_comp);
        cp.ref = txt(_rp_ref);
        cp.action = kRepairActions[std::min<uint16_t>(lv_dropdown_get_selected(_rp_comp_action), 4)];
        c.components.push_back(cp);
    }
    {
        std::string br = txt(_rp_busrail), cur;
        for (char ch : br + ";") {
            if (ch == ';' || ch == ',') {
                size_t a = cur.find_first_not_of(' '), b = cur.find_last_not_of(' ');
                if (a != std::string::npos) c.bus_rail.push_back(cur.substr(a, b - a + 1));
                cur.clear();
            } else {
                cur += ch;
            }
        }
    }
    if (!txt(_rp_m_point).empty()) {
        HCCKB::Measurement m;
        m.point = txt(_rp_m_point);
        m.type = _rp_m_type ? kMeasureTypes[std::min<uint16_t>(lv_dropdown_get_selected(_rp_m_type), 4)] : "other";
        m.before = txt(_rp_m_before);
        m.after = txt(_rp_m_after);
        m.unit = txt(_rp_m_unit);
        c.measurements.push_back(m);
    }
    c.repair_action = txt(_repair_action);
    // Bỏ checkbox: bấm "XÁC NHẬN VERIFIED" tức là đã hết panic sau khi sửa.
    c.result.panic_resolved = _rp_resolved ? lv_obj_has_state(_rp_resolved, LV_STATE_CHECKED) : verified;
    c.result.observed_days = txt(_rp_days).empty() ? -1 : atoi(txt(_rp_days).c_str());
    c.notes = txt(_repair_note);

    if (verified) {
        if (c.model.empty() || c.signature.empty()) {
            setStatus("Log thiếu model/signature - không lưu được ca");
            return false;
        }
        // Thiếu mô tả "đã sửa gì" -> vẫn lưu nhưng hạ xuống REPAIR_CONFIRMED (ca vẫn khớp lần sau).
        if (c.repair_action.empty()) verified = false;
    }
    c.status = verified ? "VERIFIED" : "REPAIR_CONFIRMED";

    time_t now = time(nullptr);
    struct tm tmv;
    localtime_r(&now, &tmv);
    char ts[32], idts[32];
    if (hcc_clock_is_valid()) {
        strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", &tmv);
        strftime(idts, sizeof(idts), "%Y%m%d_%H%M%S", &tmv);
    } else {
        // Chưa có giờ (mất nguồn, pin RTC không giữ, chưa có Wi-Fi): không ghi ngày giả kiểu 1970.
        ts[0] = '\0';
        snprintf(idts, sizeof(idts), "nosync_%lld", (long long)now);
    }
    c.date = ts;
    std::string mid;
    for (char ch : c.model) mid += isalnum((unsigned char)ch) ? (char)tolower((unsigned char)ch) : '_';
    c.id = std::string("case_") + idts + "_" + (mid.empty() ? "unknown" : mid);
    c.evidence_panic_file = _panic_file;
    if (c.evidence_panic_file.rfind("[RAM] ", 0) == 0) c.evidence_panic_file = c.evidence_panic_file.substr(6);

    std::string err;
    if (!HCCPanicKBStore::saveCase(c, err)) {
        printf("[HCC KB] lưu case lỗi: %s\n", err.c_str());
        // Hiện đúng lý do (chưa cắm thẻ / ghi lỗi) thay vì câu chung chung.
        setStatus(("Lưu thất bại: " + err).c_str());
        return false;
    }
    ensureKbLoaded(true);
    std::string msg = std::string("Đã lưu ca: kb/v1/cases/") + c.id + ".json";
    if (c.date.empty()) msg += " (chưa có giờ)";
    setStatus(msg.c_str());
    return true;
}

void HCCHome::onRepairSaveClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    if (app->submitRepairCase(false)) {
        onRepairCloseClicked(event);
        app->refreshPanicDetail();
    }
}

void HCCHome::onRepairVerifyClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    if (app->submitRepairCase(true)) {
        onRepairCloseClicked(event);
        app->refreshPanicDetail();
    }
}

void HCCHome::onRepairCloseClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_repair_dialog == nullptr) return;
    lv_obj_del(app->_repair_dialog);
    app->_repair_dialog = nullptr;
    app->_repair_kb = nullptr;
    app->_repair_model = nullptr;
    app->_repair_sig = nullptr;
    app->_repair_action = nullptr;
    app->_repair_note = nullptr;
    for (lv_obj_t **o : {&app->_rp_hw, &app->_rp_comp, &app->_rp_ref, &app->_rp_comp_action, &app->_rp_busrail,
                         &app->_rp_m_point, &app->_rp_m_type, &app->_rp_m_before, &app->_rp_m_after,
                         &app->_rp_m_unit, &app->_rp_resolved, &app->_rp_days}) {
        *o = nullptr;
    }
}

// ==================== XEM PANIC (raw viewer) ====================

void HCCHome::onPanicViewClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr || app->_panic_view_dialog != nullptr) {
        return;
    }
    if (app->_panic_file[0] == '\0' || app->_panic_file[0] == '(') {
        if (app->_panic_status_label) lv_label_set_text(app->_panic_status_label, "Chưa chọn file panic");
        return;
    }

    // Ảnh panic: không hiển thị raw nhị phân, chỉ báo.
    std::string vmime;
    if (strncmp(app->_panic_file, "[RAM] ", 6) == 0 && HCCPanicServer::receivedIsImage(&vmime)) {
        std::string n, b;
        HCCPanicServer::getReceived(n, b);
        char note[128];
        snprintf(note, sizeof(note), "(Ảnh panic: %s, %u byte)\nDùng ANALYZE để AI đọc ảnh.",
                 vmime.c_str(), (unsigned)b.size());
        std::string raw_note = note;
        // dựng dialog với raw_note
        std::string raw = raw_note;
        // (rơi xuống dùng chung phần dựng dialog bên dưới qua biến raw)
        // -- tiếp tục như text --
        app->_panic_view_dialog = nullptr; // placeholder tránh cảnh báo (sẽ set dưới)
        // Xây dialog ngay tại đây:
        app->_panic_view_dialog = lv_obj_create(app->_screen);
        lv_obj_set_size(app->_panic_view_dialog, LV_PCT(100), LV_PCT(100));
        lv_obj_center(app->_panic_view_dialog);
        lv_obj_set_style_bg_color(app->_panic_view_dialog, lv_color_hex(0x000000), 0);
        lv_obj_set_style_bg_opa(app->_panic_view_dialog, LV_OPA_70, 0);
        lv_obj_set_style_border_width(app->_panic_view_dialog, 0, 0);
        lv_obj_clear_flag(app->_panic_view_dialog, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *p = lv_obj_create(app->_panic_view_dialog);
        lv_obj_set_size(p, 700, 240);
        lv_obj_center(p);
        lv_obj_set_style_bg_color(p, lv_color_hex(0x0B141C), 0);
        lv_obj_set_style_radius(p, 12, 0);
        lv_obj_t *lbl = lv_label_create(p);
        lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(lbl, lv_pct(100));
        lv_label_set_text(lbl, raw.c_str());
        lv_obj_set_style_text_color(lbl, lv_color_hex(0xCFE3EF), 0);
        lv_obj_set_style_text_font(lbl, &lv_font_be_vietnam_18, 0);
        lv_obj_t *cb = lv_btn_create(p);
        lv_obj_set_size(cb, 120, 44);
        lv_obj_align(cb, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_add_event_cb(cb, onPanicViewCloseClicked, LV_EVENT_CLICKED, app);
        lv_obj_t *cbl = lv_label_create(cb);
        lv_label_set_text(cbl, "ĐÓNG");
        lv_obj_center(cbl);
        lv_obj_set_style_text_font(cbl, &lv_font_be_vietnam_16, 0);
        return;
    }

    std::string raw;
    if (!app->loadSelectedRaw(raw)) {
        if (app->_panic_status_label) lv_label_set_text(app->_panic_status_label, "Không đọc được panic đang chọn");
        return;
    }
    if (raw.size() > 8000) raw = raw.substr(0, 8000) + "\n... (da cat bot)";

    app->_panic_view_dialog = lv_obj_create(app->_screen);
    lv_obj_set_size(app->_panic_view_dialog, LV_PCT(100), LV_PCT(100));
    lv_obj_center(app->_panic_view_dialog);
    lv_obj_set_style_bg_color(app->_panic_view_dialog, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(app->_panic_view_dialog, LV_OPA_70, 0);
    lv_obj_set_style_border_width(app->_panic_view_dialog, 0, 0);
    lv_obj_clear_flag(app->_panic_view_dialog, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(app->_panic_view_dialog);
    lv_obj_set_size(panel, 940, 540);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x0B141C), 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x304553), 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *dlg_title = lv_label_create(panel);
    char tt[128];
    snprintf(tt, sizeof(tt), "PANIC: %s", app->_panic_file);
    lv_label_set_text(dlg_title, tt);
    lv_obj_align(dlg_title, LV_ALIGN_TOP_LEFT, 4, 2);
    lv_obj_set_style_text_color(dlg_title, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(dlg_title, &lv_font_be_vietnam_18, 0);

    lv_obj_t *close_btn = lv_btn_create(panel);
    lv_obj_set_size(close_btn, 110, 42);
    lv_obj_align(close_btn, LV_ALIGN_TOP_RIGHT, 0, -6);
    lv_obj_add_event_cb(close_btn, onPanicViewCloseClicked, LV_EVENT_CLICKED, app);
    lv_obj_t *cl = lv_label_create(close_btn);
    lv_label_set_text(cl, "ĐÓNG");
    lv_obj_center(cl);
    lv_obj_set_style_text_font(cl, &lv_font_be_vietnam_16, 0);

    lv_obj_t *content = lv_obj_create(panel);
    lv_obj_set_size(content, 900, 470);
    lv_obj_align(content, LV_ALIGN_TOP_LEFT, 0, 52);
    lv_obj_set_style_bg_color(content, lv_color_hex(0x05090D), 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_pad_all(content, 6, 0);

    lv_obj_t *body = lv_label_create(content);
    lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(body, lv_pct(100));
    lv_label_set_text(body, raw.c_str());
    lv_obj_set_style_text_color(body, lv_color_hex(0xCFE3EF), 0);
    lv_obj_set_style_text_font(body, &lv_font_be_vietnam_16, 0);
}

// ==================== XEM PHÂN TÍCH CHI TIẾT (Technical Detail) ====================

void HCCHome::onPanicDetailClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr || app->_panic_detail_dialog != nullptr) {
        return;
    }
    if (app->_panic_busy) {
        if (app->_panic_status_label) lv_label_set_text(app->_panic_status_label, "Đang phân tích, chờ xong");
        return;
    }
    // Chi tiết kỹ thuật (KB + Parser v2) + phần AI (nếu đã ANALYZE).
    std::string text = app->_kv_detail.empty() ? std::string("Chưa có phân tích") : app->_kv_detail;
    text += "\n\n#B48CFF == PHÂN TÍCH AI (AI_INFERENCE - tham khảo) ==#\n" +
            (app->_kv_ai.empty() ? std::string("-") : app->_kv_ai);
    if (text.size() > 24000) text = text.substr(0, 24000) + "\n... (đã cắt bớt)";

    app->_panic_detail_dialog = lv_obj_create(app->_screen);
    lv_obj_t *dlg = app->_panic_detail_dialog;
    lv_obj_set_size(dlg, LV_PCT(100), LV_PCT(100));
    lv_obj_center(dlg);
    lv_obj_set_style_bg_color(dlg, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(dlg, LV_OPA_70, 0);
    lv_obj_set_style_border_width(dlg, 0, 0);
    lv_obj_clear_flag(dlg, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(dlg);
    lv_obj_set_size(panel, 940, 540);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x0B141C), 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x304553), 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(panel);
    lv_label_set_text(title, "PHÂN TÍCH CHI TIẾT (kỹ thuật)");
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 4, 2);
    lv_obj_set_style_text_color(title, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(title, &lv_font_be_vietnam_18, 0);

    lv_obj_t *close_btn = lv_btn_create(panel);
    lv_obj_set_size(close_btn, 110, 42);
    lv_obj_align(close_btn, LV_ALIGN_TOP_RIGHT, 0, -6);
    lv_obj_add_event_cb(close_btn, onPanicDetailCloseClicked, LV_EVENT_CLICKED, app);
    lv_obj_t *cl = lv_label_create(close_btn);
    lv_label_set_text(cl, "ĐÓNG");
    lv_obj_center(cl);
    lv_obj_set_style_text_font(cl, &lv_font_be_vietnam_16, 0);

    lv_obj_t *area = lv_obj_create(panel);
    lv_obj_set_size(area, 910, 470);
    lv_obj_align(area, LV_ALIGN_TOP_LEFT, 0, 44);
    lv_obj_set_style_bg_color(area, lv_color_hex(0x101C28), 0);
    lv_obj_set_style_border_width(area, 0, 0);
    lv_obj_set_scroll_dir(area, LV_DIR_VER);

    lv_obj_t *lbl = lv_label_create(area);
    lv_label_set_recolor(lbl, true);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lbl, lv_pct(100));
    lv_label_set_text(lbl, text.c_str());
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xCFE3EF), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_be_vietnam_16, 0);
}

void HCCHome::onPanicDetailCloseClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_panic_detail_dialog == nullptr) return;
    lv_obj_del(app->_panic_detail_dialog);
    app->_panic_detail_dialog = nullptr;
}

void HCCHome::onPanicViewCloseClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_panic_view_dialog == nullptr) return;
    lv_obj_del(app->_panic_view_dialog);
    app->_panic_view_dialog = nullptr;
}

// ==================== CASE ĐÃ LƯU (thẻ SD) ====================
// Danh sách case do XÁC NHẬN ĐÃ SỬA ghi (kb/v1/cases/*.json) + case cũ (kb/verified, kb/repair_confirmed).
// Chỉ xem; sửa / xoá bằng cách rút thẻ SD.

void HCCHome::onSavedCasesClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_screen == nullptr || app->_case_dialog != nullptr ||
        app->_panic_detail_dialog != nullptr) {
        return;
    }
    if (app->_panic_busy) {
        if (app->_panic_status_label) lv_label_set_text(app->_panic_status_label, "Đang phân tích, chờ xong");
        return;
    }
    app->openSavedCases(0);
}

void HCCHome::openSavedCases(size_t select)
{
    HCCHome *app = this;
    app->ensureKbLoaded(true); // đọc lại thẻ SD (có thể vừa chép case vào)
    app->_case_order.clear();
    for (size_t i = 0; i < app->_kb_cases.size(); ++i) app->_case_order.push_back(i);
    std::stable_sort(app->_case_order.begin(), app->_case_order.end(), [app](size_t a, size_t b) {
        const auto &ca = app->_kb_cases[a], &cb = app->_kb_cases[b];
        if (ca.legacy_dir.empty() != cb.legacy_dir.empty()) return ca.legacy_dir.empty(); // V1 trước case cũ
        return ca.date > cb.date;                                                         // mới nhất trước
    });

    app->_case_dialog = lv_obj_create(app->_screen);
    lv_obj_t *dlg = app->_case_dialog;
    lv_obj_set_size(dlg, LV_PCT(100), LV_PCT(100));
    lv_obj_center(dlg);
    lv_obj_set_style_bg_color(dlg, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(dlg, LV_OPA_70, 0);
    lv_obj_set_style_border_width(dlg, 0, 0);
    lv_obj_clear_flag(dlg, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(dlg);
    lv_obj_set_size(panel, 980, 560);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x0B141C), 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x304553), 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    int n_v1 = 0, n_ver = 0;
    for (const auto &c : app->_kb_cases) {
        if (c.legacy_dir.empty()) n_v1++;
        if (c.status == "VERIFIED") n_ver++;
    }
    const std::string ttl = "CASE ĐÃ LƯU (thẻ SD) - " + std::to_string(app->_kb_cases.size()) + " case, " +
                            std::to_string(n_ver) + " VERIFIED, " +
                            std::to_string((int)app->_kb_cases.size() - n_v1) + " case cũ";
    lv_obj_t *title = lv_label_create(panel);
    lv_label_set_text(title, ttl.c_str());
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 4, 2);
    lv_obj_set_style_text_color(title, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(title, &lv_font_be_vietnam_18, 0);

    lv_obj_t *close_btn = lv_btn_create(panel);
    lv_obj_set_size(close_btn, 110, 42);
    lv_obj_align(close_btn, LV_ALIGN_TOP_RIGHT, 0, -6);
    lv_obj_add_event_cb(close_btn, onSavedCasesCloseClicked, LV_EVENT_CLICKED, app);
    lv_obj_t *cl = lv_label_create(close_btn);
    lv_label_set_text(cl, "ĐÓNG");
    lv_obj_center(cl);
    lv_obj_set_style_text_font(cl, &lv_font_be_vietnam_16, 0);

    if (!app->_case_order.empty()) {
        lv_obj_t *del_btn = lv_btn_create(panel);
        lv_obj_set_size(del_btn, 130, 42);
        lv_obj_align(del_btn, LV_ALIGN_TOP_RIGHT, -122, -6);
        lv_obj_set_style_bg_color(del_btn, lv_color_hex(0xC0392B), 0);
        lv_obj_add_event_cb(del_btn, onSavedCaseDeleteClicked, LV_EVENT_CLICKED, app);
        lv_obj_t *dl = lv_label_create(del_btn);
        lv_label_set_text(dl, "XÓA CASE");
        lv_obj_center(dl);
        lv_obj_set_style_text_font(dl, &lv_font_be_vietnam_16, 0);
    }

    // Trái: danh sách case
    lv_obj_t *list = lv_obj_create(panel);
    lv_obj_set_size(list, 330, 490);
    lv_obj_align(list, LV_ALIGN_TOP_LEFT, 0, 44);
    lv_obj_set_style_bg_color(list, lv_color_hex(0x101C28), 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 6, 0);
    lv_obj_set_style_pad_row(list, 6, 0);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(list, LV_DIR_VER);

    // Phải: nội dung case
    app->_case_area = lv_obj_create(panel);
    lv_obj_set_size(app->_case_area, 600, 490);
    lv_obj_align(app->_case_area, LV_ALIGN_TOP_LEFT, 340, 44);
    lv_obj_set_style_bg_color(app->_case_area, lv_color_hex(0x101C28), 0);
    lv_obj_set_style_border_width(app->_case_area, 0, 0);
    lv_obj_set_scroll_dir(app->_case_area, LV_DIR_VER);
    app->_case_text = lv_label_create(app->_case_area);
    lv_label_set_recolor(app->_case_text, true);
    lv_label_set_long_mode(app->_case_text, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(app->_case_text, lv_pct(100));
    lv_obj_set_style_text_color(app->_case_text, lv_color_hex(0xCFE3EF), 0);
    lv_obj_set_style_text_font(app->_case_text, &lv_font_be_vietnam_16, 0);

    if (app->_case_order.empty()) {
        lv_label_set_text(app->_case_text,
                          "Chưa có case nào trên thẻ SD.\n\nBấm XÁC NHẬN ĐÃ SỬA sau khi sửa xong một máy để lưu case.\n"
                          "Case được ghi vào thẻ SD: kb/v1/cases/<ngày giờ>_<model>.json");
        return;
    }
    for (size_t k = 0; k < app->_case_order.size(); ++k) {
        const HCCKB::CaseRecord &c = app->_kb_cases[app->_case_order[k]];
        lv_obj_t *b = lv_btn_create(list);
        lv_obj_set_width(b, lv_pct(100));
        lv_obj_set_height(b, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_all(b, 8, 0);
        lv_obj_set_style_radius(b, 8, 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x1F3242), 0);
        lv_obj_set_style_bg_color(b, lv_color_hex(0x2478D0), LV_STATE_CHECKED);
        lv_obj_set_style_border_side(b, LV_BORDER_SIDE_LEFT, 0);
        lv_obj_set_style_border_width(b, 5, 0);
        lv_obj_set_style_border_color(b, lv_color_hex(c.status == "VERIFIED" ? 0x3DD66E : 0xF2C94C), 0);
        lv_obj_set_user_data(b, (void *)(uintptr_t)k);
        lv_obj_add_event_cb(b, onSavedCaseItemClicked, LV_EVENT_CLICKED, app);
        lv_obj_t *l = lv_label_create(b);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(l, lv_pct(100));
        lv_label_set_text(l, HCCKB::caseListLine(c).c_str());
        lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0);
        lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
        if (k == select) app->_case_sel_btn = b;
    }
    if (select >= app->_case_order.size()) {
        select = app->_case_order.size() - 1;
        app->_case_sel_btn = lv_obj_get_child(list, (int32_t)select);
    }
    app->showSavedCase(select);
    if (app->_case_sel_btn) lv_obj_scroll_to_view(app->_case_sel_btn, LV_ANIM_OFF);
}

void HCCHome::showSavedCase(size_t k)
{
    if (_case_text == nullptr || k >= _case_order.size() || _case_order[k] >= _kb_cases.size()) return;
    _case_sel = k;
    const HCCKB::CaseRecord &c = _kb_cases[_case_order[k]];
    std::string text = HCCKB::describeCase(c);
    // File JSON gốc trên thẻ (đúng như đã lưu)
    std::string json;
    if (!c.source_file.empty() && HCCPanicStorage::readFile(c.source_file, json)) {
        if (json.size() > 8000) json = json.substr(0, 8000) + "\n... (đã cắt bớt)";
        text += "\n#8AA0B4 == FILE JSON TRÊN THẺ SD ==#\n" + HCCKB::noRecolor(json);
    }
    if (text.size() > 20000) text = text.substr(0, 20000) + "\n... (đã cắt bớt)";
    lv_label_set_text(_case_text, text.c_str());
    if (_case_area) lv_obj_scroll_to_y(_case_area, 0, LV_ANIM_OFF);
    if (_case_sel_btn) lv_obj_add_state(_case_sel_btn, LV_STATE_CHECKED);
}

void HCCHome::onSavedCaseItemClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    lv_obj_t *b = lv_event_get_current_target(event);
    if (app == nullptr || app->_case_dialog == nullptr || b == nullptr) return;
    if (app->_case_sel_btn && app->_case_sel_btn != b) lv_obj_clear_state(app->_case_sel_btn, LV_STATE_CHECKED);
    app->_case_sel_btn = b;
    app->showSavedCase((size_t)(uintptr_t)lv_obj_get_user_data(b));
}

void HCCHome::onSavedCasesCloseClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_case_dialog == nullptr) return;
    app->closeSavedCases();
}

void HCCHome::closeSavedCases()
{
    if (_case_dialog) lv_obj_del(_case_dialog); // xoá luôn hộp hỏi (con của dialog)
    _case_dialog = nullptr;
    _case_text = nullptr;
    _case_area = nullptr;
    _case_sel_btn = nullptr;
    _case_confirm = nullptr;
}

// XÓA CASE: hỏi lại, rồi chuyển file sang kb/v1/trash (không xoá hẳn).
void HCCHome::onSavedCaseDeleteClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_case_dialog == nullptr || app->_case_confirm != nullptr ||
        app->_case_sel >= app->_case_order.size()) {
        return;
    }
    const HCCKB::CaseRecord &c = app->_kb_cases[app->_case_order[app->_case_sel]];
    app->_case_confirm = lv_obj_create(app->_case_dialog);
    lv_obj_t *dlg = app->_case_confirm;
    lv_obj_set_size(dlg, LV_PCT(100), LV_PCT(100));
    lv_obj_center(dlg);
    lv_obj_set_style_bg_color(dlg, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(dlg, LV_OPA_60, 0);
    lv_obj_set_style_border_width(dlg, 0, 0);
    lv_obj_clear_flag(dlg, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *box = lv_obj_create(dlg);
    lv_obj_set_size(box, 620, 280);
    lv_obj_center(box);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x16222C), 0);
    lv_obj_set_style_border_color(box, lv_color_hex(0xC0392B), 0);
    lv_obj_set_style_border_width(box, 2, 0);
    lv_obj_set_style_radius(box, 12, 0);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);

    const std::string msg = "Xóa case này?\n\n" + HCCKB::caseListLine(c) + "\n\nFile được chuyển vào thẻ SD: kb/v1/trash/\n"
                            "(chép lại vào kb/v1/cases/ để khôi phục)";
    lv_obj_t *l = lv_label_create(box);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, lv_pct(100));
    lv_label_set_text(l, msg.c_str());
    lv_obj_align(l, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0);

    lv_obj_t *no = lv_btn_create(box);
    lv_obj_set_size(no, 160, 48);
    lv_obj_align(no, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_obj_set_style_bg_color(no, lv_color_hex(0x1F3242), 0);
    lv_obj_add_event_cb(no, onSavedCaseDeleteCancel, LV_EVENT_CLICKED, app);
    lv_obj_t *nl = lv_label_create(no);
    lv_label_set_text(nl, "HỦY");
    lv_obj_center(nl);
    lv_obj_set_style_text_font(nl, &lv_font_be_vietnam_16, 0);

    lv_obj_t *yes = lv_btn_create(box);
    lv_obj_set_size(yes, 160, 48);
    lv_obj_align(yes, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    lv_obj_set_style_bg_color(yes, lv_color_hex(0xC0392B), 0);
    lv_obj_add_event_cb(yes, onSavedCaseDeleteConfirm, LV_EVENT_CLICKED, app);
    lv_obj_t *yl = lv_label_create(yes);
    lv_label_set_text(yl, "XÓA");
    lv_obj_center(yl);
    lv_obj_set_style_text_font(yl, &lv_font_be_vietnam_16, 0);
}

void HCCHome::onSavedCaseDeleteCancel(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_case_confirm == nullptr) return;
    lv_obj_del(app->_case_confirm);
    app->_case_confirm = nullptr;
}

void HCCHome::onSavedCaseDeleteConfirm(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_case_dialog == nullptr || app->_case_sel >= app->_case_order.size()) return;
    const size_t sel = app->_case_sel;
    const HCCKB::CaseRecord c = app->_kb_cases[app->_case_order[sel]];
    std::string moved, err;
    const bool ok = HCCPanicKBStore::trashCase(c, moved, err);
    // Dialog bị xoá trong callback của nút con: để LVGL xoá sau khi event xong.
    lv_obj_t *old = app->_case_dialog;
    app->_case_dialog = nullptr;
    app->_case_text = nullptr;
    app->_case_area = nullptr;
    app->_case_sel_btn = nullptr;
    app->_case_confirm = nullptr;
    lv_obj_del_async(old);
    app->openSavedCases(sel);   // nạp lại KB + danh sách
    app->refreshPanicDetail();  // kết quả đối chiếu panic đang xem không còn dùng case đã xoá
    if (app->_panic_status_label) {
        lv_label_set_text(app->_panic_status_label, ok ? ("Đã xóa case -> " + moved).c_str() : ("Xóa thất bại: " + err).c_str());
    }
}

// ==================== USB DISK (thẻ SD -> máy tính qua Type-C) ====================

void HCCHome::onUsbDiskClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app) app->showUsbDisk();
}

void HCCHome::showUsbDisk()
{
    if (_screen == nullptr) return;
    detachScreenObjects();
    lv_obj_clean(_screen);
    lv_obj_set_style_bg_color(_screen, lv_color_hex(0x101820), 0);

    lv_obj_t *title = lv_label_create(_screen);
    lv_label_set_text(title, "USB DISK");
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 28, 20);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(title, &lv_font_be_vietnam_28, 0);

    lv_obj_t *guide = lv_label_create(_screen);
    lv_label_set_long_mode(guide, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(guide, 940);
    lv_label_set_text(guide,
                      "Bật USB DISK để chép dữ liệu giữa thẻ SD và máy tính.\n"
                      "Cắm cáp vào cổng USB của ESP32-P4, không phải cổng UART flash/monitor.\n"
                      "Chép xong: EJECT trên máy tính rồi mới bấm TẮT USB DISK.\n"
                      "Khi USB DISK đã tắt, bấm QUẢN LÝ TỆP để xem và xóa dữ liệu trực tiếp trên thẻ.");
    lv_obj_align(guide, LV_ALIGN_TOP_LEFT, 28, 70);
    lv_obj_set_style_text_color(guide, lv_color_hex(0xB8C5CF), 0);
    lv_obj_set_style_text_font(guide, &lv_font_be_vietnam_16, 0);

    _ud_state = lv_label_create(_screen);
    lv_obj_align(_ud_state, LV_ALIGN_TOP_LEFT, 28, 200);
    lv_obj_set_style_text_font(_ud_state, &lv_font_be_vietnam_22, 0);

    _ud_info = lv_label_create(_screen);
    lv_label_set_long_mode(_ud_info, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(_ud_info, 940);
    lv_obj_align(_ud_info, LV_ALIGN_TOP_LEFT, 28, 240);
    lv_obj_set_style_text_color(_ud_info, lv_color_hex(0xCFE3EF), 0);
    lv_obj_set_style_text_font(_ud_info, &lv_font_be_vietnam_16, 0);

    _ud_btn = lv_btn_create(_screen);
    lv_obj_set_size(_ud_btn, 300, 64);
    lv_obj_align(_ud_btn, LV_ALIGN_TOP_LEFT, 28, 320);
    lv_obj_set_style_radius(_ud_btn, 12, 0);
    lv_obj_add_event_cb(_ud_btn, onUsbDiskToggle, LV_EVENT_CLICKED, this);
    _ud_btn_label = lv_label_create(_ud_btn);
    lv_obj_center(_ud_btn_label);
    lv_obj_set_style_text_font(_ud_btn_label, &lv_font_be_vietnam_18, 0);

    _ud_files_btn = lv_btn_create(_screen);
    lv_obj_set_size(_ud_files_btn, 300, 64);
    lv_obj_align(_ud_files_btn, LV_ALIGN_TOP_LEFT, 350, 320);
    lv_obj_set_style_radius(_ud_files_btn, 12, 0);
    lv_obj_set_style_bg_color(_ud_files_btn, lv_color_hex(0x2478D0), 0);
    lv_obj_add_event_cb(_ud_files_btn, onSdFilesClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *files_label = lv_label_create(_ud_files_btn);
    lv_label_set_text(files_label, "QUẢN LÝ TỆP");
    lv_obj_set_style_text_font(files_label, &lv_font_be_vietnam_18, 0);
    lv_obj_center(files_label);

    lv_obj_t *back = lv_btn_create(_screen);
    lv_obj_set_size(back, 160, 52);
    lv_obj_align(back, LV_ALIGN_TOP_LEFT, 28, 470);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x1F3242), 0);
    lv_obj_add_event_cb(back, onUsbDiskBack, LV_EVENT_CLICKED, this);
    lv_obj_t *bl = lv_label_create(back);
    lv_label_set_text(bl, "QUAY LẠI");
    lv_obj_center(bl);
    lv_obj_set_style_text_font(bl, &lv_font_be_vietnam_16, 0);

    // Cập nhật trạng thái 4 lần/giây; timer tự huỷ khi nhãn trạng thái bị xoá (rời màn hình).
    lv_timer_t *t = lv_timer_create(onUsbDiskTimer, 250, this);
    lv_obj_add_event_cb(_ud_state, onUsbDiskStateDeleted, LV_EVENT_DELETE, t);
    refreshUsbDisk();
}

void HCCHome::refreshUsbDisk()
{
    if (_ud_state == nullptr) return;
    using HCCUsbDisk::State;
    const State st = HCCUsbDisk::state();
    uint32_t color = 0x8A97A3;
    if (st == State::Connected) color = 0x3DD66E;
    else if (st == State::Ready) color = 0xF2C94C;
    else if (st == State::Error) color = 0xFF6B6B;
    lv_label_set_text(_ud_state, HCCUsbDisk::stateText());
    lv_obj_set_style_text_color(_ud_state, lv_color_hex(color), 0);

    char info[256] = "";
    if (st == State::Off && HCCUsbDisk::lastCrash()[0] != '\0') {
        snprintf(info, sizeof(info), "%s", HCCUsbDisk::lastCrash());
    } else if (st == State::Error) {
        snprintf(info, sizeof(info), "%s\n%s", HCCUsbDisk::lastError(), HCCUsbDisk::phyNote());
    } else if (HCCUsbDisk::capacityMb() > 0) {
        snprintf(info, sizeof(info), "Thẻ SD: %.1f GB   |   %s%s", HCCUsbDisk::capacityMb() / 1024.0,
                 HCCUsbDisk::phyNote(),
                 st == State::Ready ? "\nMáy tính chưa nhận: cắm cáp vào cổng USB của chip, không phải cổng UART (flash/monitor)." : "");
    }
    lv_label_set_text(_ud_info, info);

    const bool on = st == State::Ready || st == State::Connected;
    const bool busy = st == State::Starting || st == State::Stopping;
    lv_label_set_text(_ud_btn_label, busy ? "ĐANG XỬ LÝ..." : (on ? "TẮT USB DISK" : "BẬT USB DISK"));
    lv_obj_set_style_bg_color(_ud_btn, lv_color_hex(on ? 0xC0392B : 0x2478D0), 0);
    if (busy || HCCSdFiles::busy()) lv_obj_add_state(_ud_btn, LV_STATE_DISABLED);
    else lv_obj_clear_state(_ud_btn, LV_STATE_DISABLED);
    if (_ud_files_btn) {
        if (st != State::Off || HCCSdFiles::busy()) lv_obj_add_state(_ud_files_btn, LV_STATE_DISABLED);
        else lv_obj_clear_state(_ud_files_btn, LV_STATE_DISABLED);
    }
}

void HCCHome::onSdFilesClicked(lv_event_t *event)
{
    auto *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (!app || HCCUsbDisk::state() != HCCUsbDisk::State::Off || HCCSdFiles::busy()) return;
    app->detachScreenObjects();
    lv_obj_clean(app->_screen);
    HCCSdFilesView::show(app->_screen, onSdFilesBack, app);
}

void HCCHome::onSdFilesBack(lv_event_t *event)
{
    auto *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app) app->showUsbDisk();
}

void HCCHome::onUsbDiskToggle(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    if (HCCSdFiles::busy()) return;
    using HCCUsbDisk::State;
    const State st = HCCUsbDisk::state();
    if (st == State::Ready || st == State::Connected || st == State::Error) {
        HCCUsbDisk::requestStop();  // lỗi: dọn phần đã dựng dở và gắn lại thẻ cho board
    } else if (st == State::Off) {
        HCCUsbDisk::requestStart();
    }
    app->refreshUsbDisk();
}

void HCCHome::onUsbDiskBack(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    using HCCUsbDisk::State;
    const State st = HCCUsbDisk::state();
    if (st != State::Off && st != State::Error) {
        if (app->_ud_info) lv_label_set_text(app->_ud_info, "Tắt USB DISK trước khi quay lại (thẻ SD đang thuộc máy tính).");
        return;
    }
    app->showHome();
}

void HCCHome::onUsbDiskTimer(lv_timer_t *timer)
{
    HCCHome *app = static_cast<HCCHome *>(timer->user_data);
    if (app) app->refreshUsbDisk();
}

void HCCHome::onUsbDiskStateDeleted(lv_event_t *event)
{
    lv_timer_t *t = static_cast<lv_timer_t *>(lv_event_get_user_data(event));
    if (t) lv_timer_del(t);
}

// ==================== QUÉT APP RÁC (ANDROID) ====================

void HCCHome::onAppScanClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app) app->showAppScan();
}

void HCCHome::showAppScan()
{
    if (_screen == nullptr) return;
    detachUsbLabels();
    detachHwLabels();   // phòng kết quả chẩn đoán async chạm nhãn đã xoá
    lv_obj_clean(_screen);
    lv_obj_set_style_bg_color(_screen, lv_color_hex(0x101820), 0);

    lv_obj_t *title = lv_label_create(_screen);
    lv_label_set_text(title, "QUÉT APP RÁC");
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 28, 18);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(title, &lv_font_be_vietnam_28, 0);

    lv_obj_t *sub = lv_label_create(_screen);
    lv_label_set_text(sub, "Cham diem rui ro theo quyen.  DO = nguy hiem (Tro nang/Admin/SMS/Thong bao), VANG = nghi ngo, XANH = an toan.  Bam XOA de go.");
    lv_obj_align(sub, LV_ALIGN_TOP_LEFT, 30, 56);
    lv_obj_set_style_text_color(sub, lv_color_hex(0x7F96A8), 0);
    lv_obj_set_style_text_font(sub, &lv_font_be_vietnam_16, 0);

    _apps_status = lv_label_create(_screen);
    lv_obj_align(_apps_status, LV_ALIGN_TOP_RIGHT, -30, 24);
    lv_obj_set_style_text_font(_apps_status, &lv_font_be_vietnam_16, 0);
    lv_obj_set_style_text_color(_apps_status, lv_color_hex(0x00D9FF), 0);
    lv_label_set_text(_apps_status, "...");

    _apps_list = lv_obj_create(_screen);
    lv_obj_set_size(_apps_list, 968, 388);
    lv_obj_align(_apps_list, LV_ALIGN_TOP_LEFT, 28, 90);
    lv_obj_set_style_bg_color(_apps_list, lv_color_hex(0x182630), 0);
    lv_obj_set_style_border_color(_apps_list, lv_color_hex(0x304553), 0);
    lv_obj_set_style_border_width(_apps_list, 1, 0);
    lv_obj_set_style_radius(_apps_list, 12, 0);
    lv_obj_set_style_pad_all(_apps_list, 8, 0);
    lv_obj_set_style_pad_row(_apps_list, 6, 0);
    lv_obj_set_flex_flow(_apps_list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(_apps_list, LV_DIR_VER);

    lv_obj_t *rescan = lv_btn_create(_screen);
    lv_obj_set_size(rescan, 200, 56);
    lv_obj_align(rescan, LV_ALIGN_TOP_LEFT, 28, 490);
    lv_obj_set_style_bg_color(rescan, lv_color_hex(0x1C7A4E), 0);
    lv_obj_add_event_cb(rescan, onAppRescan, LV_EVENT_CLICKED, this);
    { lv_obj_t *l = lv_label_create(rescan); lv_label_set_text(l, LV_SYMBOL_REFRESH "  QUET LAI"); lv_obj_center(l); lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0); }

    lv_obj_t *back = lv_btn_create(_screen);
    lv_obj_set_size(back, 160, 56);
    lv_obj_align(back, LV_ALIGN_TOP_LEFT, 248, 490);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x1F3242), 0);
    lv_obj_add_event_cb(back, onAppScanBack, LV_EVENT_CLICKED, this);
    { lv_obj_t *l = lv_label_create(back); lv_label_set_text(l, "QUAY LAI"); lv_obj_center(l); lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0); }

    if (_adb.state() == HCCAdbClient::State::Ready) {
        lv_label_set_text(_apps_status, "Dang quet...");
        _apps_note.clear();
        _apps_scan_requested = true;
        if (_usb_client) usb_host_client_unblock(_usb_client);  // đánh thức USB task
    } else {
        lv_label_set_text(_apps_status, "Cho ADB ket noi xong roi bam QUET LAI");
        lv_obj_t *hint = lv_label_create(_apps_list);
        lv_label_set_long_mode(hint, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(hint, 900);
        lv_label_set_text(hint, "Cam Android + bat USB debugging, cho ADB ket noi o man USB HUB roi quay lai bam QUET LAI.");
        lv_obj_set_style_text_color(hint, lv_color_hex(0xB8C5CF), 0);
        lv_obj_set_style_text_font(hint, &lv_font_be_vietnam_16, 0);
    }
}

void HCCHome::rebuildAppList()
{
    if (_apps_list == nullptr) return;
    lv_obj_clean(_apps_list);
    int danger = 0, susp = 0;
    for (const auto &a : _apps) { if (a.level == 2) danger++; else if (a.level == 1) susp++; }
    if (_apps_status) {
        char s[80]; snprintf(s, sizeof(s), "%d app  -  %d nguy hiem  -  %d nghi ngo",
                             (int)_apps.size(), danger, susp);
        lv_label_set_text(_apps_status, s);
        lv_obj_set_style_text_color(_apps_status, lv_color_hex(danger ? 0xFF5252 : 0x00D9FF), 0);
    }
    if (!_apps_note.empty()) {
        lv_obj_t *note = lv_label_create(_apps_list);
        lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(note, 900);
        lv_label_set_text(note, _apps_note.c_str());
        lv_obj_set_style_text_color(note, lv_color_hex(0x9FD8BE), 0);
        lv_obj_set_style_text_font(note, &lv_font_be_vietnam_16, 0);
    }
    for (size_t i = 0; i < _apps.size(); ++i) {
        const HCCAndroidApps::AppEntry &a = _apps[i];
        // Màu theo mức rủi ro: 2 = đỏ (nguy hiểm), 1 = vàng (nghi ngờ), 0 = xanh (an toàn).
        const uint32_t rowbg = a.level == 2 ? 0x3A1518 : (a.level == 1 ? 0x2A2316 : 0x14222C);
        const uint32_t icol  = a.level == 2 ? 0xFF5252 : (a.level == 1 ? 0xF2C94C : 0x3DD66E);
        const char *icon     = a.level == 0 ? LV_SYMBOL_OK : LV_SYMBOL_WARNING;

        lv_obj_t *row = lv_obj_create(_apps_list);
        lv_obj_set_size(row, 926, 54);
        lv_obj_set_style_bg_color(row, lv_color_hex(rowbg), 0);
        lv_obj_set_style_border_width(row, a.level == 2 ? 1 : 0, 0);
        lv_obj_set_style_border_color(row, lv_color_hex(0x7A2A2A), 0);
        lv_obj_set_style_radius(row, 8, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t *dot = lv_label_create(row);
        lv_label_set_text(dot, icon);
        lv_obj_set_style_text_color(dot, lv_color_hex(icol), 0);
        lv_obj_set_style_text_font(dot, &lv_font_be_vietnam_18, 0);
        lv_obj_set_pos(dot, 12, 8);

        lv_obj_t *name = lv_label_create(row);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_width(name, 650);
        lv_label_set_text(name, a.pkg.c_str());
        lv_obj_set_style_text_color(name, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_text_font(name, &lv_font_be_vietnam_16, 0);
        lv_obj_set_pos(name, 44, 6);

        // Dòng cờ rủi ro (vì sao bị đánh dấu).
        std::string reasons = HCCAndroidApps::flagsText(a.flags);
        lv_obj_t *why = lv_label_create(row);
        lv_label_set_long_mode(why, LV_LABEL_LONG_DOT);
        lv_obj_set_width(why, 650);
        lv_label_set_text(why, reasons.empty() ? "an toan" : reasons.c_str());
        lv_obj_set_style_text_color(why, lv_color_hex(icol), 0);
        lv_obj_set_style_text_font(why, &lv_font_be_vietnam_14, 0);
        lv_obj_set_pos(why, 44, 30);

        lv_obj_t *del = lv_btn_create(row);
        lv_obj_set_size(del, 110, 42);
        lv_obj_align(del, LV_ALIGN_RIGHT_MID, -8, 0);
        lv_obj_set_style_bg_color(del, lv_color_hex(0xC0392B), 0);
        lv_obj_set_user_data(del, (void *)(long)i);
        lv_obj_add_event_cb(del, onAppUninstall, LV_EVENT_CLICKED, this);
        lv_obj_t *dl = lv_label_create(del); lv_label_set_text(dl, "XOA"); lv_obj_center(dl);
        lv_obj_set_style_text_font(dl, &lv_font_be_vietnam_16, 0);
    }
}

void HCCHome::applyAppsResult(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app == nullptr) return;
    const int job = app->_apps_job;
    app->_apps_job = 0;
    if (app->_apps_list == nullptr) return;  // đã rời màn
    if (app->_apps_error) {
        app->_apps_error = false;
        if (app->_apps_status) lv_label_set_text(app->_apps_status, "Loi: khong chay duoc ADB");
        return;
    }
    const char *out = app->_adb.jobOutput();
    std::string o = out ? out : "";
    if (job == 2) {  // kết quả gỡ
        bool ok = o.find("Success") != std::string::npos;
        app->_apps_note = (ok ? "Da go: " : "GO LOI: ") + app->_apps_pending_pkg;
        if (!ok) app->_apps_note += "  (" + o.substr(0, 50) + ")";
        app->_apps_scan_requested = true;  // tự quét lại
        if (app->_usb_client) usb_host_client_unblock(app->_usb_client);
        if (app->_apps_status) lv_label_set_text(app->_apps_status, "Dang quet lai...");
    } else {         // danh sách
        app->_apps = HCCAndroidApps::parseScan(o);
        app->rebuildAppList();
    }
}

void HCCHome::onAppRescan(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    if (app->_adb.state() == HCCAdbClient::State::Ready) {
        app->_apps_note.clear();
        if (app->_apps_status) lv_label_set_text(app->_apps_status, "Dang quet...");
        app->_apps_scan_requested = true;
        if (app->_usb_client) usb_host_client_unblock(app->_usb_client);
    } else if (app->_apps_status) {
        lv_label_set_text(app->_apps_status, "Chua ket noi Android");
    }
}

void HCCHome::onAppUninstall(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    int i = (int)(long)lv_obj_get_user_data(lv_event_get_target(event));
    if (i < 0 || i >= (int)app->_apps.size()) return;
    app->_apps_pending_pkg = app->_apps[i].pkg;
    std::string cmd = HCCAndroidApps::uninstallCommand(app->_apps_pending_pkg);
    snprintf(app->_apps_uninstall_cmd, sizeof(app->_apps_uninstall_cmd), "%s", cmd.c_str());
    app->_apps_uninstall_requested = true;
    if (app->_usb_client) usb_host_client_unblock(app->_usb_client);
    if (app->_apps_status) {
        std::string s = "Dang go " + app->_apps_pending_pkg + "...";
        lv_label_set_text(app->_apps_status, s.c_str());
    }
}

void HCCHome::onAppScanBack(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    app->_apps_list = nullptr;    // chặn async chạm object đã xoá
    app->_apps_status = nullptr;
    app->showUSB();
}

// ==================== XEM LOG LỖI (ANDROID logcat) ====================

void HCCHome::onAndroidLogClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app) app->showAndroidLog();
}

void HCCHome::requestAndroidLog()
{
    // Giới hạn ~150 dòng cuối (job output ~20KB).
    if (_log_mode == 1)
        snprintf(_log_cmd, sizeof(_log_cmd), "logcat -d -b crash -v time -t 150 2>/dev/null");
    else
        snprintf(_log_cmd, sizeof(_log_cmd), "logcat -d -v time -t 150 *:E 2>/dev/null");
    _log_requested = true;
    if (_usb_client) usb_host_client_unblock(_usb_client);
}

void HCCHome::showAndroidLog()
{
    if (_screen == nullptr) return;
    detachUsbLabels();
    detachHwLabels();
    lv_obj_clean(_screen);
    lv_obj_set_style_bg_color(_screen, lv_color_hex(0x0E1116), 0);

    lv_obj_t *title = lv_label_create(_screen);
    lv_label_set_text(title, "LOG LOI ANDROID");
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 28, 18);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(title, &lv_font_be_vietnam_28, 0);

    _log_mode_lbl = lv_label_create(_screen);
    lv_obj_align(_log_mode_lbl, LV_ALIGN_TOP_LEFT, 30, 58);
    lv_obj_set_style_text_color(_log_mode_lbl, lv_color_hex(0x7F96A8), 0);
    lv_obj_set_style_text_font(_log_mode_lbl, &lv_font_be_vietnam_16, 0);
    lv_label_set_text(_log_mode_lbl, _log_mode ? "Che do: CRASH (treo/crash)" : "Che do: LOI (*:E)");

    _log_status = lv_label_create(_screen);
    lv_obj_align(_log_status, LV_ALIGN_TOP_RIGHT, -30, 24);
    lv_obj_set_style_text_font(_log_status, &lv_font_be_vietnam_16, 0);
    lv_obj_set_style_text_color(_log_status, lv_color_hex(0x00D9FF), 0);
    lv_label_set_text(_log_status, "...");

    lv_obj_t *box = lv_obj_create(_screen);
    lv_obj_set_size(box, 968, 388);
    lv_obj_align(box, LV_ALIGN_TOP_LEFT, 28, 90);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x05080B), 0);
    lv_obj_set_style_border_color(box, lv_color_hex(0x263845), 0);
    lv_obj_set_style_border_width(box, 1, 0);
    lv_obj_set_style_radius(box, 10, 0);
    lv_obj_set_style_pad_all(box, 10, 0);
    lv_obj_set_scroll_dir(box, LV_DIR_VER);

    _log_area = lv_label_create(box);
    lv_label_set_long_mode(_log_area, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(_log_area, 938);
    lv_obj_set_style_text_color(_log_area, lv_color_hex(0xCBD6DF), 0);
    lv_obj_set_style_text_font(_log_area, &lv_font_be_vietnam_14, 0);
    lv_label_set_text(_log_area, "...");

    lv_obj_t *mode = lv_btn_create(_screen);
    lv_obj_set_size(mode, 230, 56);
    lv_obj_align(mode, LV_ALIGN_TOP_LEFT, 28, 490);
    lv_obj_set_style_bg_color(mode, lv_color_hex(0x5A4A12), 0);
    lv_obj_add_event_cb(mode, onLogModeToggle, LV_EVENT_CLICKED, this);
    { lv_obj_t *l = lv_label_create(mode); lv_label_set_text(l, "DOI: LOI / CRASH"); lv_obj_center(l); lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0); }

    lv_obj_t *refresh = lv_btn_create(_screen);
    lv_obj_set_size(refresh, 180, 56);
    lv_obj_align(refresh, LV_ALIGN_TOP_LEFT, 274, 490);
    lv_obj_set_style_bg_color(refresh, lv_color_hex(0x1C7A4E), 0);
    lv_obj_add_event_cb(refresh, onLogRefresh, LV_EVENT_CLICKED, this);
    { lv_obj_t *l = lv_label_create(refresh); lv_label_set_text(l, LV_SYMBOL_REFRESH "  LAY LAI"); lv_obj_center(l); lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0); }

    lv_obj_t *back = lv_btn_create(_screen);
    lv_obj_set_size(back, 160, 56);
    lv_obj_align(back, LV_ALIGN_TOP_LEFT, 470, 490);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x1F3242), 0);
    lv_obj_add_event_cb(back, onLogBack, LV_EVENT_CLICKED, this);
    { lv_obj_t *l = lv_label_create(back); lv_label_set_text(l, "QUAY LAI"); lv_obj_center(l); lv_obj_set_style_text_font(l, &lv_font_be_vietnam_16, 0); }

    if (_adb.state() == HCCAdbClient::State::Ready) {
        lv_label_set_text(_log_status, "Dang doc log...");
        requestAndroidLog();
    } else {
        lv_label_set_text(_log_status, "Chua ket noi Android");
        lv_label_set_text(_log_area, "Cam Android + bat USB debugging, cho ADB ket noi o USB HUB roi bam LAY LAI.");
    }
}

void HCCHome::applyLogResult(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app == nullptr) return;
    app->_log_job = 0;
    if (app->_log_area == nullptr) return;  // đã rời màn
    if (app->_apps_error) {
        app->_apps_error = false;
        if (app->_log_status) lv_label_set_text(app->_log_status, "Loi: khong chay duoc ADB");
        return;
    }
    const char *out = app->_adb.jobOutput();
    std::string o = out ? out : "";
    if (o.empty()) o = "(khong co dong log - may sach hoac buffer trong)";
    if (o.size() > 12000) o = o.substr(o.size() - 12000);  // cắt bớt cho LVGL render nhẹ
    lv_label_set_text(app->_log_area, o.c_str());
    if (app->_log_status) {
        int lines = 1;
        for (char c : o) if (c == '\n') lines++;
        char s[48]; snprintf(s, sizeof(s), "%d dong", lines);
        lv_label_set_text(app->_log_status, s);
    }
}

void HCCHome::onLogModeToggle(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    app->_log_mode = app->_log_mode ? 0 : 1;
    if (app->_log_mode_lbl)
        lv_label_set_text(app->_log_mode_lbl, app->_log_mode ? "Che do: CRASH (treo/crash)" : "Che do: LOI (*:E)");
    if (app->_adb.state() == HCCAdbClient::State::Ready) {
        if (app->_log_status) lv_label_set_text(app->_log_status, "Dang doc log...");
        app->requestAndroidLog();
    }
}

void HCCHome::onLogRefresh(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    if (app->_adb.state() == HCCAdbClient::State::Ready) {
        if (app->_log_status) lv_label_set_text(app->_log_status, "Dang doc log...");
        app->requestAndroidLog();
    } else if (app->_log_status) {
        lv_label_set_text(app->_log_status, "Chua ket noi Android");
    }
}

void HCCHome::onLogBack(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr) return;
    app->_log_area = nullptr;
    app->_log_status = nullptr;
    app->_log_mode_lbl = nullptr;
    app->showUSB();
}

// ==================== IPHONE HARDWARE CHECK ====================

static lv_color_t hwStatusColor(HCCiPhoneDiagnostics::Status s)
{
    switch (s) {
        case HCCiPhoneDiagnostics::Status::Pass: return lv_color_hex(0x3DD66E);
        case HCCiPhoneDiagnostics::Status::Fail: return lv_color_hex(0xFF5252);
        case HCCiPhoneDiagnostics::Status::Check: return lv_color_hex(0xF2C94C);
        case HCCiPhoneDiagnostics::Status::Unsupported: return lv_color_hex(0x8AA0B4);
        case HCCiPhoneDiagnostics::Status::NotTested:
        default: return lv_color_hex(0x7F96A8);
    }
}

void HCCHome::onHardwareCheckClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app) app->showHardwareCheck();
}

void HCCHome::onHwBackClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app) {
        // A diagnostics result may still arrive asynchronously; it must not touch freed labels.
        app->detachHwLabels();
        app->showUSB();
    }
}

// The USB client task refreshes the USB HUB labels (lv_async_call(applyUSBResult)) at any
// time, e.g. when the phone is unplugged; every other screen must detach them before
// lv_obj_clean() frees them.
void HCCHome::detachUsbLabels()
{
    _usb_status_label = nullptr;
    _usb_info_label = nullptr;
    _usb_info_label2 = nullptr;
    _usb_mode_label = nullptr;
    _recovery_button_label = nullptr;
    _bootloader_button_label = nullptr;
    _restore27_button_label = nullptr;
    _purple_button_label = nullptr;
    _reboot_button_label = nullptr;
}

void HCCHome::detachHwLabels()
{
    _hw_sensors_status = nullptr;
    _hw_faceid_status = nullptr;
    _hw_baseband_status = nullptr;
    _hw_battery_status = nullptr;
    _hw_camera_status = nullptr;
    _hw_session_label = nullptr;
    _hw_dialog = nullptr;
    // The camera test overlay lives on the same screen: drop it (a late job result is ignored).
    _cam_panel = nullptr;
    _cam_title = nullptr;
    _cam_text = nullptr;
    _cam_status = nullptr;
    _cam_phase = CamWizardPhase::Idle;
}

// LVGL task (lv_async_call from the USB task): parse the finished ADB diagnostics job, or
// report that it could not run.
void HCCHome::applyAndroidDiagnostics(void *arg)
{
    HCCHome *app = static_cast<HCCHome *>(arg);
    if (app == nullptr) {
        return;
    }
    const HCCAdbClient::JobState job = app->_adb.jobState();
    const bool finished = !app->_hw_android_start_failed &&
                          (job == HCCAdbClient::JobState::Done || job == HCCAdbClient::JobState::TimedOut);
    app->_hw_android_start_failed = false;
    if (app->_hw_last_job_camera) {
        HCCHome::camWizardJobDone(app, finished && job == HCCAdbClient::JobState::Done);
        return;
    }
    char message[160];
    if (!finished) {
        snprintf(message, sizeof(message), "ADB: không chạy được lệnh chẩn đoán (kiểm tra kết nối)");
    } else {
        // Parse whatever arrived; groups whose section is missing stay NOT TESTED.
        app->_hw_result = HCCAndroidDiagnostics::parse(app->_adb.jobOutput());
        app->_hw_result_android = true;
        app->_hw_has_result = true;
        app->updateHwCards();
        const unsigned bytes = static_cast<unsigned>(app->_adb.jobOutputLength());
        if (job == HCCAdbClient::JobState::TimedOut) {
            snprintf(message, sizeof(message), "ADB: điện thoại không trả lời xong trong 60 giây (%u byte) - gửi log", bytes);
        } else if (strstr(app->_adb.jobOutput(), "##E") == nullptr) {
            snprintf(message, sizeof(message), "ADB: kết quả không đầy đủ (%u byte) - gửi log", bytes);
        } else {
            snprintf(message, sizeof(message), "ADB: XONG - chạm vào từng thẻ để xem evidence");
        }
    }
    if (app->_hw_session_label != nullptr) {
        lv_label_set_text(app->_hw_session_label, message);
    }
}

void HCCHome::updateHwCards()
{
    if (!_hw_has_result) return;
    auto set = [](lv_obj_t *l, const HCCiPhoneDiagnostics::Group &g) {
        if (!l) return;
        lv_label_set_text(l, HCCiPhoneDiagnostics::statusText(g.status));
        lv_obj_set_style_text_color(l, hwStatusColor(g.status), 0);
    };
    set(_hw_sensors_status, _hw_result.sensors);
    set(_hw_faceid_status, _hw_result.faceid);
    set(_hw_baseband_status, _hw_result.baseband);
    set(_hw_battery_status, _hw_result.battery);
    set(_hw_camera_status, _hw_result.camera);
}

// UI task: false (with a message) while ADB is not connected or another job is running.
bool HCCHome::androidJobReady(HCCHome *app)
{
    const HCCAdbClient::State state = app->_adb.state();
    const bool ready = state == HCCAdbClient::State::ReadingInfo || state == HCCAdbClient::State::Ready;
    if (!ready || app->_adb.jobState() == HCCAdbClient::JobState::Running) {
        if (app->_hw_session_label != nullptr) {
            lv_label_set_text(app->_hw_session_label,
                              ready ? "ADB: đang chạy, vui lòng chờ..."
                                    : "ADB: CHƯA SẴN SÀNG (bật gỡ lỗi USB, bấm Cho phép)");
        }
        return false;
    }
    return true;
}

// UI task: hands the full diagnostics job to the USB task.
void HCCHome::startAndroidJob(HCCHome *app)
{
    // Runs as an ADB shell job in the USB task; applyAndroidDiagnostics() shows the result.
    if (!HCCHome::androidJobReady(app)) {
        return;
    }
    app->_hw_android_requested = true;
    if (app->_usb_client_registered && app->_usb_client != nullptr) {
        usb_host_client_unblock(app->_usb_client);
    }
    lv_obj_t *all_labels[] = {app->_hw_sensors_status, app->_hw_faceid_status, app->_hw_baseband_status,
                              app->_hw_battery_status, app->_hw_camera_status};
    for (lv_obj_t *label : all_labels) {
        if (label != nullptr) {
            lv_label_set_text(label, "ĐANG CHẠY...");
            lv_obj_set_style_text_color(label, lv_color_hex(0x7F96A8), 0);
        }
    }
    if (app->_hw_session_label != nullptr) {
        lv_label_set_text(app->_hw_session_label, "ADB: đang chạy chẩn đoán (5-10 giây)...");
    }
}

// ==================== GUIDED CAMERA TEST ====================
//
// UI task state machine. Each step: a job notes the phone clock (and opens the camera app for the
// first front / back step), the technician looks at the phone and taps ĐẠT / LỖI / BỎ QUA on the
// board, then a job reads which camera is open and the camera errors logged since the step began.
// Camera errors turn an ĐẠT into FAIL.

namespace {

// Camera failures worth flagging (HAL / camera service), for grep -iE inside single quotes.
constexpr char kCameraErrorPattern[] =
    "CameraService.*(error|fail)|camera.*(open|connect|config).*(fail|error)|cam_err|probe fail|"
    "ERROR_CAMERA|CameraDevice.*error|camera.*died";

// Keeps only characters a logcat -T timestamp uses ("10-01 10:00:01.000").
std::string sanitizePhoneTime(const std::string &raw)
{
    std::string clean;
    for (char c : raw) {
        if ((c >= '0' && c <= '9') || c == '-' || c == ':' || c == '.' || c == ' ') {
            clean += c;
        }
    }
    while (!clean.empty() && clean.back() == ' ') {
        clean.pop_back();
    }
    return clean.size() >= 14 && clean.size() <= 24 ? clean : "";
}

std::string phoneTimeFrom(const char *output)
{
    const char *found = strstr(output, "PHONETIME=");
    if (found == nullptr) {
        return "";
    }
    found += strlen("PHONETIME=");
    const char *end = strpbrk(found, "\r\n");
    return sanitizePhoneTime(end != nullptr ? std::string(found, end - found) : std::string(found));
}

} // namespace

void HCCHome::requestCameraJob(HCCHome *app, const char *command)
{
    snprintf(app->_cam_job_command, sizeof(app->_cam_job_command), "%s", command);
    app->_cam_job_requested = true;
    if (app->_usb_client_registered && app->_usb_client != nullptr) {
        usb_host_client_unblock(app->_usb_client);
    }
}

void HCCHome::camWizardShow(HCCHome *app, const char *status)
{
    if (app->_cam_panel == nullptr) {
        return;
    }
    const bool in_step = app->_cam_index < app->_cam_steps.size() &&
                         (app->_cam_phase == CamWizardPhase::Starting ||
                          app->_cam_phase == CamWizardPhase::Tapping ||
                          app->_cam_phase == CamWizardPhase::Waiting ||
                          app->_cam_phase == CamWizardPhase::Checking);
    if (in_step) {
        const HCCAndroidDiagnostics::CameraStep &step = app->_cam_steps[app->_cam_index];
        char title[160];
        snprintf(title, sizeof(title), "Bước %u/%u: %s", static_cast<unsigned>(app->_cam_index + 1),
                 static_cast<unsigned>(app->_cam_steps.size()), step.title.c_str());
        lv_label_set_text(app->_cam_title, title);
        lv_label_set_text(app->_cam_text, step.instruction.c_str());
    } else if (app->_cam_phase == CamWizardPhase::Listing) {
        lv_label_set_text(app->_cam_title, "TEST CAMERA");
        lv_label_set_text(app->_cam_text,
                          "Mở khoá màn hình điện thoại và hướng camera vào vật có chi tiết (chữ, đồ vật), đủ sáng.\n"
                          "Board sẽ mở camera trước, rồi lần lượt từng camera sau.");
    }
    lv_label_set_text(app->_cam_status, status);
}

void HCCHome::onHwCameraTestClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app == nullptr || app->_usb_mode != USBMode::ANDROID || app->_screen == nullptr ||
        app->_cam_panel != nullptr || !HCCHome::androidJobReady(app)) {
        return;
    }

    lv_obj_t *panel = lv_obj_create(app->_screen);
    lv_obj_set_size(panel, LV_PCT(100), LV_PCT(100));
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x0B141C), 0);
    lv_obj_set_style_bg_opa(panel, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(panel, 0, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    app->_cam_panel = panel;

    app->_cam_title = lv_label_create(panel);
    lv_label_set_long_mode(app->_cam_title, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(app->_cam_title, 940);
    lv_obj_align(app->_cam_title, LV_ALIGN_TOP_LEFT, 12, 10);
    lv_obj_set_style_text_color(app->_cam_title, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(app->_cam_title, &lv_font_be_vietnam_22, 0);

    app->_cam_text = lv_label_create(panel);
    lv_label_set_long_mode(app->_cam_text, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(app->_cam_text, 940);
    lv_obj_align(app->_cam_text, LV_ALIGN_TOP_LEFT, 12, 60);
    lv_obj_set_style_text_color(app->_cam_text, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(app->_cam_text, &lv_font_be_vietnam_22, 0);

    app->_cam_status = lv_label_create(panel);
    lv_label_set_long_mode(app->_cam_status, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(app->_cam_status, 940);
    lv_obj_align(app->_cam_status, LV_ALIGN_TOP_LEFT, 12, 250);
    lv_obj_set_style_text_color(app->_cam_status, lv_color_hex(0xF2C94C), 0);
    lv_obj_set_style_text_font(app->_cam_status, &lv_font_be_vietnam_18, 0);

    const struct {
        const char *text;
        uint32_t color;
        lv_event_cb_t callback;
    } kButtons[] = {
        {"ĐẠT", 0x2E9E5B, onCamWizardPass},
        {"LỖI", 0xC0392B, onCamWizardFail},
        {"BỎ QUA", 0x5B7286, onCamWizardSkip},
        {"ĐÓNG", 0x2478D0, onCamWizardClose},
    };
    for (int i = 0; i < 4; ++i) {
        lv_obj_t *button = lv_btn_create(panel);
        lv_obj_set_size(button, 220, 64);
        lv_obj_align(button, LV_ALIGN_BOTTOM_LEFT, 4 + i * 240, -8);
        lv_obj_set_style_bg_color(button, lv_color_hex(kButtons[i].color), 0);
        lv_obj_add_event_cb(button, kButtons[i].callback, LV_EVENT_CLICKED, app);
        lv_obj_t *label = lv_label_create(button);
        lv_label_set_text(label, kButtons[i].text);
        lv_obj_center(label);
        lv_obj_set_style_text_font(label, &lv_font_be_vietnam_22, 0);
    }

    app->_cam_steps.clear();
    app->_cam_results.clear();
    app->_cam_index = 0;
    app->_cam_list_output.clear();
    app->_cam_phase = CamWizardPhase::Listing;
    HCCHome::camWizardShow(app, "Đang đọc danh sách camera từ điện thoại...");
    HCCHome::requestCameraJob(app, HCCAndroidDiagnostics::cameraListCommand());
}

void HCCHome::camWizardBeginStep(HCCHome *app)
{
    const HCCAndroidDiagnostics::CameraStep &step = app->_cam_steps[app->_cam_index];
    app->_cam_phase = CamWizardPhase::Starting;
    app->_cam_step_time.clear();
    app->_cam_note.clear();
    app->_cam_tapped_switch = false;
    app->_cam_zoom_tapped = false;

    // Phone clock first, so the error check covers the camera app launch too; then what is open
    // and which buttons the camera app shows.
    std::string command = "echo \"PHONETIME=$(date +'%m-%d %H:%M:%S.000')\";";
    if (step.launch_facing >= 0) {
        const char *facing = step.launch_facing == 1 ? "1" : "0";
        command += std::string("am start -W -a android.media.action.STILL_IMAGE_CAMERA "
                               "--ei android.intent.extras.CAMERA_FACING ") + facing +
                   " --ei android.intent.extras.LENS_FACING_FRONT " + facing +
                   " --ez android.intent.extra.USE_FRONT_CAMERA " + (step.launch_facing == 1 ? "true" : "false") +
                   " >/dev/null 2>&1;sleep 2;";
    } else {
        command += "sleep 1;";
    }
    command += HCCAndroidDiagnostics::cameraProbeCommand();
    command += "echo '##E'";
    HCCHome::camWizardShow(app, step.launch_facing >= 0 ? "Đang mở camera trên điện thoại..."
                                                        : "Đang tìm nút trong app camera...");
    HCCHome::requestCameraJob(app, command.c_str());
}

void HCCHome::camWizardTap(HCCHome *app, int x, int y)
{
    app->_cam_phase = CamWizardPhase::Tapping;
    char tap[48];
    snprintf(tap, sizeof(tap), "input tap %d %d;sleep 2;", x, y);
    std::string command = tap;
    command += HCCAndroidDiagnostics::cameraProbeCommand();
    command += "echo '##E'";
    HCCHome::camWizardShow(app, (app->_cam_note + "\nĐang chờ app camera chuyển...").c_str());
    HCCHome::requestCameraJob(app, command.c_str());
}

void HCCHome::camWizardWait(HCCHome *app)
{
    app->_cam_phase = CamWizardPhase::Waiting;
    const std::string status = (app->_cam_note.empty() ? std::string() : app->_cam_note + "\n") +
                               "Nhìn điện thoại rồi bấm ĐẠT hoặc LỖI (BỎ QUA nếu không xem được camera này).";
    HCCHome::camWizardShow(app, status.c_str());
}

// After a probe (step start or a tap): make sure the app shows the right side, then the right lens.
// Each button is tapped at most once per step; anything the board cannot do is left to the
// technician with a note.
void HCCHome::camWizardAfterProbe(HCCHome *app, const char *output)
{
    const HCCAndroidDiagnostics::CameraStep &step = app->_cam_steps[app->_cam_index];
    std::string opened;
    std::string errors;
    HCCAndroidDiagnostics::parseCameraCheck(output, &opened, &errors);

    bool side_ok = false;
    for (const std::string &id : step.facing_ids) {
        // opened is "0" or "0, 2": match whole IDs.
        const std::string padded = ", " + opened + ",";
        side_ok = side_ok || padded.find(", " + id + ",") != std::string::npos;
    }
    const char *want = step.front ? "trước" : "sau";
    if (!opened.empty() && !side_ok) {
        if (!app->_cam_tapped_switch) {
            const HCCAndroidDiagnostics::UiTap button = HCCAndroidDiagnostics::findSwitchCameraButton(output);
            app->_cam_tapped_switch = true;
            if (button.found) {
                app->_cam_note = "Board đã bấm nút đổi camera ('" + button.label + "').";
                HCCHome::camWizardTap(app, button.x, button.y);
                return;
            }
            app->_cam_note = std::string("App đang mở nhầm camera, board không tìm thấy nút đổi camera: tự đổi sang "
                                         "camera ") + want + " trên điện thoại.";
        } else {
            app->_cam_note += std::string(" App vẫn chưa sang camera ") + want + ": tự đổi trên điện thoại.";
        }
        HCCHome::camWizardWait(app);
        return;
    }
    if (opened.empty() && app->_cam_note.empty()) {
        app->_cam_note = "Không thấy camera nào đang mở: app camera có đang hiện trên điện thoại không (màn hình "
                         "khoá / hỏi quyền)?";
    }

    if (step.zoom > 0 && !app->_cam_zoom_tapped) {
        app->_cam_zoom_tapped = true;
        const HCCAndroidDiagnostics::UiTap button =
            HCCAndroidDiagnostics::findZoomButton(output, step.zoom, step.tele_rank);
        if (button.found) {
            app->_cam_note += (app->_cam_note.empty() ? "" : " ") + std::string("Board đã bấm '") + button.label + "'.";
            HCCHome::camWizardTap(app, button.x, button.y);
            return;
        }
        if (step.zoom != 1) {
            char zoom[16];
            snprintf(zoom, sizeof(zoom), "%.1fx", step.zoom);
            app->_cam_note += (app->_cam_note.empty() ? "" : " ") +
                              std::string("Không tìm thấy nút ") + zoom + " trong app: tự bấm / zoom trên điện thoại.";
        }
    }
    HCCHome::camWizardWait(app);
}

void HCCHome::camWizardNext(HCCHome *app)
{
    ++app->_cam_index;
    if (app->_cam_index < app->_cam_steps.size()) {
        HCCHome::camWizardBeginStep(app);
    } else {
        HCCHome::camWizardFinish(app);
    }
}

void HCCHome::camWizardFinish(HCCHome *app)
{
    app->_cam_phase = CamWizardPhase::Finishing;
    HCCHome::camWizardShow(app, "Đang đóng app camera trên điện thoại...");
    HCCHome::requestCameraJob(app, "input keyevent KEYCODE_HOME;echo '##E'");
}

void HCCHome::camWizardVerdict(HCCHome *app, int verdict)
{
    if (app->_cam_phase != CamWizardPhase::Waiting) {
        return;
    }
    if (verdict < 0) {
        HCCAndroidDiagnostics::CameraStepResult result;
        result.title = app->_cam_steps[app->_cam_index].title;
        result.verdict = -1;
        app->_cam_results.push_back(result);
        HCCHome::camWizardNext(app);
        return;
    }
    app->_cam_verdict = verdict;
    app->_cam_phase = CamWizardPhase::Checking;
    // Errors since the step began (or the last lines when the phone clock was not read).
    std::string command = "echo '##O';dumpsys media.camera|grep -iE 'device [0-9]+ is open'|head -4|cut -c1-100;"
                          "echo '##Y';logcat -d ";
    command += app->_cam_step_time.empty() ? std::string("-t 300") : "-T \"" + app->_cam_step_time + "\"";
    command += std::string(" 2>/dev/null|grep -iE '") + kCameraErrorPattern + "'|tail -5|cut -c1-160;echo '##E'";
    HCCHome::camWizardShow(app, "Đang đọc log lỗi camera...");
    HCCHome::requestCameraJob(app, command.c_str());
}

void HCCHome::camWizardJobDone(HCCHome *app, bool ok)
{
    if (app->_cam_panel == nullptr || app->_cam_phase == CamWizardPhase::Idle ||
        app->_cam_phase == CamWizardPhase::Done) {
        return; // closed or cancelled meanwhile
    }
    if (!ok) {
        app->_cam_phase = CamWizardPhase::Done;
        HCCHome::camWizardShow(app, "Lỗi ADB: lệnh không chạy xong (điện thoại rút ra?). Bấm ĐÓNG rồi thử lại.");
        return;
    }
    const char *output = app->_adb.jobOutput();
    switch (app->_cam_phase) {
    case CamWizardPhase::Listing:
        app->_cam_list_output = output;
        app->_cam_steps = HCCAndroidDiagnostics::cameraSteps(output);
        if (app->_cam_steps.empty()) {
            app->_cam_phase = CamWizardPhase::Done;
            HCCHome::camWizardShow(app, "Không đọc được danh sách camera từ điện thoại. Chạy RUN FULL TEST để xem "
                                        "thẻ CAMERA.");
            return;
        }
        app->_cam_index = 0;
        HCCHome::camWizardBeginStep(app);
        return;
    case CamWizardPhase::Starting:
        app->_cam_step_time = phoneTimeFrom(output);
        HCCHome::camWizardAfterProbe(app, output);
        return;
    case CamWizardPhase::Tapping:
        HCCHome::camWizardAfterProbe(app, output);
        return;
    case CamWizardPhase::Checking: {
        HCCAndroidDiagnostics::CameraStepResult result;
        result.title = app->_cam_steps[app->_cam_index].title;
        result.verdict = app->_cam_verdict;
        HCCAndroidDiagnostics::parseCameraCheck(output, &result.opened, &result.errors);
        app->_cam_results.push_back(result);
        HCCHome::camWizardNext(app);
        return;
    }
    case CamWizardPhase::Finishing: {
        // Only the CAMERA card changes; the other cards keep their results.
        if (!app->_hw_has_result || !app->_hw_result_android) {
            app->_hw_result = HCCAndroidDiagnostics::parse("");
        }
        app->_hw_result.camera =
            HCCAndroidDiagnostics::cameraTestGroup(app->_cam_list_output.c_str(), app->_cam_results);
        app->_hw_result_android = true;
        app->_hw_has_result = true;
        app->updateHwCards();

        // The first items are the steps; the camera list follows them.
        unsigned pass = 0, fail = 0, skipped = 0;
        const auto &items = app->_hw_result.camera.items;
        for (size_t i = 0; i < app->_cam_results.size() && i < items.size(); ++i) {
            pass += items[i].status == HCCiPhoneDiagnostics::Status::Pass;
            fail += items[i].status == HCCiPhoneDiagnostics::Status::Fail;
            skipped += items[i].status == HCCiPhoneDiagnostics::Status::NotTested;
        }
        char summary[200];
        snprintf(summary, sizeof(summary),
                 "Xong %u camera: %u ĐẠT, %u LỖI, %u bỏ qua.\nBấm ĐÓNG rồi chạm thẻ CAMERA để xem chi tiết.",
                 static_cast<unsigned>(app->_cam_results.size()), pass, fail, skipped);
        app->_cam_phase = CamWizardPhase::Done;
        lv_label_set_text(app->_cam_title, "KẾT QUẢ TEST CAMERA");
        lv_label_set_text(app->_cam_text, summary);
        lv_label_set_text(app->_cam_status, "");
        if (app->_hw_session_label != nullptr) {
            lv_label_set_text(app->_hw_session_label, "ADB: test camera XONG - chạm thẻ CAMERA để xem");
        }
        return;
    }
    default:
        return;
    }
}

void HCCHome::camWizardClose(HCCHome *app)
{
    if (app->_cam_panel != nullptr) {
        lv_obj_del(app->_cam_panel);
    }
    app->_cam_panel = nullptr;
    app->_cam_title = nullptr;
    app->_cam_text = nullptr;
    app->_cam_status = nullptr;
    // A job still running reports into Idle and is ignored.
    app->_cam_phase = CamWizardPhase::Idle;
}

void HCCHome::onCamWizardPass(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app != nullptr) {
        HCCHome::camWizardVerdict(app, 1);
    }
}

void HCCHome::onCamWizardFail(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app != nullptr) {
        HCCHome::camWizardVerdict(app, 0);
    }
}

void HCCHome::onCamWizardSkip(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app != nullptr) {
        HCCHome::camWizardVerdict(app, -1);
    }
}

void HCCHome::onCamWizardClose(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app != nullptr) {
        HCCHome::camWizardClose(app);
    }
}

void HCCHome::onHwRunFullClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (!app) return;
    if (app->_usb_mode == USBMode::ANDROID) {
        HCCHome::startAndroidJob(app);
        return;
    }
    HCCiPhoneDiagnostics diag(&app->_usb_transport);
    app->_hw_result = diag.runFullCheck();
    app->_hw_result_android = false;
    app->_hw_has_result = true;
    app->updateHwCards();
}

void HCCHome::onHwCardClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (!app || app->_screen == nullptr || app->_hw_dialog != nullptr) return;
    if (!app->_hw_has_result) {
        return;  // chưa chạy test
    }
    lv_obj_t *card = lv_event_get_target(event);
    intptr_t idx = reinterpret_cast<intptr_t>(lv_obj_get_user_data(card));
    const HCCiPhoneDiagnostics::Group *g = nullptr;
    if (idx == 0) g = &app->_hw_result.sensors;
    else if (idx == 1) g = &app->_hw_result.faceid;
    else if (idx == 2) g = &app->_hw_result.baseband;
    else if (idx == 3) g = &app->_hw_result.battery;
    else g = &app->_hw_result.camera;

    // Dựng nội dung evidence.
    std::string body;
    for (const auto &it : g->items) {
        body += it.name + "  [" + HCCiPhoneDiagnostics::statusText(it.status) + "]\n";
        if (!it.source.empty())   body += "  Nguồn: " + it.source + "\n";
        if (!it.evidence.empty()) body += "  Evidence: " + it.evidence + "\n";
        if (!it.code.empty())     body += "  Code: " + it.code + "\n";
        if (it.ts != 0) {
            time_t t = (time_t)it.ts;
            struct tm tmv;
            localtime_r(&t, &tmv);
            char ts[24];
            strftime(ts, sizeof(ts), "%H:%M:%S", &tmv);
            body += std::string("  Thời điểm: ") + ts + "\n";
        }
        body += "\n";
    }
    if (body.empty()) body = "(không có dữ liệu)";

    app->_hw_dialog = lv_obj_create(app->_screen);
    lv_obj_set_size(app->_hw_dialog, LV_PCT(100), LV_PCT(100));
    lv_obj_center(app->_hw_dialog);
    lv_obj_set_style_bg_color(app->_hw_dialog, lv_color_hex(0x000000), 0);
    lv_obj_set_style_bg_opa(app->_hw_dialog, LV_OPA_70, 0);
    lv_obj_set_style_border_width(app->_hw_dialog, 0, 0);
    lv_obj_clear_flag(app->_hw_dialog, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *panel = lv_obj_create(app->_hw_dialog);
    lv_obj_set_size(panel, 900, 500);
    lv_obj_center(panel);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x0B141C), 0);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x304553), 0);
    lv_obj_set_style_border_width(panel, 1, 0);
    lv_obj_set_style_radius(panel, 12, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *dtitle = lv_label_create(panel);
    lv_label_set_text(dtitle, g->name.c_str());
    lv_obj_align(dtitle, LV_ALIGN_TOP_LEFT, 4, 2);
    lv_obj_set_style_text_color(dtitle, lv_color_hex(0x00D9FF), 0);
    lv_obj_set_style_text_font(dtitle, &lv_font_be_vietnam_18, 0);

    lv_obj_t *close_btn = lv_btn_create(panel);
    lv_obj_set_size(close_btn, 110, 42);
    lv_obj_align(close_btn, LV_ALIGN_TOP_RIGHT, 0, -6);
    lv_obj_add_event_cb(close_btn, onHwDialogCloseClicked, LV_EVENT_CLICKED, app);
    lv_obj_t *cl = lv_label_create(close_btn);
    lv_label_set_text(cl, "ĐÓNG");
    lv_obj_center(cl);
    lv_obj_set_style_text_font(cl, &lv_font_be_vietnam_16, 0);

    lv_obj_t *content = lv_obj_create(panel);
    lv_obj_set_size(content, 860, 420);
    lv_obj_align(content, LV_ALIGN_TOP_LEFT, 0, 52);
    lv_obj_set_style_bg_color(content, lv_color_hex(0x05090D), 0);
    lv_obj_set_style_border_width(content, 0, 0);
    lv_obj_set_style_pad_all(content, 8, 0);

    lv_obj_t *lbl = lv_label_create(content);
    lv_label_set_long_mode(lbl, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(lbl, lv_pct(100));
    lv_label_set_text(lbl, body.c_str());
    lv_obj_set_style_text_color(lbl, lv_color_hex(0xCFE3EF), 0);
    lv_obj_set_style_text_font(lbl, &lv_font_be_vietnam_16, 0);
}

void HCCHome::onHwDialogCloseClicked(lv_event_t *event)
{
    HCCHome *app = static_cast<HCCHome *>(lv_event_get_user_data(event));
    if (app && app->_hw_dialog) {
        lv_obj_del(app->_hw_dialog);
        app->_hw_dialog = nullptr;
    }
}

void HCCHome::showHardwareCheck()
{
    if (_screen == nullptr) return;

    detachUsbLabels();
    detachHwLabels();

    const bool android = _usb_mode == USBMode::ANDROID;
    // Never show an iPhone result for an Android phone or the other way round.
    if (_hw_has_result && _hw_result_android != android) {
        _hw_has_result = false;
    }

    lv_obj_clean(_screen);
    lv_obj_set_style_bg_color(_screen, lv_color_hex(0x101820), 0);

    lv_obj_t *title = lv_label_create(_screen);
    lv_label_set_text(title, android ? "ANDROID HARDWARE CHECK" : "IPHONE HARDWARE CHECK");
    lv_obj_align(title, LV_ALIGN_TOP_LEFT, 28, 18);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), 0);
    lv_obj_set_style_text_font(title, &lv_font_be_vietnam_28, 0);

    // Trạng thái phiên.
    lv_obj_t *sess = lv_label_create(_screen);
    _hw_session_label = sess;
    bool ready = false;
    if (android) {
        const HCCAdbClient::State adb_state = _adb.state();
        ready = adb_state == HCCAdbClient::State::ReadingInfo || adb_state == HCCAdbClient::State::Ready;
        lv_label_set_text(sess, ready ? "ADB: SẴN SÀNG" : "ADB: CHƯA SẴN SÀNG (bật gỡ lỗi USB, bấm Cho phép)");
    } else {
        ready = _usb_transport.sessionEstablished() && _usb_transport.deviceInfoReady();
        lv_label_set_text(sess, ready ? "Phiên Lockdown: SẴN SÀNG" : "Phiên Lockdown: CHƯA SẴN SÀNG (cắm & mở khoá máy)");
    }
    lv_obj_align(sess, LV_ALIGN_TOP_LEFT, 30, 58);
    lv_obj_set_style_text_color(sess, ready ? lv_color_hex(0x69E0C0) : lv_color_hex(0xF2C94C), 0);
    lv_obj_set_style_text_font(sess, &lv_font_be_vietnam_18, 0);

    // iPhone: SENSORS | FACE ID | BASEBAND | BATTERY; Android adds CAMERA (5 narrower cards).
    const char *iphone_names[] = {"SENSORS", "FACE ID", "BASEBAND", "BATTERY"};
    const char *android_names[] = {"SENSORS", "VÂN TAY / FACE", "BASEBAND / SIM", "BATTERY", "CAMERA"};
    const char *const *names = android ? android_names : iphone_names;
    lv_obj_t **statusLabels[] = {&_hw_sensors_status, &_hw_faceid_status,
                                 &_hw_baseband_status, &_hw_battery_status, &_hw_camera_status};
    const int card_count = android ? 5 : 4;
    const int card_width = android ? 184 : 232;
    const int card_step = android ? 196 : 246;
    for (int i = 0; i < card_count; ++i) {
        lv_obj_t *card = lv_obj_create(_screen);
        lv_obj_set_size(card, card_width, 200);
        lv_obj_align(card, LV_ALIGN_TOP_LEFT, 28 + i * card_step, 100);
        lv_obj_set_style_bg_color(card, lv_color_hex(0x182630), 0);
        lv_obj_set_style_border_color(card, lv_color_hex(0x304553), 0);
        lv_obj_set_style_border_width(card, 1, 0);
        lv_obj_set_style_radius(card, 12, 0);
        lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(card, reinterpret_cast<void *>(static_cast<intptr_t>(i)));
        lv_obj_add_event_cb(card, onHwCardClicked, LV_EVENT_CLICKED, this);

        lv_obj_t *cn = lv_label_create(card);
        lv_label_set_text(cn, names[i]);
        lv_label_set_long_mode(cn, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(cn, card_width - 32);
        lv_obj_align(cn, LV_ALIGN_TOP_LEFT, 16, 14);
        lv_obj_set_style_text_color(cn, lv_color_hex(0xB8C5CF), 0);
        lv_obj_set_style_text_font(cn, &lv_font_be_vietnam_18, 0);

        lv_obj_t *st = lv_label_create(card);
        lv_label_set_text(st, "NOT TESTED");
        lv_obj_align(st, LV_ALIGN_LEFT_MID, 16, 6);
        lv_obj_set_style_text_color(st, lv_color_hex(0x7F96A8), 0);
        lv_obj_set_style_text_font(st, &lv_font_be_vietnam_22, 0);
        *statusLabels[i] = st;

        lv_obj_t *hint = lv_label_create(card);
        lv_label_set_text(hint, android ? "Chạm để xem" : "Chạm để xem evidence");
        lv_obj_align(hint, LV_ALIGN_BOTTOM_LEFT, 16, -14);
        lv_obj_set_style_text_color(hint, lv_color_hex(0x5B7286), 0);
        lv_obj_set_style_text_font(hint, &lv_font_be_vietnam_16, 0);
    }
    if (_hw_has_result) updateHwCards();

    // RUN FULL TEST
    lv_obj_t *run_btn = lv_btn_create(_screen);
    lv_obj_set_size(run_btn, 300, 56);
    lv_obj_align(run_btn, LV_ALIGN_TOP_LEFT, 28, 330);
    lv_obj_set_style_bg_color(run_btn, lv_color_hex(0x2E9E5B), 0);
    lv_obj_add_event_cb(run_btn, onHwRunFullClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *run_lbl = lv_label_create(run_btn);
    lv_label_set_text(run_lbl, "RUN FULL TEST");
    lv_obj_center(run_lbl);
    lv_obj_set_style_text_font(run_lbl, &lv_font_be_vietnam_18, 0);

    // Android: guided test of every camera (the camera list alone does not prove a module works).
    if (android) {
        lv_obj_t *cam_btn = lv_btn_create(_screen);
        lv_obj_set_size(cam_btn, 300, 56);
        lv_obj_align(cam_btn, LV_ALIGN_TOP_LEFT, 348, 330);
        lv_obj_set_style_bg_color(cam_btn, lv_color_hex(0x2478D0), 0);
        lv_obj_add_event_cb(cam_btn, onHwCameraTestClicked, LV_EVENT_CLICKED, this);
        lv_obj_t *cam_lbl = lv_label_create(cam_btn);
        lv_label_set_text(cam_lbl, "TEST CAMERA");
        lv_obj_center(cam_lbl);
        lv_obj_set_style_text_font(cam_lbl, &lv_font_be_vietnam_18, 0);
    }

    // Ghi chú giới hạn.
    lv_obj_t *note = lv_label_create(_screen);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(note, 940);
    lv_label_set_text(note, android ?
        "SENSORS/VÂN TAY/CAMERA: so sánh linh kiện máy khai báo với linh kiện hệ thống thực sự thấy; "
        "khai báo mà không thấy -> FAIL/CHECK (nghi hỏng IC, cáp). PASS = linh kiện lên, chưa đo chức năng. "
        "BASEBAND: modem, IMEI, SIM, mạng, sóng, băng tần. BATTERY: % chai, chu kỳ, sạc, dòng, nhiệt độ." :
        "SENSORS: iOS không cấp dữ liệu sensor qua Lockdown -> UNSUPPORTED. "
        "FACE ID: chỉ dò lỗi subsystem qua os_trace (không bao giờ PASS, không đụng sinh trắc). "
        "BASEBAND: dùng Lockdown GetValue thật + log CommCenter làm evidence.");
    lv_obj_align(note, LV_ALIGN_TOP_LEFT, 28, 400);
    lv_obj_set_style_text_color(note, lv_color_hex(0x8AA0B4), 0);
    lv_obj_set_style_text_font(note, &lv_font_be_vietnam_16, 0);

    // Back về USB HUB.
    lv_obj_t *back_button = lv_btn_create(_screen);
    lv_obj_set_size(back_button, 160, 52);
    lv_obj_align(back_button, LV_ALIGN_BOTTOM_RIGHT, -28, -22);
    lv_obj_add_event_cb(back_button, onHwBackClicked, LV_EVENT_CLICKED, this);
    lv_obj_t *back_label = lv_label_create(back_button);
    lv_label_set_text(back_label, "BACK");
    lv_obj_center(back_label);
    lv_obj_set_style_text_font(back_label, &lv_font_be_vietnam_18, 0);
}
