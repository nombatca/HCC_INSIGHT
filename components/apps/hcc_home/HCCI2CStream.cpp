#include "HCCI2CStream.hpp"

namespace HCCI2CStream {

using HCCI2CAnalyze::AddrStat;
using HCCI2CAnalyze::Phase;

void Decoder::reset()
{
    _prev_scl = _prev_sda = -1;
    _in_tx = _first = false;
    _pending_restart = false;
    _bits = 0;
    _byte = 0;
    _t = 0;
    _lost = 0;
    _scl_rises = 0;
    _starts = 0;
    _bytes_seen = 0;
    _cur = Phase();
    _have = false;
    _which_ack = 0;
    _pending = 0;
    _nstats = 0;
    _total_phases = 0;
    _rhead = _rcount = 0;
    _last_packed = 0x01;
    _nregs = 0;
    _reg_last = 0;
    for (int i = 0; i < 128; ++i) {
        _ptr[i] = -1;
    }
    _map.reset();
}

void Decoder::startOrRestart()
{
    commitPhase();
    ++_starts;
    _pending_restart = _in_tx;  // đang trong giao dịch -> đây là repeated START
    _cur = Phase();
    _which_ack = 0;
    _in_tx = true;
    _first = true;
    _bits = 0;
    _byte = 0;
}

void Decoder::stop()
{
    commitPhase();
    _which_ack = 0;
    _in_tx = false;
    _pending_restart = false;
}

void Decoder::onByte(uint8_t val, bool is_addr)
{
    ++_bytes_seen;
    if (is_addr) {
        commitPhase();
        _cur = Phase();
        _cur.addr = static_cast<uint8_t>(val >> 1);
        _cur.read = (val & 1) != 0;
        _cur.t_sample = static_cast<int>(_t);
        _cur.restart = _pending_restart;
        _have = true;
        _which_ack = 1;
    } else if (_have) {
        _pending = val;
        _which_ack = 2;
    }
}

void Decoder::onAck(bool ack)
{
    if (_which_ack == 1 && _have) {
        _cur.addr_ack = ack;
    } else if (_which_ack == 2 && _have) {
        if (_cur.ndata < HCCI2CAnalyze::kMaxData) {
            _cur.data[_cur.ndata] = _pending;
            _cur.data_ack[_cur.ndata] = ack;
            _cur.ndata++;
        } else {
            _cur.truncated = true;
        }
    }
    _which_ack = 0;
}

void Decoder::commitPhase()
{
    if (!_have) {
        return;
    }
    addStat(_cur);
    accumReg(_cur);
    _map.addPhase(_cur);
    _recent[_rhead] = _cur;
    _rhead = (_rhead + 1) % kRecentPhases;
    if (_rcount < kRecentPhases) {
        ++_rcount;
    }
    ++_total_phases;
    _have = false;
}

void Decoder::dropPhase()
{
    _have = false;
}

void Decoder::addStat(const Phase &p)
{
    AddrStat *s = nullptr;
    for (int i = 0; i < _nstats; ++i) {
        if (_stats[i].addr == p.addr) {
            s = &_stats[i];
            break;
        }
    }
    if (s == nullptr) {
        if (_nstats >= kMaxAddr) {
            return;  // quá nhiều địa chỉ -> bỏ (bus baseband chỉ vài địa chỉ)
        }
        s = &_stats[_nstats++];
        *s = AddrStat();
        s->addr = p.addr;
    }
    if (p.read) {
        s->reads++;
    } else {
        s->writes++;
    }
    if (!p.addr_ack) {
        s->addr_nacks++;
    }
    s->bytes += p.ndata;
    for (uint8_t i = 0; i < p.ndata; ++i) {
        if (!p.data_ack[i]) {
            s->data_nacks++;
        }
    }
}

HCCI2CStream::RegCell *Decoder::regSlot(uint8_t addr, uint8_t reg)
{
    // Cache: thử ô kế ô vừa dùng (chuỗi auto-increment) rồi chính ô đó trước khi dò tuyến tính.
    if (_nregs > 0) {
        const int n1 = _reg_last + 1;
        if (n1 < _nregs && _regs[n1].addr == addr && _regs[n1].reg == reg) {
            _reg_last = n1;
            return &_regs[n1];
        }
        if (_reg_last < _nregs && _regs[_reg_last].addr == addr && _regs[_reg_last].reg == reg) {
            return &_regs[_reg_last];
        }
    }
    for (int i = 0; i < _nregs; ++i) {
        if (_regs[i].addr == addr && _regs[i].reg == reg) {
            _reg_last = i;
            return &_regs[i];
        }
    }
    if (_nregs >= kMaxReg) {
        return nullptr;
    }
    _reg_last = _nregs;
    RegCell *c = &_regs[_nregs++];
    *c = RegCell();
    c->addr = addr;
    c->reg = reg;
    return c;
}

void Decoder::accumReg(const HCCI2CAnalyze::Phase &p)
{
    // Chỉ theo dõi tối đa kRegTrack byte giá trị đầu mỗi giao dịch: thanh ghi cấu hình thường ngắn; dump dài
    // không cần tách thành 32 "thanh ghi" (và regSlot dò tuyến tính -> giảm tải luồng thu, tránh tràn DMA).
    constexpr uint8_t kRegTrack = 8;
    if (!p.read) {
        // Ghi: byte đầu = offset thanh ghi; các byte sau = giá trị (tự tăng offset).
        if (p.ndata >= 1) {
            const uint8_t reg = p.data[0];
            _ptr[p.addr] = reg;
            const uint8_t lim = p.ndata < (uint8_t)(1 + kRegTrack) ? p.ndata : (uint8_t)(1 + kRegTrack);
            for (uint8_t j = 1; j < lim; ++j) {
                RegCell *c = regSlot(p.addr, static_cast<uint8_t>(reg + (j - 1)));
                if (c) {
                    c->wval = p.data[j];
                    c->wn++;
                    c->has_w = true;
                }
            }
        }
    } else {
        // Đọc: dùng con trỏ thanh ghi do pha ghi trước đặt.
        const int16_t base = _ptr[p.addr];
        if (base >= 0) {
            const uint8_t lim = p.ndata < kRegTrack ? p.ndata : kRegTrack;
            for (uint8_t j = 0; j < lim; ++j) {
                RegCell *c = regSlot(p.addr, static_cast<uint8_t>(base + j));
                if (c) {
                    c->rval = p.data[j];
                    c->rn++;
                    c->has_r = true;
                }
            }
        }
    }
}

void Decoder::idle(uint64_t n)
{
    _t += n;
    // Bus nghỉ ở mức cao ổn định: coi như kết thúc giao dịch đang dở.
    if (_in_tx || _bits || _have) {
        commitPhase();
        _in_tx = false;
        _bits = 0;
        _byte = 0;
        _first = false;
        _which_ack = 0;
    }
    _prev_scl = 1;
    _prev_sda = 1;
    _last_packed = 0x01;  // buộc xử lý đầy đủ byte kế (lập lại _prev)
}

void Decoder::lost(uint64_t n)
{
    _lost += n;
    _t += n;
    // Mất mẫu (tràn DMA): không tin được giao dịch đang dở -> bỏ, đồng bộ lại.
    dropPhase();
    _in_tx = false;
    _bits = 0;
    _byte = 0;
    _first = false;
    _which_ack = 0;
    _prev_scl = _prev_sda = -1;
    _last_packed = 0x01;
}

}  // namespace HCCI2CStream
