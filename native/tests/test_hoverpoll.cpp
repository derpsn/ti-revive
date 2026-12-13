// The help mode's notes and the display's hover must follow the pointer where a host delivers no mouse moves to the
// plug-in's window (Bitwig Studio 6.1 on Linux: the first control showed its note, then nothing followed): the
// editor's timer asks where the pointer is, and HoverPoll says when that is a move nobody reported.
#include "editor/hoverpoll.h"
#include "check.h"

using namespace vti;

// bug caught: hover that depends on move events alone - no event arrives, the pointer stands somewhere else
TEST(hoverpoll_a_changed_place_without_an_event_is_a_move)
{
    HoverPoll p;
    p.seen(10, 10);                    // the one move the host delivered
    CHECK(p.moved(40, 25, 907, 513));  // no event since, the pointer is elsewhere: hover there
    CHECK(!p.moved(40, 25, 907, 513)); // it rests: nothing to do
    CHECK(p.moved(41, 25, 907, 513));
}

// bug caught: every tick working for nothing (a rest, a place the event already reported, the pointer outside)
TEST(hoverpoll_no_work_at_rest_or_outside)
{
    HoverPoll p;
    p.seen(10, 10);
    CHECK(!p.moved(10, 10, 907, 513));  // the event told it already
    CHECK(!p.moved(-5, 10, 907, 513));  // left of the editor
    CHECK(!p.moved(907, 10, 907, 513)); // right of it
    CHECK(!p.moved(10, 513, 907, 513)); // below it
    CHECK(p.moved(12, 10, 907, 513));   // back inside at another place
}

// bug caught: the first poll of an editor nobody moved the mouse over yet does nothing
TEST(hoverpoll_first_poll_inside_counts)
{
    HoverPoll p;
    CHECK(p.moved(0, 0, 907, 513));
}
