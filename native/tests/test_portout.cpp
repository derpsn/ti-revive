// What the broker's output ports turn a program's MIDI bytes into (portout.h, #65): whole messages as USB-MIDI packets
// for the port's cable, running status and realtime bytes as MIDI allows, F4/F5 dropped (E622). Hardware-free.
#include "check.h"
#include <vector>
extern "C" {
#include "portout.h"
}

namespace {
typedef std::vector<uint8_t> bytes;

// every message the core hands on, as its packets
std::vector<bytes> run(uint8_t cable, std::vector<bytes> reads)
{
    static vti_portout p; // big (the SysEx buffer): not on the stack
    vti_portout_init(&p, cable);
    std::vector<bytes> out;
    for (auto &r : reads)
        vti_portout_feed(
            &p, r.data(), (int)r.size(),
            [](void *u, const uint8_t *pk, int n) { ((std::vector<bytes> *)u)->push_back(bytes(pk, pk + n)); }, &out);
    return out;
}
} // namespace

TEST(portout_packs_channel_messages_for_the_ports_cable)
{
    auto o = run(1, {{0x90, 60, 100, 0xC3, 5, 0xE0, 0, 64}});
    CHECK_EQ(o.size(), 3u);
    CHECK(o.size() == 3 && o[0] == (bytes{0x19, 0x90, 60, 100}));
    CHECK(o.size() == 3 && o[1] == (bytes{0x1C, 0xC3, 5, 0})); // program change: two bytes, the third is 0
    CHECK(o.size() == 3 && o[2] == (bytes{0x1E, 0xE0, 0, 64}));
    auto d = run(0, {{0x80, 60, 0}}); // cable 0 = the DIN MIDI Out port
    CHECK(d.size() == 1 && d[0] == (bytes{0x08, 0x80, 60, 0}));
}

TEST(portout_follows_running_status_and_split_reads)
{
    auto o = run(1, {{0x90, 60}, {100, 62, 100}, {64}, {0}});
    CHECK_EQ(o.size(), 3u);
    CHECK(o.size() == 3 && o[1] == (bytes{0x19, 0x90, 62, 100}) && o[2] == (bytes{0x19, 0x90, 64, 0}));
}

TEST(portout_sends_sysex_whole_and_realtime_at_once)
{
    // a clock byte inside a SysEx goes first, on its own; the SysEx follows complete, in CIN 4..7 pieces
    auto o = run(1, {{0xF0, 0x00, 0x20}, {0xF8, 0x33, 0x01, 0x10}, {0x30, 0xF7}});
    CHECK_EQ(o.size(), 2u);
    CHECK(o.size() == 2 && o[0] == (bytes{0x1F, 0xF8, 0, 0}));
    CHECK(o.size() == 2 && o[1] == (bytes{0x14, 0xF0, 0x00, 0x20, 0x14, 0x33, 0x01, 0x10, 0x16, 0x30, 0xF7, 0}));
}

TEST(portout_drops_the_virus_private_status_bytes)
{
    // F4 (the DSPs' private commands) and F5 (stamped traffic) with their data bytes, then a note again (E622)
    auto o = run(1, {{0xF4, 1, 2, 3, 0xF5, 9, 9, 0x90, 60, 100}});
    CHECK(o.size() == 1 && o[0] == (bytes{0x19, 0x90, 60, 100}));
}

TEST(portout_lone_f4_voids_an_open_sysex_and_its_tail)
{
    // portwait.h ends a held stream it had to cut with a lone F4: the SysEx open before it and the live data bytes
    // and F7 after it must all go nowhere, the next status plays (review 2026-12-10 #1)
    auto o = run(1, {{0xF0, 0x00, 0x20, 0x33}, {0xF4}, {0x10, 0x20, 0x30, 0xF7, 0x90, 60, 1}});
    CHECK(o.size() == 1 && o[0] == (bytes{0x19, 0x90, 60, 1}));
}

TEST(portout_drops_stray_data_and_a_sysex_cut_short)
{
    // data without a status; a SysEx ended by a new status (MIDI: the SysEx is void) is not sent
    auto o = run(1, {{5, 6, 0xF0, 0x00, 0x20, 0x90, 60, 1}});
    CHECK(o.size() == 1 && o[0] == (bytes{0x19, 0x90, 60, 1}));
}

TEST(portout_drops_a_sysex_too_big_for_its_buffer)
{
    bytes big{0xF0};
    big.resize(VTI_PORTOUT_SYSEX_MAX + 10, 0x11);
    big.push_back(0xF7);
    auto o = run(1, {big, {0x90, 60, 1}});
    CHECK(o.size() == 1 && o[0] == (bytes{0x19, 0x90, 60, 1}));
}

TEST(portout_packs_system_common_messages)
{
    auto o = run(0, {{0xF2, 1, 2, 0xF3, 4, 0xF6}});
    CHECK_EQ(o.size(), 3u);
    CHECK(o.size() == 3 && o[0] == (bytes{0x03, 0xF2, 1, 2}) && o[1] == (bytes{0x02, 0xF3, 4, 0}) &&
          o[2] == (bytes{0x05, 0xF6, 0, 0}));
}

TEST(portout_rate_bucket_waits_like_a_midi_cable)
{
    vti_rate r;
    vti_rate_init(&r, 3125, 1000);
    CHECK_EQ(vti_rate_wait_ms(&r, 1000, 0), 0); // the burst
    CHECK_EQ(vti_rate_wait_ms(&r, 3125, 0), 1000); // a second of cable time after it
    CHECK_EQ(vti_rate_wait_ms(&r, 10, 2000), 0); // refilled
}

TEST(portout_pace_counts_3_midi_bytes_a_packet_at_cable_speed)
{
    vti_rate r;
    vti_portout_rate_init(&r);
    CHECK_EQ(vti_portout_pace(&r, 4, 0), 0); // the first message goes at once
    // a 1000-packet SysEx at the same moment: 3000 bytes, 997 left of the burst, 2003 over = 641 ms at 3125 bytes/s
    CHECK_EQ(vti_portout_pace(&r, 4000, 0), 641);
}
