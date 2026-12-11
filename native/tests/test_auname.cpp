// auname.h: the AU groups a part parameter like the original AU, "[N] name" in clump N named "Part NN" (E639)
#include "check.h"
#include "device/auname.h"
using namespace vti;

TEST(auname_part_title_splits)
{
    int part = 0;
    std::string name;
    CHECK(split_part_title("[1] Filter1 Cutoff", part, name));
    CHECK_EQ(part, 1);
    CHECK(name == "Filter1 Cutoff");
    CHECK(split_part_title("[16] Arp Mode", part, name));
    CHECK_EQ(part, 16);
    CHECK(name == "Arp Mode");
    CHECK(clump_name(3) == "Part 03");
    CHECK(clump_name(16) == "Part 16");
}

TEST(auname_other_titles_stay)
{
    int part = 7;
    std::string name = "x";
    CHECK(!split_part_title("Aftertouch", part, name));
    CHECK(!split_part_title("[0] Cutoff", part, name));  // no part 0
    CHECK(!split_part_title("[17] Cutoff", part, name)); // 16 parts
    CHECK(!split_part_title("[1]Cutoff", part, name));   // the space belongs to the form
    CHECK(!split_part_title("[1] ", part, name));        // no name left
    CHECK(!split_part_title("[] Cutoff", part, name));
    CHECK(!split_part_title("", part, name));
    CHECK(clump_name(0).empty());
    CHECK(clump_name(17).empty());
}

TEST(auname_channel_aftertouch_and_bend_go_to_their_part)
{
    CHECK_EQ(midi_param_part(0x100000 + 0x80), 1);              // channel 1 aftertouch -> part 1
    CHECK_EQ(midi_param_part(0x100000 + 0x81), 1);              // channel 1 bend
    CHECK_EQ(midi_param_part(0x100000 + 15 * 0x1000 + 0x81), 16); // channel 16
    CHECK_EQ(midi_param_part(0x100000 + 3 * 0x1000 + 7), 0);    // a hidden CC: not grouped
    CHECK_EQ(midi_param_part(0x100000 + 16 * 0x1000 + 0x80), 0); // no channel 17
    CHECK_EQ(midi_param_part(153), 0);                          // a Virus parameter (its part comes from the title)
}
