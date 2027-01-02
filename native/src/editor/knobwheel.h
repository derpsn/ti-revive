// knobwheel.h - abstracts the mouse wheel on a knob or slider, transcribe scroll notch to a change in value.
//
// Why: a fractional move (modern touchpads) add up to a value change, but should not carry over when mouse
// moves away from a control

#pragma once
#include <string>

namespace vti {

class KnobWheel {
public:
    int steps(const std::string &param, int part, double dy)
    {
        if (param_ != param || part_ != part)
            param_ = param, part_ = part, acc_ = 0; // new control, no mvt carried over
        acc_ += dy;
        const int s = (int)acc_;
        acc_ -= s;
        return s;
    }

private:
    std::string param_;
    int part_ = -1;
    double acc_ = 0; 
};

} // namespace vti