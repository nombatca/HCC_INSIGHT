#include "HCCI2CMapBaseline.hpp"

#include <stdio.h>
#include <string.h>

namespace HCCI2CMapBaseline {

using HCCI2CTxnMap::MapEntry;

namespace {

MapRef *findRef(Baseline &b, uint8_t addr, const uint8_t *wb, uint8_t nwb)
{
    for (int i = 0; i < b.n; ++i) {
        if (b.e[i].addr == addr && b.e[i].nwrite == nwb && memcmp(b.e[i].wbytes, wb, nwb) == 0) {
            return &b.e[i];
        }
    }
    return nullptr;
}

const MapEntry *findCur(const MapEntry *cur, int ncur, uint8_t addr, const uint8_t *wb, uint8_t nwb)
{
    for (int i = 0; i < ncur; ++i) {
        if (cur[i].addr == addr && cur[i].nwrite == nwb && memcmp(cur[i].wbytes, wb, nwb) == 0) {
            return &cur[i];
        }
    }
    return nullptr;
}

}  // namespace

void addCapture(Baseline &b, const MapEntry *cur, int ncur)
{
    b.caps++;
    for (int i = 0; i < ncur; ++i) {
        const MapEntry &c = cur[i];
        MapRef *r = findRef(b, c.addr, c.wbytes, c.nwrite);
        if (r == nullptr) {
            if (b.n >= kMaxEntries) {
                continue;
            }
            r = &b.e[b.n++];
            *r = MapRef();
            r->addr = c.addr;
            r->nwrite = c.nwrite;
            memcpy(r->wbytes, c.wbytes, c.nwrite);
            r->pairing = c.pairing;
            r->rlen_min = r->rlen_max = c.read_len;
            if (c.has_read) {
                r->read_seen = true;
                uint8_t nr = c.nread;
                if (nr > kMaxRead) {
                    nr = kMaxRead;
                }
                r->nref = nr;
                memcpy(r->ref, c.rbytes, nr);
                for (uint8_t k = 0; k < nr; ++k) {
                    r->stable[k] = true;  // mới: coi như ổn định, sẽ hạ nếu lần sau khác
                }
            }
            r->seen_in = 1;
            continue;
        }
        // Đã có: cập nhật.
        r->seen_in++;
        if (c.pairing > r->pairing) {
            r->pairing = c.pairing;  // ưu tiên ghép mạnh hơn (WR > WONLY/RONLY)
        }
        if (c.read_len < r->rlen_min) {
            r->rlen_min = c.read_len;
        }
        if (c.read_len > r->rlen_max) {
            r->rlen_max = c.read_len;
        }
        if (c.has_read) {
            if (!r->read_seen) {
                // Lần đầu thấy đọc cho key này.
                r->read_seen = true;
                uint8_t nr = c.nread;
                if (nr > kMaxRead) {
                    nr = kMaxRead;
                }
                r->nref = nr;
                memcpy(r->ref, c.rbytes, nr);
                for (uint8_t k = 0; k < nr; ++k) {
                    r->stable[k] = true;
                }
            } else {
                // So từng vị trí: khác -> hạ ổn định. Độ dài khác -> vị trí vượt cũng bất ổn.
                const uint8_t common = c.nread < r->nref ? c.nread : r->nref;
                for (uint8_t k = 0; k < common; ++k) {
                    if (c.rbytes[k] != r->ref[k]) {
                        r->stable[k] = false;
                    }
                }
                for (uint8_t k = common; k < r->nref; ++k) {
                    r->stable[k] = false;  // lần này ngắn hơn -> vị trí dôi không xác nhận được
                }
            }
        }
    }
}

int compare(const Baseline &b, const MapEntry *cur, int ncur, bool capture_overflow, MapCmpRow *out, int maxout)
{
    int m = 0;
    // 1) Theo các key của chuẩn.
    for (int i = 0; i < b.n && m < maxout; ++i) {
        const MapRef &r = b.e[i];
        MapCmpRow &o = out[m++];
        o = MapCmpRow();
        o.addr = r.addr;
        o.nwrite = r.nwrite;
        memcpy(o.wbytes, r.wbytes, r.nwrite);
        o.in_base = true;
        o.seen_in = r.seen_in;
        o.caps = b.caps;
        o.base_rlen_min = r.rlen_min;
        o.base_rlen_max = r.rlen_max;

        const MapEntry *c = findCur(cur, ncur, r.addr, r.wbytes, r.nwrite);
        if (c == nullptr) {
            o.verdict = MV_MISSING;
            continue;
        }
        o.in_cur = true;
        o.cur_rlen = c->read_len;
        if (c->addr_nack) {
            o.verdict = MV_NACK_ADDR;
            continue;
        }
        // Dữ liệu bị cắt/tràn -> loại khỏi kết luận byte (nhưng vẫn báo lệch độ dài nếu rõ).
        const bool excl = capture_overflow || c->rtrunc;
        o.excluded = excl;
        if (r.read_seen && c->has_read && (c->read_len < r.rlen_min || c->read_len > r.rlen_max)) {
            o.verdict = MV_LEN_DIFF;
            continue;
        }
        if (!excl && r.read_seen && c->has_read) {
            uint16_t mask = 0;
            bool changed = false;
            const uint8_t common = (c->nread < r.nref ? c->nread : r.nref);
            for (uint8_t k = 0; k < common && k < 16; ++k) {
                if (r.stable[k] && c->rbytes[k] != r.ref[k]) {
                    mask |= (uint16_t)(1u << k);
                    changed = true;
                }
            }
            if (changed) {
                o.verdict = MV_BYTE_CHANGED;
                o.changed_mask = mask;
                continue;
            }
        }
        o.verdict = MV_OK;
    }
    // 2) Key chỉ có ở main lỗi -> MỚI.
    for (int i = 0; i < ncur && m < maxout; ++i) {
        const MapEntry &c = cur[i];
        bool in_base = false;
        for (int j = 0; j < b.n; ++j) {
            if (b.e[j].addr == c.addr && b.e[j].nwrite == c.nwrite &&
                memcmp(b.e[j].wbytes, c.wbytes, c.nwrite) == 0) {
                in_base = true;
                break;
            }
        }
        if (in_base) {
            continue;
        }
        MapCmpRow &o = out[m++];
        o = MapCmpRow();
        o.addr = c.addr;
        o.nwrite = c.nwrite;
        memcpy(o.wbytes, c.wbytes, c.nwrite);
        o.in_cur = true;
        o.cur_rlen = c.read_len;
        o.caps = b.caps;
        o.verdict = MV_NEW;
    }
    return m;
}

const char *verdictText(MapVerdict v)
{
    switch (v) {
    case MV_OK:
        return "OK";
    case MV_MISSING:
        return "THIẾU";
    case MV_NEW:
        return "MỚI";
    case MV_NACK_ADDR:
        return "NACK ĐC";
    case MV_LEN_DIFF:
        return "ĐỔI ĐỘ DÀI";
    case MV_BYTE_CHANGED:
        return "ĐỔI BYTE";
    }
    return "";
}

#ifdef ESP_PLATFORM

}  // namespace HCCI2CMapBaseline

#include <sys/stat.h>

#include "bsp/esp-bsp.h"

namespace HCCI2CMapBaseline {

namespace {
const char *kDir = BSP_SD_MOUNT_POINT "/i2c";
const char *kPath = BSP_SD_MOUNT_POINT "/i2c/mapbase.imb";
}  // namespace

bool save(const Baseline &b, char *msg, size_t n)
{
    const esp_err_t mnt = bsp_sdcard_mount();
    if (mnt != ESP_OK && mnt != ESP_ERR_INVALID_STATE) {
        snprintf(msg, n, "Chưa gắn/đọc được thẻ SD (%s)", esp_err_to_name(mnt));
        return false;
    }
    mkdir(kDir, 0775);
    FILE *f = fopen(kPath, "w");
    if (f == nullptr) {
        snprintf(msg, n, "Không mở được thẻ SD (%s)", kPath);
        return false;
    }
    fprintf(f, "HCCI2C-MAPBASE v1\n");
    fprintf(f, "name %.31s\n", b.name[0] ? b.name : "main_tot");
    fprintf(f, "caps %u\n", (unsigned)b.caps);
    for (int i = 0; i < b.n; ++i) {
        const MapRef &r = b.e[i];
        fprintf(f, "ent %02X %u", r.addr, r.nwrite);
        for (uint8_t k = 0; k < r.nwrite; ++k) {
            fprintf(f, " %02X", r.wbytes[k]);
        }
        fprintf(f, " pr %u seen %u rl %u %u nr %u ref", r.pairing, (unsigned)r.seen_in, r.rlen_min, r.rlen_max,
                r.nref);
        for (uint8_t k = 0; k < r.nref; ++k) {
            fprintf(f, " %02X", r.ref[k]);
        }
        uint32_t stbits = 0;
        for (uint8_t k = 0; k < r.nref && k < 32; ++k) {
            if (r.stable[k]) {
                stbits |= (1u << k);
            }
        }
        fprintf(f, " st %08X rs %d\n", (unsigned)stbits, r.read_seen ? 1 : 0);
    }
    fclose(f);
    snprintf(msg, n, "Đã lưu chuẩn MAP: %d cặp, %u lần boot -> %s", b.n, (unsigned)b.caps,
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
    out.caps = 0;  // không dùng "out = Baseline();" (temp ~4,6KB -> tràn stack task LVGL)
    out.n = 0;
    out.name[0] = '\0';
    char line[400];
    bool header = false;
    while (fgets(line, sizeof(line), f) != nullptr) {
        if (!header) {
            header = strncmp(line, "HCCI2C-MAPBASE", 14) == 0;
            continue;
        }
        unsigned caps = 0;
        char nm[32] = "";
        if (sscanf(line, "caps %u", &caps) == 1) {
            out.caps = (uint16_t)caps;
            continue;
        }
        if (sscanf(line, "name %31s", nm) == 1) {
            snprintf(out.name, sizeof(out.name), "%s", nm);
            continue;
        }
        if (strncmp(line, "ent ", 4) == 0 && out.n < kMaxEntries) {
            MapRef &r = out.e[out.n];
            r = MapRef();
            const char *p = line + 4;
            unsigned addr = 0, nwb = 0;
            int adv = 0;
            if (sscanf(p, "%x %u%n", &addr, &nwb, &adv) != 2) {
                continue;
            }
            p += adv;
            r.addr = (uint8_t)addr;
            r.nwrite = (uint8_t)(nwb > kMaxWrite ? kMaxWrite : nwb);
            for (uint8_t k = 0; k < r.nwrite; ++k) {
                unsigned bv = 0;
                if (sscanf(p, " %x%n", &bv, &adv) != 1) {
                    break;
                }
                p += adv;
                r.wbytes[k] = (uint8_t)bv;
            }
            unsigned pr = 0, seen = 0, rmin = 0, rmax = 0, nref = 0;
            const char *q = strstr(p, "pr ");
            if (q && sscanf(q, "pr %u seen %u rl %u %u nr %u%n", &pr, &seen, &rmin, &rmax, &nref, &adv) == 5) {
                r.pairing = (uint8_t)pr;
                r.seen_in = (uint16_t)seen;
                r.rlen_min = (uint8_t)rmin;
                r.rlen_max = (uint8_t)rmax;
                r.nref = (uint8_t)(nref > kMaxRead ? kMaxRead : nref);
                q += adv;
                const char *refp = strstr(q, "ref");
                if (refp) {
                    refp += 3;
                    for (uint8_t k = 0; k < r.nref; ++k) {
                        unsigned bv = 0;
                        if (sscanf(refp, " %x%n", &bv, &adv) != 1) {
                            break;
                        }
                        refp += adv;
                        r.ref[k] = (uint8_t)bv;
                    }
                    unsigned stbits = 0, rs = 0;
                    const char *stp = strstr(refp, "st ");
                    if (stp && sscanf(stp, "st %x rs %u", &stbits, &rs) >= 1) {
                        for (uint8_t k = 0; k < r.nref && k < 32; ++k) {
                            r.stable[k] = (stbits >> k) & 1;
                        }
                        r.read_seen = rs ? true : (r.nref > 0);
                    }
                }
            }
            out.n++;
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

void removeFile(void)
{
    ::remove(kPath);
}

#endif  // ESP_PLATFORM

}  // namespace HCCI2CMapBaseline
