// transportlog.h - what the host's transport did and how far the Virus' clock is behind the song, for diag.log (#41).
//
// Why: an arpeggio that stays late for a whole recording and is right at the next Play left no trace in a report. Two
// things can do that: the restart rule (transport.h, the original's) ignores a host position that is off by less than
// 0.05 quarter, and clock ticks are held back while a dump request is open. Both last until the next Play or loop jump.
// It cannot show what the host does with its own metronome, or whether the host delays the track.
//
// process() writes without locks and never waits; a full ring drops the record and counts it. One thread drains.
#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace vti {

class TransportLog {
public:
    static constexpr int SIZE = 64;
    static constexpr int NOTES = 4; // note-ons logged after a Play
    static constexpr int LOOPS = 4; // loop jumps logged after a Play; the rest is only counted
    struct Host {
        double beat, tempo; // the block's start in quarters
        int block;
        bool loop;
        double loop_from, loop_to;
        int64_t err, rest; // the timeline against the newest Virus frame (TimelineFollow)
    };
    struct Rec {
        enum Kind { Play, Jump, Stop, Clock, Note } kind;
        Host host;
        double late_ms; // Clock: the Virus' clock behind the song
        int count;      // Clock: ticks held since the restart; Stop: loop jumps since Play
        bool live;      // Note
    };

    // a restart of the clock on the host's position: at Play, or at a loop or jump
    void start(const Host &h, bool from_stop)
    {
        if (from_stop) {
            loops_ = notes_ = 0;
            logged_ms_ = 0;
        } else
            loops_++;
        playing_ = true;
        expected_ = h.beat;
        held_ = 0;
        since_ = 0;
        first_ = loops_ <= LOOPS;
        if (first_)
            push({from_stop ? Rec::Play : Rec::Jump, h, 0, 0, false});
    }
    // the ticks held back were made up for: F2 again at this block (HeldTicks)
    void made_up(double beat)
    {
        expected_ = beat;
        held_ = 0;
    }
    void stop(double beat)
    {
        Host h{};
        h.beat = beat;
        push({Rec::Stop, h, 0, loops_, false});
        playing_ = false;
    }
    // every playing block, after start(): its length in quarters and the clock ticks held back in it
    void block(const Host &h, double len_qn, int held)
    {
        if (!playing_)
            return;
        held_ += held;
        // the clock runs on from the restart by the blocks' lengths; the host's position may not
        const double late_ms = h.tempo > 0 ? (h.beat - expected_ + held_ / 24.0) * 60000.0 / h.tempo : 0;
        expected_ += len_qn;
        since_ += len_qn;
        if (since_ < 2 || (!first_ && std::fabs(late_ms - logged_ms_) < 1.0)) // at most one line in two quarters
            return;
        push({Rec::Clock, h, late_ms, held_, false});
        first_ = false;
        logged_ms_ = late_ms;
        since_ = 0;
    }
    void note(double beat, bool live)
    {
        if (!playing_ || notes_ >= NOTES)
            return;
        notes_++;
        Host h{};
        h.beat = beat;
        push({Rec::Note, h, 0, 0, live});
    }

    template <class F> void drain(F &&f) // the worker
    {
        uint32_t r = read_.load(std::memory_order_relaxed);
        for (; r != write_.load(std::memory_order_acquire); r++) {
            f(recs_[r % SIZE]);
            read_.store(r + 1, std::memory_order_release);
        }
    }
    uint32_t dropped() const { return dropped_.load(std::memory_order_relaxed); }

private:
    void push(const Rec &r)
    {
        const uint32_t w = write_.load(std::memory_order_relaxed);
        if (w - read_.load(std::memory_order_acquire) >= (uint32_t)SIZE) {
            dropped_.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        recs_[w % SIZE] = r;
        write_.store(w + 1, std::memory_order_release);
    }

    Rec recs_[SIZE] = {};
    std::atomic<uint32_t> write_{0}, read_{0}, dropped_{0};
    // process() only
    bool playing_ = false, first_ = false;
    double expected_ = 0, since_ = 0, logged_ms_ = 0;
    int held_ = 0, loops_ = 0, notes_ = 0;
};

inline std::string transportlog_line(const TransportLog::Rec &r)
{
    using Rec = TransportLog::Rec;
    const TransportLog::Host &h = r.host;
    char loop[64] = "no loop", b[256];
    if (h.loop)
        snprintf(loop, sizeof loop, "loop %.3f to %.3f", h.loop_from, h.loop_to);
    if (r.kind == Rec::Note)
        snprintf(b, sizeof b, "transport: note at beat %.3f, %s", h.beat, r.live ? "played live" : "from the track");
    else if (r.kind == Rec::Stop)
        snprintf(b, sizeof b, "transport: Stop at beat %.3f after %d loops or jumps", h.beat, r.count);
    else if (r.kind == Rec::Clock)
        snprintf(b, sizeof b, "transport: clock %.1f ms behind the song at beat %.3f, %d tick(s) held, err %lld, kept %lld",
                 std::fabs(r.late_ms) < 0.05 ? 0.0 : r.late_ms, h.beat, r.count, (long long)h.err, (long long)h.rest);
    else
        snprintf(b, sizeof b, "transport: %s beat %.3f, %s, %.2f BPM, block %d, err %lld, kept %lld",
                 r.kind == Rec::Play ? "Play at" : "loop or jump to", h.beat, loop, h.tempo, h.block, (long long)h.err,
                 (long long)h.rest);
    return b;
}

} // namespace vti
