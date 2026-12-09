#include "HCCI2CBaseline.hpp"

#include <stdio.h>
#include <string.h>

namespace HCCI2CBaseline {

using HCCI2CAnalyze::AddrStat;

namespace {

const AddrStat *findAddr(const AddrStat *a, int n, uint8_t addr)
{
    for (int i = 0; i < n; ++i) {
        if (a[i].addr == addr) {
            return &a[i];
        }
    }
    return nullptr;
}

// Lệch "đáng kể": chênh > max(3, 50% giá trị chuẩn). Số đếm init dao động nhẹ giữa các lần.
bool countDiff(uint32_t base, uint32_t cur)
{
    const uint32_t hi = base > cur ? base : cur;
    const uint32_t lo = base > cur ? cur : base;
    const uint32_t d = hi - lo;
    const uint32_t tol = base / 2 > 3 ? base / 2 : 3;
    return d > tol;
}

}  // namespace

int compare(const Baseline &b, const AddrStat *cur, int ncur, CmpRow *out, int maxout)
{
    int m = 0;
    // 1) Theo thứ tự địa chỉ của chuẩn trước (giữ bố cục quen thuộc), rồi địa chỉ lạ chỉ có ở hiện tại.
    for (int i = 0; i < b.n && m < maxout; ++i) {
        CmpRow &r = out[m++];
        r = CmpRow();
        r.addr = b.addr[i].addr;
        r.in_base = true;
        r.base = b.addr[i];
        const AddrStat *c = findAddr(cur, ncur, r.addr);
        if (c == nullptr) {
            r.in_cur = false;
            r.v = V_MISSING;
            continue;
        }
        r.in_cur = true;
        r.cur = *c;
        if (c->addr_nacks > 0 && b.addr[i].addr_nacks == 0) {
            r.v = V_NACK_NOW;
        } else if (countDiff(b.addr[i].reads, c->reads) || countDiff(b.addr[i].writes, c->writes)) {
            r.v = V_COUNT_DIFF;
        } else {
            r.v = V_OK;
        }
    }
    // 2) Địa chỉ chỉ có ở hiện tại.
    for (int i = 0; i < ncur && m < maxout; ++i) {
        if (findAddr(b.addr, b.n, cur[i].addr) != nullptr) {
            continue;
        }
        CmpRow &r = out[m++];
        r = CmpRow();
        r.addr = cur[i].addr;
        r.in_cur = true;
        r.cur = cur[i];
        r.v = V_NEW;
    }
    return m;
}

const char *verdictText(Verdict v)
{
    switch (v) {
    case V_OK:
        return "OK";
    case V_COUNT_DIFF:
        return "LỆCH";
    case V_MISSING:
        return "THIẾU";
    case V_NACK_NOW:
        return "KHÔNG ĐÁP";
    case V_NEW:
        return "LẠ";
    }
    return "";
}

#ifdef ESP_PLATFORM

}  // namespace HCCI2CBaseline

#include <sys/stat.h>

#include "bsp/esp-bsp.h"

namespace HCCI2CBaseline {

namespace {
const char *kDir = BSP_SD_MOUNT_POINT "/i2c";
const char *kPath = BSP_SD_MOUNT_POINT "/i2c/baseline.ibl";
}  // namespace

bool save(const char *name, const AddrStat *cur, int ncur, uint32_t total, char *msg, size_t n)
{
    mkdir(kDir, 0775);
    FILE *f = fopen(kPath, "w");
    if (f == nullptr) {
        snprintf(msg, n, "Không mở được thẻ SD (%s)", kPath);
        return false;
    }
    if (ncur > kMaxAddr) {
        ncur = kMaxAddr;
    }
    fprintf(f, "HCCI2C-BASELINE v1\n");
    fprintf(f, "name %.31s\n", name && name[0] ? name : "main_tot");
    fprintf(f, "total %u\n", (unsigned)total);
    for (int i = 0; i < ncur; ++i) {
        const AddrStat &a = cur[i];
        fprintf(f, "addr %02X R %u W %u an %u dn %u by %u\n", a.addr, (unsigned)a.reads, (unsigned)a.writes,
                (unsigned)a.addr_nacks, (unsigned)a.data_nacks, (unsigned)a.bytes);
    }
    fclose(f);
    snprintf(msg, n, "Đã lưu chuẩn: %d địa chỉ -> %s", ncur, kPath + strlen(BSP_SD_MOUNT_POINT) + 1);
    return true;
}

bool load(Baseline &out)
{
    FILE *f = fopen(kPath, "r");
    if (f == nullptr) {
        return false;
    }
    out = Baseline();
    char line[128];
    bool header = false;
    while (fgets(line, sizeof(line), f) != nullptr) {
        if (!header) {
            header = strncmp(line, "HCCI2C-BASELINE", 15) == 0;
            continue;
        }
        unsigned total = 0;
        char nm[32] = "";
        unsigned addr, r, w, an, dn, by;
        if (sscanf(line, "total %u", &total) == 1) {
            out.total_phases = total;
        } else if (sscanf(line, "name %31s", nm) == 1) {
            snprintf(out.name, sizeof(out.name), "%s", nm);
        } else if (sscanf(line, "addr %x R %u W %u an %u dn %u by %u", &addr, &r, &w, &an, &dn, &by) == 6) {
            if (out.n < kMaxAddr) {
                AddrStat &a = out.addr[out.n++];
                a = AddrStat();
                a.addr = (uint8_t)addr;
                a.reads = r;
                a.writes = w;
                a.addr_nacks = an;
                a.data_nacks = dn;
                a.bytes = by;
            }
        }
    }
    fclose(f);
    return out.n > 0 || header;
}

bool exists(void)
{
    struct stat st;
    return stat(kPath, &st) == 0;
}

void remove(void)
{
    ::remove(kPath);
}

#endif  // ESP_PLATFORM

}  // namespace HCCI2CBaseline
