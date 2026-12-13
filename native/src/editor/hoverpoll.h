// hoverpoll.h - the pointer's place asked from the system on the editor's timer, for hosts that do not deliver plain
// mouse moves to the plug-in's window (Bitwig Studio 6.1 on Linux: one move after the pointer came in, then none;
// user report 2026-12-13): what follows the mouse without a click - the help mode's notes, the display's hover -
// then follows the polled place. Says when a polled place is a move nobody reported yet.
#pragma once

namespace vti {

struct HoverPoll {
    // the pointer at px, py in the editor's coordinates (w x h): true when it stands inside and has moved since the
    // last poll or reported move
    bool moved(double px, double py, double w, double h)
    {
        const bool inside = px >= 0 && py >= 0 && px < w && py < h;
        const bool move = inside && (!have_ || px != x_ || py != y_);
        x_ = px, y_ = py, have_ = true;
        return move;
    }
    // a mouse move event reported this place: a poll that finds it there has nothing to add
    void seen(double px, double py) { x_ = px, y_ = py, have_ = true; }

private:
    double x_ = 0, y_ = 0;
    bool have_ = false;
};

} // namespace vti
