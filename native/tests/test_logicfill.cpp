// Logic 10.x froze the track header of the AU parameters at positions 25..27 of the id-sorted parameter list, which
// are part 1's Filter1 Cutoff, EnvAmt and Reso (#37, E648); hidden read-only fillers in front move them back. Bugs
// these tests catch: fillers in another host (VST3 hosts may list read-only parameters), too few fillers
// (part 1's filter still on 25..27), filler ids that collide with the plug-in's own (lowest part id 128).
#include "check.h"
#include "device/logicfill.h"

using namespace vti;

TEST(logicfill_only_for_logic)
{
    // Logic 10.7.4 needs them, Logic 12.4 shows the same clean menu with them (E648): every Logic gets them
    CHECK(logic_needs_fillers("com.apple.logic10"));
    CHECK(!logic_needs_fillers("com.apple.garageband10"));
    CHECK(!logic_needs_fillers("com.ableton.live"));
    CHECK(!logic_needs_fillers(""));
}

TEST(logicfill_moves_part_1_filter_off_25_to_27)
{
    // part 1's Filter1 Cutoff, EnvAmt, Reso have ids 153..155, the first part parameter is 128 (offset 25..27)
    const int first_part_id = 128;
    for (int id = 153; id <= 155; id++) {
        const int pos = LOGIC_FILL_COUNT + (id - first_part_id);
        CHECK(pos < 25 || pos > 27);
    }
    CHECK(LOGIC_FILL_FIRST + LOGIC_FILL_COUNT <= first_part_id); // no id of ours is taken
    CHECK(LOGIC_FILL_COUNT >= 28); // every part parameter lands behind position 27
}
