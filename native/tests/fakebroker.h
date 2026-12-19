// fakebroker.h - a fake broker on its own Unix socket (never the real one's) for the tests of its clients:
// test_broker.cpp, test_nerdlive.cpp. POSIX only.
#pragma once
#include "device/usbmidi.h"
#include "../../src/broker/vtiproto.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace vti;
using Bytes = std::vector<uint8_t>;

namespace {
bool io(int fd, void *p, size_t n, bool wr)
{
    auto *b = (uint8_t *)p;
    while (n) {
        ssize_t r = wr ? ::send(fd, b, n, MSG_NOSIGNAL) : ::recv(fd, b, n, 0);
        if (r <= 0)
            return false;
        b += r, n -= (size_t)r;
    }
    return true;
}

struct Msg {
    uint16_t type;
    Bytes data;
};

// one client at a time; answers like the broker, or stays silent where a test wants a timeout
struct FakeBroker {
    std::string path;
    int lfd = -1, cfd = -1;
    std::thread th;
    std::mutex mu;
    std::vector<Msg> got;
    bool present = true;
    std::atomic<bool> client_gone{false}; // the one client closed its connection (or stop() did)
    std::atomic<bool> answer_control{true}, answer_audio{true}, answer_observe{true};
    std::atomic<int32_t> audio_result{1};
    std::atomic<bool> answer_owner{true};
    std::atomic<uint32_t> plugin_owns{0}; // VTIMSG_OWNER_REPLY: 1 = a plug-in owns the Virus (T6)
    // T7: VTIMSG_WRITTEN after every WRITE (a protocol-6 broker), or only when the test calls report()
    std::atomic<bool> report_writes{false};
    std::atomic<uint32_t> wrote{0}; // data bytes of all WRITE messages so far
    // R11-7: WRITE messages not sent (refused by `refuse_write`), the second u32 of a report unless `short_reports`
    std::atomic<uint32_t> unsent{0};
    std::atomic<bool> short_reports{false};
    std::function<bool(const Bytes &write)> refuse_write; // ep + data; true = refused like a rule 2 write
    void report()
    {
        Bytes r = u32(wrote);
        if (!short_reports) {
            Bytes n = u32(unsent);
            r.insert(r.end(), n.begin(), n.end());
        }
        reply(VTIMSG_WRITTEN, r);
    }
    // optional: own answers to control requests (setup = the 8 setup bytes; empty reply = -1), and SysEx the client
    // writes (USB-MIDI put back together), e.g. a fake Virus answering dump requests with reply_sysex()
    std::function<Bytes(const Bytes &setup)> on_control;
    std::function<void(FakeBroker &, const Bytes &sysex)> on_sysex;
    void reply_sysex(const Bytes &m)
    {
        Bytes rx = {0x86};
        auto pk = usbmidi_pack(m, 3);
        rx.insert(rx.end(), pk.begin(), pk.end());
        for (size_t off = 1; off < rx.size(); off += 1020) { // below VTIMSG_MAX, on packet boundaries
            Bytes part = {0x86};
            part.insert(part.end(), rx.begin() + off, rx.begin() + std::min(rx.size(), off + 1020));
            reply(VTIMSG_RX, part);
        }
    }

    FakeBroker()
    {
        path = (std::filesystem::temp_directory_path() / ("vtitests-broker-" + std::to_string(getpid()) + ".sock")).string();
        ::unlink(path.c_str());
        sockaddr_un sa{};
        sa.sun_family = AF_UNIX;
        snprintf(sa.sun_path, sizeof sa.sun_path, "%s", path.c_str());
        lfd = ::socket(AF_UNIX, SOCK_STREAM, 0);
        if (lfd < 0 || ::bind(lfd, (sockaddr *)&sa, sizeof sa) || ::listen(lfd, 16)) // 16: later connections wait unserved (broker_open_close_from_two_threads)
            std::fprintf(stderr, "  fake broker: cannot listen on %s\n", path.c_str());
        th = std::thread([this] { serve(); });
    }
    ~FakeBroker() { stop(); }
    void stop()
    {
        if (lfd >= 0)
            ::shutdown(lfd, SHUT_RDWR);
        if (cfd >= 0)
            ::shutdown(cfd, SHUT_RDWR);
        if (th.joinable())
            th.join();
        if (cfd >= 0)
            ::close(cfd), cfd = -1;
        if (lfd >= 0)
            ::close(lfd), lfd = -1;
        ::unlink(path.c_str());
    }
    void reply(uint16_t type, const Bytes &d)
    {
        std::lock_guard<std::mutex> g(wmu); // the test thread and the server thread both send
        vtimsg h{type, (uint16_t)d.size()};
        io(cfd, &h, sizeof h, true);
        if (!d.empty())
            io(cfd, (void *)d.data(), d.size(), true);
    }
    static Bytes u32(uint32_t v) { return Bytes{(uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24)}; }
    void serve()
    {
        cfd = ::accept(lfd, nullptr, nullptr);
        if (cfd < 0)
            return;
        Bytes buf(VTIMSG_MAX);
        UsbMidiParser parser([this](uint8_t, int, const Bytes &m) {
            if (on_sysex && !m.empty() && m[0] == 0xF0)
                on_sysex(*this, m);
        });
        vtimsg h;
        while (io(cfd, &h, sizeof h, false) && h.len <= VTIMSG_MAX && (!h.len || io(cfd, buf.data(), h.len, false))) {
            Bytes d(buf.begin(), buf.begin() + h.len);
            {
                std::lock_guard<std::mutex> g(mu);
                got.push_back({h.type, d});
            }
            const bool refused = h.type == VTIMSG_WRITE && refuse_write && refuse_write(d);
            if (h.type == VTIMSG_WRITE && !d.empty()) {
                wrote += (uint32_t)d.size() - 1;
                unsent += refused;
                if (report_writes)
                    report();
            }
            if (h.type == VTIMSG_HELLO)
                reply(VTIMSG_STATE, u32(present ? 1 : 0));
            else if (h.type == VTIMSG_WRITE && d.size() > 1 && !refused)
                parser.feed(d[0], d.data() + 1, d.size() - 1);
            else if (h.type == VTIMSG_CONTROL && on_control && d.size() >= 12) {
                Bytes data = on_control(Bytes(d.begin() + 4, d.begin() + 12));
                Bytes r(d.begin(), d.begin() + 4);
                Bytes res = u32(data.empty() ? (uint32_t)-1 : (uint32_t)data.size());
                r.insert(r.end(), res.begin(), res.end());
                r.insert(r.end(), data.begin(), data.end());
                reply(VTIMSG_CONTROL_REPLY, r);
            } else if (h.type == VTIMSG_CONTROL && answer_control && d.size() >= 12) {
                uint16_t len = (uint16_t)(d[10] | d[11] << 8);
                Bytes r(d.begin(), d.begin() + 4); // seq
                bool in = d[4] & 0x80;
                Bytes res = u32(in ? len : (uint32_t)(d.size() - 12));
                r.insert(r.end(), res.begin(), res.end());
                for (int i = 0; in && i < len; i++)
                    r.push_back((uint8_t)(0xA0 + i));
                reply(VTIMSG_CONTROL_REPLY, r);
            } else if (h.type == VTIMSG_AUDIO && answer_audio)
                reply(VTIMSG_AUDIO_REPLY, u32((uint32_t)audio_result.load()));
            else if (h.type == VTIMSG_OWNER && answer_owner)
                reply(VTIMSG_OWNER_REPLY, u32(plugin_owns));
            else if (h.type == VTIMSG_OBSERVE && answer_observe) {
                reply(VTIMSG_OBSERVE_REPLY, u32(VTI_PROTO_VERSION));
                reply(VTIMSG_OBS_LOG, Bytes{'h', 'i'});
            }
        }
        client_gone = true;
    }
    std::vector<Msg> messages(uint16_t type)
    {
        std::lock_guard<std::mutex> g(mu);
        std::vector<Msg> out;
        for (auto &m : got)
            if (m.type == type)
                out.push_back(m);
        return out;
    }

private:
    std::mutex wmu;
};

template <class F> bool eventually(F f, int ms = 1000)
{
    for (int i = 0; i < ms / 5; i++) {
        if (f())
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return f();
}
} // namespace
