// The POSIX broker's handling of client messages (src/broker/vtibroker_posix.c, through brokerharness.c): a socketpair
// is one client, the device is a stub. Linux only (own binary brokertests); nothing here opens USB.
#include "check.h"
#include <chrono>
#include <cstring>
#include <functional>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>
extern "C" {
#include "owner.h"
#include "vtiproto.h"
void bh_device(int open);
void bh_serve(int fd);
int bh_clients(void);
int bh_observers(void);
int bh_writes(uint8_t *last, int *len);
void bh_busy(int on);
int bh_inside(void);
int bh_stopped(void);
int bh_send(int fd, int len);
int bh_controls(void);
void bh_hubs(const char *t);
void bh_streaming(int on);
void bh_hold_stop(int on);
int bh_in_stop(void);
void bh_rx(const uint8_t *data, int len);
int bh_close(int stuck);
int bh_open(void);
int bh_opening(void);
void bh_signal(void);
int bh_exited(void);
void bh_restart(void);
void bh_unlinked(void);
int bh_is_streaming(void);
void bh_pause_audio(void);
int bh_paused(void);
}

namespace {
int client() // the test's end of a new broker client
{
    int s[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, s))
        return -1;
    bh_serve(s[1]);
    return s[0];
}

void msg(int fd, uint16_t type, const std::vector<uint8_t> &payload)
{
    vtimsg h{type, (uint16_t)payload.size()};
    std::vector<uint8_t> b((uint8_t *)&h, (uint8_t *)&h + sizeof h);
    b.insert(b.end(), payload.begin(), payload.end());
    CHECK_EQ(::write(fd, b.data(), b.size()), (ssize_t)b.size());
}

bool until(const std::function<bool()> &f, int ms = 2000)
{
    for (int i = 0; i < ms; i++) {
        if (f())
            return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return f();
}

// the reply to one control request (seq), -2 when none comes within `ms`
int control_reply(int fd, uint32_t seq, int ms)
{
    for (;;) {
        pollfd p{fd, POLLIN, 0};
        vtimsg h;
        uint8_t b[VTIMSG_MAX];
        if (poll(&p, 1, ms) != 1 || ::read(fd, &h, sizeof h) != (ssize_t)sizeof h)
            return -2;
        for (size_t got = 0; got < h.len;) {
            const ssize_t r = ::read(fd, b + got, h.len - got);
            if (r <= 0)
                return -2;
            got += (size_t)r;
        }
        uint32_t s;
        memcpy(&s, b, 4);
        if (h.type == VTIMSG_CONTROL_REPLY && h.len >= 8 && s == seq)
            return 0;
    }
}

// true once the broker has handled everything this client sent so far: one client's messages are handled in order on
// its reader thread, so the reply to a control request (a standard GET_DESCRIPTOR read) comes after all of them.
// Replaces "sleep, then check that nothing happened": a slow broker can no longer pass by handling a message late.
bool handled(int fd, uint32_t seq)
{
    msg(fd, VTIMSG_CONTROL, {(uint8_t)seq, (uint8_t)(seq >> 8), 0, 0, 0x80, 0x06, 0x00, 0x01, 0x00, 0x00, 0x12, 0x00});
    return control_reply(fd, seq, 2000) == 0;
}

// every test starts from a quiet broker: a failed test before it can leave clients still being served (and owning
// the Virus), busy on, or the fake device open; without this one failure hid the next test's catch (audit 2026-12-09)
void fresh()
{
    CHECK(until([] { return bh_clients() == 0; }, 10000));
    bh_busy(0);
    bh_device(0);
}

void hello(int fd, const std::string &name)
{
    std::vector<uint8_t> p = {VTI_PROTO_VERSION, 0, 0, 0};
    p.insert(p.end(), name.begin(), name.end());
    msg(fd, VTIMSG_HELLO, p);
}

// the text of the next VTIMSG_INFO the client gets (other messages are skipped), "<none>" when none comes within 2 s
std::string next_info(int fd)
{
    for (;;) {
        pollfd p{fd, POLLIN, 0};
        vtimsg h;
        uint8_t b[VTIMSG_MAX];
        if (poll(&p, 1, 2000) != 1 || ::read(fd, &h, sizeof h) != (ssize_t)sizeof h)
            return "<none>";
        for (size_t got = 0; got < h.len;) {
            const ssize_t r = ::read(fd, b + got, h.len - got);
            if (r <= 0)
                return "<none>";
            got += (size_t)r;
        }
        if (h.type == VTIMSG_INFO)
            return std::string((const char *)b, h.len);
    }
}

// the next VTIMSG_STATE the client gets (other messages are skipped), -1 when none comes within 2 s
int next_state(int fd)
{
    for (;;) {
        pollfd p{fd, POLLIN, 0};
        vtimsg h;
        uint8_t b[VTIMSG_MAX];
        if (poll(&p, 1, 2000) != 1 || ::read(fd, &h, sizeof h) != (ssize_t)sizeof h)
            return -1;
        for (size_t got = 0; got < h.len;) {
            const ssize_t r = ::read(fd, b + got, h.len - got);
            if (r <= 0)
                return -1;
            got += (size_t)r;
        }
        if (h.type == VTIMSG_STATE && h.len >= 4)
            return b[0];
    }
}

int writes()
{
    uint8_t b[VTIMSG_MAX];
    int n;
    return bh_writes(b, &n);
}
} // namespace

TEST(broker_second_observe_keeps_one_observer)
{
    fresh();
    // B1: a second OBSERVE attached a second queue and writer; the first stayed in the observer list after the client
    // was freed (its writer then wrote to freed memory)
    int fd = client();
    msg(fd, VTIMSG_OBSERVE, {0});
    msg(fd, VTIMSG_OBSERVE, {0});
    CHECK(until([] { return bh_observers() >= 1; }));
    // an observer gets no reply to anything (read-only), so no handled() barrier here: a short wait instead
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    CHECK_EQ(bh_observers(), 1);
    close(fd);
    CHECK(until([] { return bh_clients() == 0; }));
    CHECK_EQ(bh_observers(), 0);
}

TEST(broker_write_never_passes_original_patch)
{
    fresh();
    // B3 (rule 2): the plug-in's sendguard.h rule for every client - a write carrying Multi "Original Patch" (72 00 03)
    // or status F4 is refused whole; other writes reach the Virus
    bh_device(1);
    int fd = client();
    const std::vector<uint8_t> note = {0x06, 0x29, 0x90, 0x3C, 0x64};
    const std::vector<uint8_t> orig = {0x06, 0x24, 0xF0, 0x00, 0x20, 0x24, 0x33, 0x01, 0x10,
                                       0x24, 0x72, 0x00, 0x03, 0x26, 0x05, 0xF7, 0x00};
    msg(fd, VTIMSG_WRITE, note);
    CHECK(until([] { return writes() == 1; }));
    msg(fd, VTIMSG_WRITE, orig);
    msg(fd, VTIMSG_WRITE, {0x06, 0x2F, 0xF4, 0x00, 0x00});
    msg(fd, VTIMSG_WRITE, note);
    CHECK(until([] { return writes() == 2; }));
    uint8_t last[VTIMSG_MAX];
    int n = 0;
    CHECK_EQ(bh_writes(last, &n), 2);
    CHECK_EQ(n, 4);
    CHECK_EQ(last[0], 0x29);
    close(fd);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_owner_hands_over_on_observe_and_close)
{
    fresh();
    // B11 (the POSIX side of B6): the owning plug-in becomes an observer -> the next waiting plug-in owns the Virus;
    // when that one leaves, the next one
    bh_device(1);
    int a = client(), b = client(), c = client();
    hello(a, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(a), 1);
    hello(b, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(b), 2);
    hello(c, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(c), 2);
    msg(a, VTIMSG_OBSERVE, {0});
    CHECK_EQ(next_state(b), 1);
    close(b);
    CHECK_EQ(next_state(c), 1);
    close(a);
    close(c);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_next_owner_is_the_longest_waiting)
{
    fresh();
    // T23: the next owner was the waiting plug-in in the lowest slot; slots are reused, so a plug-in that came later
    // into a freed lower slot jumped ahead of one that had waited longer
    bh_device(1);
    int a = client(), gap = client(), b = client();
    hello(a, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(a), 1);
    hello(b, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(b), 2);
    close(gap); // frees the slot between a and b
    CHECK(until([] { return bh_clients() == 2; }));
    int c = client(); // takes the freed lower slot
    hello(c, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(c), 2);
    close(a);
    CHECK_EQ(next_state(b), 1); // b has waited longest
    close(b);
    CHECK_EQ(next_state(c), 1);
    close(c);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_second_hello_changes_nothing)
{
    fresh();
    // B11 (the POSIX side of B6): the name and the owner are decided with the first HELLO; a client that says it is
    // the plug-in later does not take the Virus from the plug-in that comes next
    bh_device(1);
    int cc = client(), p = client();
    hello(cc, "tirevive-cc");
    CHECK_EQ(next_state(cc), 1);
    hello(cc, VTI_PLUGIN_NAME);
    CHECK(handled(cc, 100)); // the second HELLO is handled
    hello(p, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(p), 1); // the owner, not waiting
    close(cc);
    close(p);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}


TEST(broker_busy_write_does_not_hold_control_requests)
{
    fresh();
    // T5 (R12-5): a write waiting on a busy Virus held the global device lock, so another client's control request
    // (and audio, close, the dead-device check) waited for it. Now only the TX path waits; one message stays whole
    // on the wire, so a second client's write waits for the first message to end.
    bh_device(1);
    bh_busy(1);
    int a = client(), b = client();
    msg(a, VTIMSG_WRITE, {0x06, 0x29, 0x90, 0x3C, 0x64});
    CHECK(until([] { return bh_inside() == 1; }));
    // GET_DESCRIPTOR (device), a standard read
    msg(b, VTIMSG_CONTROL, {7, 0, 0, 0, 0x80, 0x06, 0x00, 0x01, 0x00, 0x00, 0x12, 0x00});
    CHECK_EQ(control_reply(b, 7, 1000), 0);
    msg(b, VTIMSG_WRITE, {0x06, 0x29, 0x80, 0x3C, 0x00});
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK_EQ(writes(), 1); // b's message waits: never inside a's
    bh_busy(0);
    CHECK(until([] { return writes() == 2 && bh_inside() == 0; }));
    close(a);
    close(b);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

// audit 2026-11-29 #6: an observer that no longer reads has its writer thread waiting in send() (no timeout, by
// design). When that client then ended its connection badly, obs_detach waited for the writer for good: the client
// slot stayed taken and the broker never went idle.
TEST(broker_observer_that_stopped_reading_can_still_leave)
{
    fresh();
    bh_device(1);
    int obs = client(), w = client();
    msg(obs, VTIMSG_OBSERVE, {1}); // with traffic
    CHECK(until([] { return bh_observers() == 1; }));
    // the harness has no device traffic to copy: the broker's log lines fill the observer's socket and queue
    // (one line per refused write, about 1 MB in all)
    for (int i = 0; i < 12000; i++)
        msg(w, VTIMSG_WRITE, {0x05, 0x19, 0x90, 0x3C, 0x64});
    msg(w, VTIMSG_WRITE, {0x06, 0x29, 0x80, 0x3C, 0x00});
    CHECK(until([] { return writes() == 1; }, 10000));
    const vtimsg bad{VTIMSG_WRITE, 5000}; // longer than a message may be: the broker ends this client
    CHECK_EQ(::write(obs, &bad, sizeof bad), (ssize_t)sizeof bad);
    CHECK(until([] { return bh_clients() == 1; }, 3000));
    close(obs);
    close(w);
    CHECK(until([] { return bh_clients() == 0; }, 3000));
    bh_device(0);
}

// audit 2026-11-29 #5: the rule 2 helpers had tests (test_ctrlguard.cpp), their use in the client thread had none:
// with the checks taken out there, every test still passed. These fail then.
TEST(broker_refused_control_request_never_reaches_the_virus)
{
    fresh();
    bh_device(1);
    int fd = client();
    const int before = bh_controls();
    // GET_DESCRIPTOR (device), a standard read: passes, so the count is one that moves
    msg(fd, VTIMSG_CONTROL, {7, 0, 0, 0, 0x80, 0x06, 0x00, 0x01, 0x00, 0x00, 0x12, 0x00});
    CHECK_EQ(control_reply(fd, 7, 1000), 0);
    CHECK_EQ(bh_controls(), before + 1);
    // a vendor request to the device (the flash protocol uses these, E026/E040), one that reads and a class request
    msg(fd, VTIMSG_CONTROL, {8, 0, 0, 0, 0x40, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
    CHECK_EQ(control_reply(fd, 8, 1000), 0); // answered (with an error), not passed on
    msg(fd, VTIMSG_CONTROL, {9, 0, 0, 0, 0xC0, 0x01, 0x00, 0x00, 0x00, 0x00, 0x04, 0x00});
    CHECK_EQ(control_reply(fd, 9, 1000), 0);
    msg(fd, VTIMSG_CONTROL, {10, 0, 0, 0, 0x21, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
    CHECK_EQ(control_reply(fd, 10, 1000), 0);
    CHECK_EQ(bh_controls(), before + 1);
    close(fd);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_write_to_another_endpoint_never_reaches_the_virus)
{
    fresh();
    bh_device(1);
    int fd = client();
    msg(fd, VTIMSG_WRITE, {0x05, 0x19, 0x90, 0x3C, 0x64}); // the MIDI port's endpoint
    msg(fd, VTIMSG_WRITE, {0x86, 0x29, 0x90, 0x3C, 0x64}); // an IN endpoint
    msg(fd, VTIMSG_WRITE, {0x02, 0x00, 0x00, 0x00, 0x00}); // the audio OUT endpoint
    msg(fd, VTIMSG_WRITE, {0x06, 0x29, 0x80, 0x3C, 0x00}); // the plug-in channel: the only one that passes
    CHECK(handled(fd, 100)); // all four writes are handled
    uint8_t last[VTIMSG_MAX];
    int n = 0;
    CHECK_EQ(bh_writes(last, &n), 1);
    CHECK_EQ(n, 4);
    CHECK_EQ(last[1], 0x80);
    close(fd);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_switches_the_notes_off_when_a_player_goes)
{
    fresh();
    // a DAW that crashed cannot send its note-offs: the broker does, but only for a client that played notes
    bh_device(1);
    int quiet = client();
    msg(quiet, VTIMSG_WRITE, {0x06, 0x2B, 0xB0, 0x07, 0x64}); // a controller, no note
    CHECK(until([] { return writes() == 1; }));
    close(quiet);
    CHECK(until([] { return bh_clients() == 0; }));
    CHECK_EQ(writes(), 1);
    int player = client();
    msg(player, VTIMSG_WRITE, {0x06, 0x29, 0x90, 0x3C, 0x64});
    CHECK(until([] { return writes() == 2; }));
    close(player);
    CHECK(until([] { return bh_clients() == 0; }));
    uint8_t last[VTIMSG_MAX];
    int n = 0;
    CHECK_EQ(bh_writes(last, &n), 3);
    CHECK_EQ(n, 128); // sustain off + All Notes Off on 16 channels
    CHECK_EQ(last[2], 64);
    bh_device(0);
}

TEST(broker_busy_write_stops_when_its_client_goes)
{
    fresh();
    // T5: the retry loop keeps a message whole while the client is there; a client that left does not hold the TX
    // path for the whole bound
    bh_device(1);
    bh_busy(1);
    int a = client();
    msg(a, VTIMSG_WRITE, {0x06, 0x29, 0x90, 0x3C, 0x64});
    CHECK(until([] { return bh_inside() == 1; }));
    close(a);
    CHECK(until([] { return bh_stopped() == 1; }));
    bh_busy(0);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

namespace {
// the u32 of the next message of `type` (others skipped), -1 when none comes within `ms`
int reply_u32(int fd, uint16_t type, int ms = 1000)
{
    for (;;) {
        pollfd p{fd, POLLIN, 0};
        vtimsg h;
        uint8_t b[VTIMSG_MAX];
        if (poll(&p, 1, ms) != 1 || ::read(fd, &h, sizeof h) != (ssize_t)sizeof h)
            return -1;
        for (size_t got = 0; got < h.len;) {
            const ssize_t r = ::read(fd, b + got, h.len - got);
            if (r <= 0)
                return -1;
            got += (size_t)r;
        }
        if (h.type == type && h.len >= 4)
            return b[0];
    }
}

uint8_t last_byte() // the third byte of the last write that reached the Virus (the note number of a note-on)
{
    uint8_t b[VTIMSG_MAX];
    int n;
    bh_writes(b, &n);
    return n >= 3 ? b[2] : 0;
}

const std::vector<uint8_t> kSxOpen = {0x06, 0x34, 0xF0, 0x00, 0x20}; // a dump starts on cable 3, no F7 yet
const std::vector<uint8_t> kSxEnd = {0x06, 0x35, 0xF7, 0x00, 0x00};
std::vector<uint8_t> note(uint8_t n) { return {0x06, 0x29, 0x90, n, 0x64}; }
} // namespace

TEST(broker_tells_whether_a_plugin_owns_the_virus)
{
    fresh();
    // T6 (R11-1): the Control Center asks before bulk work; only a plug-in other than the asker counts
    bh_device(1);
    int cc = client();
    hello(cc, "TI Revive Control Center");
    msg(cc, VTIMSG_OWNER, {});
    CHECK_EQ(reply_u32(cc, VTIMSG_OWNER_REPLY), 0);
    int p = client();
    hello(p, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(p), 1);
    msg(cc, VTIMSG_OWNER, {});
    CHECK_EQ(reply_u32(cc, VTIMSG_OWNER_REPLY), 1);
    msg(p, VTIMSG_OWNER, {});
    CHECK_EQ(reply_u32(p, VTIMSG_OWNER_REPLY), 0);
    close(p);
    CHECK(until([] { return bh_clients() == 1; }));
    msg(cc, VTIMSG_OWNER, {});
    CHECK_EQ(reply_u32(cc, VTIMSG_OWNER_REPLY), 0);
    close(cc);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_open_sysex_holds_other_clients_until_f7)
{
    fresh();
    // T6 (R12-3): the Virus has one parser for all cables but 5 (E252); another client's message inside a dump in
    // pieces would end or corrupt it. The holder's own events still go.
    bh_device(1);
    int a = client(), b = client();
    msg(a, VTIMSG_WRITE, kSxOpen);
    CHECK(until([] { return writes() == 1; }));
    msg(b, VTIMSG_WRITE, note(0x3C));
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    msg(a, VTIMSG_WRITE, note(0x40));
    CHECK(until([] { return writes() == 2; }));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK_EQ(writes(), 2); // b still waits
    CHECK_EQ(last_byte(), 0x40);
    msg(a, VTIMSG_WRITE, kSxEnd);
    CHECK(until([] { return writes() == 4; }));
    CHECK_EQ(last_byte(), 0x3C); // b's, after the F7
    close(a);
    close(b);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_open_sysex_hold_ends_when_its_client_dies)
{
    fresh();
    // T6 (R12-9): a client that died inside its SysEx holds nobody; the broker sends nothing to close it (no F7 is
    // known to be harmless, E596)
    bh_device(1);
    int a = client(), b = client();
    msg(a, VTIMSG_WRITE, kSxOpen);
    CHECK(until([] { return writes() == 1; }));
    msg(b, VTIMSG_WRITE, note(0x3C));
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    CHECK_EQ(writes(), 1);
    const auto t0 = std::chrono::steady_clock::now();
    close(a);
    CHECK(until([] { return writes() == 2; }));
    CHECK(std::chrono::steady_clock::now() - t0 < std::chrono::milliseconds(1000));
    CHECK_EQ(last_byte(), 0x3C); // b's note, nothing in between
    close(b);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_refused_sysex_holds_nobody)
{
    fresh();
    // review item 53: the start of a SysEx that rule 2 refused never reached the Virus, but the client's next note took
    // it for open and held the others
    bh_device(1);
    int a = client(), b = client();
    msg(a, VTIMSG_WRITE, {0x06, 0x24, 0xF0, 0x00, 0x20, 0x24, 0x33, 0x01, 0x10, 0x24, 0x72, 0x00, 0x03});
    msg(a, VTIMSG_WRITE, note(0x40));
    CHECK(until([] { return writes() == 1; }));
    msg(b, VTIMSG_WRITE, note(0x3C));
    CHECK(until([] { return writes() == 2; }, 1500)); // held, it came after 2 s
    CHECK_EQ(last_byte(), 0x3C);
    close(a);
    close(b);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_open_sysex_hold_is_bounded)
{
    fresh();
    // T6: a SysEx that stays open (a client stuck mid-dump) holds the others at most 2 s, and a stale one (nothing
    // from its client for 2 s) holds nobody any more
    bh_device(1);
    int a = client(), b = client();
    msg(a, VTIMSG_WRITE, kSxOpen);
    CHECK(until([] { return writes() == 1; }));
    msg(b, VTIMSG_WRITE, note(0x3C));
    std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    CHECK_EQ(writes(), 1);
    CHECK(until([] { return writes() == 2; }, 5000));
    msg(b, VTIMSG_WRITE, note(0x3E));
    CHECK(until([] { return writes() == 3; }, 1500));
    close(a);
    close(b);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

namespace {
// the u32 of the next VTIMSG_WRITTEN (others skipped), -1 when none comes within `ms`; `unsent`: its second u32
int64_t next_written(int fd, int ms = 1000, uint32_t *unsent = nullptr)
{
    for (;;) {
        pollfd p{fd, POLLIN, 0};
        vtimsg h;
        uint8_t b[VTIMSG_MAX];
        if (poll(&p, 1, ms) != 1 || ::read(fd, &h, sizeof h) != (ssize_t)sizeof h)
            return -1;
        for (size_t got = 0; got < h.len;) {
            const ssize_t r = ::read(fd, b + got, h.len - got);
            if (r <= 0)
                return -1;
            got += (size_t)r;
        }
        uint32_t v;
        memcpy(&v, b, 4);
        if (h.type == VTIMSG_WRITTEN && h.len >= 4) {
            if (unsent)
                memcpy(unsent, b + 4, h.len >= 8 ? 4 : 0);
            return v;
        }
    }
}
} // namespace

TEST(broker_reports_each_write_done)
{
    fresh();
    // T7 (R3-3, R12-2): a protocol-6 client hears when each WRITE is handled - the running count of its data bytes -,
    // a refused one too, and a write the Virus still refuses only once it took it
    bh_device(1);
    int a = client();
    hello(a, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(a), 1);
    uint32_t unsent = 99;
    msg(a, VTIMSG_WRITE, note(0x3C));
    CHECK_EQ(next_written(a, 1000, &unsent), 4);
    CHECK_EQ(unsent, 0u);
    msg(a, VTIMSG_WRITE, {0x06, 0x2F, 0xF4, 0x00, 0x00}); // rule 2: refused, still reported
    CHECK_EQ(next_written(a, 1000, &unsent), 8);
    CHECK_EQ(unsent, 1u); // R11-7: the count of WRITE messages not sent tells the client so (a restore ends)
    msg(a, VTIMSG_WRITE, {0x07, 0x2F, 0x00, 0x00, 0x00}); // rule 2: not the plug-in endpoint
    CHECK_EQ(next_written(a, 1000, &unsent), 12);
    CHECK_EQ(unsent, 2u);
    bh_busy(1);
    msg(a, VTIMSG_WRITE, note(0x3E));
    CHECK(until([] { return bh_inside() == 1; }));
    CHECK_EQ(next_written(a, 100), -1); // still below us
    bh_busy(0);
    CHECK_EQ(next_written(a, 1000, &unsent), 16);
    CHECK_EQ(unsent, 2u);
    close(a);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_old_client_gets_no_write_reports)
{
    fresh();
    // T7: a client of protocol 5 or older (and one without HELLO) gets no VTIMSG_WRITTEN: nothing it does not know
    bh_device(1);
    int a = client(), b = client();
    std::vector<uint8_t> p = {5, 0, 0, 0};
    const std::string name = "old client";
    p.insert(p.end(), name.begin(), name.end());
    msg(a, VTIMSG_HELLO, p);
    CHECK_EQ(next_state(a), 1);
    msg(a, VTIMSG_WRITE, note(0x3C));
    msg(b, VTIMSG_WRITE, note(0x3E));
    CHECK(until([] { return writes() == 2; }));
    CHECK_EQ(next_written(a, 200), -1);
    CHECK_EQ(next_written(b, 200), -1);
    close(a);
    close(b);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_send_refuses_a_message_longer_than_the_protocol)
{
    fresh();
    // review A10: the 16-bit header length wrapped and the client read the rest of the payload as the next messages
    int s[2];
    CHECK(socketpair(AF_UNIX, SOCK_STREAM, 0, s) == 0);
    CHECK_EQ(bh_send(s[1], VTIMSG_MAX + 1), -1);
    pollfd p{s[0], POLLIN, 0};
    CHECK_EQ(poll(&p, 1, 0), 0); // nothing was sent
    CHECK_EQ(bh_send(s[1], 4), 0);
    close(s[0]);
    close(s[1]);
}

// the INFO after HELLO names the hubs above the open Virus (hubpath.h, E660), and none when it is on the computer's own
// port; the plug-in shows a notice from it
TEST(brokermsg_info_names_hubs)
{
    fresh();
    bh_device(1);
    bh_hubs("Generic USB Hub (05e3:0610, USB 2.0)");
    const int fd = client();
    hello(fd, "TI Revive Virus Control");
    const std::string info = next_info(fd);
    CHECK(info.rfind("version=", 0) == 0);
    CHECK(info.find("\thub=Generic USB Hub (05e3:0610, USB 2.0)") != std::string::npos);
    close(fd);
    CHECK(until([] { return bh_clients() == 0; }, 10000));
    bh_hubs("");
    const int fd2 = client();
    hello(fd2, "TI Revive Virus Control");
    CHECK(next_info(fd2).find("hub=") == std::string::npos);
    close(fd2);
    bh_device(0);
}

// the type of the next message a client gets within `ms`, -1 when none comes; `first` = its first payload byte
static int next_type(int fd, int ms, uint8_t *first = nullptr)
{
    pollfd p{fd, POLLIN, 0};
    vtimsg h;
    uint8_t b[VTIMSG_MAX];
    if (poll(&p, 1, ms) != 1 || ::read(fd, &h, sizeof h) != (ssize_t)sizeof h)
        return -1;
    for (size_t got = 0; got < h.len;) {
        const ssize_t r = ::read(fd, b + got, h.len - got);
        if (r <= 0)
            return -1;
        got += (size_t)r;
    }
    if (first)
        *first = b[0];
    return h.type;
}

TEST(broker_audio_stop_of_a_leaving_owner_does_not_hold_the_replies)
{
    fresh();
    // audit 2026-12-22 #9: the owner's audio was stopped under the client-list lock, so a slow stop kept the Virus'
    // replies from every other client. The next program's plug-in still gets the Virus only after the stop
    bh_device(1);
    int owner = client(), next = client(), cc = client();
    hello(owner, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(owner), 1);
    hello(next, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(next), 2);
    CHECK_EQ(next_type(next, 2000), VTIMSG_INFO);
    hello(cc, "tirevive-cc");
    CHECK_EQ(next_state(cc), 1);
    CHECK_EQ(next_type(cc, 2000), VTIMSG_INFO);
    bh_streaming(1);
    bh_hold_stop(1);
    close(owner);
    CHECK(until([] { return bh_in_stop() == 1; }));
    std::thread reader([] {
        const uint8_t note[4] = {0x29, 0x90, 60, 100};
        bh_rx(note, 4);
    });
    CHECK_EQ(next_type(cc, 2000), VTIMSG_RX);
    CHECK_EQ(next_type(next, 50), -1); // no STATE 1 yet: it would start its audio on the old stream
    msg(cc, VTIMSG_OWNER, {});
    uint8_t owned = 0;
    CHECK_EQ(next_type(cc, 2000, &owned), VTIMSG_OWNER_REPLY);
    CHECK_EQ(owned, 1); // no gap in which a restore would think the Virus is free
    bh_hold_stop(0);
    CHECK_EQ(next_state(next), 1);
    reader.join();
    close(next);
    close(cc);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_streaming(0);
    bh_device(0);
}

TEST(broker_close_leaves_the_handle_open_under_lost_transfers)
{
    fresh();
    // audit #9: after a stop that gave up, closing the USB handle would free what libusb still works on
    for (int stuck : {0, 1}) {
        bh_device(1);
        CHECK_EQ(bh_close(stuck), stuck);
    }
}

TEST(broker_serves_clients_while_the_virus_refuses_the_handshake)
{
    fresh();
    // audit 2026-12-22 #10: the open held both device locks for up to 30 s, so a client got no state and no answer
    bh_busy(1);
    int opened = -1;
    std::thread dev([&] { opened = bh_open(); });
    CHECK(until([] { return bh_opening() == 1; }));
    int fd = client();
    hello(fd, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(fd), 0); // not open yet
    CHECK(handled(fd, 200));
    CHECK_EQ(bh_opening(), 1);
    bh_busy(0); // the Virus takes the handshake after all: the same open goes through
    dev.join();
    CHECK_EQ(opened, 1);
    CHECK_EQ(next_state(fd), 1);
    close(fd);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_exit_ends_a_refused_open_and_waits_for_its_give_back)
{
    fresh();
    // audit #10: SIGTERM waited for the whole open (30 s); and it must not exit in the middle of it either, the Virus'
    // interfaces would not go back to snd-usb-audio
    bh_busy(1);
    int opened = -1;
    std::thread dev([&] { opened = bh_open(); });
    CHECK(until([] { return bh_opening() == 1; }));
    std::this_thread::sleep_for(std::chrono::milliseconds(20)); // refused at least once: the locks are free
    bh_signal();
    CHECK(until([] { return bh_exited() != 0; }));
    CHECK_EQ(bh_exited(), 1);
    bh_busy(0);
    dev.join();
    CHECK(until([] { return bh_exited() != 0; }));
    CHECK_EQ(opened, 0);
    bh_restart();
    bh_device(0);
}

TEST(broker_exit_ends_the_unlink_a_busy_virus_refuses)
{
    fresh();
    // audit 2026-12-22 #20: the unlink after the last user left was tried for 30 s, and SIGTERM waited for it
    bh_device(1);
    int fd = client();
    hello(fd, VTI_PLUGIN_NAME);
    CHECK_EQ(next_state(fd), 1);
    bh_busy(1);
    close(fd);
    CHECK(until([] { return bh_inside() == 1; }));
    bh_signal();
    CHECK(until([] { return bh_exited() != 0; }));
    bh_busy(0);
    CHECK(until([] { return bh_exited() != 0; }));
    bh_restart();
    bh_device(0);
}

TEST(broker_link_of_a_client_that_left_ends_and_its_message_is_not_sent)
{
    fresh();
    // audit #20: the link before a client's first message was tried for 30 s though the client was gone, and every
    // other client's write waited behind it; without the link its message must not reach the Virus either
    bh_device(1);
    bh_unlinked();
    bh_busy(1);
    int fd = client();
    msg(fd, VTIMSG_WRITE, {0x06, 0x2B, 0xB0, 0x07, 0x64}); // a controller: no notes off afterwards
    CHECK(until([] { return bh_inside() == 1; }));
    close(fd);
    CHECK(until([] { return bh_clients() == 0; }));
    CHECK_EQ(writes(), 0);
    bh_busy(0);
    CHECK(until([] { return bh_clients() == 0; }));
    bh_device(0);
}

TEST(broker_audio_just_started_survives_another_client_leaving)
{
    fresh();
    // audit 2026-12-22 #22: without a plug-in the last client with audio stops the stream when it leaves. One that asked
    // for audio at that moment was not counted yet: it got "streaming" and the stream was stopped
    bh_device(1);
    bh_streaming(1);
    int a = client(), b = client();
    hello(a, "tirevive-cc");
    CHECK_EQ(next_state(a), 1);
    CHECK_EQ(next_type(a, 2000), VTIMSG_INFO);
    hello(b, "tirevive-cc");
    CHECK_EQ(next_state(b), 1);
    CHECK_EQ(next_type(b, 2000), VTIMSG_INFO);
    uint8_t r = 0;
    msg(a, VTIMSG_AUDIO, {1, 0, 0, 0});
    CHECK_EQ(next_type(a, 2000, &r), VTIMSG_AUDIO_REPLY);
    CHECK_EQ(r, 1);
    bh_pause_audio();
    msg(b, VTIMSG_AUDIO, {1, 0, 0, 0});
    CHECK(until([] { return bh_paused() == 1; }));
    close(a);
    CHECK_EQ(next_type(b, 3000, &r), VTIMSG_AUDIO_REPLY);
    CHECK_EQ(r, 1);
    CHECK_EQ(bh_is_streaming(), 1);
    close(b); // the last one: now it stops
    CHECK(until([] { return bh_is_streaming() == 0; }));
    CHECK(until([] { return bh_clients() == 0; }));
    bh_streaming(0);
    bh_device(0);
}
