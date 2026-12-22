// livegate.h - keeps a played note away from the moment the Virus takes a waiting message out of its stamp queue (E685).
// Clock ticks, Active Sensing and sequenced events go out up to 3072 frames ahead and wait in the Virus; it takes each
// one out 1024 frames before it is due. A played note ("now", no lead) that arrives in that same 64-frame step takes
// over the waiting message's stamp in about one of three cases and sounds up to 23 ms late. So such a note waits here
// until the step is over, about 2 ms. Plain logic for the worker thread, no locks, the time comes from the caller.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace vti {

// Where the ring's newest frame would be now if the audio did not come in steps of 4 ms: the upper envelope of
// newest - rate x time over the last 2 to 4 s (two buckets, so lost audio is forgotten and the crystals may differ).
class RingClock {
public:
    void sample(int64_t newest, double t, double rate)
    {
        const double o = (double)newest - rate * t;
        if (rate != rate_ || t < since_ || t - since_ > 3 * BUCKET_S) { // first look, another rate, a pause
            rate_ = rate, since_ = t, last_ = cur_ = o, valid_ = false;
            return;
        }
        if (t - since_ >= BUCKET_S)
            last_ = cur_, cur_ = o, since_ = t, valid_ = true;
        cur_ = std::max(cur_, o);
        if (o < last_ - LOST) // more than one step behind: audio was lost, the old bucket is wrong
            last_ = cur_ = o, since_ = t, valid_ = false;
    }
    bool valid() const { return valid_; }
    double now(double t, double rate) const { return rate * t + std::max(last_, cur_); }

private:
    static constexpr double BUCKET_S = 2;
    static constexpr double LOST = 1024;
    double rate_ = 0, since_ = 0, last_ = 0, cur_ = 0;
    bool valid_ = false;
};

class LiveGate {
public:
    static constexpr int TAKEN_OUT = 1024; // the Virus takes a message out this long before it is due (E235, E685)
    // the window, as frames from RingClock's estimate to the release: late notes measured at 319 to 443 at 44.1 kHz and
    // 434 to 488 at 48 kHz (E686, E687), the rest is margin (USB sends once per ms). The delay of the path is part of it, so
    // it holds only for the ring the broker fills itself on Linux
    struct Window {
        int lo, hi;
    };
    static constexpr Window window(double rate) { return rate > 46000 ? Window{315, 540} : Window{285, 480}; }
    static constexpr int MAX_HOLD = 450; // 10 ms, enough for two messages close together; no gap by then (dense automation): at once, as before

    // a stamped message went out, due at this ring frame
    void queued(int64_t due) { due_[n_++ % N] = due; }

    // frames a played note has to wait, 0 = go now
    int hold(double estimate, double rate) const
    {
        const Window w = window(rate);
        int h = 0;
        for (bool again = true; again;) {
            again = false;
            for (unsigned i = 0; i < std::min(n_, N); i++) {
                const int64_t q = due_[i] - TAKEN_OUT - (int64_t)std::llround(estimate) - h;
                if (q >= w.lo && q <= w.hi) {
                    h += (int)(q - w.lo) + 1;
                    again = true;
                }
            }
            if (h > MAX_HOLD)
                return 0;
        }
        return h;
    }

private:
    static constexpr unsigned N = 128; // 70 ms of clock ticks, notes and automation at its limit of 250/s
    int64_t due_[N] = {};
    unsigned n_ = 0;
};

} // namespace vti
