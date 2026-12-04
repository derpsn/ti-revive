// Parameters the host set (automation playback) that the AU still has to announce to the host (#37: Logic 10.6.3
// redraws a track's value only on a parameter-change notify): marked on any thread, drained by the UI timer.
#include "check.h"
#include "device/pendingids.h"
#include <vector>

using namespace vti;

TEST(pendingids_empty_drains_nothing)
{
    PendingIds<64> p;
    unsigned calls = 0;
    CHECK_EQ(p.drain([&](uint32_t) { calls++; }), 0u);
    CHECK_EQ(calls, 0u);
}

TEST(pendingids_marks_once_per_id_until_drained)
{
    PendingIds<64> p;
    p.mark(153);
    p.mark(153); // several values of one parameter between two timer ticks: one notify
    p.mark(7);
    std::vector<uint32_t> got;
    CHECK_EQ(p.drain([&](uint32_t id) { got.push_back(id); }), 2u);
    CHECK(got.size() == 2);
    CHECK((got[0] == 7 && got[1] == 153) || (got[0] == 153 && got[1] == 7));
    CHECK_EQ(p.drain([&](uint32_t) {}), 0u); // drained
}

TEST(pendingids_id_zero_and_large_ids)
{
    PendingIds<64> p;
    p.mark(0);
    p.mark(0x100000 + 0x1000 * 3 + 74); // the MIDI map's ids
    std::vector<uint32_t> got;
    p.drain([&](uint32_t id) { got.push_back(id); });
    CHECK(got.size() == 2);
    CHECK((got[0] == 0 || got[1] == 0));
    CHECK((got[0] == 0x10304a || got[1] == 0x10304a));
}

TEST(pendingids_collision_keeps_the_newest)
{
    PendingIds<64> p; // shortcut documented in the header: ids 64 apart share a slot, the older one is skipped
    p.mark(5);
    p.mark(69);
    std::vector<uint32_t> got;
    p.drain([&](uint32_t id) { got.push_back(id); });
    CHECK(got.size() == 1);
    CHECK(got[0] == 69);
}
