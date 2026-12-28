/*
 * HCCRffe: đọc thanh ghi thiết bị MIPI RFFE (bit-bang SCLK / SDATA) và so với dữ liệu tham chiếu
 * (bảng JC BUS2MM4 trong firmware hoặc file trên thẻ SD).
 *
 * Chân SCLK / SDATA đặt trong menuconfig (HCC RFFE), mặc định SCLK = GPIO2, SDATA = GPIO3 (-1 = chưa nối).
 * RFFE chạy mức 1,8 V; GPIO của board là 3,3 V nên phải qua mạch chuyển mức hai chiều.
 *
 * Dữ liệu tham chiếu thêm (do người dùng cung cấp):
 *   /sdcard/rffe/<MODEL>/<DATA>.csv
 *   mỗi dòng: usid,reg,expected[,mask[,tên[,ic]]]   (số hex 0x.. hoặc thập phân; dòng '#' là ghi chú)
 *   ví dụ:    0x5,0x00,0x38,0xFF,REG0,<tên IC theo nguồn của bạn>
 *   Cột ic (tùy chọn) gắn USID với IC RFFE của model; firmware chỉ hiển thị, không tự suy ra IC.
 * Bảng JC BUS2MM4 nhúng sẵn (rffe_jc_database.h); file /sdcard/rffe/JC_BUS2MM4_iPhone_RFFE_USID.csv nếu có sẽ thay thế
 *   (model_id,type_code,rffe_line,device_part,usid_dec,usid_hex): SELECT MODEL = model_id,
 *   RFFE DATA = rffe_line; mỗi linh kiện kiểm 0x1F & 0x0F == USID. USID 0 (broadcast) không quét.
 *   Tên hiển thị: model "IP 15 PROMAX"..., đường RFFE bỏ ký tự rác ở cuối (@ & [, DATA3 -> DATA ...).
 *
 * SCAN: tự đảo chiều SCLK <-> SDATA: chiều đầu không thấy USID nào thì thử chiều ngược lại (nối ngược dây vẫn quét được).
 * Bus phải ở mức 0 khi nghỉ (không thì bỏ chiều đó). Hỏi USID 1..15 (0 là broadcast); USID chỉ được nhận khi
 * thanh ghi 0x1F đúng parity, bit[3:0] == USID đang hỏi và đọc lại hai lần cùng giá trị (không nối gì -> 0 USID).
 * Lưu ý board P4 WIFI6: GPIO14..19 và 54 là SDIO / reset của chip Wi-Fi C6 - firmware từ chối các chân này.
 * USID có trong dữ liệu tham chiếu: đọc đúng các thanh ghi đó (địa chỉ > 0x1F dùng Extended Register Read) và so (giá trị & mask) == (chuẩn & mask). USID không có tham
 * chiếu: đọc thô 0x00..0x1F, không kết luận.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <vector>

namespace HCCRffe {

struct RefEntry {
    uint8_t usid;
    uint16_t reg;
    uint8_t expected;
    uint8_t mask;
    char name[24];
    char ic[24];     // tên IC theo dữ liệu tham chiếu ("" nếu file không ghi)
};

struct RegResult {
    uint16_t reg;
    uint8_t value;
    bool read_ok;    // bit chẵn lẻ đúng
    bool has_ref;
    uint8_t expected;
    uint8_t mask;
    char name[24];
};

struct UsidResult {
    uint8_t usid;
    bool responded;
    bool in_ref;     // USID có trong dữ liệu tham chiếu
    char ic[24];     // IC của USID theo dữ liệu tham chiếu ("" nếu không có)
    uint8_t id_regs[3];  // giá trị thô 0x1D, 0x1E, 0x1F
    bool id_ok[3];
    int pass;
    int fail;
    int no_read;
    std::vector<RegResult> regs;
};

struct Report {
    bool scanned = false;      // false: chỉ là bản xem trước dữ liệu tham chiếu
    char message[160] = "";
    std::vector<UsidResult> usids;
};

bool configured(void);
// nullptr khi chân hợp lệ; ngược lại là lý do (chưa đặt chân, trùng chân, trùng SDIO Wi-Fi).
const char *configError(void);
// true nếu model lấy từ file JC BUS2MM4 (dữ liệu chỉ có USID theo đường RFFE, kiểm bằng thanh ghi 0x1F).
bool isJcModel(const char *model);
const char *jcFileName(void);
// Nguồn bảng JC đang dùng: "firmware" (rffe_jc_database.h) hoặc "thẻ SD" (file CSV ghi đè).
const char *jcSource(void);
// Chân SCLK / SDATA đang dùng (sau lần quét gần nhất; có thể đã đảo so với menuconfig).
int sclkPin(void);
int sdataPin(void);
// true khi lần quét gần nhất tìm thấy USID với SCLK / SDATA đảo so với menuconfig (dây nối ngược).
bool pinsSwapped(void);

// Danh sách cho lv_dropdown (ngăn cách '\n'). Trả số mục, -1 nếu không đọc được thẻ / thư mục.
// Model = các model trong bảng JC (firmware / thẻ) và thư mục /sdcard/rffe/<MODEL>/.
int listModels(char *out, size_t out_size);
// Model JC: danh sách đường RFFE của model; model thư mục: các file .csv.
int listData(const char *model, char *out, size_t out_size);

// Nạp file CSV tham chiếu. Trả false + err khi lỗi; dòng sai cú pháp bị bỏ qua (đếm vào *skipped).
bool loadReference(const char *model, const char *file, std::vector<RefEntry> &out, int *skipped,
                   char *err, size_t err_size);

// Bảng xem trước (chưa scan) dựng từ dữ liệu tham chiếu.
void buildPreview(const std::vector<RefEntry> &ref, Report &out);

// Quét ở task nền. Trả false nếu đang quét.
bool startScan(const std::vector<RefEntry> &ref);
bool busy(void);
// Tăng mỗi lần quét xong; report() chỉ đọc khi !busy().
uint32_t reportSerial(void);
const Report &report(void);

// ==================== Dump toàn bộ thanh ghi 1 USID ====================
// Đọc thô 0x00..0xFF của một USID (Register Read <=0x1F, Extended Register Read >=0x20). Chỉ là giá trị thô
// + bit chẵn lẻ; không kết luận. Tự thử cả hai chiều chân để tìm USID.
struct DumpResult {
    uint8_t usid = 0;
    bool responded = false;
    uint8_t values[256] = {};  // giá trị thô từng thanh ghi
    bool ok[256] = {};         // bit chẵn lẻ đúng (đọc tin cậy)
    int nok = 0;               // số thanh ghi đọc tin cậy
    bool swapped = false;      // tìm thấy ở chiều dây đảo
    char message[120] = "";
};
bool startDump(uint8_t usid);  // false nếu đang bận
uint32_t dumpSerial(void);
const DumpResult &dumpResult(void);

// ==================== SPMI ====================
// SPMI (MIPI System Power Management Interface) dùng cùng khung lệnh với RFFE: SSC, SID 4 bit, Register Read
// (011a aaaa), Extended Register Read Long (0011 1bbb + địa chỉ 16 bit), parity lẻ, bus park -> dùng chung
// driver bit-bang và chân SCLK / SDATA (kể cả tự đảo chiều).
// Quét SID 0..15: SID chỉ được nhận khi đọc thanh ghi 0x00 hai lần đều đúng parity và cùng giá trị
// (bus nghỉ phải ở mức 0; không nối gì -> 0 SID). Khi SID phản hồi, đọc thêm 21 cặp thanh ghi LDO
// 0x7060/7061 ... 0x8460/8461. Chỉ hiển thị byte đúng parity, không suy điện áp thực.
struct SpmiSid {
    uint8_t sid;
    bool responded;
    uint8_t r0;          // thanh ghi 0x00
    bool long_ok;        // đọc được 0x0100..0x0105 bằng Extended Register Read Long
    uint8_t ext[6];      // giá trị thô 0x0100..0x0105
    uint8_t ldo[21][2];  // 0x7060/7061, 7160/7161 ... 8460/8461
    bool ldo_ok[21][2];  // từng byte đọc đúng parity
    uint8_t ldo_read_ok; // số byte LDO đọc đúng parity
};

struct SpmiReport {
    bool scanned = false;
    bool suspicious = false;  // quá nhiều SID cùng giá trị: nghi nhiễu / bus bị kéo -> không kết luận
    char message[160] = "";
    std::vector<SpmiSid> sids;  // 16 phần tử, SID 0..15
};

// Mượn chân SCLK / SDATA cho việc khác (vd BẮT DỮ LIỆU SPMI dùng PARLIO): false nếu đang quét / chưa cấu hình chân.
// releasePins() trả lại chân; lần quét sau tự cấu hình lại GPIO.
bool claimPins(void);
void releasePins(void);

// Quét ở task nền (dùng chung khoá bận với quét RFFE). false nếu đang quét / chưa cấu hình chân.
bool startSpmiScan(void);
uint32_t spmiSerial(void);
const SpmiReport &spmiReport(void);
}  // namespace HCCRffe
