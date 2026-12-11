// gesturelog.h - the host gestures (beginEdit/endEdit) the plug-in opens on its own, for the diag log (#37). While a
// gesture is open, Logic shows the plug-in's value instead of the lane, even in Read: in the reporter's 10.6.3 only
// Filter1 Cutoff (and Resonance) froze while every other lane followed (video 2026-12-08), and the two paths that open
// gestures by themselves - Virus knob reports (hostgestures.h) and editor drags (editgestures.h) - left no trace.
// One line per 10 s, only when something began or ended or is still held. All calls on the host's UI thread; the
// mutex is for the editor's thread on hosts that differ.
#pragma once
#include <cstdint>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>

namespace vti {

class GestureLog {
public:
    enum Source { Virus, Editor };
    static constexpr int64_t WINDOW_MS = 10000;

    void begin(uint32_t id, Source s, int64_t now)
    {
        std::lock_guard<std::mutex> lk(mu_);
        begun_[s]++;
        held_[id] = {s, now};
    }
    void end(uint32_t id, Source s)
    {
        std::lock_guard<std::mutex> lk(mu_);
        ended_[s]++;
        held_.erase(id);
    }
    // `name(id)` gives the parameter's name for the line
    template <class Name> std::string line(int64_t now, Name &&name)
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (!started_)
            started_ = true, since_ = now;
        if (now - since_ < WINDOW_MS)
            return {};
        since_ = now;
        if (!begun_[0] && !begun_[1] && !ended_[0] && !ended_[1] && held_.empty())
            return {};
        char b[160];
        std::snprintf(b, sizeof b, "gestures: Virus knobs begun %u ended %u, editor begun %u ended %u", begun_[0],
                      ended_[0], begun_[1], ended_[1]);
        std::string l = b;
        const char *sep = "; held: ";
        for (auto &[id, h] : held_) {
            std::snprintf(b, sizeof b, " (%s) %.1f s", h.src == Virus ? "Virus" : "editor", (now - h.since) / 1000.0);
            l += sep + name(id) + b;
            sep = ", ";
        }
        begun_[0] = begun_[1] = ended_[0] = ended_[1] = 0;
        return l;
    }

private:
    struct Held {
        Source src;
        int64_t since;
    };
    std::mutex mu_;
    unsigned begun_[2] = {}, ended_[2] = {};
    std::map<uint32_t, Held> held_;
    bool started_ = false;
    int64_t since_ = 0;
};

} // namespace vti
