// textprobe.h - what a host asks for a parameter's value text while its automation plays (#37). Logic 10.6.3 on
// Catalina left the track header's value standing during playback, Logic on macOS 27 follows it; which request the old
// Logic sends (none, or one with an old value) decides the fix. host() runs on the audio thread (atomics only), text()
// and line() on the host's UI thread; line() gives at most one diag line a second, only in seconds with automation.
// Header only: the plug-in and the tests use it.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>

namespace vti {

class TextProbe {
public:
    void host(uint32_t id, double v) // a value of the host's automation, in process()
    {
        // shortcut: id and value are two stores, a line can pair them across two changes; fine for a probe
        host_id_.store(id, std::memory_order_relaxed);
        host_v_.store(v, std::memory_order_relaxed);
        host_n_.fetch_add(1, std::memory_order_relaxed);
    }

    void text(uint32_t id, double v) // a value text the host asked for (getParamStringByValue)
    {
        text_id_ = id;
        text_v_ = v;
        text_n_++;
    }

    std::string line(uint32_t now_ms)
    {
        if (!started_) {
            started_ = true;
            since_ = now_ms;
        }
        if (now_ms - since_ < 1000)
            return {};
        since_ = now_ms;
        const unsigned hosts = host_n_.exchange(0, std::memory_order_relaxed);
        const unsigned texts = text_n_;
        text_n_ = 0;
        if (!hosts) // texts alone: REAPER and Live ask whenever their parameter view is open
            return {};
        char b[200];
        int n = std::snprintf(b, sizeof b, "value text probe: automation in %u (last id %u = %.3f)", hosts,
                              (unsigned)host_id_.load(std::memory_order_relaxed),
                              host_v_.load(std::memory_order_relaxed));
        n += std::snprintf(b + n, sizeof b - n, ", text asked %u", texts);
        if (texts)
            std::snprintf(b + n, sizeof b - n, " (last id %u = %.3f)", (unsigned)text_id_, text_v_);
        return b;
    }

private:
    std::atomic<uint32_t> host_id_{0};
    std::atomic<double> host_v_{0};
    std::atomic<unsigned> host_n_{0};
    uint32_t text_id_ = 0;
    double text_v_ = 0;
    unsigned text_n_ = 0;
    bool started_ = false;
    uint32_t since_ = 0;
};

} // namespace vti
