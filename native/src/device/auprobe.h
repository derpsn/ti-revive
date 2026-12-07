// auprobe.h - what Logic asks the Audio Unit while its automation plays (#37). Logic 10.6.3 on Catalina leaves the
// track header's value standing, Logic 11 follows it; the rc5 notices reached 10.6.3 only partly (value texts asked
// 0-3 a second, Logic 11: 78-240). This counts, in the AU layer the plug-in's own probe cannot see, the properties
// the host reads (by ID), its parameter reads and the change notices sent, so one log shows what the old Logic uses.
// set()/get()/prop() may run on any thread (atomics only); line() on the AU's UI timer gives at most one line a second,
// only in seconds with automation. The AU appends the line to the plug-in's diag.log itself: the SDK's
// SingleComponentEffect hides IConnectionPoint from the wrapper, so rc6 sent it to the plug-in in vain. Header only:
// the AU and the tests use it.
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace vti {

// the settings file's text (native/src/cc/settings.h): false only with a whole line plugin-log=off, the Options
// switch of the plug-in log (on by default)
inline bool au_log_allowed(const char *settings)
{
    static const char key[] = "plugin-log=off";
    for (const char *p = settings; p && *p; p = std::strchr(p, '\n'), p = p ? p + 1 : nullptr)
        if (!std::strncmp(p, key, sizeof key - 1) &&
            (p[sizeof key - 1] == 0 || p[sizeof key - 1] == '\n' || p[sizeof key - 1] == '\r'))
            return false;
    return true;
}

class AuProbe {
public:
    void set(uint32_t id) // the host set a parameter (automation)
    {
        set_id_.store(id, std::memory_order_relaxed);
        set_n_.fetch_add(1, std::memory_order_relaxed);
    }

    void get(uint32_t id) // the host read a parameter's value
    {
        get_n_.fetch_add(1, std::memory_order_relaxed);
        if (id == set_id_.load(std::memory_order_relaxed))
            get_same_.fetch_add(1, std::memory_order_relaxed);
    }

    void info(uint32_t id) // the host read a parameter's info (name, range, flags): AUBase's GetParameterInfo
    {
        info_n_.fetch_add(1, std::memory_order_relaxed);
        if (id == set_id_.load(std::memory_order_relaxed))
            info_same_.fetch_add(1, std::memory_order_relaxed);
    }

    void notice() { notices_.fetch_add(1, std::memory_order_relaxed); } // a change notice we sent

    void prop(uint32_t id) // the host read a property; IDs past the table are counted as "other"
    {
        for (Slot &s : slots_) {
            uint32_t k = s.key.load(std::memory_order_relaxed);
            if (!k && s.key.compare_exchange_strong(k, id + 1, std::memory_order_relaxed))
                k = id + 1;
            if (k == id + 1) {
                s.n.fetch_add(1, std::memory_order_relaxed);
                return;
            }
        }
        other_.fetch_add(1, std::memory_order_relaxed);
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
        const unsigned sets = set_n_.exchange(0, std::memory_order_relaxed);
        const unsigned gets = get_n_.exchange(0, std::memory_order_relaxed);
        const unsigned same = get_same_.exchange(0, std::memory_order_relaxed);
        const unsigned notes = notices_.exchange(0, std::memory_order_relaxed);
        const unsigned infos = info_n_.exchange(0, std::memory_order_relaxed);
        const unsigned info_same = info_same_.exchange(0, std::memory_order_relaxed);
        std::string props;
        for (Slot &s : slots_)
            if (const unsigned n = s.n.exchange(0, std::memory_order_relaxed))
                props += " " + std::to_string(s.key.load(std::memory_order_relaxed) - 1) + "x" + std::to_string(n);
        if (const unsigned n = other_.exchange(0, std::memory_order_relaxed))
            props += " otherx" + std::to_string(n);
        if (!sets) // reads alone happen whenever a host's parameter view is open
            return {};
        char b[120];
        std::snprintf(b, sizeof b, "AU probe: set %u (last id %u), value reads %u (%u of that id), notices sent %u,",
                      sets, (unsigned)set_id_.load(std::memory_order_relaxed), gets, same, notes);
        std::string s = b;
        if (infos) { // what a hover over Logic's track header value asks may be here (#37 video)
            s.pop_back();
            s += ", info reads " + std::to_string(infos) + " (" + std::to_string(info_same) + " of that id),";
        }
        return s + std::string(" properties") + (props.empty() ? " none" : props);
    }

private:
    struct Slot {
        std::atomic<uint32_t> key{0}; // property ID + 1 (ClassInfo is 0), 0 = free
        std::atomic<unsigned> n{0};
    };
    Slot slots_[24];
    std::atomic<unsigned> other_{0};
    std::atomic<uint32_t> set_id_{0xffffffff};
    std::atomic<unsigned> set_n_{0}, get_n_{0}, get_same_{0}, notices_{0}, info_n_{0}, info_same_{0};
    bool started_ = false;
    uint32_t since_ = 0;
};

} // namespace vti
