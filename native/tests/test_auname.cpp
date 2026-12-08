// auname.h: the AU shows a part parameter like the original AU, the name without its part in clump "Part NN" (E639)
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
