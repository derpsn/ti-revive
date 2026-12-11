// The Virus' front panel as a controller for other synths (#70, E629): with the option ctrl-cc on, the broker turns the
// panel's parameter messages on the "TI Revive Synth" port into plain CCs, one MIDI channel per page. Hardware-free.
#include "check.h"
#include <set>
#include <string>
#include <vector>
extern "C" {
#include "ctrlcc.h"
}

namespace {
using Msgs = std::vector<std::vector<uint8_t>>;

Msgs run(vti_ctrlcc *c, std::vector<uint8_t> packets)
{
    Msgs out;
    vti_ctrlcc_filter(
        c, 0x85, packets.data(), (int)packets.size(),
        [](void *u, const uint8_t *m, int n) { ((Msgs *)u)->push_back(std::vector<uint8_t>(m, m + n)); }, &out);
    return out;
}

Msgs keyport(std::vector<uint8_t> packets)
{
    Msgs out;
    vti_keyport_filter(
        0x85, packets.data(), (int)packets.size(),
        [](void *u, const uint8_t *m, int n) { ((Msgs *)u)->push_back(std::vector<uint8_t>(m, m + n)); }, &out);
    return out;
}

vti_ctrlcc on_with_defaults()
{
    vti_ctrlcc c;
    vti_ctrlcc_config(&c, "ctrl-cc=on\n");
    return c;
}

bool reserved(int cc)
{
    return cc == 0 || cc == 32 || cc == 6 || cc == 38 || (cc >= 96 && cc <= 101) || cc >= 120;
}

// a page parameter SysEx in USB-MIDI packets on cable 1: F0 00 20 33 01 dev page part param value F7
std::vector<uint8_t> sysex(uint8_t page, uint8_t part, uint8_t param, uint8_t value)
{
    return {0x14, 0xF0, 0x00, 0x20, 0x14, 0x33, 0x01, 0x10, 0x14, page, part, param, 0x16, value, 0xF7, 0x00};
}
} // namespace

TEST(ctrlcc_config_reads_the_option_and_the_channels)
{
    vti_ctrlcc c;
    vti_ctrlcc_config(&c, "");
    CHECK(!c.on);
    vti_ctrlcc_config(&c, "ctrl-cc=on\n");
    CHECK(c.on && c.ch[0] == 13 && c.ch[1] == 14 && c.ch[2] == 15); // channels 14, 15, 16 by default (0-based here)
    vti_ctrlcc_config(&c, "ctrl-cc-ch-a=1\r\nctrl-cc=on\nctrl-cc-ch-b=9\nctrl-cc-ch-c=17\n");
    CHECK(c.on && c.ch[0] == 0 && c.ch[1] == 8 && c.ch[2] == 15); // 17 is no channel: the default stays
    vti_ctrlcc_config(&c, "ctrl-cc=off\n");
    CHECK(!c.on);
}

TEST(ctrlcc_off_is_byte_identical_to_the_keyport)
{
    vti_ctrlcc c;
    vti_ctrlcc_config(&c, "");
    std::vector<uint8_t> all = {0x19, 0x90, 60, 100, 0x1B, 0xB0, 40, 64, 0x1A, 0xA0, 43, 50, 0x1C, 0xC0, 5, 0,
                                0x1B, 0xB2, 1, 3,   0x1E, 0xE0, 0,  64, 0x1D, 0xD0, 50, 0};
    auto s = sysex(0x6E, 0x40, 0x7B, 2);
    all.insert(all.end(), s.begin(), s.end());
    CHECK(run(&c, all) == keyport(all));
    CHECK_EQ(run(&c, all).size(), 7u);
}

TEST(ctrlcc_page_a_cc_goes_to_channel_14)
{
    auto c = on_with_defaults();
    auto o = run(&c, {0x1B, 0xB0, 40, 99}); // Filter 1 Cutoff from part 1 (E629)
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBD, 40, 99}));
    o = run(&c, {0x1B, 0xB3, 40, 5}); // any part's channel
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBD, 40, 5}));
}

TEST(ctrlcc_page_b_poly_pressure_goes_to_channel_15)
{
    auto c = on_with_defaults();
    auto o = run(&c, {0x1A, 0xA0, 43, 70}); // Oscillator 3 Semitone (E629)
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBE, 43, 70}));
}

TEST(ctrlcc_page_c_sysex_goes_to_channel_16)
{
    auto c = on_with_defaults();
    const int cc = vti_ctrlcc_map_c[0x7B]; // Arpeggiator BackupMode, 6E 40 7B vv (E629): 123 is a channel mode CC
    CHECK(cc < 128 && !reserved(cc));
    auto o = run(&c, sysex(0x6E, 0x40, 0x7B, 3));
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBF, (uint8_t)cc, 3}));
    // Reverb Send, 6E 40 02 vv: CC 2 is the breath controller, so it moves (heard on CC 2 before the move, #70)
    const int send = vti_ctrlcc_map_c[0x02];
    CHECK(send < 128 && send != 2);
    o = run(&c, sysex(0x6E, 0x40, 0x02, 77));
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBF, (uint8_t)send, 77}));
}

TEST(ctrlcc_panel_navigation_sends_nothing)
{
    // Oscillators/Select (B 127, E629) and Filters/Select (B 122) pick what the knobs edit, they are no sound
    auto c = on_with_defaults();
    CHECK(run(&c, {0x1A, 0xA0, 127, 1}).empty());
    CHECK(run(&c, {0x1A, 0xA0, 122, 1}).empty());
    CHECK(run(&c, sysex(0x71, 0x40, 127, 2)).empty());
}

TEST(ctrlcc_pages_a_and_b_as_sysex_too)
{
    // with the globals 0x5E/0x5F off the Virus sends pages A and B as SysEx 70/71 (E629): same numbers, same CCs
    auto c = on_with_defaults();
    auto o = run(&c, sysex(0x70, 0x40, 40, 11));
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBD, 40, 11}));
    o = run(&c, sysex(0x71, 0x00, 43, 12));
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBE, 43, 12}));
}

TEST(ctrlcc_performance_controls_pass_unchanged)
{
    auto c = on_with_defaults();
    // keys, wheels, pedals, bank select and program change are no panel parameter moves: as today
    std::vector<uint8_t> perf = {0x19, 0x90, 60, 100, 0x1B, 0xB0, 1, 64,  0x1B, 0xB0, 7,  100, 0x1B, 0xB0, 64, 127,
                                 0x1B, 0xB1, 0, 0,    0x1B, 0xB1, 32, 1,  0x1C, 0xC1, 5,  0,   0x1B, 0xB0, 123, 0,
                                 0x1E, 0xE0, 0, 64,   0x1D, 0xD0, 50, 0};
    CHECK(run(&c, perf) == keyport(perf));
}

TEST(ctrlcc_other_sysex_never_passes)
{
    auto c = on_with_defaults();
    CHECK(run(&c, sysex(0x73, 0x40, 0x10, 1)).empty()); // the sample-rate echo (E629)
    CHECK(run(&c, sysex(0x72, 0x00, 0x1D, 2)).empty()); // Panel Part: out of v1
    // a bank dump or the handshake reply: longer than a parameter message
    CHECK(run(&c, {0x14, 0xF0, 0x00, 0x20, 0x14, 0x33, 0x01, 0x10, 0x14, 0x6E, 0x40, 0x7B, 0x14, 0x01, 0x02, 0x03,
                   0x16, 0x04, 0xF7, 0x00})
              .empty());
    // another maker's header
    CHECK(run(&c, {0x14, 0xF0, 0x00, 0x20, 0x14, 0x34, 0x01, 0x10, 0x14, 0x6E, 0x40, 0x7B, 0x16, 0x01, 0xF7, 0x00}).empty());
}

TEST(ctrlcc_shifted_sysex_pieces_are_dropped)
{
    // E630: a byte too many shifts the packet frames; pieces without an F0 first, or with status bytes inside, are not
    // a parameter message
    auto c = on_with_defaults();
    CHECK(run(&c, {0x14, 0xF0, 0xF4, 0x00, 0x14, 0x20, 0x33, 0x01, 0x14, 0x10, 0x6E, 0x40, 0x16, 0x7B, 0x01, 0xF7})
              .empty());
    CHECK(run(&c, {0x14, 0x20, 0x33, 0x01, 0x14, 0x10, 0x6E, 0x40, 0x16, 0x7B, 0x01, 0xF7}).empty()); // no F0
    // and the next whole message is read again
    auto o = run(&c, sysex(0x6E, 0x40, 0x7B, 4));
    CHECK(o.size() == 1 && o[0][2] == 4);
}

TEST(ctrlcc_sysex_split_over_transfers)
{
    auto c = on_with_defaults();
    auto s = sysex(0x70, 0x40, 40, 21);
    Msgs all;
    for (size_t i = 0; i < s.size(); i += 4) {
        auto o = run(&c, std::vector<uint8_t>(s.begin() + (long)i, s.begin() + (long)i + 4)); // one packet per transfer
        all.insert(all.end(), o.begin(), o.end());
    }
    CHECK(all.size() == 1 && all[0] == (std::vector<uint8_t>{0xBD, 40, 21}));
}

TEST(ctrlcc_maps_avoid_reserved_numbers_and_never_share_one)
{
    const uint8_t *maps[3] = {vti_ctrlcc_map_a, vti_ctrlcc_map_b, vti_ctrlcc_map_c};
    int params = 0;
    for (auto *m : maps) {
        std::set<int> used;
        for (int n = 0; n < 128; n++) {
            // only the panel's navigation (Oscillators/Select, Filters/Select) sends nothing: no parameter is dropped
            CHECK(m[n] != VTI_CTRLCC_DROP || (m == vti_ctrlcc_map_b && (n == 122 || n == 127)));
            if (m[n] >= 128) // not a parameter (passes or drops), or one that found no free number
                continue;
            params++;
            CHECK(!reserved(m[n]));
            // a moved parameter never lands on what synths take as a performance control on any channel
            // page A keeps the Virus' own CC numbers; on pages B and C no target at all is one
            const int t = m[n];
            const bool perf = t == 1 || t == 2 || t == 4 || t == 7 || t == 10 || t == 11 || (t >= 64 && t <= 69);
            // the one exception (maintainer, #70): page B has no other free CC for Patch Distortion/Intensity
            const bool exception = m == vti_ctrlcc_map_b && n == 101 && t == 2;
            CHECK(m == vti_ctrlcc_map_a ? t == n : !perf || exception);
            CHECK(used.insert(m[n]).second); // injective per page
        }
    }
    CHECK(params > 250); // pages A, B and C of the device model (E629: page A alone is over 100)
    CHECK_EQ((int)vti_ctrlcc_map_a[40], 40);
    CHECK_EQ((int)vti_ctrlcc_map_b[43], 43);
    CHECK_EQ((int)vti_ctrlcc_map_b[101], 2);
    CHECK_EQ((int)vti_ctrlcc_map_b[122], VTI_CTRLCC_DROP);
    CHECK_EQ((int)vti_ctrlcc_map_b[127], VTI_CTRLCC_DROP);
    CHECK_EQ((int)vti_ctrlcc_map_a[1], VTI_CTRLCC_PASS); // mod wheel
    CHECK_EQ((int)vti_ctrlcc_map_a[7], VTI_CTRLCC_PASS); // volume
    CHECK_EQ((int)vti_ctrlcc_map_a[64], VTI_CTRLCC_PASS); // hold pedal
}

namespace {
Msgs run_ep(vti_ctrlcc *c, uint8_t ep, std::vector<uint8_t> packets)
{
    Msgs out;
    vti_ctrlcc_filter(
        c, ep, packets.data(), (int)packets.size(),
        [](void *u, const uint8_t *m, int n) { ((Msgs *)u)->push_back(std::vector<uint8_t>(m, m + n)); }, &out);
    return out;
}

// the same page SysEx on cable 2 of the plug-in channel
std::vector<uint8_t> sysex2(uint8_t page, uint8_t part, uint8_t param, uint8_t value)
{
    return {0x24, 0xF0, 0x00, 0x20, 0x24, 0x33, 0x01, 0x10, 0x24, page, part, param, 0x26, value, 0xF7, 0x00};
}
} // namespace

TEST(ctrlcc_plugin_session_panel_moves_come_on_ep86_cable_2)
{
    // with the plug-in linked the panel's moves leave the Virus on EP 0x86 cable 2 (E619); #70: translated as well
    auto c = on_with_defaults();
    auto o = run_ep(&c, 0x86, {0x2B, 0xB0, 40, 99});
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBD, 40, 99}));
    o = run_ep(&c, 0x86, {0x2A, 0xA0, 43, 70});
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBE, 43, 70}));
    o = run_ep(&c, 0x86, sysex2(0x6E, 0x40, 0x7B, 3));
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBF, vti_ctrlcc_map_c[0x7B], 3}));
}

TEST(ctrlcc_plugin_channel_passes_nothing_but_panel_parameters)
{
    // notes, wheels and pedals reach the port from EP 0x85 cable 1; the plug-in channel's own traffic never does
    auto c = on_with_defaults();
    CHECK(run_ep(&c, 0x86, {0x29, 0x90, 60, 100}).empty());      // a note on cable 2
    CHECK(run_ep(&c, 0x86, {0x2B, 0xB0, 1, 64}).empty());        // mod wheel number: passes on cable 1 only
    CHECK(run_ep(&c, 0x86, {0x2C, 0xC0, 5, 0}).empty());         // program change
    CHECK(run_ep(&c, 0x86, {0x3B, 0xB0, 40, 99}).empty());       // cable 3 (dumps, replies)
    CHECK(run_ep(&c, 0x86, {0x1B, 0xB0, 40, 99}).empty());       // cable 1 on EP 0x86
    CHECK(run_ep(&c, 0x86, sysex2(0x73, 0x00, 0x54, 1)).empty()); // a global (sync information), no page
    CHECK(run_ep(&c, 0x86, sysex2(0x71, 0x40, 127, 2)).empty());  // panel navigation
}

TEST(ctrlcc_off_takes_nothing_from_the_plugin_channel)
{
    vti_ctrlcc c;
    vti_ctrlcc_config(&c, "");
    CHECK(run_ep(&c, 0x86, {0x2B, 0xB0, 40, 99}).empty());
    CHECK(run_ep(&c, 0x86, sysex2(0x6E, 0x40, 0x7B, 3)).empty());
}

TEST(ctrlcc_sysex_on_both_paths_does_not_mix)
{
    // a cable-1 SysEx cut between transfers while a cable-2 one passes: each keeps its own pieces
    auto c = on_with_defaults();
    auto one = sysex(0x6E, 0x40, 0x02, 77), two = sysex2(0x70, 0x40, 40, 11);
    CHECK(run_ep(&c, 0x85, std::vector<uint8_t>(one.begin(), one.begin() + 8)).empty());
    auto o = run_ep(&c, 0x86, two);
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBD, 40, 11}));
    o = run_ep(&c, 0x85, std::vector<uint8_t>(one.begin() + 8, one.end()));
    CHECK(o.size() == 1 && o[0] == (std::vector<uint8_t>{0xBF, vti_ctrlcc_map_c[0x02], 77}));
}
