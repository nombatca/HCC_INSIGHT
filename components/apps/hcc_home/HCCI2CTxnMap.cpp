#include "HCCI2CTxnMap.hpp"

#include <string.h>

namespace HCCI2CTxnMap {

using HCCI2CAnalyze::Phase;

void Mapper::reset(uint32_t window_samples)
{
    _n = 0;
    _last = -1;
    _window = window_samples;
    _have_w = false;
    _w_addr = 0;
    _w_n = 0;
    _w_trunc = false;
    _w_addr_nack = false;
    _w_wnack = 0;
    _w_t = _w_end_t = 0;
}

MapEntry *Mapper::upsert(uint8_t addr, const uint8_t *wb, uint8_t nwb, bool wtrunc, uint8_t pairing)
{
    // Cache: thử ô vừa dùng trước (giao dịch lặp lại hay gặp) -> O(1) thay vì dò tuyến tính.
    if (_last >= 0 && _last < _n && _e[_last].addr == addr && _e[_last].nwrite == nwb &&
        memcmp(_e[_last].wbytes, wb, nwb) == 0) {
        return &_e[_last];
    }
    for (int i = 0; i < _n; ++i) {
        MapEntry &e = _e[i];
        if (e.addr == addr && e.nwrite == nwb && memcmp(e.wbytes, wb, nwb) == 0) {
            _last = i;
            return &e;
        }
    }
    if (_n >= kMaxEntries) {
        return nullptr;
    }
    _last = _n;
    MapEntry &e = _e[_n++];
    e = MapEntry();
    e.addr = addr;
    e.nwrite = nwb;
    memcpy(e.wbytes, wb, nwb);
    e.wtrunc = wtrunc;
    e.pairing = pairing;
    return &e;
}

void Mapper::recordRead(MapEntry *e, const Phase &r)
{
    if (!e) {
        return;
    }
    e->has_read = true;
    e->read_len = r.ndata;
    uint8_t nr = r.ndata;
    if (nr > kMaxRead) {
        nr = kMaxRead;
    }
    e->nread = nr;
    memcpy(e->rbytes, r.data, nr);
    e->rtrunc = r.truncated || r.ndata > kMaxRead;
    if (!r.addr_ack) {
        e->addr_nack = true;
    }
    // NACK giữa lượt đọc là bất thường; NACK byte CUỐI là master kết thúc bình thường -> bỏ qua byte cuối.
    // (Không tính vào wnack vì đó là NACK đọc, nhưng vẫn giữ addr_nack ở trên.)
}

void Mapper::finalizePendingAsWOnly()
{
    if (!_have_w) {
        return;
    }
    MapEntry *e = upsert(_w_addr, _w_bytes, _w_n, _w_trunc, P_WONLY);
    if (e) {
        if (e->count == 0) {
            e->first_t = _w_t;
        }
        e->count++;
        e->last_t = _w_t;
        if (_w_addr_nack) {
            e->addr_nack = true;
        }
        e->wnack = (uint16_t)(e->wnack + _w_wnack);
        // giữ pairing: nếu entry từng là W+R thì không hạ xuống W-only.
        if (e->pairing == P_WONLY) {
            e->pairing = P_WONLY;
        }
    }
    _have_w = false;
}

void Mapper::addPhase(const Phase &p)
{
    if (p.read) {
        // Có pha ghi treo cùng địa chỉ -> thử ghép.
        if (_have_w && _w_addr == p.addr) {
            bool paired = false;
            uint8_t ptype = P_WR_RESTART;
            if (p.restart) {
                paired = true;
                ptype = P_WR_RESTART;
            } else if (_window > 0 && (uint32_t)p.t_sample >= _w_end_t &&
                       (uint32_t)p.t_sample - _w_end_t <= _window) {
                paired = true;
                ptype = P_WR_STOP;
            }
            if (paired) {
                MapEntry *e = upsert(_w_addr, _w_bytes, _w_n, _w_trunc, ptype);
                if (e) {
                    if (e->count == 0) {
                        e->first_t = _w_t;
                    }
                    e->count++;
                    e->last_t = (uint32_t)p.t_sample;
                    e->pairing = ptype;  // ghép chắc/dự kiến ghi đè W-only
                    if (_w_addr_nack) {
                        e->addr_nack = true;
                    }
                    e->wnack = (uint16_t)(e->wnack + _w_wnack);
                    recordRead(e, p);
                }
                _have_w = false;
                return;
            }
            // Không ghép được: pha ghi thành W-only, pha đọc thành R-only.
            finalizePendingAsWOnly();
        } else if (_have_w) {
            // Pha ghi treo khác địa chỉ -> chốt W-only trước.
            finalizePendingAsWOnly();
        }
        // R-only: khóa = (địa chỉ, không byte ghi).
        MapEntry *e = upsert(p.addr, nullptr, 0, false, P_RONLY);
        if (e) {
            if (e->count == 0) {
                e->first_t = (uint32_t)p.t_sample;
            }
            e->count++;
            e->last_t = (uint32_t)p.t_sample;
            if (e->pairing == P_WONLY || e->pairing == P_RONLY) {
                e->pairing = P_RONLY;
            }
            recordRead(e, p);
        }
        return;
    }

    // Pha GHI: chốt pha ghi treo trước đó (nếu có) rồi treo pha này.
    finalizePendingAsWOnly();
    _have_w = true;
    _w_addr = p.addr;
    uint8_t nw = p.ndata;
    _w_trunc = p.truncated || p.ndata > kMaxWrite;
    if (nw > kMaxWrite) {
        nw = kMaxWrite;
    }
    _w_n = nw;
    memcpy(_w_bytes, p.data, nw);
    _w_addr_nack = !p.addr_ack;
    _w_wnack = 0;
    for (uint8_t i = 0; i < p.ndata; ++i) {
        if (!p.data_ack[i]) {
            _w_wnack++;
        }
    }
    _w_t = (uint32_t)p.t_sample;
    _w_end_t = (uint32_t)p.t_sample;  // xấp xỉ: dùng mẫu byte địa chỉ (đủ cho cửa sổ ghép)
}

void Mapper::flush()
{
    finalizePendingAsWOnly();
}

WRMatch matchReadback(const MapEntry *e, int n, int ri)
{
    WRMatch r;
    if (ri < 0 || ri >= n) {
        return r;
    }
    const MapEntry &rb = e[ri];
    if (!rb.has_read || rb.nwrite < 1) {
        return r;  // phải là đọc-lại có byte chọn (offset)
    }
    const uint8_t off = rb.wbytes[0];
    int best = -1;
    for (int i = 0; i < n; ++i) {
        if (i == ri) {
            continue;
        }
        const MapEntry &w = e[i];
        if (w.addr != rb.addr || w.nwrite < 2 || w.wbytes[0] != off) {
            continue;  // cùng địa chỉ + cùng byte chọn + có dữ liệu ghi sau offset
        }
        if (best < 0 || w.last_t > e[best].last_t) {
            best = i;  // pha ghi mới nhất
        }
    }
    if (best < 0) {
        return r;
    }
    const MapEntry &w = e[best];
    const uint8_t wdata = (uint8_t)(w.nwrite - 1);  // số byte dữ liệu ghi (sau offset)
    const uint8_t total = wdata < rb.nread ? wdata : rb.nread;
    uint8_t m = 0;
    for (uint8_t k = 0; k < total; ++k) {
        if (w.wbytes[1 + k] == rb.rbytes[k]) {
            m++;
        }
    }
    r.found = true;
    r.matched = m;
    r.total = total;
    r.write_idx = best;
    r.dt = rb.last_t > w.last_t ? rb.last_t - w.last_t : w.last_t - rb.last_t;
    return r;
}

}  // namespace HCCI2CTxnMap
