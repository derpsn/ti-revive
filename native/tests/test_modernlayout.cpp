// The Modern skin's layout patches (src/editor/modernlayout) on a hand-written layout in the format of the editor
// description (no Access files needed): only the named control on the named page moves, the rest stays.
#include "check.h"
#include "editor/modernlayout.h"
#include <algorithm>
#include <string>
#include "editor/stripcache.h"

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
    // ... and says which rows found nothing. Bug caught: a typo in a table row's page or parameter does nothing
    // and nobody hears of it (review 2026-12-13; vtirender's live check lists them)
    std::vector<size_t> none;
    CHECK(apply_patches(l, {{"BG_Page_A.png", "Knob", "X/Volume", 10, 20, 43, 43, ""},
                            {"BG_Page_A.png", "Knob", "X/Volumee", 1, 1, 1, 1, ""},
                            {"BG_Page_X.png", "Knob", "X/Volume", 1, 1, 1, 1, ""}}, &none) == 1);
    CHECK(none == std::vector<size_t>({1, 2}));
}

// The part panel's rows (place_parts). Bugs caught: the TI's 16 rows at the original's 26 px (the two-line rows
// overlap), the Snow's four panels taken for TI rows (resized to 28 px) or left at the narrow panel's left edge.
static EditorLayout parts_layout(int rows, int pitch, int row_h)
{
    std::string xml = R"(<Editor><Frame width="907" height="513">
        <Container NormalBack="BG_Channels.png"><Size left="0" top="45" width="192" height="468"/>)";
    for (int i = 0; i < rows; i++)
        xml += "<PatchContainer><Size left=\"13\" top=\"" + std::to_string(5 + pitch * i) + "\" width=\"177\" height=\"" +
               std::to_string(row_h) + R"("/>
            <VUSlider Parameter="Multi Parameters/Part Volume"><Size left="43" top="13" width="73" height="10"/></VUSlider>
            <Knob Parameter="Multi Parameters/Panorama"><Size left="150" top="1" width="24" height="24"/></Knob>
        </PatchContainer>)";
    xml += "</Container></Frame></Editor>";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    return l;
}

TEST(modernlayout_ti_part_rows_stand_30_px_apart)
{
    EditorLayout l = parts_layout(16, 26, 25);
    apply_modern(l);
    const Element &panel = l.elements.at(0);
    CHECK(panel.x == 0 && panel.y == 0 && panel.w == PARTS_W && panel.h == 513);
    CHECK(panel.children.size() == 16);
    const int wider = PARTS_W - 192 - 2;
    for (size_t i = 0; i < panel.children.size(); i++) {
        const Element &row = panel.children[i];
        CHECK(row.x == 13 && row.y == 18 + 30 * (int)i && row.w == 177 + wider && row.h == 28);
        const Element &vol = row.children.at(0), &pan = row.children.at(1);
        CHECK(vol.x == 42 && vol.y == 15 && vol.w == 73 + wider && vol.h == 13); // the strip takes the width won
        CHECK(pan.x == 152 + wider && pan.y == 2);
    }
    CHECK(panel.children.back().y + 28 <= 513); // the last row inside the frame
}

TEST(modernlayout_snow_part_panels_keep_their_contents)
{
    EditorLayout l = parts_layout(4, 104, 98);
    apply_modern(l);
    const Element &panel = l.elements.at(0);
    CHECK(panel.w == PARTS_W && panel.children.size() == 4);
    for (size_t i = 0; i < panel.children.size(); i++) {
        const Element &row = panel.children[i];
        CHECK(row.y == 16 + 122 * (int)i && row.x == 13 + (PARTS_W - 192) / 2); // in the middle of the wider card
        CHECK(row.w == 177 && row.h == 98);                                      // the panel itself as it was
        CHECK(row.children.at(0).x == 43 && row.children.at(0).w == 73 && row.children.at(1).x == 150);
    }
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

// a menu with up / down keys at its right edge becomes one control: the keys as high as the menu and flush with
// it, bitmaps of their own (the menu's keeps its tiling); menus without keys and keys elsewhere stay
TEST(modernlayout_joins_a_menu_and_its_keys)
{
    std::string xml = R"(<Editor><Bitmaps><bmp1 Name="DSP_Menu.png" Tile="true"><TileInsetRect left="4" top="3" right="20" bottom="3"/></bmp1></Bitmaps>
      <Frame width="900" height="500">
        <Container NormalBack="BG_Page_A.png"><Size left="192" top="45" width="705" height="426"/>
            <Menu NormalBack="DSP_Menu.png" Parameter="X/Mode"><Size left="28" top="287" width="110" height="23"/></Menu>
            <IncButton NormalBack="Inc.png" Parameter="X/Mode"><Size left="136" top="289" width="17" height="9"/></IncButton>
            <DecButton NormalBack="Dec.png" Parameter="X/Mode"><Size left="136" top="299" width="23" height="9"/></DecButton>
            <Menu NormalBack="DSP_Menu.png" Parameter="X/Plain"><Size left="28" top="371" width="76" height="23"/></Menu>
            <IncButton NormalBack="Inc.png" Parameter="X/Far"><Size left="300" top="13" width="17" height="9"/></IncButton>
        </Container>
      </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    if (l.elements.size() != 1 || l.elements[0].children.size() != 5)
        return;
    CHECK(join_menu_keys(l) == 1);
    const auto &c = l.elements[0].children;
    // the keys 20 px wide (user 2026-12-11: 12 and 17 px were too narrow to hit); the menu gives up the difference,
    // so the pair ends where it did (138 + 17)
    CHECK(c[0].x == 28 && c[0].w == 107 && c[0].get("NormalBack") == "DSP_Menu_Keys_23.png");
    CHECK(l.tiles.count("DSP_Menu_Keys_23.png") == 1 && l.tiles["DSP_Menu_Keys_23.png"].right == 20);
    CHECK(c[1].x == 135 && c[1].y == 287 && c[1].w == 20 && c[1].h == 12 && c[1].get("NormalBack") == "DSP_Key_Up_12.png");
    CHECK(c[2].x == 135 && c[2].y == 299 && c[2].h == 11 && c[2].get("NormalBack") == "DSP_Key_Down_11.png");
    CHECK(c[2].w == 20); // both keys one width (the Snow's layout has a down key 6 px wider than its up key)
    CHECK(c[3].get("NormalBack") == "DSP_Menu.png");            // no keys: as it was
    CHECK(c[4].x == 300 && c[4].get("NormalBack") == "Inc.png"); // a key without its menu: as it was
}

// a control inside nested groups is reached from the group named as the patch's root (here the oscillator's
// parameter box two levels down); the root is any container with that bitmap, not only a page
TEST(modernlayout_reaches_nested_controls_from_a_group)
{
    std::string xml = R"(<Editor><Frame width="900" height="500">
        <Container NormalBack="BG_Page_A.png"><Size left="192" top="45" width="705" height="426"/>
            <Container NormalBack="BG_Classic.png" Condition="X/Osc 1/classic"><Size left="19" top="189" width="251" height="64"/>
                <Container Condition="X/Osc 1/is Classic"><Size left="62" top="13" width="127" height="37"/>
                    <Container NormalBack="BOX_Wave.png" Condition="X/Shape &lt; 64"><Size left="0" top="0" width="127" height="36"/>
                        <Menu NormalBack="Klein.png" Parameter="X/Wave"><Size left="109" top="20" width="15" height="13"/></Menu>
                    </Container>
                </Container>
            </Container>
            <Menu NormalBack="Klein.png" Parameter="X/Wave"><Size left="1" top="2" width="15" height="13"/></Menu>
        </Container>
    </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    if (l.elements.size() != 1 || l.elements[0].children.size() != 2)
        return;
    LayoutPatch box{"BG_Classic.png", "Container", "", 0, 0, 236, 40, ""};
    box.cond = "Shape < 64";
    CHECK(apply_patches(l, {box, {"BG_Classic.png", "Menu", "X/Wave", 213, 13, 15, 13, ""}}) == 2);
    const Element &mid = l.elements[0].children[0].children.at(0), &inner = mid.children.at(0);
    CHECK(mid.w == 127);                                    // the group between: not named, not touched
    CHECK(inner.w == 236 && inner.h == 40);                 // two levels below the root
    CHECK(inner.children.at(0).x == 213 && inner.children.at(0).y == 13);
    CHECK(l.elements[0].children[1].x == 1);                // the same control outside the root: untouched
}

// a control with a bitmap for its disabled state (a matrix slider while its slot is off): a new bitmap name gives
// the disabled one the matching name, so both are drawn at the new size
TEST(modernlayout_renames_the_disabled_bitmap_too)
{
    std::string xml = R"(<Editor><Frame width="900" height="500">
        <Container NormalBack="BG_Page_A.png"><Size left="192" top="45" width="705" height="426"/>
            <HorizontalSlider NormalBack="FDR_113_Bip.png" DisabledBack="FDR_113_Bip_Trs.png" Parameter="X/Amount"><Size left="38" top="61" width="133" height="22"/></HorizontalSlider>
            <Knob NormalBack="KNB.png" Parameter="X/Knob"><Size left="1" top="2" width="43" height="43"/></Knob>
        </Container>
    </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    if (l.elements.size() != 1 || l.elements[0].children.size() != 2)
        return;
    CHECK(apply_patches(l, {{"BG_Page_A.png", "HorizontalSlider", "X/Amount", 218, 58, 120, 22, "FDR_New_Bip.png"},
                            {"BG_Page_A.png", "Knob", "X/Knob", 5, 5, 30, 30, "KNB_New.png"}}) == 2);
    const auto &c = l.elements[0].children;
    CHECK(c[0].get("NormalBack") == "FDR_New_Bip.png" && c[0].get("DisabledBack") == "FDR_New_Bip_Trs.png");
    CHECK(c[1].get("NormalBack") == "KNB_New.png" && c[1].get("DisabledBack").empty()); // none before, none after
}

// a menu moved by a patch leaves its up / down keys behind: the layout's own stepper keys (DSP_Menu_Inc / _Dec
// bitmaps) follow their menu from anywhere in the same group; other keys only from its edge (the browser's)
TEST(modernlayout_stepper_keys_follow_a_moved_menu)
{
    std::string xml = R"(<Editor><Frame width="900" height="500">
        <Container NormalBack="BG_Page_A.png"><Size left="192" top="45" width="705" height="426"/>
            <Menu NormalBack="DSP_Menu.png" Parameter="X/Mode"><Size left="200" top="51" width="118" height="20"/></Menu>
            <IncButton NormalBack="DSP_Menu_Inc.png" Parameter="X/Mode"><Size left="312" top="36" width="12" height="7"/></IncButton>
            <DecButton NormalBack="DSP_Menu_Dec.png" Parameter="X/Mode"><Size left="312" top="43" width="12" height="6"/></DecButton>
            <Menu NormalBack="DSP_Menu.png" Parameter="X/Bank"><Size left="19" top="7" width="386" height="23"/></Menu>
            <IncButton NormalBack="BTN_Next.png" Parameter="X/Bank"><Size left="443" top="7" width="22" height="23"/></IncButton>
            <DecButton NormalBack="BTN_Prev.png" Parameter="X/Bank"><Size left="413" top="7" width="22" height="23"/></DecButton>
        </Container>
    </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    if (l.elements.size() != 1 || l.elements[0].children.size() != 6)
        return;
    CHECK(join_menu_keys(l) == 1);
    const auto &c = l.elements[0].children;
    CHECK(c[0].w == 110 && c[1].w == 20 && c[2].w == 20); // (12 px keys: the menu 8 px narrower)
    CHECK(c[1].x == 310 && c[1].y == 51 && c[1].h == 10 && c[2].x == 310 && c[2].y == 61 && c[2].h == 10);
    CHECK(c[4].x == 443 && c[4].get("NormalBack") == "BTN_Next.png"); // keys of their own, 8 px away: as they were
    CHECK(c[5].x == 413 && c[3].get("NormalBack") == "DSP_Menu.png");
}

// elements without a parameter or bitmap of their own (the Config page's info texts) are told apart by where they
// stand in the layout: a patch may name that place
TEST(modernlayout_addresses_an_element_by_its_place)
{
    std::string xml = R"(<Editor><Frame width="900" height="500">
        <Container NormalBack="BG_Page_A.png"><Size left="192" top="45" width="705" height="426"/>
            <StaticText><Size left="45" top="372" width="100" height="12"/></StaticText>
            <StaticText><Size left="45" top="384" width="150" height="12"/></StaticText>
        </Container>
    </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    if (l.elements.size() != 1 || l.elements[0].children.size() != 2)
        return;
    LayoutPatch p{"BG_Page_A.png", "StaticText", "", 45, 187, 150, 12, ""};
    p.from_x = 45, p.from_y = 384;
    CHECK(apply_patches(l, {p}) == 1);
    CHECK(l.elements[0].children[0].y == 372 && l.elements[0].children[1].y == 187);
}

// a tiled bitmap (a menu's) renamed by a patch keeps its tiling under the new name: drawn once at the new size
// instead of the old picture repeated (the Config page's menu showed two chevrons)
TEST(modernlayout_a_renamed_bitmap_keeps_its_tiling)
{
    std::string xml = R"(<Editor><Bitmaps><bmp1 Name="DSP_Menu_3.png" Tile="true"><TileInsetRect left="4" top="3" right="16" bottom="3"/></bmp1></Bitmaps>
      <Frame width="900" height="500">
        <Container NormalBack="BG_Page_A.png"><Size left="192" top="45" width="705" height="426"/>
            <Menu NormalBack="DSP_Menu_3.png" Parameter="X/Mode"><Size left="42" top="49" width="130" height="13"/></Menu>
        </Container>
      </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    CHECK(apply_patches(l, {{"BG_Page_A.png", "Menu", "X/Mode", 30, 55, 240, 20, "DSP_Menu_Tall.png"}}) == 1);
    CHECK(l.tiles.count("DSP_Menu_Tall.png") == 1 && l.tiles["DSP_Menu_Tall.png"].right == 16);
    CHECK(l.tiles.count("DSP_Menu_3.png") == 1); // the other menus still use it
}

// the frame's columns (user 2026-12-11, round 3): the page cards ended at 889, the tab bar at 893 and the bottom bar
// at 901, and the part panel stood 12 px left of the pages. Every page's cards span PAGE_X0..PAGE_X1.
TEST(modernlayout_every_page_spans_the_frame_columns)
{
    for (const auto &[page, cards] : page_cards()) {
        int x0 = 9999, x1 = 0;
        for (const Card &c : cards)
            if (c.w > 0 && !c.sub && std::string(c.title) != "#")
                x0 = std::min(x0, c.x), x1 = std::max(x1, c.x + c.w);
        if (x0 != PAGE_X0 || x1 != PAGE_X1)
            std::fprintf(stderr, "  %s: cards from %d to %d\n", page.c_str(), x0, x1);
        CHECK(x0 == PAGE_X0 && x1 == PAGE_X1);
    }
}

// ... and the frame's parts follow: the part panel PARTS_W wide, the pages' contents PAGE_DX further right, the
// bottom bar beginning where the part panel ends, every page tab and the Utility key inside PAGE_X0..PAGE_X1
TEST(modernlayout_frame_parts_share_the_columns)
{
    std::string xml = R"(<Editor><Frame width="907" height="513">
        <Container NormalBack="BG_Header.png"><Size left="0" top="0" width="907" height="45"/>
            <Container><Size left="212" top="14" width="630" height="23"/>
                <RadioButton NormalBack="BTN_Page_Easy.png" Parameter="VirusControl/SelectedPage"><Size left="1" top="0" width="62" height="21"/></RadioButton>
                <RadioButton NormalBack="BTN_Page_Common.png" Parameter="VirusControl/SelectedPage"><Size left="568" top="0" width="62" height="21"/></RadioButton>
            </Container>
            <RadioButton NormalBack="BTN_Utility.png" Parameter="VirusControl/Selected Section"><Size left="850" top="14" width="37" height="21"/></RadioButton>
        </Container>
        <Container NormalBack="BG_Channels.png"><Size left="0" top="45" width="192" height="468"/></Container>
        <Container NormalBack="BG_Bottom.png"><Size left="0" top="471" width="907" height="41"/></Container>
        <Container NormalBack="BG_Page_Osc.png"><Size left="192" top="45" width="705" height="426"/>
            <Knob NormalBack="KNB.png" Parameter="X/Knob"><Size left="10" top="20" width="43" height="43"/></Knob>
        </Container>
    </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    if (l.elements.size() != 4)
        return;
    apply_modern(l);
    const Element &head = l.elements[0], &parts = l.elements[1], &bottom = l.elements[2], &page = l.elements[3];
    CHECK(parts.x == 0 && parts.w == PARTS_W);
    CHECK(bottom.x == PARTS_W && bottom.x + bottom.w == 907);
    CHECK(page.x + page.children.at(0).x == 192 + 10 + PAGE_DX); // the page's contents moved as one
    CHECK(page.x == PARTS_W && page.x + page.w == 907);          // (its ground: from the part panel to the frame's end)
    const Element &tabs = head.children.at(0), &utility = head.children.at(1);
    const Element &easy = tabs.children.at(0), &common = tabs.children.at(1);
    // A header key answers in its whole column of the tab bar's card (user 2026-12-11 round 4: a click in the
    // thin space between the card's edge and the lit face did nothing): the bar's height, from the card's left
    // end to its right end without a gap; the face it draws keeps its place and size ("Face": x, y, w, h inside)
    CHECK(tabs.x + easy.x == PAGE_X0);
    CHECK(tabs.x + common.x + common.w == utility.x);
    CHECK(utility.x + utility.w == PAGE_X1);
    for (const Element *k : {&easy, &common})
        CHECK(tabs.y + k->y == 10 && k->h == 30);
    CHECK(utility.y == 10 && utility.h == 30);
    // (user 2026-12-12: a 21 px face stood half a pixel off the 30 px bar's middle, 4 px above it and 5 below;
    // 22 px leave 4 on both sides)
    CHECK(easy.get("Face") == "5,4,62,22");   // the first tab's face 5 px inside the bar
    CHECK(easy.w == 5 + 62 + 1); // ... and the column of the divider to its right neighbour (round 4, idea A3)
    CHECK(common.get("Face") == "0,4,62,22");
    CHECK(utility.get("Face") == "3,4,51,22"); // ends 6 px before the tab bar's end
}

// The diagnostics pages ("Virus unavailable" and its siblings) have their text lines 10 px apart, closer than the
// skin's 11 px text is high (user 2026-12-11: lines 2 and 3 stood in each other). Each line keeps 14 px from the
// one above; lines further apart keep their distance.
TEST(modernlayout_diagnostics_lines_keep_a_line_height)
{
    std::string xml = R"(<Editor><Frame width="907" height="513">
        <Container NormalBack="BG_Diagnostics.png"><Size left="0" top="45" width="907" height="426"/>
            <Container><Size left="508" top="62" width="386" height="302"/>
                <StaticText Text="title"><Size left="9" top="15" width="351" height="14"/></StaticText>
                <StaticText Text="one"><Size left="9" top="45" width="351" height="12"/></StaticText>
                <StaticText Text="two"><Size left="9" top="55" width="351" height="12"/></StaticText>
                <StaticText Text="three"><Size left="9" top="65" width="351" height="12"/></StaticText>
            </Container>
            <Container><Size left="508" top="62" width="386" height="302"/>
                <StaticText Text="title"><Size left="9" top="55" width="351" height="14"/></StaticText>
                <StaticText Text="one"><Size left="9" top="95" width="351" height="12"/></StaticText>
                <StaticText Text="two"><Size left="9" top="115" width="351" height="12"/></StaticText>
                <StaticText Text="three"><Size left="9" top="130" width="351" height="12"/></StaticText>
            </Container>
        </Container>
    </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    if (l.elements.size() != 1 || l.elements[0].children.size() != 2)
        return;
    apply_modern(l);
    const auto &close = l.elements[0].children[0].children, &apart = l.elements[0].children[1].children;
    CHECK(close.at(0).y == 15 && close.at(1).y == 45); // 30 px apart: kept
    CHECK(close.at(2).y == 59 && close.at(3).y == 73); // 10 px apart: 14 now, the later line moves along
    CHECK(apart.at(0).y == 55 && apart.at(1).y == 95 && apart.at(2).y == 115 && apart.at(3).y == 130);
}

// Round 6f (user: the 17 x 13 on/off keys are hard to hit): the Modern layout gives every such key a HitPad, the
// renderer's larger click area (29 x 29 like the round light it replaced). Bug caught: a key left with its drawn
// size as click area; a pad on a key that is no on/off key.
TEST(modernlayout_on_off_keys_get_a_larger_click_area)
{
    std::string xml = R"(<Editor><Frame width="900" height="500">
        <Container NormalBack="BG_Page_A.png"><Size left="192" top="45" width="705" height="426"/>
            <Button NormalBack="BTN_Alu_LED_NRM.png" Parameter="X/Mono"><Size left="10" top="20" width="17" height="13"/></Button>
            <Button NormalBack="BTN_Arp_Hold_NRM.png" Parameter="Arpeggiator/HoldEnable"><Size left="40" top="20" width="17" height="13"/></Button>
            <Button NormalBack="BTN_Channel_Mute.png" Parameter="X/Mute"><Size left="70" top="20" width="17" height="13"/></Button>
            <RadioButton NormalBack="BTN_Filter_Analog_LED.png" Parameter="Filter 1/Mode"><Size left="100" top="20" width="17" height="13"/></RadioButton>
        </Container>
    </Frame></Editor>)";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    apply_modern(l);
    const auto &c = l.elements.at(0).children;
    CHECK(c.at(0).get("HitPad") == "6,8");
    CHECK(c.at(1).get("HitPad") == "6,8");
    CHECK(c.at(2).get("HitPad").empty());
    CHECK(c.at(3).get("HitPad") == "6,8"); // (ANALOG MODE: a radio button in the layout)
}

// The Modern skin's kept pictures (stripcache.h). Catches: a knob showing the wrong frame for its value (frame
// from the source row), a picture drawn for one editor size or pixel fraction copied at another (blurred or the
// wrong size after a scale change), a cache that never hits (as slow as before) or grows without end.
TEST(strip_cache_frames_scale_and_budget)
{
    using namespace vti;
    CHECK(strip_frame(0, 47, 128) == 0 && strip_frame(46, 47, 128) == 0 && strip_frame(47, 47, 128) == 1);
    CHECK(strip_frame(47 * 127 + 5, 47, 128) == 127);
    CHECK(strip_frame(47 * 500, 47, 128) == 127 && strip_frame(-3, 47, 128) == 0); // never outside the strip
    StripCache<int> c(100);
    int knob = 0, wheel = 0;
    const StripKey f5{&knob, 5, 1000, 0, 0, 0, true};
    CHECK(!c.find(f5));
    CHECK(c.put(f5, 55, 40) && c.find(f5) && *c.find(f5) == 55 && c.bytes() == 40 && c.size() == 1);
    // another frame, drawing, scale, pixel fraction or target is another picture
    CHECK(!c.find(StripKey{&knob, 6, 1000, 0, 0, 0, true}));
    CHECK(!c.find(StripKey{&wheel, 5, 1000, 0, 0, 0, true}));
    CHECK(!c.find(StripKey{&knob, 5, 1250, 0, 0, 0, true})); // the editor at 125 %: drawn anew
    CHECK(!c.find(StripKey{&knob, 5, 1000, 4, 0, 0, true}));
    CHECK(!c.find(StripKey{&knob, 5, 1000, 0, 0, 0, false}));
    // over the budget the least recently used goes: f5 was just used, so the 6 goes when the 7 comes
    const StripKey f6{&knob, 6, 1000, 0, 0, 0, true}, f7{&knob, 7, 1000, 0, 0, 0, true};
    c.put(f6, 66, 40);
    CHECK(c.find(f5) && c.bytes() == 80);
    c.put(f7, 77, 40);
    CHECK(c.find(f5) && !c.find(f6) && c.find(f7) && *c.find(f7) == 77 && c.bytes() == 80 && c.size() == 2);
    // one picture larger than the whole budget is still kept (the one being drawn), alone
    c.put(f6, 66, 500);
    CHECK(c.size() == 1 && c.find(f6) && c.bytes() == 500);
    // the same key again replaces its picture, counted once
    c.put(f6, 67, 30);
    CHECK(c.size() == 1 && *c.find(f6) == 67 && c.bytes() == 30);
    c.clear();
    CHECK(c.size() == 0 && c.bytes() == 0 && !c.find(f6));
    // The open editors share one budget (modernvector.cpp): when another one opens, this one's share shrinks and
    // its least recently used pictures go at once. Bug caught: every open editor keeping the whole 96 MB.
    c.put(f5, 55, 40), c.put(f6, 66, 40);
    CHECK(c.find(f5)); // f6 is the older one now
    c.set_budget(50);
    CHECK(c.find(f5) && !c.find(f6) && c.bytes() == 40);
    c.set_budget(10); // smaller than the newest picture: that one stays, as in put
    CHECK(c.size() == 1 && c.find(f5));
    c.set_budget(100); // the other editor closed: room again
    c.put(f6, 66, 40);
    CHECK(c.size() == 2 && c.bytes() == 80);
}
