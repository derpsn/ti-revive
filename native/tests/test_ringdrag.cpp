// A ring knob's white dot can be grabbed and led around the ring (ringdrag.h; user 2026-12-01, Modern skin).
#include "check.h"
#include "editor/ringdrag.h"

#include <cmath>

using namespace vti;

namespace {
const double S = 176; // the Easy page's cutoff ring
// a mouse position on the ring at value v
void at(double v, double &x, double &y)
{
    const double a = RING_A0 + v * RING_SWEEP, r = S / 2 - 6;
    x = S / 2 + r * std::cos(a), y = S / 2 + r * std::sin(a);
}
} // namespace

TEST(ringdrag_only_the_dot_is_grabbed)
{
    double x, y;
    at(0.7, x, y);
    CHECK(ring_on_dot(S, 0.7, x, y));
    CHECK(ring_on_dot(S, 0.7, x + 4, y - 4)); // a few pixels beside it still count
    CHECK(!ring_on_dot(S, 0.2, x, y));        // the ring elsewhere: the usual up/down drag
    CHECK(!ring_on_dot(S, 0.7, S / 2, S / 2)); // the display in the middle
}

TEST(ringdrag_value_follows_the_angle)
{
    double x, y;
    for (double v : {0.0, 0.25, 0.5, 0.75, 1.0}) {
        at(v, x, y);
        CHECK(std::fabs(ring_value(0.5, S, x, y) - v) < 0.01);
    }
    CHECK(std::fabs(ring_value(0.5, S, S / 2, 0) - 0.5) < 0.01); // straight up = the middle
}

// below the knob the ring is open: the value stays at the end it came from and does not jump to the other one
TEST(ringdrag_no_jump_across_the_open_bottom)
{
    CHECK(ring_value(0.95, S, S / 2 + 10, S) == 1.0); // in the gap, right half
    CHECK(ring_value(0.95, S, S / 2 - 10, S) == 1.0); // dragged on through the gap: still the top end
    double x, y;
    at(0.1, x, y);
    CHECK(ring_value(1.0, S, x, y) == 1.0);           // and up the other side: no jump from 127 to 12
    CHECK(ring_value(0.05, S, S / 2 + 10, S) == 0.0); // the same from the low end
    CHECK(ring_value(0.5, S, S / 2, S / 2) == 0.5);   // the exact centre has no angle: unchanged
}
