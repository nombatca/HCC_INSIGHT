#include "HCCI2CStream.hpp"

namespace HCCI2CStream {

using HCCI2CAnalyze::AddrStat;
using HCCI2CAnalyze::Phase;

void Decoder::reset()
{
    _prev_scl = _prev_sda = -1;
    _in_tx = _first = false;
    _bits = 0;
    _byte = 0;
    _t = 0;
    _lost = 0;
    _scl_rises = 0;
    _cur = Phase();
    _have = false;
    _which_ack = 0;
    _pending = 0;
    _nstats = 0;
    _total_phases = 0;
    _rhead = _rcount = 0;
}

void Decoder::sample(int scl, int sda)
{
    scl = scl ? 1 : 0;
    sda = sda ? 1 : 0;
    ++_t;
    if (_prev_scl < 0) {
        _prev_scl = scl;
        _prev_sda = sda;
        return;
    }
    const int scl0 = _prev_scl, scl1 = scl;
    const int sda0 = _prev_sda, sda1 = sda;
    _prev_scl = scl;
    _prev_sda = sda;

    if (scl1 && !scl0) {
        ++_scl_rises;
    }

    // START / STOP: SDA đổi mức khi SCL cao.
    if (scl0 && scl1 && sda0 != sda1) {
        if (sda0 && !sda1) {
            startOrRestart();
        } else {
            stop();
        }
        return;
    }
    // Chỉ lấy mẫu bit tại cạnh lên SCL trong lúc giao dịch.
    if (!_in_tx || !(scl1 && !scl0)) {
        return;
    }
    if (_bits < 8) {
        _byte = static_cast<uint8_t>((_byte << 1) | sda1);
        ++_bits;
        if (_bits == 8) {
            onByte(_byte, _first);
        }
    } else {
        onAck(sda1 == 0);  // ACK = SDA kéo thấp ở nhịp thứ 9
        _bits = 0;
        _byte = 0;
        _first = false;
    }
}

void Decoder::startOrRestart()
{
    commitPhase();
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
}

void Decoder::onByte(uint8_t val, bool is_addr)
{
    if (is_addr) {
        commitPhase();
        _cur = Phase();
        _cur.addr = static_cast<uint8_t>(val >> 1);
        _cur.read = (val & 1) != 0;
        _cur.t_sample = static_cast<int>(_t);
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
}

}  // namespace HCCI2CStream
