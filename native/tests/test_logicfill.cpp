// Logic ties AU automation to the position in the parameter list, not to the id (#37, E649). The original Access AU
// lists every id 0..10371 in Logic and GarageBand, unused ones as "(free)", so position == id. Bugs these tests catch:
// fillers in another host (VST3 hosts may list read-only parameters), a missing filler or a gap (every later lane in
// a Logic project moves), a filler on one of our ids (a lost AU entry), fillers past the original's count, part 1's
// filter back on positions 25..27 (#37 frozen header, E648), a filler taken for a part parameter (clumped).
#include "check.h"
#include "device/logicfill.h"
#include "device/auname.h"

#include <algorithm>
#include <vector>

using namespace vti;

TEST(logicfill_only_for_logic_and_garageband)
{
    // the original switches to its full list when the host's name starts with "Logic" or "Garage" (E649)
    CHECK(logic_needs_fillers("com.apple.logic10"));
    CHECK(logic_needs_fillers("com.apple.garageband10"));
    CHECK(!logic_needs_fillers("com.apple.mainstage3")); // the original's 125-slot mode there, not copied
    CHECK(!logic_needs_fillers("com.ableton.live"));
    CHECK(!logic_needs_fillers(""));
}

// our part parameters as automation.xml gives them: 128.., with the hole at 1574 the original leaves unmapped
static std::vector<int> sample_ids()
{
    std::vector<int> ids;
    for (int id = 128; id <= 9894; id += 3)
        if (id != 1574)
            ids.push_back(id);
    ids.push_back(1573);
    return ids;
}

TEST(logicfill_position_equals_id)
{
    const auto real = sample_ids();
    auto all = logic_fillers(real, ORIGINAL_LOGIC_PARAMS);
    for (int id : all)
        CHECK(std::find(real.begin(), real.end(), id) == real.end()); // no filler on one of our ids
    all.insert(all.end(), real.begin(), real.end());
    std::sort(all.begin(), all.end());
    CHECK_EQ((int)all.size(), ORIGINAL_LOGIC_PARAMS);
    for (int i = 0; i < (int)all.size(); i++)
        CHECK_EQ(all[i], i);
}

TEST(logicfill_part_1_filter_off_25_to_27)
{
    auto f = logic_fillers(sample_ids(), ORIGINAL_LOGIC_PARAMS);
    for (int pos = 25; pos <= 27; pos++)
        CHECK(std::find(f.begin(), f.end(), pos) != f.end());
    CHECK(std::find(f.begin(), f.end(), 1574) != f.end()); // the original's unmapped duplicate
    CHECK(std::find(f.begin(), f.end(), 128) == f.end());
}

TEST(logicfill_none_past_the_count)
{
    std::vector<int> real{5, 12000}; // an id past the original's count keeps its own place at the end
    auto f = logic_fillers(real, 20);
    CHECK_EQ((int)f.size(), 19);
    for (int id : f)
        CHECK(id >= 0 && id < 20 && id != 5);
}

TEST(logicfill_filler_recognised)
{
    CHECK(is_logic_filler(LOGIC_FILL_NAME, 26));
    CHECK(!is_logic_filler("[1] Filter1 Cutoff", 153));
    CHECK(!is_logic_filler(LOGIC_FILL_NAME, 0x100000)); // MIDI map ids are never fillers
    int part = 0;
    std::string rest;
    CHECK(!split_part_title(LOGIC_FILL_NAME, part, rest)); // no "Part NN" clump for a filler
}
