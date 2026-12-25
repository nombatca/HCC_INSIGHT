#include "HCCI2CAnalyze.hpp"

namespace HCCI2CAnalyze {

using HCCI2CScope::Event;

std::vector<Phase> parse(const std::vector<Event> &ev)
{
    std::vector<Phase> out;
    Phase cur;
    bool have = false;   // cur đang mở (đã thấy byte địa chỉ)
    int which_ack = 0;   // ACK kế thuộc về: 0 = không, 1 = byte địa chỉ, 2 = byte dữ liệu
    uint8_t pending = 0; // byte dữ liệu đang chờ ACK
    bool last_restart = false; // START/RESTART gần nhất là repeated START?

    auto flush = [&]() {
        if (have) {
            out.push_back(cur);
            have = false;
        }
    };

    for (const Event &e : ev) {
        switch (e.type) {
        case Event::Start:
        case Event::Restart:
            flush();
            cur = Phase();
            which_ack = 0;
            last_restart = (e.type == Event::Restart);
            break;
        case Event::Stop:
            flush();
            which_ack = 0;
            last_restart = false;
            break;
        case Event::Byte:
            if (e.addr) {
                // Byte địa chỉ: mở pha mới (đóng pha trước nếu còn, dù thường đã có START/RESTART).
                flush();
                cur = Phase();
                cur.addr = static_cast<uint8_t>(e.value >> 1);
                cur.read = (e.value & 1) != 0;
                cur.t_sample = e.i0;
                cur.restart = last_restart;
                have = true;
                which_ack = 1;
            } else if (have) {
                // Byte dữ liệu: chờ ACK rồi mới ghi (để khớp data_ack).
                pending = e.value;
                which_ack = 2;
            }
            break;
        case Event::Ack:
        case Event::Nack: {
            const bool ack = (e.type == Event::Ack);
            if (which_ack == 1 && have) {
                cur.addr_ack = ack;
            } else if (which_ack == 2 && have) {
                if (cur.ndata < kMaxData) {
                    cur.data[cur.ndata] = pending;
                    cur.data_ack[cur.ndata] = ack;
                    cur.ndata++;
                } else {
                    cur.truncated = true;
                }
            }
            which_ack = 0;
            break;
        }
        }
    }
    flush();
    return out;
}

std::vector<AddrStat> stats(const std::vector<Phase> &phases)
{
    std::vector<AddrStat> out;
    for (const Phase &p : phases) {
        AddrStat *s = nullptr;
        for (AddrStat &a : out) {
            if (a.addr == p.addr) {
                s = &a;
                break;
            }
        }
        if (s == nullptr) {
            AddrStat a;
            a.addr = p.addr;
            out.push_back(a);
            s = &out.back();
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
    return out;
}

}  // namespace HCCI2CAnalyze
