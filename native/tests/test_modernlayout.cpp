// The Modern skin's layout patches (src/editor/modernlayout) on a hand-written layout in the format of the editor
// description (no Access files needed): only the named control on the named page moves, the rest stays.
#include "check.h"
#include "editor/modernlayout.h"
#include <string>

using namespace vti;

static EditorLayout two_pages()
{
    std::string xml = R"(<Editor><Frame width="900" height="500">
        <Container NormalBack="BG_Page_A.png"><Size left="192" top="45" width="705" height="426"/>
            <Knob NormalBack="KNB_Small.png" Parameter="X/Volume"><Size left="10" top="20" width="43" height="43"/></Knob>
            <TextSlider Parameter="X/Volume"><Size left="14" top="30" width="34" height="12"/></TextSlider>
        </Container>
        <Container NormalBack="BG_Page_B.png"><Size left="192" top="45" width="705" height="426"/>
            <Knob NormalBack="KNB_Small.png" Parameter="X/Volume"><Size left="10" top="20" width="43" height="43"/></Knob>
        </Container>
    </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    return l;
}

TEST(modernlayout_moves_only_the_named_control)
{
    EditorLayout l = two_pages();
    CHECK(l.elements.size() == 2);
    if (l.elements.size() != 2)
        return;
    const int n = apply_patches(l, {{"BG_Page_A.png", "Knob", "X/Volume", 100, 110, 64, 64, "KNB_Big.png"}});
    CHECK(n == 1);
    const Element &a = l.elements[0].children.at(0), &text = l.elements[0].children.at(1);
    CHECK(a.x == 100 && a.y == 110 && a.w == 64 && a.h == 64 && a.get("NormalBack") == "KNB_Big.png");
    CHECK(text.x == 14 && text.y == 30); // another type with the same parameter: untouched
    const Element &b = l.elements[1].children.at(0); // the same parameter on another page: untouched
    CHECK(b.x == 10 && b.w == 43 && b.get("NormalBack") == "KNB_Small.png");
}

TEST(modernlayout_keeps_the_bitmap_without_a_new_name)
{
    EditorLayout l = two_pages();
    CHECK(apply_patches(l, {{"BG_Page_A.png", "TextSlider", "X/Volume", 40, 50, 34, 12, ""}}) == 1);
    const Element &text = l.elements.at(0).children.at(1);
    CHECK(text.x == 40 && text.y == 50 && text.get("NormalBack").empty());
}

TEST(modernlayout_counts_only_what_it_found)
{
    EditorLayout l = two_pages();
    // a page or control the layout does not have (another firmware's editor): nothing changes, 0 applied
    CHECK(apply_patches(l, {{"BG_Page_C.png", "Knob", "X/Volume", 1, 1, 1, 1, ""},
                            {"BG_Page_A.png", "Knob", "X/Other", 1, 1, 1, 1, ""}}) == 0);
    CHECK(l.elements.at(0).children.at(0).x == 10);
}

// groups that swap in place (an oscillator's classic / wavetable controls) are containers without a parameter:
// addressed by their bitmap and a part of their show condition; moving one moves its children with it
TEST(modernlayout_moves_a_group_by_bitmap_and_condition)
{
    std::string xml = R"(<Editor><Frame width="900" height="500">
        <Container NormalBack="BG_Page_A.png"><Size left="192" top="45" width="705" height="426"/>
            <Container NormalBack="BG_FM.png" Condition="X/Osc 2/is Classic"><Size left="273" top="130" width="167" height="65"/>
                <Knob NormalBack="KNB.png" Parameter="X/FM"><Size left="11" top="13" width="43" height="43"/></Knob>
            </Container>
            <Container NormalBack="BG_FM.png" Condition="X/Osc 2/is Wavetable"><Size left="273" top="130" width="167" height="65"/>
            </Container>
            <Container NormalBack="BG_Other.png" Condition="X/Osc 2/is Classic"><Size left="1" top="2" width="3" height="4"/>
            </Container>
        </Container>
    </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    if (l.elements.size() != 1 || l.elements[0].children.size() != 3)
        return;
    LayoutPatch p{"BG_Page_A.png", "Container", "", 273, 138, 167, 80, ""};
    p.was = "BG_FM.png", p.cond = "is Classic";
    CHECK(apply_patches(l, {p}) == 1);
    const auto &c = l.elements[0].children;
    CHECK(c[0].y == 138 && c[0].h == 80 && c[0].children.at(0).y == 13); // the child keeps its place in the group
    CHECK(c[1].y == 130 && c[1].h == 65);                                // the same bitmap, another condition
    CHECK(c[2].x == 1 && c[2].h == 4);                                   // the same condition, another bitmap
}
