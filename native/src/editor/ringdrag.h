// ringdrag.h - a ring knob's white dot grabbed and led around the ring (Modern skin; user 2026-12-01: "make this
// white indicator clickable to drag around"). A press beside the dot keeps the usual up/down drag.
// Geometry as modernskin.inc knob() draws a wheel (since round 6 the dot is the pointer mark on the wheel's rim, at
// nearly the same radius): s = the knob's size, x / y inside it, values 0..1.
#pragma once

#include <algorithm>
#include <cmath>

namespace vti {

constexpr double RING_PI = 3.14159265358979323846; // M_PI is not standard (MSVC: rc1 failed on it)
const double RING_A0 = 0.75 * RING_PI, RING_SWEEP = 1.5 * RING_PI; // 7:30 clockwise to 4:30, open at the bottom

// is (x, y) on the dot of a ring knob that stands at v? 5 px around the dot count, it is small
inline bool ring_on_dot(double s, double v, double x, double y)
{
    const double lw = std::max(4.0, s * 0.04), r = s / 2 - lw / 2 - 2, a = RING_A0 + v * RING_SWEEP;
    return std::hypot(x - (s / 2 + r * std::cos(a)), y - (s / 2 + r * std::sin(a))) <= lw * 0.9 + 5;
}

// the value under the mouse while the dot is dragged; prev = the value before this move
inline double ring_value(double prev, double s, double x, double y)
{
    const double dx = x - s / 2, dy = y - s / 2;
    if (std::hypot(dx, dy) < 1)
        return prev; // the centre has no angle
    const double rel = std::fmod(std::atan2(dy, dx) - RING_A0 + 4 * RING_PI, 2 * RING_PI);
    double v = rel <= RING_SWEEP ? rel / RING_SWEEP : rel - RING_SWEEP < (2 * RING_PI - RING_SWEEP) / 2 ? 1 : 0;
    if (std::fabs(v - prev) > 0.5) // across the open bottom: stay at the end it came from, no jump to the other
        v = prev > 0.5 ? 1 : 0;
    return v;
}

} // namespace vti
