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
    CHECK(c[0].x == 28 && c[0].w == 110 && c[0].get("NormalBack") == "DSP_Menu_Keys_23.png");
    CHECK(l.tiles.count("DSP_Menu_Keys_23.png") == 1 && l.tiles["DSP_Menu_Keys_23.png"].right == 20);
    CHECK(c[1].x == 138 && c[1].y == 287 && c[1].w == 17 && c[1].h == 12 && c[1].get("NormalBack") == "DSP_Key_Up_12.png");
    CHECK(c[2].x == 138 && c[2].y == 299 && c[2].h == 11 && c[2].get("NormalBack") == "DSP_Key_Down_11.png");
    CHECK(c[2].w == c[1].w); // both keys as wide as the upper one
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
    CHECK(c[1].x == 318 && c[1].y == 51 && c[1].h == 10 && c[2].x == 318 && c[2].y == 61 && c[2].h == 10);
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

// The TI's part list as an accordion (user 2026-11-29): a slim line and a full card per part in a layer of their own;
// the selected part shows its card, the others their line; what is not shown is parked above the frame.
// `no_pan`: that row has no pan knob (a layout the list cannot be built from)
static EditorLayout part_panel(int rows, int no_pan = -1)
{
    std::string xml = R"(<Editor><Frame width="907" height="516">
        <Container NormalBack="BG_Channels.png" Condition="X/Show Part Panel"><Size left="0" top="45" width="192" height="426"/>)";
    for (int i = 0; i < rows; i++) {
        const std::string n = std::to_string(i), top = std::to_string(7 + 26 * i);
        xml += R"(<PatchContainer><Size left="13" top=")" + top + R"(" width="177" height="24"/>
            <Container NormalBack="DSP_Channel_BG_SEL.png"><Size left="40" top="0" width="108" height="10"/>
                <NameEdit Parameter="Single Patch Name/Name" ControlFont="FNT.png" Part=")" + n + R"("><Size left="2" top="0" width="60" height="10"/></NameEdit>
                <PatchSaveMenu Parameter="Repository Actions/Current Patch Save Action" NormalBack="BTN_Channel_Save_SEL.png" Part=")" + n + R"("><Size left="86" top="0" width="22" height="9"/></PatchSaveMenu>
                <HierarchicMenu Parameter="Repository Actions/Current Patch" NormalBack="BTN_Channel_Load_SEL.png" Part=")" + n + R"("><Size left="63" top="0" width="22" height="9"/></HierarchicMenu>
            </Container>
            <VUSlider Parameter="Internal MIDI Standard Parameters/07 Volume" NormalBack="BG_VU_Meter.png" NormalHandle="VU_H.png" Part=")" + n + R"("><Size left="39" top="10" width="110" height="12"/></VUSlider>
            )" + std::string(i == no_pan ? "" : R"(<Knob Parameter="Patch Common/Panorama" NormalBack="KNB_Klein.png" Part=")" + n + R"("><Size left="150" top="0" width="24" height="24"/></Knob>)") + R"(
            <RadioButton Parameter="Multi Parameters/Panel Part" NormalBack="BTN_Channel_0)" + std::to_string(i + 1) + R"(.png" OnValue=")" + n + R"("><Size left="0" top="0" width="21" height="21"/></RadioButton>
            <Button Parameter="Multi Part Bits/Part Enable" NormalBack="BTN_Channel_Mute.png" Part=")" + n + R"("><Size left="22" top="0" width="17" height="10"/></Button>
        </PatchContainer>)";
    }
    xml += "</Container></Frame></Editor>";
    EditorLayout l;
    std::string err;
    CHECK(l.load(std::vector<uint8_t>(xml.begin(), xml.end()), err));
    apply_modern(l);
    return l;
}

// the layer: last in the layout (drawn over the pages), shown with the part panel, a line and a card per part
static const Element *part_layer(const EditorLayout &l)
{
    return !l.elements.empty() && l.elements.back().get("PartList") == "true" ? &l.elements.back() : nullptr;
}

// audit 2026-11-29 #14: a row the list could not build stayed in the old panel while the others moved out: from there
// on every line showed the part before it, and the editor still counted 16 parts. All rows or none; the count
// comes from the list.
TEST(modernlayout_part_list_needs_every_row)
{
    EditorLayout whole = part_panel(3);
    CHECK_EQ(part_list_parts(whole), 3);
    EditorLayout broken = part_panel(3, 1);
    CHECK_EQ(part_list_parts(broken), 0);
    CHECK(part_layer(broken) == nullptr);
    CHECK(broken.elements.size() == 1 && broken.elements[0].children.size() == 3); // the panel as it was
    PartList s;
    CHECK(!place_part_list(broken, s));
}

TEST(modernlayout_part_list_line_and_card_per_part)
{
    EditorLayout l = part_panel(3);
    const Element *layer = part_layer(l);
    CHECK(layer && layer->children.size() == 6 && layer->get("Condition") == "X/Show Part Panel");
    CHECK(l.elements.size() == 2 && l.elements[0].children.empty()); // the old rows left the panel
    if (!layer || layer->children.size() != 6)
        return;
    const int P = PartList::PARKED;
    // part 1 selected at the start: its card, the others' lines below it
    CHECK(layer->children[1].y == PartList::Y && layer->children[1].h == PartList::CARD && layer->children[0].y == P);
    CHECK(layer->children[2].y == PartList::Y + PartList::CARD && layer->children[3].y == P);
    CHECK(layer->children[4].y == PartList::Y + PartList::CARD + PartList::LINE);
    // a line: the part's key over its whole width, last (it takes the click), the rest only shown
    const Element &line = layer->children[2];
    CHECK(line.w == PartList::W && line.h == PartList::LINE && line.children.size() >= 2);
    CHECK(line.children.back().type == "RadioButton" && line.children.back().w == PartList::W &&
          line.children.back().get("NormalBack") == "PRT_Min_02.png");
    for (size_t i = 0; i + 1 < line.children.size(); i++)
        CHECK(line.children[i].get("Enabled") == "false" && line.children[i].get("Part") == "1");
    // a card: clipped (it grows and shrinks), the part's key as its ground, first; every control of the row in it
    const Element &card = layer->children[3];
    CHECK(card.get("Clip") == "true" && card.children.front().type == "RadioButton" &&
          card.children.front().h == PartList::CARD && card.children.front().get("NormalBack") == "PRT_Card_02.png");
    int name = 0, menus = 0, values = 0, knob = 0, vu = 0;
    for (auto &c : card.children) {
        name += c.type == "NameEdit", menus += c.type == "HierarchicMenu" || c.type == "PatchSaveMenu";
        values += c.type == "TextSlider", knob += c.type == "Knob", vu += c.type == "VUSlider";
        CHECK(c.x >= 0 && c.y >= 0 && c.x + c.w <= PartList::W && c.y + c.h <= PartList::CARD);
        CHECK(c.type == "RadioButton" || c.get("Part") == "1");
    }
    CHECK(name == 1 && menus == 2 && values == 2 && knob == 1 && vu == 1);
    // the pan value needs room for "L< 100.0%" (user 2026-11-29: it was squeezed into 30 px)
    for (auto &c : card.children)
        if (c.type == "TextSlider" && c.get("Parameter") == "Patch Common/Panorama")
            CHECK(c.w >= 46);
}

TEST(modernlayout_part_list_follows_the_selection)
{
    EditorLayout l = part_panel(3);
    const Element *layer = part_layer(l);
    if (!layer || layer->children.size() != 6)
        return;
    PartList s;
    s.n = 3, s.sel = 2;
    CHECK(place_part_list(l, s));
    const auto &c = layer->children;
    CHECK(c[0].y == PartList::Y && c[2].y == PartList::Y + PartList::LINE && c[5].y == PartList::Y + 2 * PartList::LINE);
    CHECK(c[1].y == PartList::PARKED && c[3].y == PartList::PARKED && c[4].y == PartList::PARKED);
    CHECK(s.line_at(PartList::X + 5, PartList::Y + 3) == 0 && s.line_at(PartList::X + 5, PartList::Y + 25) == 1);
    CHECK(s.line_at(PartList::X + 5, PartList::Y + 45) == -1); // the selected part's card is no line
    CHECK(s.line_at(PartList::X - 1, PartList::Y + 3) == -1 && s.line_at(PartList::X + 5, PartList::Y - 1) == -1);
    // half way from part 1 to part 3: both are cards, together as high as a card and a line; nothing is lost
    s.prev = 0, s.t = 0.5;
    CHECK(place_part_list(l, s));
    CHECK(c[1].y == PartList::Y && c[1].h > PartList::LINE && c[1].h < PartList::CARD && c[0].y == PartList::PARKED);
    CHECK(c[5].y > PartList::PARKED && c[1].h + c[5].h == PartList::CARD + PartList::LINE);
    CHECK(c[2].y == PartList::Y + c[1].h && c[5].y == c[2].y + PartList::LINE);
    EditorLayout none; // a layout without the part list (the Snow)
    CHECK(!place_part_list(none, s));
}

// resting on a line shows that part's card beside the list, inside the list's height; the list itself stays
TEST(modernlayout_part_list_card_beside_the_list)
{
    EditorLayout l = part_panel(3);
    const Element *layer = part_layer(l);
    if (!layer || layer->children.size() != 6)
        return;
    PartList s;
    s.n = 3, s.sel = 0, s.fly = 2;
    CHECK(place_part_list(l, s));
    const auto &c = layer->children;
    CHECK(c[4].y == PartList::Y + PartList::CARD + PartList::LINE);            // its line stays
    CHECK(c[5].x == PartList::FLY_X && c[5].h == PartList::CARD);              // its card beside the list
    CHECK(c[5].y == PartList::Y + 2 * PartList::LINE && c[5].y == s.fly_top()); // not below the list's end
    CHECK(s.on_fly(PartList::FLY_X + 3, s.fly_top() + 3) && !s.on_fly(PartList::FLY_X - 1, s.fly_top() + 3));
    // close to its line (user 2026-11-29): it starts over the lines' right end, and is drawn and hit above them
    CHECK(PartList::FLY_X < PartList::X + PartList::W && layer->get("TopChild") == "5");
    // it unfolds when it appears and folds away when it goes: its height follows fly_t
    s.fly_t = 0.5;
    CHECK(place_part_list(l, s) && c[5].h > 0 && c[5].h < PartList::CARD && c[5].y == s.fly_top());
    s.fly_t = 0;
    CHECK(place_part_list(l, s) && c[5].y == PartList::PARKED);
    s.fly_t = 1;
    s.fly = -1;
    CHECK(place_part_list(l, s) && c[5].y == PartList::PARKED && c[5].x == PartList::X && !s.on_fly(200, 100));
    CHECK(layer->get("TopChild").empty());
}

// which card shows beside the list: the line the mouse has rested on for 120 ms, until the mouse has been off that
// line and the card for 150 ms. The user's bug (2026-11-29): after going from one line to the next and standing
// still there, the card closed and opened again with every tick.
TEST(modernlayout_part_hover_rests_and_leaves)
{
    PartList s; // part 1 selected: its card, then the lines of parts 2..16
    const int x = PartList::X + 40, line3 = PartList::Y + PartList::CARD + PartList::LINE + 5, line4 = line3 + PartList::LINE;
    CHECK(s.line_at(x, line3) == 2 && s.line_at(x, line4) == 3);
    PartHover h;
    h.move(s, x, line3, 1000);
    CHECK(h.fly(s, 1100, false) == -1); // not yet rested
    CHECK((s.fly = h.fly(s, 1130, false)) == 2);
    CHECK((s.fly = h.fly(s, 5000, false)) == 2); // stays while the mouse stands on its line
    h.move(s, x, line4, 6000);                   // on to the next line
    CHECK((s.fly = h.fly(s, 6050, false)) == 2);
    CHECK((s.fly = h.fly(s, 6130, false)) == 3);
    for (long long t = 6146; t < 7000; t += 16) // and standing still there: the card stays
        CHECK((s.fly = h.fly(s, t, false)) == 3);
    h.move(s, PartList::FLY_X + 20, s.fly_top() + 20, 7000); // onto the card
    CHECK((s.fly = h.fly(s, 9000, false)) == 3);
    // the card lies over the right end of the lines below its own: the mouse there is on the card, not on a line
    CHECK(s.line_at(PartList::FLY_X + 5, s.fly_top() + PartList::LINE + 5) == 4);
    h.move(s, PartList::FLY_X + 5, s.fly_top() + PartList::LINE + 5, 9010);
    CHECK((s.fly = h.fly(s, 9090, false)) == 3);
    h.move(s, 600, 300, 9100); // away, onto the page
    CHECK((s.fly = h.fly(s, 9200, false)) == 3);
    CHECK((s.fly = h.fly(s, 9240, true)) == 3 && (s.fly = h.fly(s, 9400, true)) == 3); // a drag or menu holds it
    CHECK((s.fly = h.fly(s, 9416, false)) == -1);
    CHECK((s.fly = h.fly(s, 9900, false)) == -1);
    // the part of the card becomes the selected part (a click on its line): no card for it any more
    h.move(s, x, line3, 20000);
    CHECK((s.fly = h.fly(s, 20200, false)) == 2);
    s.sel = 2;
    CHECK(h.fly(s, 20216, false) == -1);
}
