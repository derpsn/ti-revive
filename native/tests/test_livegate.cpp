// A played note must not reach the Virus while it takes a waiting message out of its stamp queue: it would take over that
// message's stamp and sound up to 23 ms late (livegate.h, E685).
#include "check.h"
#include "device/livegate.h"

using vti::LiveGate;
using vti::RingClock;

static constexpr double RATE = 44100;
static constexpr int LO = LiveGate::window(RATE).lo, HI = LiveGate::window(RATE).hi;
// the estimate at which a message due at `due` has `q` frames to its release
static double at(int64_t due, int q) { return (double)(due - LiveGate::TAKEN_OUT - q); }

// bug: the note goes out inside the window (E685: 3 of 100 notes 23 ms late)
TEST(livegate_holds_a_note_inside_the_window_until_it_is_over)
{
    LiveGate g;
    g.queued(50000);
    CHECK_EQ(g.hold(at(50000, HI), RATE), HI - LO + 1);
    CHECK_EQ(g.hold(at(50000, LO), RATE), 1);
}

// bug: one window for both rates: at 48 kHz 7 of 633 notes still came late, 434 to 488 frames before the release (E686)
TEST(livegate_covers_the_late_notes_measured_at_both_rates)
{
    LiveGate g;
    g.queued(50000);
    for (int q : {319, 322, 347, 403})
        CHECK(g.hold(at(50000, q), 44100) > 0);
    for (int q : {434, 454, 488})
        CHECK(g.hold(at(50000, q), 48000) > 0);
}

// bug: every note is held, also those in no danger (played notes later for nothing)
TEST(livegate_lets_a_note_outside_the_window_go_at_once)
{
    LiveGate g;
    CHECK_EQ(g.hold(1000.0, RATE), 0); // nothing waits in the Virus
    g.queued(50000);
    CHECK_EQ(g.hold(at(50000, HI + 1), RATE), 0);
    CHECK_EQ(g.hold(at(50000, LO - 1), RATE), 0);
}

// bug: the hold ends inside the window of the next message (a clock tick right before an Active Sensing)
TEST(livegate_holds_past_two_windows_that_touch)
{
    LiveGate g;
    g.queued(50060); // not in order: the worker queues a block's events, and the safety net can move one
    g.queued(50000);
    CHECK_EQ(g.hold(at(50000, LO + 10), RATE), 11 + 60);
}

// bug: past the tick's window the note goes out into that of the Active Sensing 159 frames behind it (22 ms late, E687)
TEST(livegate_covers_a_tick_with_an_active_sensing_behind_it)
{
    LiveGate g;
    g.queued(50000), g.queued(50159);
    CHECK_EQ(g.hold(at(50000, 361), RATE), 361 - LO + 1 + 159);
    CHECK(g.hold(at(50159, 443), RATE) > 0);
    CHECK(g.hold(at(50000, HI), RATE) > 0); // the longest wait of such a pair is within the limit
}

// bug: dense automation (a message every few frames) holds a played note for as long as it lasts
TEST(livegate_never_holds_longer_than_the_limit)
{
    LiveGate g;
    for (int i = 0; i < 40; i++)
        g.queued(50000 + i * 40);
    CHECK_EQ(g.hold(at(50000, LO + 10), RATE), 0); // no gap within the limit: at once, as before
}

// bug: old entries are never forgotten, or only the newest message counts: ticks go out 3072 frames ahead, so several wait
TEST(livegate_knows_every_message_that_still_waits)
{
    LiveGate g;
    for (int i = 0; i < 200; i++)
        g.queued(10000 + i * 919);
    const int64_t due = 10000 + 196 * 919; // four back: still in the Virus' queue
    CHECK(g.hold(at(due, HI), RATE) > 0);
}

// bug: the ring grows in 4 ms steps, and the note's place is taken from the last step (up to 176 frames off)
TEST(ringclock_follows_the_moment_audio_arrives_not_the_last_step)
{
    RingClock c;
    const double rate = 44100;
    double worst = 0;
    for (int i = 0; i < 6000; i++) { // the worker looks about every 1.3 ms, 7.8 s in all
        const double t = i * 0.0013;
        const int64_t newest = (int64_t)(t * rate / 176) * 176;
        c.sample(newest, t, rate);
        if (t > 5)
            worst = std::max(worst, std::fabs(c.now(t, rate) - t * rate));
    }
    CHECK(c.valid());
    CHECK(worst < 16);
}

// bug: after a stall of the audio the estimate stays ahead by the lost frames, and the gate holds at the wrong place
TEST(ringclock_recovers_after_lost_audio)
{
    RingClock c;
    const double rate = 44100;
    double t = 0;
    for (int i = 0; i < 12000; i++) {
        t = i * 0.0013;
        c.sample((int64_t)((t - (t > 7 ? 0.05 : 0)) * rate / 176) * 176, t, rate); // 50 ms lost at 7 s
    }
    CHECK(std::fabs(c.now(t, rate) - (t - 0.05) * rate) < 16);
}

// bug: the gate trusts an estimate from the first few looks at the ring
TEST(ringclock_is_not_valid_before_it_has_seen_enough)
{
    RingClock c;
    for (int i = 0; i < 100; i++)
        c.sample(i * 57, i * 0.0013, 44100);
    CHECK(!c.valid());
}
