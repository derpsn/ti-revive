// The transport lines of the plug-in log (#41): an arpeggio that stays late for a whole recording must leave a trace.
#include "check.h"
#include "device/transportlog.h"

#include <string>
#include <vector>

using namespace vti;

static std::vector<std::string> lines(TransportLog &t)
{
    std::vector<std::string> v;
    t.drain([&](const TransportLog::Rec &r) { v.push_back(transportlog_line(r)); });
    return v;
}
static bool has(const std::vector<std::string> &v, size_t i, const char *part)
{
    return i < v.size() && v[i].find(part) != std::string::npos;
}

static TransportLog::Host host(double beat)
{
    TransportLog::Host h{};
    h.beat = beat, h.tempo = 120, h.block = 480;
    h.loop = true, h.loop_from = 0, h.loop_to = 16;
    return h;
}
// 10 ms blocks at 120 BPM = 0.02 quarters; `off` = the host's position is that much further than the blocks so far
static double play(TransportLog &t, double beat, int blocks, double off = 0, int held = 0)
{
    for (int i = 0; i < blocks; i++, beat += 0.02)
        t.block(host(beat + off), 0.02, i == 0 ? held : 0);
    return beat;
}

TEST(transportlog_play_names_position_loop_and_block)
{
    TransportLog t;
    t.start(host(-8), true);
    const auto v = lines(t);
    CHECK_EQ(v.size(), 1u);
    CHECK(has(v, 0, "Play at beat -8.000"));
    CHECK(has(v, 0, "loop 0.000 to 16.000"));
    CHECK(has(v, 0, "block 480"));
}

TEST(transportlog_steady_clock_is_reported_once)
{
    TransportLog t;
    t.start(host(0), true);
    play(t, 0, 1000); // 10 s
    const auto v = lines(t);
    CHECK_EQ(v.size(), 2u);
    CHECK(has(v, 1, "clock 0.0 ms behind"));
}

// the restart rule ignores a position error below 0.05 quarter, so the clock keeps it until the next Play
TEST(transportlog_small_host_jump_shows_as_a_late_clock)
{
    TransportLog t;
    t.start(host(0), true);
    const double b = play(t, 0, 200);
    lines(t);
    play(t, b, 300, 0.03); // the host is 0.03 quarter = 15 ms further than the clock
    const auto v = lines(t);
    CHECK_EQ(v.size(), 1u);
    CHECK(has(v, 0, "clock 15.0 ms behind"));
}

TEST(transportlog_held_ticks_make_the_clock_late)
{
    TransportLog t;
    t.start(host(0), true);
    const double b = play(t, 0, 200);
    lines(t);
    play(t, b, 300, 0, 2); // 2 of 24 ticks per quarter = 41.7 ms
    const auto v = lines(t);
    CHECK_EQ(v.size(), 1u);
    CHECK(has(v, 0, "clock 41.7 ms behind"));
    CHECK(has(v, 0, "2 tick(s) held"));
}

TEST(transportlog_restart_clears_the_late_clock)
{
    TransportLog t;
    t.start(host(0), true);
    play(t, 0, 200, 0, 3);
    t.start(host(0), false);
    lines(t);
    play(t, 0, 200);
    const auto v = lines(t);
    CHECK_EQ(v.size(), 1u);
    CHECK(has(v, 0, "clock 0.0 ms behind"));
}

TEST(transportlog_made_up_ticks_bring_the_clock_back)
{
    TransportLog t;
    t.start(host(0), true);
    const double b = play(t, 0, 200, 0, 3);
    lines(t);
    t.made_up(b);
    play(t, b, 300);
    const auto v = lines(t);
    CHECK_EQ(v.size(), 1u);
    CHECK(has(v, 0, "clock 0.0 ms behind"));
    CHECK(has(v, 0, "0 tick(s) held"));
}

TEST(transportlog_first_notes_say_live_or_track)
{
    TransportLog t;
    t.start(host(0), true);
    lines(t);
    t.note(4.25, true);
    t.note(5, false);
    for (int i = 0; i < 50; i++)
        t.note(6, true);
    const auto v = lines(t);
    CHECK_EQ(v.size(), (size_t)TransportLog::NOTES);
    CHECK(has(v, 0, "note at beat 4.250, played live"));
    CHECK(has(v, 1, "note at beat 5.000, from the track"));
}

TEST(transportlog_notes_without_play_are_not_logged)
{
    TransportLog t;
    t.note(0, true);
    t.start(host(0), true);
    t.stop(1);
    t.note(1, true);
    CHECK_EQ(lines(t).size(), 2u);
}

// a one-beat loop left running overnight must not fill the log
TEST(transportlog_many_loops_stay_short_and_are_counted)
{
    TransportLog t;
    t.start(host(0), true);
    std::vector<std::string> v;
    for (int i = 0; i < 100; i++) {
        t.start(host(0), false);
        play(t, 0, 120);
        for (auto &l : lines(t))
            v.push_back(l);
    }
    t.stop(2);
    const auto s = lines(t);
    CHECK(v.size() <= 2u * TransportLog::LOOPS + 1);
    CHECK(has(v, 1, "loop or jump to beat 0.000"));
    CHECK_EQ(s.size(), 1u);
    CHECK(has(s, 0, "100 loops or jumps"));
}

TEST(transportlog_full_ring_drops_and_counts)
{
    TransportLog t;
    for (int i = 0; i < 200; i++)
        t.start(host(0), true);
    CHECK_EQ(t.dropped(), (uint32_t)(200 - TransportLog::SIZE));
    CHECK_EQ(lines(t).size(), (size_t)TransportLog::SIZE);
}
