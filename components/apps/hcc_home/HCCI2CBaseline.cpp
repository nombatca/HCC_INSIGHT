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

int compareReg(const Baseline &b, uint8_t addr, const HCCI2CStream::RegCell *cur, int ncur, RegCmpRow *out,
               int maxout)
{
    using HCCI2CStream::RegCell;
    auto findReg = [](const RegCell *a, int n, uint8_t ad, uint8_t rg) -> const RegCell * {
        for (int i = 0; i < n; ++i) {
            if (a[i].addr == ad && a[i].reg == rg) {
                return &a[i];
            }
        }
        return nullptr;
    };
    // Giá trị chính của một ô: ưu tiên value GHI (rail do write đặt), nếu không có thì value ĐỌC.
    auto primary = [](const RegCell &c, bool &ok) -> uint8_t {
        if (c.has_w) {
            ok = true;
            return c.wval;
        }
        if (c.has_r) {
            ok = true;
            return c.rval;
        }
        ok = false;
        return 0;
    };

    int m = 0;
    for (int i = 0; i < b.nreg && m < maxout; ++i) {
        if (b.reg[i].addr != addr) {
            continue;
        }
        RegCmpRow &r = out[m++];
        r = RegCmpRow();
        r.reg = b.reg[i].reg;
        r.in_base = true;
        r.base = b.reg[i];
        const RegCell *c = findReg(cur, ncur, addr, r.reg);
        if (c == nullptr) {
            r.v = V_MISSING;
            continue;
        }
        r.in_cur = true;
        r.cur = *c;
        bool bok = false, cok = false;
        const uint8_t bv = primary(r.base, bok), cv = primary(r.cur, cok);
        r.v = (bok && cok && bv != cv) ? V_COUNT_DIFF : V_OK;
    }
    for (int i = 0; i < ncur && m < maxout; ++i) {
        if (cur[i].addr != addr) {
            continue;
        }
        if (findReg(b.reg, b.nreg, addr, cur[i].reg) != nullptr) {
            continue;
        }
        RegCmpRow &r = out[m++];
        r = RegCmpRow();
        r.reg = cur[i].reg;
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

bool save(const char *name, const AddrStat *cur, int ncur, uint32_t total, const HCCI2CStream::RegCell *regs,
          int nreg, char *msg, size_t n)
{
    const esp_err_t mnt = bsp_sdcard_mount();
    if (mnt != ESP_OK && mnt != ESP_ERR_INVALID_STATE) {  // INVALID_STATE = đã mount sẵn
        snprintf(msg, n, "Chưa gắn/đọc được thẻ SD (%s)", esp_err_to_name(mnt));
        return false;
    }
    mkdir(kDir, 0775);
    FILE *f = fopen(kPath, "w");
    if (f == nullptr) {
        snprintf(msg, n, "Không mở được thẻ SD (%s)", kPath);
        return false;
    }
    if (ncur > kMaxAddr) {
        ncur = kMaxAddr;
    }
    if (nreg > kMaxReg) {
        nreg = kMaxReg;
    }
    fprintf(f, "HCCI2C-BASELINE v2\n");
    fprintf(f, "name %.31s\n", name && name[0] ? name : "main_tot");
    fprintf(f, "total %u\n", (unsigned)total);
    for (int i = 0; i < ncur; ++i) {
        const AddrStat &a = cur[i];
        fprintf(f, "addr %02X R %u W %u an %u dn %u by %u\n", a.addr, (unsigned)a.reads, (unsigned)a.writes,
                (unsigned)a.addr_nacks, (unsigned)a.data_nacks, (unsigned)a.bytes);
    }
    for (int i = 0; i < nreg; ++i) {
        const HCCI2CStream::RegCell &c = regs[i];
        fprintf(f, "reg %02X %02X w %u %02X r %u %02X\n", c.addr, c.reg, c.has_w ? (unsigned)c.wn : 0u,
                (unsigned)c.wval, c.has_r ? (unsigned)c.rn : 0u, (unsigned)c.rval);
    }
    fclose(f);
    snprintf(msg, n, "Đã lưu chuẩn: %d địa chỉ, %d thanh ghi -> %s", ncur, nreg,
             kPath + strlen(BSP_SD_MOUNT_POINT) + 1);
    return true;
}

bool load(Baseline &out)
{
    bsp_sdcard_mount();
    FILE *f = fopen(kPath, "r");
    if (f == nullptr) {
        return false;
    }
    out.n = 0;  // không dùng "out = Baseline();" (temp lớn -> rủi ro tràn stack task LVGL)
    out.nreg = 0;
    out.total_phases = 0;
    out.name[0] = '\0';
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
        unsigned raddr, rreg, wn, wv, rn, rv;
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
        } else if (sscanf(line, "reg %x %x w %u %x r %u %x", &raddr, &rreg, &wn, &wv, &rn, &rv) == 6) {
            if (out.nreg < kMaxReg) {
                HCCI2CStream::RegCell &c = out.reg[out.nreg++];
                c = HCCI2CStream::RegCell();
                c.addr = (uint8_t)raddr;
                c.reg = (uint8_t)rreg;
                c.wn = wn;
                c.wval = (uint8_t)wv;
                c.has_w = wn > 0;
                c.rn = rn;
                c.rval = (uint8_t)rv;
                c.has_r = rn > 0;
            }
        }
    }
    fclose(f);
    return out.n > 0 || header;
}

bool exists(void)
{
    bsp_sdcard_mount();
    struct stat st;
    return stat(kPath, &st) == 0;
}

void remove(void)
{
    ::remove(kPath);
}

#endif  // ESP_PLATFORM

}  // namespace HCCI2CBaseline
