// knobwheel.h - the mouse wheel over a knob or slider: notches into value steps (ylmrx, #86).
//
// Why: a trackpad sends parts of a notch; they add up to a step, but what is left must not carry over when the mouse
// goes to another control. And a turn is one gesture for the host, as a drag is (editgestures.h): no mouse up tells
// its end, so it ends when the wheel has rested, or with a click or another control.
#pragma once
#include <cstdint>
#include <string>
#include <utility>

namespace vti {

class KnobWheel {
public:
    static constexpr int64_t REST_MS = 400; // our choice: longer than the gap between two notches of a slow turn

    bool on(const std::string &param, int part) const { return param_ == param && part_ == part; }
    int steps(const std::string &param, int part, double dy)
    {
        if (!on(param, part))
            param_ = param, part_ = part, acc_ = 0; // another control: nothing carried over
        acc_ += dy;
        const int s = (int)acc_;
        acc_ -= s;
        return s;
    }
    void turned(int64_t now_ms) { held_ = true, last_ms_ = now_ms; } // a value changed: the host gesture is open
    bool rested(int64_t now_ms) const { return held_ && now_ms - last_ms_ >= REST_MS; }
    bool release() { return std::exchange(held_, false); } // true: a gesture was open, the caller ends it

private:
    std::string param_;
    int part_ = -1;
    double acc_ = 0;
    bool held_ = false;
    int64_t last_ms_ = 0;
};

} // namespace vti
