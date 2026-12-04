// pendingids.h - parameters the host set that the Audio Unit still has to announce back (#37): Logic 10.6.3 plays
// automation into the AU but redraws the track header's value only on a parameter-change notify (rc4 probe: 0 value
// texts asked while automation played). mark() runs where the host sets a parameter (also the render thread: atomics
// only), drain() on the UI timer; several values of one parameter between two ticks give one notify.
// Header only: the AU (macOS) and the tests use it.
#pragma once
#include <atomic>
#include <cstdint>

namespace vti {

template <unsigned N> class PendingIds {
public:
    void mark(uint32_t id) { slot_[id % N].store(id + 1, std::memory_order_relaxed); }

    template <class F> unsigned drain(F &&notify)
    {
        unsigned n = 0;
        for (auto &s : slot_)
            if (const uint32_t v = s.exchange(0, std::memory_order_relaxed)) {
                notify(v - 1);
                n++;
            }
        return n;
    }

private:
    // shortcut: ids N apart share a slot and the older one loses its notify until its next value; a table keyed by
    // the real ids if a host shows a parameter that stays stale
    std::atomic<uint32_t> slot_[N] = {};
};

} // namespace vti
