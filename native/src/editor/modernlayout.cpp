// modernlayout.cpp - see modernlayout.h
#include "editor/modernlayout.h"
#include <algorithm>

namespace vti {

namespace {

// the page containers with this background, wherever they sit in the layout
void pages(std::vector<Element> &in, const std::string &back, std::vector<Element *> &out)
{
    for (auto &e : in) {
        if (e.get("NormalBack") == back)
            out.push_back(&e);
        pages(e.children, back, out);
    }
}

} // namespace

namespace {

// the patch applied to everything below `in` that it names
int patch_below(std::vector<Element> &in, const LayoutPatch &p, EditorLayout &layout)
{
    int n = 0;
    for (auto &c : in) {
        if (c.type == p.type && c.get("Parameter") == p.param && (p.was.empty() || c.get("NormalBack") == p.was) &&
            (p.cond.empty() || c.get("Condition").find(p.cond) != std::string::npos) &&
            (p.from_x < 0 || (c.x == p.from_x && c.y == p.from_y))) {
            c.x = p.x, c.y = p.y, c.w = p.w, c.h = p.h;
            if (!p.back.empty()) {
                auto t = layout.tiles.find(c.get("NormalBack")); // a tiled picture stays tiled under its new name
                if (t != layout.tiles.end())
                    layout.tiles[p.back] = t->second;
                c.attr["NormalBack"] = p.back;
                if (!c.get("DisabledBack").empty()) // its disabled picture at the new size too ("_Trs")
                    c.attr["DisabledBack"] = p.back.substr(0, p.back.rfind('.')) + "_Trs.png";
                // and its pressed one ("_PRS"): the original's is often shared with other keys of another size and
                // look (the LFO link keys pressed showed a round LED at the wrong size)
                if (!c.get("PressedBack").empty())
                    c.attr["PressedBack"] = p.back.substr(0, p.back.rfind('.')) + "_PRS.png";
            }
            n++;
        }
        n += patch_below(c.children, p, layout);
    }
    return n;
}

} // namespace

int apply_patches(EditorLayout &layout, const std::vector<LayoutPatch> &patches)
{
    int n = 0;
    for (const auto &p : patches) {
        std::vector<Element *> found;
        pages(layout.elements, p.page, found);
        for (Element *root : found)
            n += patch_below(root->children, p, layout);
    }
    return n;
}

namespace {

bool is_menu(const Element &e) { return e.type == "Menu" || e.type == "HierarchicMenu"; }

// the key of this type that belongs to the menu: same parameter and either at the menu's right edge, beside it,
// or one of the layout's own stepper keys (DSP_Menu_Inc / _Dec ...), which a patch may have left where the menu was
Element *key_of(std::vector<Element> &in, const Element &m, const char *type)
{
    for (auto &k : in) {
        if (k.type != type || k.get("Parameter") != m.get("Parameter"))
            continue;
        const bool beside = k.x >= m.x + m.w - 6 && k.x <= m.x + m.w + 6 && k.y < m.y + m.h && k.y + k.h > m.y;
        if (beside || k.get("NormalBack").rfind("DSP_Menu_", 0) == 0)
            return &k;
    }
    return nullptr;
}

int join_in(std::vector<Element> &in, EditorLayout &layout)
{
    int n = 0;
    for (auto &m : in) {
        if (!m.children.empty())
            n += join_in(m.children, layout);
        if (!is_menu(m) || m.get("Parameter").empty())
            continue;
        Element *up = key_of(in, m, "IncButton"), *down = key_of(in, m, "DecButton");
        if (!up || !down)
            continue;
        const std::string was = m.get("NormalBack"), now = "DSP_Menu_Keys_" + std::to_string(m.h) + ".png";
        auto t = layout.tiles.find(was);
        if (t != layout.tiles.end())
            layout.tiles[now] = t->second;
        m.attr["NormalBack"] = now;
        const int top = (m.h + 1) / 2; // the upper key takes the odd pixel
        // one stepper (the Snow's layout has a down key 6 px wider than its up key), KEYS_W wide: the layout's 12
        // and 17 px were too narrow to hit (user 2026-12-11). The menu gives up the difference, so the pair ends
        // where it did and nothing beside it has to move.
        const int KEYS_W = MENU_KEYS_W;
        m.w -= KEYS_W - up->w;
        up->x = down->x = m.x + m.w;
        up->w = down->w = KEYS_W;
        up->y = m.y, up->h = top;
        down->y = m.y + top, down->h = m.h - top;
        up->attr["NormalBack"] = "DSP_Key_Up_" + std::to_string(up->h) + ".png";
        down->attr["NormalBack"] = "DSP_Key_Down_" + std::to_string(down->h) + ".png";
        n++;
    }
    return n;
}

} // namespace

int join_menu_keys(EditorLayout &layout) { return join_in(layout.elements, layout); }

const std::map<std::string, std::vector<Card>> &page_cards()
{
    static const std::map<std::string, std::vector<Card>> m = {
        {"BG_Page_Easy.png",
         // the signal's way as the layout: sources -> filter -> amp, the performance controls below
         // (user 2026-12-11: Amp and Soft knobs narrower, for wider Volume, Filter and Effects)
         {{216, 48, 274, 234, "Volume"},
          {506, 48, 296, 234, "Filter"},
          {818, 48, 83, 234, "Amp"},
          {216, 290, 370, 177, "Soft knobs"},
          {226, 392, 110, 20, "#"}, {346, 392, 110, 20, "#"}, {466, 392, 110, 20, "#"}, // the knobs' name fields
          {594, 290, 307, 177, "Effects"}}},
        // one card per patch list, its toolbar line on top (the bank menu is its title)
        {"BG_Page_Browser.png", {{216, 48, 685, 208, ""}, {216, 259, 685, 208, ""}}},
        {"BG_Page_Osc.png",
         // oscillator 1 and 2: the title on one line with the mode menu
         // (user 2026-12-11: the middle card wide enough for its title; the lower cards as wide as their
         // names need at the type scale)
         {{216, 48, 242, 248, "Osc 1", false, 17},
          {466, 48, 185, 248, "Oscillator common"},
          {659, 48, 242, 248, "Osc 2", false, 17},
          {216, 304, 284, 77, "Oscillator 3"}, // (as wide as the unison row's four names at the page's size)
          {216, 389, 284, 78, "Unison"},
          {508, 304, 76, 77, "Noise"},
          {508, 389, 76, 78, "Punch"},
          {592, 304, 309, 163, "Mixer"},
          {474, 194, 169, 94, "", true}, // the FM / sync panel's place (its container draws it and its title)
          // R2 (user 2026-12-13): the sub oscillator's two shape keys in a panel of their own, titled on two
          // lines as the original prints it above them; as wide as the room left of the ring
          {222, 96, 51, 71, "Sub\nosc", true}}},
        {"BG_Page_Filter.png",
         // filter 1 and 2: the title on one line with the mode keys
         {{216, 48, 242, 248, "Filter 1", false, 17},
          {466, 48, 185, 248, "Filter common"},
          {659, 48, 242, 248, "Filter 2", false, 17},
          {216, 304, 252, 163, "Filter / aux envelopes"},
          {476, 304, 164, 163, "Amplifier"},
          {648, 304, 253, 163, "Amplifier envelope"},
          {474, 108, 169, 150, "", true}}},
        {"BG_Page_LFO.png",
         {{216, 48, 364, 145, "LFO 1"},
          {588, 48, 313, 145, "LFO modulation 1"},
          {216, 200, 364, 145, "LFO 2"},
          {588, 200, 313, 145, "LFO modulation 2"},
          {216, 352, 444, 115, "LFO 3"},
          {668, 352, 233, 115, "LFO modulation 3"}}},
        // a slot per card: title and source on the header line, three rows (amount, destination) below
        {"BG_Page_Matrix.png",
         {{216, 48, 338, 135, "Slot 1", false, 9}, {286, 67, 0, 0, "Source"},
          {216, 190, 338, 135, "Slot 2", false, 9}, {286, 209, 0, 0, "Source"},
          {216, 332, 338, 135, "Slot 3", false, 9}, {286, 351, 0, 0, "Source"},
          {562, 48, 339, 135, "Slot 4", false, 9}, {632, 67, 0, 0, "Source"},
          {562, 190, 339, 135, "Slot 5", false, 9}, {632, 209, 0, 0, "Source"},
          {562, 332, 339, 135, "Slot 6", false, 9}, {632, 351, 0, 0, "Source"}}},
        // the pattern editor's keys in a row at its bottom: shift, and "Randomize" before its three keys
        {"BG_Page_Arp.png",
         // (user 2026-12-13: RANDOMIZE ends 8 px before its first key; it ran under it)
         {{216, 48, 685, 86, "Arpeggiator settings"}, {216, 142, 685, 325, "Pattern editor"}, {648, 445, 0, 0, "Randomize"}}},
        // the EQ's bands are cards of their own; the distortion's filter panel comes with its container's bitmap
        {"BG_Page_FX.png",
         {{216, 48, 262, 98, "Characters"},
          {216, 154, 262, 136, "Distortion"},
          {216, 298, 262, 62, "Input"},
          {216, 368, 262, 99, "Env follower"},
          {486, 48, 415, 98, "Chorus"},
          {486, 154, 415, 100, "Phaser"},
          {486, 262, 415, 98, "Filter bank"},
          {486, 368, 110, 99, "EQ low"},
          {604, 368, 168, 99, "EQ mid"},
          {780, 368, 121, 99, "EQ hi"},
          {788, 162, 107, 88, "LFO", true},
          {555, 237, 0, 0, "Stages"}}},
        // the delay's right-hand panel (LFO or filter, by its type) comes with its container's bitmap
        {"BG_Page_FX_2.png",
         {{216, 48, 685, 135, "Delay"},
          {216, 190, 685, 135, "Reverb"},
          {216, 332, 685, 135, "Vocoder"},
          {626, 72, 266, 100, "", true}, // the delay's LFO / filter panel's place (its container draws it)
          {682, 204, 212, 104, "Predelay", true},
          {226, 362, 130, 92, "Mode", true}, // the vocoder's mode and bands (R2)
          {566, 362, 160, 100, "Carrier", true},
          {728, 362, 166, 100, "Modulator", true}}},
        // three rows over the page's height: settings, bender and category, a card per soft knob; the surround
        // slider's two ends named below it
        {"BG_Page_Common.png",
         {{216, 48, 338, 135, "Common parameters"},
          {562, 48, 339, 135, "Output"},
          {216, 190, 338, 135, "Pitch bender"},
          {562, 190, 339, 135, "Category"},
          {216, 332, 223, 135, "Soft knob 1"},
          {447, 332, 223, 135, "Soft knob 2"},
          {678, 332, 223, 135, "Soft knob 3"},
          {580, 113, 0, 0, "Main out"},
          {820, 113, 0, 0, "Second out"}}},
        // REMOTE: the templates, the picked knob's name and MIDI string, and the Virus' front panel (remote_panel)
        {"BG_Page_Remote.png",
         {{216, 48, 685, 93, ""},
          {216, 144, 685, 24, ""},
          {223, 170, 671, 296, ""},
          {274, 148, 84, 16, "#"}, {448, 148, 414, 16, "#"}, {228, 151, 0, 0, "Knob"},
          {372, 151, 0, 0, "MIDI string"}, {696, 54, 0, 0, "Template name"}, {696, 100, 0, 0, "MIDI channel"},
          {696, 68, 118, 18, "#"}}},
        // Config: the audio settings in one card, the versions in another right below it
        {"BG_Page_Preferences.png", {{216, 48, 685, 104, "Audio"}, {216, 160, 685, 92, "Info"}}}};
    return m;
}

const Card *section_card(const std::string &page, int x, int y, int w, int h)
{
    auto pc = page_cards().find(page);
    if (pc == page_cards().end())
        return nullptr;
    const Card *best = nullptr;
    int most = 0;
    for (const Card &c : pc->second) {
        if (c.sub || c.w == 0 || !*c.title || std::string(c.title) == "#")
            continue;
        const int ow = std::min(x + w, c.x + c.w) - std::max(x, c.x), oh = std::min(y + h, c.y + c.h) - std::max(y, c.y);
        if (ow > 0 && oh > 0 && ow * oh > most)
            most = ow * oh, best = &c;
    }
    return best;
}

namespace {

// The section headers (Locks/..., a double-click locks the section, E378) onto their cards' titles: the original's
// header bars stand where its sections begin, the Modern cards have their titles elsewhere. Each keeps its card's
// title (attribute "Title") for the skin's locked look. Its width is a generous guess of the title's (8 px a letter
// in the 9 px small caps) and a padlock, but it ends before the first control or caption on the title's row (the
// matrix slots' Source, the effects' on keys): the skin draws the frame at the measured width inside it.
struct Box {
    std::string page;
    int x, y, w, h;
};
void controls(const std::vector<Element> &in, int ox, int oy, const std::string &page, std::vector<Box> &out)
{
    for (const auto &e : in) {
        const std::string &bg = e.get("NormalBack");
        const std::string pg = bg.rfind("BG_Page_", 0) == 0 ? bg : page;
        if (!e.get("Parameter").empty() && e.get("Parameter").rfind("Locks/", 0) != 0 &&
            e.type.find("Container") == std::string::npos && e.w > 0 && e.h > 0)
            out.push_back({pg, ox + e.x, oy + e.y, e.w, e.h});
        controls(e.children, ox + e.x, oy + e.y, pg, out);
    }
}
void place_headers(std::vector<Element> &in, int ox, int oy, const std::string &page, const std::vector<Box> &others)
{
    for (auto &e : in) {
        const std::string &bg = e.get("NormalBack");
        const std::string pg = bg.rfind("BG_Page_", 0) == 0 ? bg : page;
        if (e.type == "DblClkButton" && e.get("Parameter").rfind("Locks/", 0) == 0)
            if (const Card *c = section_card(pg, ox + e.x, oy + e.y, e.w, e.h)) {
                const int inset = c->w < 80 ? 7 : 12; // where the title's accent mark starts (modernskin container)
                const int x = c->x + inset - 5, y = c->y + 5 + c->ty, h = 20;
                int w = std::min(c->w - inset, (int)std::string(c->title).size() * 8 + 40);
                std::vector<Box> stops = others;
                for (const Card &k : page_cards().at(pg))
                    if (k.w == 0) // a caption: about 7 px a letter at 9.5 px
                        stops.push_back({pg, k.x, k.y, (int)std::string(k.title).size() * 7, 12});
                for (const Box &b : stops)
                    if (b.page == pg && b.y < y + h && b.y + b.h > y && b.x >= x + 20 && b.x + b.w > x)
                        w = std::min(w, b.x - 3 - x);
                // where it stood (frame coordinates): the skin's labels keep clear of that as before, the reviewed
                // label layout depends on it
                e.attr["WasRect"] = std::to_string(ox + e.x) + "," + std::to_string(oy + e.y) + "," +
                                    std::to_string(e.w) + "," + std::to_string(e.h);
                e.x = x - ox, e.y = y - oy, e.w = w, e.h = h;
                e.attr["Title"] = c->title;
            }
        place_headers(e.children, ox + e.x, oy + e.y, pg, others);
    }
}

// The header's keys (user 2026-12-11: UTILITY filled its 37 px key): the page tabs' faces 62 px wide without the
// 1 px between them, which leaves the Utility key's 51 px up to 6 px before the card's end; the tab bar spans the
// pages' columns (PAGE_X0..PAGE_X1), the first face 5 px inside it.
// A key answers in its whole column of the bar (round 4: a click between the bar's edge and the lit face did
// nothing): its element takes the bar's height (y 10..40) and reaches to its neighbour, the first one from the
// bar's left end, Utility to its right end. "Face" says where the skin draws the key in it: x, y, w, h.
// A tab's element also holds the first pixel column of its right neighbour's, where the divider between the two
// stands: the one drawn later can cover it when lit (modernskin.inc button).
void place_tabs(std::vector<Element> &in)
{
    auto face = [](Element &e, int fx, int fw) {
        // (22 px high in the 30 px bar, 4 px above and below: 21 stood half a pixel off its middle, user 2026-12-12)
        e.attr["Face"] = std::to_string(fx) + ",4," + std::to_string(fw) + ",22";
        e.h = 30;
    };
    for (auto &e : in) {
        const std::string &p = e.get("Parameter");
        const bool tab = p == "VirusControl/SelectedPage" || p == "VirusControl/SelectedUtilityPage";
        if (tab) { // (their group stands at 212, 14: it moves up to the bar's top below)
            const int i = (e.x - 1) / 63, left = i == 0 ? 5 : 0; // its place among the ten
            e.x = PAGE_X0 + 5 - 212 + i * 62 - left, e.w = left + 62 + (i < 9), e.y = 0;
            face(e, left, 62);
        } else if (p == "VirusControl/Selected Section") {
            e.x = PAGE_X1 - 6 - 51 - 3, e.w = 3 + 51 + 6, e.y = 10;
            face(e, 3, 51);
        }
        place_tabs(e.children);
        if (!e.children.empty() && e.children[0].attr.count("Face") && !tab)
            e.y = 10, e.h = 30;
    }
}

// The part panel over the frame's whole height (user 2026-12-11): the header has no logo above it any more and
// the bottom bar begins right of it. The TI's 16 rows stand 30 px apart instead of 26, each 28 px high in two
// lines, so that its texts take the type scale: number, Mute over Direct, the name over the volume strip, Load
// over Save, pan. The Snow's four panels keep their contents and stand further apart.
void place_parts(EditorLayout &layout)
{
    auto set = [](Element &e, int x, int y, int w, int h) { e.x = x, e.y = y, e.w = w, e.h = h; };
    for (auto &e : layout.elements) {
        const std::string &bg = e.get("NormalBack");
        if (bg == "BG_Bottom.png" && e.x == 0) {
            // Live from under the part panel to the bar's left end, the display (and the alert in its place) right
            // of it; boxes and keys on the centre line of the bar's card, 34 px from y 2 (user 2026-12-11)
            for (auto &c : e.children) {
                // (Live 9 px inside the bar's card, which begins at PAGE_X0; the keys at the right end stay)
                const bool live = c.get("Parameter") == "VirusControl/Live Mode", box = c.x == 192 + 21;
                c.x = live ? CARD_GAP + 9 : box ? CARD_GAP + 9 + 43 + 8 : c.x - PARTS_W;
                if (c.h >= 20)
                    c.y = 2 + (34 - c.h) / 2;
            }
            e.x = PARTS_W, e.w -= PARTS_W;
        }
        // a page begins where the part panel ends and reaches the frame's end (BG_Page_Right's strip too); its
        // contents move as one, PAGE_DX to the right
        if (bg.rfind("BG_Page_", 0) == 0 && e.x == 192) {
            for (auto &c : e.children)
                c.x += 192 + PAGE_DX - PARTS_W;
            e.x = PARTS_W, e.w = layout.width - e.x;
        }
        if (bg == "BG_Header.png")
            place_tabs(e.children);
        if (bg.find("Channels") == std::string::npos || e.w != 192 || e.y == 0)
            continue;
        set(e, 0, 0, PARTS_W, layout.height);
        // the name's field and the volume strip take the width won, but 2 px: the lock mark at the rows' end
        // stood on the card's edge
        const int wider = PARTS_W - 192 - 2;
        std::vector<Element *> rows;
        for (auto &c : e.children)
            if (c.type == "PatchContainer")
                rows.push_back(&c);
        const bool ti = rows.size() == 16;
        for (size_t i = 0; i < rows.size(); i++) {
            Element &row = *rows[i];
            if (!ti) { // the Snow: 98 px panels, 122 px apart, in the middle of the wider card
                row.y = 16 + 122 * (int)i, row.x += (PARTS_W - 192) / 2;
                continue;
            }
            set(row, 13, 18 + 30 * (int)i, 177 + wider, 28);
            for (auto &c : row.children) {
                const std::string &p = c.get("Parameter");
                if (c.type.find("Container") != std::string::npos) { // the name's field and the two keys
                    set(c, 42, 0, 108 + wider, 28);
                    for (auto &k : c.children)
                        if (k.type == "NameEdit")
                            set(k, 4, 0, 66 + wider, 14);
                        else if (k.type == "HierarchicMenu") // Load
                            set(k, 76 + wider, 0, 32, 13);
                        else if (k.type == "PatchSaveMenu")
                            set(k, 76 + wider, 15, 32, 13);
                } else if (c.type == "VUSlider")
                    set(c, 42, 15, 73 + wider, 13);
                else if (c.type == "Knob")
                    set(c, 152 + wider, 2, 24, 24);
                else if (p == "Multi Parameters/Panel Part")
                    set(c, 0, 1, 21, 26);
                else if (p == "Multi Part Bits/Part Enable")
                    set(c, 23, 0, 17, 13);
                else if (p == "VirusControl/Direct Monitoring")
                    set(c, 23, 15, 17, 13);
                else if (p == "LockView/Part Lock Indicator")
                    set(c, 178 + wider, 4, 3, 20);
            }
        }
    }
}

// A menu and its keys on a sub panel get bitmap names of their own ("..._Sub.png"): the skin draws their face
// lighter there, a menu's usual face has the panel's colour (user 2026-12-11: menu and keys looked like two things).
// Knobs and keys too (user 2026-12-13, round 6c: hard to see on a sub panel): the skin draws their body, edge and
// track lighter by the step between a card and a sub panel. on_sub: inside a container that is a sub panel as a
// whole (the distortion's FILTER).
void panel_menus(std::vector<Element> &in, int ox, int oy, const std::string &page, EditorLayout &layout, bool on_sub = false)
{
    for (auto &e : in) {
        const std::string bg = e.get("NormalBack");
        const std::string pg = bg.rfind("BG_Page_", 0) == 0 ? bg : page;
        auto pc = page_cards().find(pg);
        bool sub = on_sub;
        if (pc != page_cards().end())
            for (const Card &c : pc->second)
                sub = sub || (c.sub && ox + e.x >= c.x && oy + e.y >= c.y && ox + e.x + e.w <= c.x + c.w &&
                              oy + e.y + e.h <= c.y + c.h);
        if (sub && bg.size() > 4 && bg.find("_Sub.png") == std::string::npos &&
            (is_menu(e) || e.type == "IncButton" || e.type == "DecButton" || e.type == "Knob" || e.type == "Button" ||
             e.type == "RadioButton")) {
            const std::string now = bg.substr(0, bg.size() - 4) + "_Sub.png";
            auto t = layout.tiles.find(bg);
            if (t != layout.tiles.end())
                layout.tiles[now] = t->second;
            e.attr["NormalBack"] = now;
            if (!e.get("DisabledBack").empty())
                e.attr["DisabledBack"] = bg.substr(0, bg.size() - 4) + "_Sub_Trs.png";
        }
        panel_menus(e.children, ox + e.x, oy + e.y, pg, layout,
                    on_sub || bg == "BG_Page_FX_DistortionFilter.png" || bg == "BG_Page_FX_DistortionStomps.png");
    }
}

// The diagnostics pages' texts ("Virus unavailable", "No Virus TI can be found", ...) stand 10 px apart in the
// layout, closer than the skin's 11 px text is high (user 2026-12-11: lines 2 and 3 stood in each other): each line
// at least LINE_PITCH under the one above it, the lines below move down with it; wider gaps stay as they are.
// (viruseditor.cpp puts its own lines under the "No Virus" page's last one: DIAG_NOTE_Y.)
void space_lines(std::vector<Element> &in, bool diagnostics)
{
    int moved = 0, last = -1000; // how far the lines so far moved down; the line above, where the layout has it
    for (auto &e : in) {
        if (diagnostics && e.type == "StaticText") {
            if (e.y > last && e.y - last < LINE_PITCH)
                moved += LINE_PITCH - (e.y - last);
            last = e.y, e.y += moved;
        }
        space_lines(e.children, diagnostics || e.get("NormalBack") == "BG_Diagnostics.png");
    }
}

} // namespace

void apply_modern(EditorLayout &layout)
{
    apply_patches(layout, modern_patches());
    space_lines(layout.elements, false);
    place_parts(layout);
    join_menu_keys(layout);
    panel_menus(layout.elements, 0, 0, "", layout);
    std::vector<Box> others;
    controls(layout.elements, 0, 0, "", others);
    place_headers(layout.elements, 0, 0, "", others);
}

const std::vector<LayoutPatch> &modern_patches()
{
    // Easy (user review 2026-11-28, round 4): the signal's way as the layout - sources, filter (the hero: a large
    // cutoff ring with a larger response display), amp - and six equal knobs below
    static const std::string E = "BG_Page_Easy.png";
    static const std::string B = "BG_Page_Browser.png";
    static const std::string O = "BG_Page_Osc.png";
    static const std::string F = "BG_Page_Filter.png";
    static const std::string L = "BG_Page_LFO.png";
    static const std::string M = "BG_Page_Matrix.png";
    static const std::string A = "BG_Page_Arp.png";
    static const std::string X = "BG_Page_FX.png";
    static const std::string Y = "BG_Page_FX_2.png";
    static const std::string P = "BG_Page_Common.png";
    static const std::string G = "BG_Page_Preferences.png"; // the Utility section's Config page
    static const std::string R = "BG_Page_Remote.png";
    static const std::string C = "BG_Osc_Classic.png"; // a classic or HyperSaw oscillator's lower group
    static const std::string W = "DSP_BG_LFO_Wave.png"; // an LFO's shape display (named so by a patch below)
    static const std::vector<LayoutPatch> p = {
        {E, "MaskedKnob", "Oscillators/Volume+Saturation", 21, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Oscillators/Volume+Saturation", 37, 112, 48, 18, ""},
        {E, "MaskedKnob", "Suboscillator/Volume", 109, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Suboscillator/Volume", 125, 112, 48, 18, ""},
        {E, "MaskedKnob", "Ring Modulator/Volume", 197, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Ring Modulator/Volume", 213, 112, 48, 18, ""},
        {E, "MaskedKnob", "Filter 1/Cutoff", 316, 33, 176, 176, "KNB_Easy_Cutoff.png"},
        {E, "LP4Response", "Filter 1/Cutoff", 352, 87, 104, 72, ""},
        {E, "HP4Response", "Filter 1/Cutoff", 352, 87, 104, 72, ""},
        {E, "BP4Response", "Filter 1/Cutoff", 352, 87, 104, 72, ""},
        {E, "BS4Response", "Filter 1/Cutoff", 352, 87, 104, 68, ""},
        {E, "VerticalKnob", "Filter 1/Mode", 374, 69, 60, 12, "FDR_Easy_Filter_Mode.png"},
        {E, "TextSlider", "Filter 1/Cutoff", 380, 162, 48, 18, ""},
        {E, "MaskedKnob", "Filter 1/Resonance", 502, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Filter 1/Resonance", 518, 112, 48, 18, ""},
        {E, "Knob", "Amp Envelope/Attack", 630, 47, 52, 52, "KNB_Easy_Env.png"},
        {E, "Knob", "Amp Envelope/Decay", 630, 133, 52, 52, "KNB_Easy_Env.png"},
        // the soft knobs' name texts 6 px inside their fields (user 2026-12-11: too near the left edge)
        // (user 2026-12-13, round 6: knob, its parameter's field right under it, then the name; the fields end
        // where the effects' knobs end, so that the six names of the two cards stand on one line)
        {E, "Knob", "Softknobs/Softknob 1", 45, 279, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 1", 28, 350, 98, 14, ""},
        {E, "Knob", "Softknobs/Softknob 2", 165, 279, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 2", 148, 350, 98, 14, ""},
        {E, "Knob", "Softknobs/Softknob 3", 285, 279, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 3", 268, 350, 98, 14, ""},
        // the effects have no name fields: knob and label sit in the middle of the space below the title
        {E, "Knob", "Delay/Send", 409, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Reverb/Send", 512, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Chorus/Mix", 614, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Chorus/Mix2", 614, 303, 64, 64, "KNB_Easy_Soft.png"},
        // Browser (round 1): one toolbar line per list - bank menu, previous / next keys, and for the upper list the
        // category filter and a search box as high as the menus, 8 px between all of them; the bitmaps only this
        // page uses keep their names
        {B, "PatchBrowser", "Browser 0/Selected Bank", 19, 32, 671, 178, ""},
        {B, "HierarchicMenu", "Browser 0/Selected Bank", 19, 7, 386, 23, ""},
        {B, "DecButton", "Browser 0/Selected Bank", 413, 7, 22, 23, "BTN_Browser_Prev.png"},
        {B, "IncButton", "Browser 0/Selected Bank", 443, 7, 22, 23, "BTN_Browser_Next.png"},
        {B, "Menu", "Repository Actions/Category Filter", 473, 7, 76, 23, ""},
        {B, "RadioButton", "Repository Actions/Search", 557, 7, 23, 23, ""},
        {B, "SearchEdit", "Repository Actions/Search", 580, 7, 110, 23, ""},
        {B, "HierarchicMenu", "Browser 1/Selected Bank", 19, 218, 386, 23, ""},
        {B, "DecButton", "Browser 1/Selected Bank", 413, 218, 22, 23, "BTN_Browser_Prev.png"},
        {B, "IncButton", "Browser 1/Selected Bank", 443, 218, 22, 23, "BTN_Browser_Next.png"},
        // Osc (round 1): oscillator 2's FM / sync knobs sit in a titled panel high enough for their labels below
        // them, the FM mode menu inside it
        // (user 2026-12-11: the panel over the wider card's width, 93 px high: its mode menu beside its title,
        // the knobs below with their names inside the panel)
        // (the sync panel has no menu: its knobs beside the title, their two-line names below)
        {O, "Container", "", 270, 149, 169, 94, "", "BG_Osc_FM.png"},
        {O, "Container", "", 270, 149, 169, 94, "", "BG_Osc_HSaw_Sync.png"},
        {"BG_Osc_FM.png", "Knob", "Oscillator 2/FM Amount", 12, 31, 43, 43, ""},
        {"BG_Osc_FM.png", "Knob", "Oscillator 2 Wavetable/FM Amount", 12, 31, 43, 43, ""},
        {"BG_Osc_FM.png", "Knob", "Oscillator 2/FilterEnv > FM", 63, 31, 43, 43, ""},
        {"BG_Osc_FM.png", "Knob", "Oscillator 2 Wavetable/FilterEnv > FM", 63, 31, 43, 43, ""},
        {"BG_Osc_FM.png", "Knob", "Velocity Response/FM Amount", 114, 31, 43, 43, ""},
        {"BG_Osc_HSaw_Sync.png", "Knob", "Oscillator 2 HyperSaw/CrossOscillatorSyncFrequency", 12, 20, 43, 43, ""},
        {"BG_Osc_HSaw_Sync.png", "Knob", "Velocity Response/FM Amount", 63, 20, 43, 43, ""},
        {"BG_Osc_HSaw_Sync.png", "Knob", "Oscillator 2 HyperSaw/FilterEnv > SyncFrequency", 114, 20, 43, 43, ""},
        {O, "Menu", "Oscillator 2/FM Mode", 314, 153, 100, 23, ""}, // its keys follow (join_menu_keys)
        {O, "Menu", "Oscillator 2 Wavetable/FM Mode WaveTable", 314, 153, 100, 23, ""},
        // the common card's two rows above the panel: sync and envelope amount, then three knobs, each where its
        // name is centred below it (user 2026-12-11 round 3: VEL▸PW stood 8 px right of its knob): PHASE INIT
        // begins at the card's edge, so the middle knob stands 62 px from the first and 50 from the last (with
        // 6 px to spare for a wider typeface)
        // (the sync key ends where the envelope knob beside it ends: its name 4 px under it on the knob name's line,
        // user 2026-12-12; so do the menus, keys and sliders below that stand in a row of knobs)
        // (round 6, R1: the sync key - a 17 x 13 on/off key now - on the middle line of the knob beside it)
        {O, "Button", "Oscillator 1/Sync", 290, 42, 17, 13, ""},
        {O, "Knob", "Oscillator 2/FilterEnv > Pitch", 390, 27, 43, 43, ""},
        {O, "Knob", "Oscillator 2 HyperSaw/FilterEnv > Pitch", 390, 27, 43, 43, ""},
        {O, "Knob", "Oscillator 2 Wavetable/FilterEnv > Pitch", 390, 27, 43, 43, ""},
        {O, "Knob", "Oscillators/Phase Init", 278, 87, 43, 43, ""},
        {O, "Knob", "Velocity Response/Pulse Width", 340, 87, 43, 43, ""},
        {O, "Knob", "Patch Common/Portamento", 390, 87, 43, 43, ""},
        // the Noise and Punch cards: a smaller knob below the title
        {O, "Knob", "Noise Oscillator/Color", 325, 283, 34, 34, "KNB_Osc_Small.png"},
        {O, "Knob", "Patch Common/Punch Intensity", 325, 368, 34, 34, "KNB_Osc_Small.png"},
        // oscillator 3 and unison: the knobs as far apart as their names are wide, menu and knobs on one
        // centre line, the names below inside the card
        // (round 4: the two menus end where their rows' knobs end, so that their names stand 4 px under them on
        // the knob names' line: menu and name in the middle of the card's room below its title)
        // (round 6, R1: both menus on their knobs' middle line; the names stay on the knob names' line)
        {O, "Menu", "Oscillator 3/Mode", 28, 283, 110, 23, ""},
        {O, "Knob", "Oscillator 3/Semitone", 174, 273, 43, 43, ""},
        {O, "Knob", "Oscillator 3/Detune", 234, 273, 43, 43, ""},
        {O, "Menu", "Unison/Mode", 22, 368, 90, 23, ""},
        {O, "Knob", "Unison/Detune", 123, 358, 43, 43, ""},
        {O, "Knob", "Unison/Pan Spread", 181, 358, 43, 43, ""},
        {O, "Knob", "Unison/LFO Phase", 240, 358, 43, 43, ""},
        // the mixer's two slider columns in its narrower card (page_lines joins them)
        // (round 6: pictures of their own for the two balances here: the other pages' are 133 x 14, and a strip
        // shows the right frames only on a control of its own size - round 6d, the balance faders jumped)
        {O, "HorizontalSlider", "Oscillator 1/Balance", 396, 285, 125, 22, "FDR_Mixer.png"},
        {O, "HorizontalSlider", "Oscillator 3/Volume", 396, 330, 125, 22, ""},
        {O, "HorizontalSlider", "Suboscillator/Volume", 396, 375, 125, 22, ""},
        {O, "HorizontalSlider", "Oscillators/Volume+Saturation", 560, 285, 125, 22, "FDR_Mixer_OscVol.png"},
        {O, "HorizontalSlider", "Noise Oscillator/Volume", 560, 330, 125, 22, ""},
        {O, "HorizontalSlider", "Ring Modulator/Volume", 560, 375, 125, 22, ""},
        // oscillator 2's mode menu starts right of the card's title, like oscillator 1's, which ends 4 px
        // before the semitone knob beside its lower edge
        {O, "Menu", "Oscillator 2/Mode", 517, 24, 124, 23, ""},
        {O, "Menu", "Oscillator 1/Mode", 77, 24, 122, 23, ""},
        // oscillator 1 and 2 in their 242 px cards: side knobs, ring and its display 8 to 10 px closer together
        {O, "Knob", "Oscillator 1/Semitone", 203, 47, 43, 43, ""},
        {O, "MaskedKnob", "Oscillator 1/Shape", 70, 55, 129, 129, ""},
        {O, "MaskedKnob", "Oscillator 1 HyperSaw/Density", 70, 55, 129, 129, ""},
        {O, "MaskedKnob", "Oscillator 1 Wavetable/WaveTableIndex", 70, 55, 129, 129, ""},
        {O, "Container", "", 89, 75, 91, 91, "", "DSP_BG_Osc_View_Classic.png", "Oscillator 1/"},
        {O, "Container", "", 89, 75, 91, 91, "", "DSP_BG_Osc_View_Table.png", "Oscillator 1/"},
        {O, "Container", "", 89, 75, 91, 91, "", "DSP_BG_Osc_View_HSaw.png", "Oscillator 1/"},
        {O, "RadioButton", "Suboscillator/Shape", 28, 104, 31, 13, "", "BTN_Tri_NRM.png"}, // (in the SUB OSC panel)
        {O, "RadioButton", "Suboscillator/Shape", 28, 88, 31, 13, "", "BTN_Pulse_NRM.png"},
        {O, "Container", "", 11, 189, 251, 64, "", "BG_Osc_Wavetable.png", "Oscillator 1/"},
        {O, "Container", "", 11, 189, 251, 64, "", "BG_Osc_Wave_PWM.png", "Oscillator 1/"},
        {O, "Container", "", 11, 189, 251, 64, "", "BG_Osc_Simple.png", "Oscillator 1/"},
        {O, "Container", "", 48, 189, 203, 64, "", "BG_Osc_Complex.png", "Oscillator 1/"},
        {O, "Knob", "Oscillator 2/Semitone", 463, 47, 43, 43, ""},
        {O, "Knob", "Oscillator 2/Detune", 646, 47, 43, 43, ""},
        {O, "MaskedKnob", "Oscillator 2/Shape", 508, 55, 129, 129, ""},
        {O, "MaskedKnob", "Oscillator 2 HyperSaw/Density", 508, 55, 129, 129, ""},
        {O, "MaskedKnob", "Oscillator 2 Wavetable/WaveTableIndex", 508, 55, 129, 129, ""},
        {O, "Container", "", 527, 75, 91, 91, "", "DSP_BG_Osc_View_Classic.png", "Oscillator 2/"},
        {O, "Container", "", 527, 75, 91, 91, "", "DSP_BG_Osc_View_Table.png", "Oscillator 2/"},
        {O, "Container", "", 527, 75, 91, 91, "", "DSP_BG_Osc_View_HSaw.png", "Oscillator 2/"},
        {O, "Container", "", 447, 189, 251, 64, "", "BG_Osc_Wavetable.png", "Oscillator 2/"},
        {O, "Container", "", 447, 189, 251, 64, "", "BG_Osc_Wave_PWM.png", "Oscillator 2/"},
        {O, "Container", "", 447, 189, 251, 64, "", "BG_Osc_Simple.png", "Oscillator 2/"},
        {O, "Container", "", 456, 189, 203, 64, "", "BG_Osc_Complex.png", "Oscillator 2/"},
        // the side knobs 65 px apart (user 2026-12-11 round 3: keep the names, move the knobs): two two-line names
        // (SEMI TONE, VEL▸OSC1) fit between them with their room (LABEL_GAP) and NAME_ROOM more between the two
        // than between their own lines. The upper ones begin right under the title's line, the lower ones end
        // 6 px above the classic box; lower they would stand in the wavetable knobs' row
        {O, "Knob", "Oscillator 1/Keyfollow", 22, 155, 43, 43, ""},
        {O, "Knob", "Velocity Response/Osc1 Shape", 203, 155, 43, 43, ""},
        {O, "Knob", "Velocity Response/Osc2 Shape", 463, 155, 43, 43, ""},
        {O, "Knob", "Oscillator 2/Keyfollow", 646, 155, 43, 43, ""},
        // Osc round 3: the classic oscillators' box (wave select, pulse width, the HyperSaw's fields) over the
        // card's width at its bottom, its contents on one centre line
        {O, "Container", "", 20, 196, 226, 52, "", C, "Oscillator 1/uses Classic Display"},
        {O, "Container", "", 463, 196, 226, 52, "", C, "Oscillator 2/uses Classic Display"},
        {C, "Container", "", 0, 8, 226, 40, "", "", "is Classic Oscillator"},
        {C, "Container", "", 0, 0, 226, 40, "", "", "Shape < 64"},
        {C, "Container", "", 0, 0, 226, 40, "", "", "Shape > 63"},
        {C, "Container", "", 0, 8, 226, 40, "", "DSP_BG_Mode_Par_HSaw.png"},
        {C, "VerticalKnob", "Oscillator 1/WaveSelect", 6, 3, 64, 34, ""},
        {C, "VerticalKnob", "Oscillator 2/WaveSelect", 6, 3, 64, 34, ""},
        {C, "TextSlider", "Oscillator 1/WaveSelect", 78, 14, 110, 12, ""},
        {C, "TextSlider", "Oscillator 2/WaveSelect", 78, 14, 110, 12, ""},
        {C, "Menu", "Oscillator 1/WaveSelect", 200, 12, 16, 16, ""},
        {C, "Menu", "Oscillator 2/WaveSelect", 200, 12, 16, 16, ""},
        {C, "HorizontalKnob", "Oscillator 1/Pulsewidth", 72, 6, 148, 28, ""},
        {C, "HorizontalKnob", "Oscillator 2/Pulsewidth", 72, 6, 148, 28, ""},
        // (round 4: the HyperSaw's bars begin 7 px under the word HYPERSAW instead of 2, on the same ground line)
        {"DSP_BG_Osc_View_HSaw.png", "OscHypersawShape", "Oscillator 1 HyperSaw/DetuneSpread", 13, 25, 64, 34, ""},
        {"DSP_BG_Osc_View_HSaw.png", "OscHypersawShape", "Oscillator 2 HyperSaw/DetuneSpread", 13, 25, 64, 34, ""},
        {C, "TextSlider", "Oscillator 1 HyperSaw/DetuneSpread", 58, 8, 56, 24, ""},
        {C, "TextSlider", "Oscillator 2 HyperSaw/DetuneSpread", 58, 8, 56, 24, ""},
        {C, "TextSlider", "Oscillator 2 HyperSaw/CrossOscillatorSyncFrequency", 162, 8, 56, 24, ""},
        // Filter (round 1): the mode keys right of the card's title, larger envelope keys (hard to hit before),
        // lower displays and amplifier knobs under the titles
        {F, "Container", "", 100, 28, 134, 22, "", "", "Filter 1/Analog Mode Off"},
        {F, "Container", "", 100, 28, 150, 25, "", "", "Filter 1/Analog Mode On"},
        {F, "RadioButton", "Filter 2/Mode", 544, 28, 31, 15, "", "BTN_Filter_Mode_LP.png"},
        {F, "RadioButton", "Filter 2/Mode", 576, 28, 31, 15, "", "BTN_Filter_Mode_HP.png"},
        {F, "RadioButton", "Filter 2/Mode", 608, 28, 31, 15, "", "BTN_Filter_Mode_BP.png"},
        {F, "RadioButton", "Filter 2/Mode", 640, 28, 31, 15, "", "BTN_Filter_Mode_BS.png"},
        // (user 2026-12-11) filter 1 and 2 in 242 px cards for a wider middle card: side knobs, ring and display
        // 8 to 10 px closer together; the +/- key lower, clear of the name above it, beside the arrow (page_lines)
        {F, "Knob", "Filter 1/Envelope Amount", 25, 53, 43, 43, ""},
        {F, "Knob", "Velocity Response/Filter 1 Envelope Amount", 25, 151, 43, 43, ""},
        {F, "Button", "Filter 1/Polarity", 27, 127, 19, 19, ""},
        {F, "Knob", "Filter 1/Resonance", 203, 53, 43, 43, ""},
        {F, "Knob", "Velocity Response/Filter 1 Resonance", 203, 151, 43, 43, ""},
        {F, "MaskedKnob", "Filter 1/Cutoff", 70, 55, 129, 129, ""},
        {F, "LP4Response", "Filter 1/Cutoff", 94, 88, 81, 63, ""},
        {F, "BP4Response", "Filter 1/Cutoff", 94, 88, 81, 59, ""},
        {F, "HP4Response", "Filter 1/Cutoff", 94, 88, 81, 59, ""},
        {F, "BS4Response", "Filter 1/Cutoff", 94, 88, 81, 55, ""},
        {F, "TextSlider", "Filter 1/Cutoff", 126, 148, 18, 12, ""},
        {F, "VerticalKnob", "Filter 1/Mode", 104, 81, 60, 12, ""}, // wide enough for "Low Pass"
        {F, "Knob", "Filter 2/Resonance", 463, 53, 43, 43, ""},
        {F, "Knob", "Velocity Response/Filter 2 Resonance", 463, 151, 43, 43, ""},
        {F, "Knob", "Filter 2/Envelope Amount", 641, 53, 43, 43, ""},
        {F, "Knob", "Velocity Response/Filter 2 Envelope Amount", 641, 151, 43, 43, ""},
        {F, "Button", "Filter 2/Polarity", 663, 127, 19, 19, ""},
        {F, "MaskedKnob", "Filter 2/Cutoff", 510, 55, 129, 129, ""},
        {F, "MaskedKnob", "Filter 2/Offset for FilterLink", 510, 55, 129, 129, ""},
        {F, "LP4Response", "Filter 2/Cutoff", 534, 88, 81, 63, ""},
        {F, "BP4Response", "Filter 2/Cutoff", 534, 88, 81, 59, ""},
        {F, "HP4Response", "Filter 2/Cutoff", 534, 88, 81, 59, ""},
        {F, "BS4Response", "Filter 2/Cutoff", 534, 88, 81, 55, ""},
        {F, "LP4Response", "Filter 2/Offset for FilterLink", 534, 88, 81, 63, ""},
        {F, "BP4Response", "Filter 2/Offset for FilterLink", 534, 88, 81, 59, ""},
        {F, "HP4Response", "Filter 2/Offset for FilterLink", 534, 88, 81, 59, ""},
        {F, "BS4Response", "Filter 2/Offset for FilterLink", 534, 88, 81, 55, ""},
        {F, "TextSlider", "Filter 2/Cutoff", 566, 148, 18, 12, ""},
        {F, "TextSlider", "Filter 2/Offset for FilterLink", 566, 148, 18, 12, ""},
        {F, "VerticalKnob", "Filter 2/Mode", 544, 81, 60, 12, ""},
        // analog mode: a key with its name, like the cutoff link's (the skin draws it by the new bitmap names)
        {F, "RadioButton", "Filter 1/Mode", 160, 211, 90, 19, "BTN_Filter_Analog.png", "BTN_Alu_LED_NRM.png"},
        {F, "RadioButton", "Filter 1/Mode", 160, 211, 90, 19, "BTN_Filter_Analog_REV.png", "BTN_Alu_LED_REV_NRM.png"},
        // the middle card: lower sliders (14 px, as the Common page's), the display panel 4 px lower and wider,
        // its link keys wide enough for their words with room between them
        {F, "HorizontalSlider", "Oscillators/Volume+Saturation", 288, 29, 133, 14, ""},
        // (user 2026-12-13, round 6e: the routing keys and the diagram under them as wide as the panel lets them,
        // 6 px inside it - the words filled their keys and the diagram's boxes)
        {F, "RadioButton", "Filters/Routing", 276, 67, 37, 15, "", "BTN_Filter_Routing_Ser4.png"},
        {F, "RadioButton", "Filters/Routing", 316, 67, 37, 15, "", "BTN_Filter_Routing_Ser6.png"},
        {F, "RadioButton", "Filters/Routing", 356, 67, 37, 15, "", "BTN_Filter_Routing_Par4.png"},
        {F, "RadioButton", "Filters/Routing", 396, 67, 37, 15, "", "BTN_Filter_Routing_Split.png"},
        // (round 4: the saturation type's menu 20 px high like the delay's; its 7 px come from the room between the
        // panel's top, the keys, the display, the menu and the keyboard, now 4 px each)
        {F, "VerticalSlider", "Filters/Routing", 276, 86, 157, 42, ""},
        {F, "Menu", "Voice Saturation/Type", 301, 132, 95, 20, ""},
        []{ LayoutPatch p{"BG_Page_Filter.png", "StaticText", "", 298, 133, 112, 18, ""}; p.from_x = 298, p.from_y = 132; return p; }(),
        {F, "InverseHorizontalKnob", "Filters/Keyfollow Base", 292, 169, 125, 21, ""},
        {F, "Button", "Filters/Cutoff Link", 275, 194, 77, 15, ""},
        {F, "Button", "VirusControl Links/Filter Link", 357, 194, 77, 15, ""},
        // (the displays 68 px high: the knobs' names below them end inside the cards with their room)
        {F, "RadioButton", "Envelope/Select", 24, 287, 26, 22, "BTN_Filter_Env_Key_F.png", "BTN_Filter_Env_Filter.png"},
        {F, "RadioButton", "Envelope/Select", 24, 310, 26, 22, "BTN_Filter_Env_Key_3.png", "BTN_Filter_Env_3.png"},
        {F, "RadioButton", "Envelope/Select", 24, 333, 26, 22, "BTN_Filter_Env_Key_4.png", "BTN_Filter_Env_4.png"},
        {F, "ADSTREnvelope", "Filter Envelope/Attack", 56, 287, 201, 68, ""},
        {F, "ADSTREnvelope", "Envelope 3/Attack", 56, 287, 201, 68, ""},
        {F, "ADSTREnvelope", "Envelope 4/Attack", 56, 287, 201, 68, ""},
        {F, "ADSTREnvelope", "Amp Envelope/Attack", 452, 287, 225, 68, ""},
        {F, "Knob", "Patch Common/Volume", 283, 288, 43, 43, ""},
        {F, "Knob", "Patch Common/Panorama", 333, 288, 43, 43, ""},
        {F, "Knob", "Delay/Send", 383, 288, 43, 43, ""},
        {F, "Knob", "Velocity Response/Volume", 283, 348, 43, 43, ""},
        {F, "Knob", "Velocity Response/Panorama", 333, 348, 43, 43, ""},
        {F, "Knob", "Reverb/Send", 383, 348, 43, 43, ""},
        // the envelope knobs a little closer and higher: rows and labels end inside their cards; key follow
        // too, centred under its filter's ring
        {F, "Knob", "Filter 1/Keyfollow", 113, 187, 43, 43, ""},
        {F, "Knob", "Filter 2/Keyfollow", 553, 187, 43, 43, ""},
        {F, "HorizontalSlider", "Filters/Balance", 288, 217, 133, 14, ""},
        {F, "Knob", "Filter Envelope/Attack", 20, 359, 43, 43, ""},
        {F, "Knob", "Filter Envelope/Decay", 69, 359, 43, 43, ""},
        {F, "Knob", "Filter Envelope/Sustain", 118, 359, 43, 43, ""},
        {F, "Knob", "Filter Envelope/Sustain Time", 167, 359, 43, 43, ""},
        {F, "Knob", "Filter Envelope/Release", 216, 359, 43, 43, ""},
        {F, "Knob", "Envelope 3/Attack", 20, 359, 43, 43, ""},
        {F, "Knob", "Envelope 3/Decay", 69, 359, 43, 43, ""},
        {F, "Knob", "Envelope 3/Sustain", 118, 359, 43, 43, ""},
        {F, "Knob", "Envelope 3/Sustain Time", 167, 359, 43, 43, ""},
        {F, "Knob", "Envelope 3/Release", 216, 359, 43, 43, ""},
        {F, "Knob", "Envelope 4/Attack", 20, 359, 43, 43, ""},
        {F, "Knob", "Envelope 4/Decay", 69, 359, 43, 43, ""},
        {F, "Knob", "Envelope 4/Sustain", 118, 359, 43, 43, ""},
        {F, "Knob", "Envelope 4/Sustain Time", 167, 359, 43, 43, ""},
        {F, "Knob", "Envelope 4/Release", 216, 359, 43, 43, ""},
        {F, "Knob", "Amp Envelope/Attack", 448, 359, 43, 43, ""},
        {F, "Knob", "Amp Envelope/Decay", 497, 359, 43, 43, ""},
        {F, "Knob", "Amp Envelope/Sustain", 546, 359, 43, 43, ""},
        {F, "Knob", "Amp Envelope/Sustain Time", 595, 359, 43, 43, ""},
        {F, "Knob", "Amp Envelope/Release", 644, 359, 43, 43, ""},
        // LFO (round 1): larger rate rings in the middle of their cards' height, the second knob row and the
        // sliders high enough for their labels, the modulation rows clear of the titles
        // (user 2026-12-11 round 3) the three shape displays: a box of their own name and size (the shared one is
        // drawn for the oscillators' 226 x 40 box: only its top left corner was round here), 5 px higher, so
        // that both text lines stand as far from its edges (CLK OFF stood on the lower one)
        []{ LayoutPatch p{"BG_Page_LFO.png", "Container", "", 185, 61, 126, 40, "DSP_BG_LFO_Wave.png", "DSP_BG_Mode_Par_Wave.png"}; p.from_x = 185, p.from_y = 61; return p; }(),
        []{ LayoutPatch p{"BG_Page_LFO.png", "Container", "", 185, 213, 126, 40, "DSP_BG_LFO_Wave.png", "DSP_BG_Mode_Par_Wave.png"}; p.from_x = 185, p.from_y = 213; return p; }(),
        []{ LayoutPatch p{"BG_Page_LFO.png", "Container", "", 185, 366, 126, 40, "DSP_BG_LFO_Wave.png", "DSP_BG_Mode_Par_Wave.png"}; p.from_x = 185, p.from_y = 366; return p; }(),
        {W, "VerticalKnob", "LFO 1/Shape", 2, 3, 64, 34, ""},
        {W, "VerticalKnob", "LFO 2/Shape", 2, 3, 64, 34, ""},
        {W, "VerticalKnob", "LFO 3/Shape", 2, 3, 64, 34, ""},
        {W, "TextSlider", "LFO 1/Shape", 71, 6, 52, 12, ""},
        {W, "TextSlider", "LFO 2/Shape", 71, 6, 52, 12, ""},
        {W, "TextSlider", "LFO 3/Shape", 71, 6, 52, 12, ""},
        []{ LayoutPatch p{"DSP_BG_LFO_Wave.png", "StaticText", "", 71, 22, 24, 12, ""}; p.from_x = 71, p.from_y = 23; return p; }(),
        {W, "Menu", "LFO 1/Clock", 93, 22, 30, 12, ""},
        {W, "Menu", "LFO 2/Clock", 93, 22, 30, 12, ""},
        {W, "Menu", "LFO 3/Clock", 93, 22, 30, 12, ""},
        {L, "MaskedKnob", "LFO 1/Rate", 24, 34, 100, 100, "KNB_LFO_Rate_Big.png"},
        {L, "MaskedKnob", "LFO 1 Clock/Divider", 24, 34, 100, 100, "KNB_LFO_Rate_Big.png"},
        {L, "TextSlider", "LFO 1/Rate", 50, 75, 48, 18, ""},
        {L, "TextSlider", "LFO 1 Clock/Divider", 50, 75, 48, 18, ""},
        {L, "Knob", "LFO 1/Keyfollow", 134, 22, 43, 43, ""},
        {L, "Knob", "LFO 1/Trigger Phase", 134, 84, 43, 43, ""},
        // (user 2026-12-11) the contour slider 14 px high: its name on the trigger phase's line inside the card;
        // Mono and Env mode above each other: MONO below its key, then ENV / MODE on two lines above its own
        // (round 4, the original's order), NAME_ROOM between the two names
        {L, "HorizontalSlider", "LFO 1/Contour", 181, 113, 133, 14, ""},
        // (user 2026-12-13, round 6: 17 x 13 on/off keys. R1: Mono on the middle line of the key follow knob, its
        // name on that knob's name line; Env mode's two-line name NAME_ROOM under it, above its key as before)
        {L, "Button", "LFO 1/Poly Mode", 340, 37, 17, 13, ""},
        {L, "Button", "LFO 1/Envelope Mode", 340, 116, 17, 13, ""},
        {L, "Knob", "LFO 1/Dest Osc1", 395, 29, 43, 43, ""},
        {L, "Knob", "LFO 1/Dest Osc2", 455, 29, 43, 43, ""},
        {L, "Knob", "LFO 1/Dest Pulsewidth", 518, 29, 43, 43, ""},
        {L, "Knob", "LFO 1/Dest Reso1+2", 576, 29, 43, 43, ""},
        {L, "Knob", "LFO 1/Dest Filtergain", 633, 29, 43, 43, ""},
        {L, "Button", "VirusControl Links/LFO1 Mod Link", 435, 90, 24, 16, "BTN_LFO_Link.png"},
        // (R1: the ASSIGN menu on its amount knob's middle line. The knob has no name, so ASSIGN stays right under
        // its menu: on the knob's lower edge it would need 7 px the card does not have under FILTER GAIN)
        {L, "Knob", "LFO 1/Dest Assign Amount", 485, 93, 43, 43, ""},
        {L, "Menu", "LFO 1/Dest Assign Target", 538, 103, 142, 23, ""},
        {L, "MaskedKnob", "LFO 2/Rate", 24, 186, 100, 100, "KNB_LFO_Rate_Big.png"},
        {L, "MaskedKnob", "LFO 2 Clock/Divider", 24, 186, 100, 100, "KNB_LFO_Rate_Big.png"},
        {L, "TextSlider", "LFO 2/Rate", 50, 227, 48, 18, ""},
        {L, "TextSlider", "LFO 2 Clock/Divider", 50, 227, 48, 18, ""},
        {L, "Knob", "LFO 2/Keyfollow", 134, 174, 43, 43, ""},
        {L, "Knob", "LFO 2/Trigger Phase", 134, 236, 43, 43, ""},
        {L, "HorizontalSlider", "LFO 2/Contour", 181, 265, 133, 14, ""},
        {L, "Button", "LFO 2/Poly Mode", 340, 189, 17, 13, ""},
        {L, "Button", "LFO 2/Envelope Mode", 340, 268, 17, 13, ""},
        {L, "Knob", "LFO 2/Dest Cutoff1", 395, 181, 43, 43, ""},
        {L, "Knob", "LFO 2/Dest Cutoff2", 455, 181, 43, 43, ""},
        {L, "Knob", "LFO 2/Dest Shape1+2", 518, 181, 43, 43, ""},
        {L, "Knob", "LFO 2/Dest Panorama", 576, 181, 43, 43, ""},
        {L, "Knob", "LFO 2/Dest FM Amount", 633, 181, 43, 43, ""},
        {L, "Button", "VirusControl Links/LFO2 Mod Link", 435, 242, 24, 16, "BTN_LFO_Link.png"},
        {L, "Knob", "LFO 2/Dest Assign Amount", 485, 245, 43, 43, ""},
        {L, "Menu", "LFO 2/Dest Assign Target", 538, 255, 142, 23, ""},
        {L, "MaskedKnob", "LFO 3/Rate", 32, 332, 83, 83, ""},
        {L, "MaskedKnob", "LFO 3 Clock/Divider", 32, 332, 83, 83, ""},
        {L, "TextSlider", "LFO 3/Rate", 50, 365, 48, 18, ""},
        {L, "TextSlider", "LFO 3 Clock/Divider", 50, 365, 48, 18, ""},
        {L, "Knob", "LFO 3/Keyfollow", 134, 349, 43, 43, ""},
        // (round 4: Mono ends where the row's knobs end: its name as near to it as on LFO 1 and 2)
        {L, "Button", "LFO 3/Poly Mode", 340, 364, 17, 13, ""}, // (round 6: on the knobs' middle line)
        // Matrix: the source menu on the header line; per row the amount slider, then its destination menu (the
        // original's order: round 2, user "sliders first and then combobox"); the block in the middle of the card
        {M, "Menu", "Assign Slot 1/Source", 134, 16, 204, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 1/Amount 1", 48, 50, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 1/Destination 1", 178, 50, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 1/Amount 2", 48, 76, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 1/Destination 2", 178, 76, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 1/Amount 3", 48, 102, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 1/Destination 3", 178, 102, 160, 23, ""},
        {M, "Menu", "Assign Slot 2/Source", 134, 158, 204, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 2/Amount 1", 48, 192, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 2/Destination 1", 178, 192, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 2/Amount 2", 48, 218, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 2/Destination 2", 178, 218, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 2/Amount 3", 48, 244, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 2/Destination 3", 178, 244, 160, 23, ""},
        {M, "Menu", "Assign Slot 3/Source", 134, 300, 204, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 3/Amount 1", 48, 334, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 3/Destination 1", 178, 334, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 3/Amount 2", 48, 360, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 3/Destination 2", 178, 360, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 3/Amount 3", 48, 386, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 3/Destination 3", 178, 386, 160, 23, ""},
        {M, "Menu", "Assign Slot 4/Source", 480, 16, 204, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 4/Amount 1", 394, 50, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 4/Destination 1", 524, 50, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 4/Amount 2", 394, 76, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 4/Destination 2", 524, 76, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 4/Amount 3", 394, 102, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 4/Destination 3", 524, 102, 160, 23, ""},
        {M, "Menu", "Assign Slot 5/Source", 480, 158, 204, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 5/Amount 1", 394, 192, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 5/Destination 1", 524, 192, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 5/Amount 2", 394, 218, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 5/Destination 2", 524, 218, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 5/Amount 3", 394, 244, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 5/Destination 3", 524, 244, 160, 23, ""},
        {M, "Menu", "Assign Slot 6/Source", 480, 300, 204, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 6/Amount 1", 394, 334, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 6/Destination 1", 524, 334, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 6/Amount 2", 394, 360, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 6/Destination 2", 524, 360, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 6/Amount 3", 394, 386, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 6/Destination 3", 524, 386, 160, 23, ""},
        // Arp: the pattern editor below its title - velocity knobs, step keys, bars, the length slider, the length
        // knobs - and its keys (shift, randomize) in a row at the bottom (round 2: the user wants them there); the
        // editor's own background gets a name of its own (the layout shares one bitmap with the "switch to
        // User" state); the settings' knobs a little higher, their labels clear of the card's edge
        {A, "Container", "", 19, 105, 671, 317, "BG_Arp_User_Pattern.png", "BG_Arp_User_Pattern_Dis.png",
         "Editor is Active"},
        {A, "Container", "", 19, 105, 671, 317, "", "BG_Arp_User_Pattern_Dis.png", "is NOT Active"},
        {A, "KickButton", "VirusControl/ExecuteARPShiftLeft", 30, 396, 31, 19, ""},
        {A, "KickButton", "VirusControl/ExecuteARPShiftRight", 62, 396, 31, 19, ""},
        {A, "KickButton", "VirusControl/ExecuteARPRandomNote", 522, 396, 51, 19, ""},
        {A, "KickButton", "VirusControl/ExecuteARPRandomVelo", 574, 396, 51, 19, ""},
        {A, "KickButton", "VirusControl/ExecuteARPRandomLength", 626, 396, 51, 19, ""},
        // (user 2026-12-12: the four menus end where the row's knobs end, their names 4 px under them; the hold key
        // stays on the menus' line)
        // (user 2026-12-13, round 6, R1: menus and the hold key - a 17 x 13 on/off key with its name below now -
        // on the knobs' middle line, all seven names on the knobs' name line)
        {A, "Menu", "Arpeggiator/Mode", 28, 36, 102, 23, ""},
        {A, "Menu", "Arpeggiator/Pattern", 159, 36, 102, 23, ""},
        {A, "Menu", "Arpeggiator/OctaveRange", 291, 36, 51, 23, ""},
        {A, "Menu", "Arpeggiator/Clock", 370, 36, 102, 23, ""},
        {A, "Button", "Arpeggiator/HoldEnable", 654, 41, 17, 13, ""},
        // (72 px apart: SWING stands centred under its knob beside NOTE LENGTH, round 3's check)
        {A, "Knob", "Arpeggiator/NoteLength", 514, 26, 43, 43, ""},
        {A, "Knob", "Arpeggiator/Swing", 586, 26, 43, 43, ""},
        {A, "ArpEdit", "Arpeggiator User Pattern/Step 1 Velocity", 14, 92, 640, 118, ""},
        {A, "HorizontalSlider", "Arpeggiator/UserPatternLength", 14, 216, 640, 11, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 1 Velocity", 12, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 1 Bitfield", 14, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 1 Length", 12, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 2 Velocity", 32, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 2 Bitfield", 35, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 2 Length", 32, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 3 Velocity", 52, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 3 Bitfield", 55, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 3 Length", 52, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 4 Velocity", 72, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 4 Bitfield", 75, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 4 Length", 72, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 5 Velocity", 92, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 5 Bitfield", 95, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 5 Length", 92, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 6 Velocity", 112, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 6 Bitfield", 115, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 6 Length", 112, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 7 Velocity", 132, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 7 Bitfield", 135, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 7 Length", 132, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 8 Velocity", 152, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 8 Bitfield", 155, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 8 Length", 152, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 9 Velocity", 172, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 9 Bitfield", 175, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 9 Length", 172, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 10 Velocity", 192, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 10 Bitfield", 195, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 10 Length", 192, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 11 Velocity", 212, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 11 Bitfield", 215, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 11 Length", 212, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 12 Velocity", 232, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 12 Bitfield", 235, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 12 Length", 232, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 13 Velocity", 252, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 13 Bitfield", 255, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 13 Length", 252, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 14 Velocity", 272, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 14 Bitfield", 275, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 14 Length", 272, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 15 Velocity", 292, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 15 Bitfield", 295, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 15 Length", 292, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 16 Velocity", 312, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 16 Bitfield", 315, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 16 Length", 312, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 17 Velocity", 332, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 17 Bitfield", 335, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 17 Length", 332, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 18 Velocity", 352, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 18 Bitfield", 355, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 18 Length", 352, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 19 Velocity", 372, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 19 Bitfield", 375, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 19 Length", 372, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 20 Velocity", 392, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 20 Bitfield", 395, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 20 Length", 392, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 21 Velocity", 412, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 21 Bitfield", 415, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 21 Length", 412, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 22 Velocity", 432, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 22 Bitfield", 435, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 22 Length", 432, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 23 Velocity", 452, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 23 Bitfield", 455, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 23 Length", 452, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 24 Velocity", 472, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 24 Bitfield", 475, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 24 Length", 472, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 25 Velocity", 492, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 25 Bitfield", 495, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 25 Length", 492, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 26 Velocity", 512, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 26 Bitfield", 515, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 26 Length", 512, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 27 Velocity", 532, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 27 Bitfield", 535, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 27 Length", 532, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 28 Velocity", 552, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 28 Bitfield", 555, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 28 Length", 552, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 29 Velocity", 572, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 29 Bitfield", 575, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 29 Length", 572, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 30 Velocity", 592, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 30 Bitfield", 595, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 30 Length", 592, 260, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 31 Velocity", 612, 18, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 31 Bitfield", 615, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 31 Length", 612, 234, 24, 24, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 32 Velocity", 632, 44, 24, 24, ""},
        {A, "Button", "Arpeggiator User Pattern/Step 32 Bitfield", 635, 74, 19, 15, ""},
        {A, "Knob", "Arpeggiator User Pattern/Step 32 Length", 632, 260, 24, 24, ""},
        // FX 1 (round 1): the two "intensity" containers in one place and the inactive tone knob on its twins'
        // (their labels were drawn twice, 1-2 px apart), a wider Slow / Fast switch, the input menus higher
        // (user 2026-12-11) Distortion: the type menu beside the card's title; below it one row - mix, the first
        // parameter, and the filter's panel, high enough for its title above the knobs and two-line names below
        {X, "Menu", "Patch Distortion/Type", 130, 113, 136, 23, ""},
        {X, "Knob", "Patch Distortion/Mix", 26, 163, 43, 43, ""},
        {X, "Container", "", 70, 141, 68, 100, "", "BG_Page_FX_DistortionIntensity.png"},
        {X, "Container", "", 70, 141, 68, 100, "", "BG_Page_FX_DistortionDrive.png"},
        {X, "Container", "", 70, 141, 68, 100, "", "BG_Page_FX_DistortionCutoff.png"},
        {"BG_Page_FX_DistortionIntensity.png", "Knob", "Patch Distortion/Intensity", 12, 22, 43, 43, ""},
        {"BG_Page_FX_DistortionDrive.png", "Knob", "Patch Distortion/Intensity", 12, 22, 43, 43, ""},
        {"BG_Page_FX_DistortionCutoff.png", "Knob", "Patch Distortion/Intensity", 12, 22, 43, 43, ""},
        {X, "Container", "", 138, 141, 130, 100, "", "BG_Page_FX_DistortionFilter.png"},
        {X, "Container", "", 138, 141, 130, 100, "", "BG_Page_FX_DistortionStomps.png"},
        {X, "Container", "", 138, 141, 130, 100, "", "BG_Page_FX_DistortionQuality.png"},
        {X, "Container", "", 138, 141, 130, 100, "", "BG_Page_FX_DistortionNone.png"},
        {"BG_Page_FX_DistortionFilter.png", "Knob", "Patch Distortion/Treble Booster", 18, 22, 43, 43, ""},
        {"BG_Page_FX_DistortionFilter.png", "Knob", "Patch Distortion/High Cut", 73, 22, 43, 43, ""},
        {"BG_Page_FX_DistortionStomps.png", "Knob", "Patch Distortion/Tone127", 18, 22, 43, 43, ""},
        {"BG_Page_FX_DistortionStomps.png", "Knob", "Patch Distortion/Tone64", 18, 22, 43, 43, ""},
        {"BG_Page_FX_DistortionStomps.png", "Knob", "Patch Distortion/High Cut", 73, 22, 43, 43, ""},
        {"BG_Page_FX_DistortionQuality.png", "Knob", "Patch Distortion/Quality", 18, 22, 43, 43, ""},
        // Env follower: the knobs as far apart as ATTACK and RELEASE are wide, both names below
        // (user 2026-12-13, round 6, R1: the menus of this page on their knobs' middle line; the filter bank's
        // first knob 1 px higher, on the line of the knobs beside it)
        {X, "Menu", "Input Follower/Select", 78, 367, 76, 23, ""},
        {X, "Menu", "Analog Boost/Type", 78, 49, 144, 23, ""},
        {X, "Menu", "Filter Bank/Type", 342, 260, 118, 23, ""}, // (its knobs stand in a background of their own)
        {X, "Knob", "Filter Bank/Mix", 5, 13, 43, 43, ""},
        {X, "Knob", "Input Follower/Attack", 160, 357, 43, 43, ""},
        {X, "Knob", "Input Follower/Release", 222, 357, 43, 43, ""},
        // the chorus' type menu 96 px wide: the rotary speaker's switch and three knobs follow it as far apart as
        // LOW/HIGH, ANGLE and DISTANCE are wide, all three names below
        {X, "Menu", "Chorus/Type", 59, 32, 96, 23, ""},
        {X, "Button", "Chorus/Speed", 159, 32, 68, 24, ""},
        {"BG_Page_FX_Chorus_Rotary.png", "Knob", "Chorus/LowHigh Bal", 241, 22, 43, 43, ""},
        {"BG_Page_FX_Chorus_Rotary.png", "Knob", "Chorus/Mic Angle", 297, 22, 43, 43, ""},
        {"BG_Page_FX_Chorus_Rotary.png", "Knob", "Chorus/Distance", 350, 22, 43, 43, ""},
        {X, "Menu", "Input/Mode", 33, 279, 66, 13, ""},
        {X, "Menu", "Input/Select", 114, 279, 67, 13, ""},
        {X, "Menu", "Input/Atomizer", 196, 279, 67, 13, ""},
        // FX 2 (round 1): the delay's and reverb's on / off lights beside their cards' titles, the vocoder's link
        // as the chain key between the two Q knobs it links
        // (round 6: 17 x 13 on/off keys, their middle where the lights' was)
        {Y, "Button", "FX/Delay Switch", 86, 11, 17, 13, "BTN_FX_Switch_LED.png"},
        {Y, "Button", "FX/Reverb Switch", 96, 153, 17, 13, "BTN_FX_Switch_LED.png"},
        // R2 (user 2026-12-13): the delay LFO's shape keys in a card of their own inside the LFO panel (the skin
        // draws it, titled SHAPE), 5 px inside it
        {Y, "RadioButton", "Delay/LFO Shape", 280, 56, 31, 13, "", "BTN_Sine_NRM.png"},
        {Y, "RadioButton", "Delay/LFO Shape", 280, 70, 31, 13, "", "BTN_Tri_NRM.png"},
        {Y, "RadioButton", "Delay/LFO Shape", 312, 56, 31, 13, "", "BTN_Saw_NRM.png"},
        {Y, "RadioButton", "Delay/LFO Shape", 312, 70, 31, 13, "", "BTN_Pulse_NRM.png"},
        {Y, "RadioButton", "Delay/LFO Shape", 344, 56, 31, 13, "", "BTN_SH_NRM.png"},
        {Y, "RadioButton", "Delay/LFO Shape", 344, 70, 31, 13, "", "BTN_SG_NRM.png"},
        {Y, "Button", "VirusControl Links/Vocoder Link", 509, 399, 24, 16, "BTN_LFO_Link.png"},
        {Y, "Menu", "Reverb/Clock", 584, 206, 98, 23, ""}, // (round 6, R1: on its knobs' middle line)
        // R2 (user 2026-12-13): the vocoder's mode and bands in one panel, as in the original: its title MODE, the
        // menu (20 px high, like the delay's), the second title BANDS (the skin draws it), the field
        {Y, "TextSlider", "Vocoder/Bands", 32, 383, 52, 22, ""}, // wide enough for a field box with its marks
        // (user 2026-12-11) the vocoder's left part: the mode menu under its name clear of the card's title, the
        // bands field and the lower slider ending with the knob row (one line of names), 14 px sliders
        {Y, "Menu", "Vocoder/Mode", 32, 339, 110, 20, ""},
        // (round 6c: both are bipolar - the balance fader's picture, filled from its middle)
        {Y, "HorizontalSlider", "Vocoder/Balance", 165, 317, 133, 14, "FDR_113_Bip.png"},
        {Y, "HorizontalSlider", "Vocoder/Spectral Balance", 165, 367, 133, 14, "FDR_113_Bip.png"},
        // Common (round 1): the page's whole height in three rows of cards, two controls above each other per
        // column, larger fields and menus (their stepper keys follow: join_menu_keys)
        {P, "TextSlider", "Patch Common/Transpose", 30, 49, 64, 24, ""},
        {P, "TextSlider", "Multi Part Parameter/Detune", 30, 97, 64, 24, ""},
        {P, "Menu", "Patch Common/Smooth Mode", 200, 51, 118, 20, ""},
        {P, "Menu", "Oscillators/KeyMode", 200, 99, 118, 20, ""},
        {P, "HorizontalSlider", "Surround/Balance", 376, 52, 290, 14, ""},
        {P, "Menu", "Multi Part Parameter/Output Select Control2", 376, 99, 276, 20, ""},
        {P, "Menu", "Multi Part Parameter/Output Select Control3", 376, 99, 276, 20, ""},
        {P, "Menu", "Multi Part Parameter/pr Output Select Control2", 376, 99, 276, 20, ""}, // the Snow's
        {P, "Menu", "Multi Part Parameter/pr Output Select Control3", 376, 99, 276, 20, ""},
        {P, "TextSlider", "Patch Common/Bender Down", 30, 191, 64, 24, ""},
        {P, "TextSlider", "Patch Common/Bender Up", 30, 239, 64, 24, ""},
        {P, "Menu", "Patch Common/Bender Scale", 200, 193, 118, 20, ""},
        {P, "Menu", "Categories/Category 1", 376, 193, 276, 20, ""},
        {P, "Menu", "Categories/Category 2", 376, 241, 276, 20, ""},
        {P, "Menu", "Soft Knobs/Destination 1", 26, 333, 178, 23, ""},
        {P, "Menu", "Soft Knobs/Name 1", 26, 381, 178, 23, ""},
        {P, "Menu", "Soft Knobs/Destination 2", 257, 333, 178, 23, ""},
        {P, "Menu", "Soft Knobs/Name 2", 257, 381, 178, 23, ""},
        {P, "Menu", "Soft Knobs/Destination 3", 488, 333, 178, 23, ""},
        {P, "Menu", "Soft Knobs/Name 3", 488, 381, 178, 23, ""},
        // Config (round 1): the two audio menus larger under their names, the versions block right below them
        // (its texts have no names: addressed by where they stand)
        {G, "Menu", "Global USB/Virus Control USB IO Configuration", 30, 55, 240, 20, "DSP_Menu_Config.png"},
        {G, "Menu", "Global Surround/Output Control2", 300, 55, 240, 20, ""},
        {G, "Menu", "Global Surround/Output Control3", 300, 55, 240, 20, ""},
        {G, "Menu", "Global Surround/pr Output Control2", 300, 55, 240, 20, ""}, // the Snow's
        {G, "Menu", "Global Surround/pr Output Control3", 300, 55, 240, 20, ""},
        {G, "URLButton", "VirusControl/Access Website", 45, 147, 260, 12, ""},
        {G, "TextSlider", "Internal System Info/TIOS Version String", 200, 175, 150, 12, ""},
        {G, "TextSlider", "Internal System Info/Virus TI Control Version String", 200, 189, 120, 12, ""},
        {G, "TextSlider", "Internal System Info/Audio Driver Version String", 540, 147, 100, 12, ""},
        {G, "TextSlider", "Internal System Info/Audio Library Version String", 540, 161, 100, 12, ""},
        {G, "TextSlider", "Internal System Info/Audio Host Interface Version String", 540, 175, 100, 12, ""},
        {G, "TextSlider", "Internal System Info/MIDI Driver Version String", 540, 189, 100, 12, ""},
        []{ LayoutPatch p{G, "StaticText", "", 45, 175, 100, 12, ""}; p.from_x = 45, p.from_y = 372; return p; }(),
        []{ LayoutPatch p{G, "StaticText", "", 45, 189, 150, 12, ""}; p.from_x = 45, p.from_y = 384; return p; }(),
        []{ LayoutPatch p{G, "StaticText", "", 362, 147, 144, 12, ""}; p.from_x = 362, p.from_y = 348; return p; }(),
        []{ LayoutPatch p{G, "StaticText", "", 362, 161, 144, 12, ""}; p.from_x = 362, p.from_y = 360; return p; }(),
        []{ LayoutPatch p{G, "StaticText", "", 362, 175, 144, 12, ""}; p.from_x = 362, p.from_y = 372; return p; }(),
        []{ LayoutPatch p{G, "StaticText", "", 362, 189, 144, 12, ""}; p.from_x = 362, p.from_y = 384; return p; }(),
        // REMOTE (round 1): larger fields and keys for the template's name, the picked knob's name and MIDI string
        {R, "SearchEdit", "Remote Templates/Template Name", 494, 25, 114, 14, ""},
        {R, "HierarchicMenu", "Repository Actions/Load Template File", 616, 23, 34, 18, ""},
        {R, "HierarchicMenu", "Repository Actions/Save Template File", 653, 23, 34, 18, ""},
        {R, "SearchEdit", "Remote Templates/Knob Name", 73, 104, 78, 14, ""},
        {R, "SearchEdit", "Remote Templates/MIDI String", 247, 104, 408, 14, ""},
        {R, "HierarchicMenu", "Remote Templates/Knob Template", 664, 102, 18, 18, ""},
        {R, "SearchEdit", "Remote Templates/MIDI String Info", 208, 90, 376, 9, ""}, // above the string
        // the Snow's part panel: the pan slider's neutral position is its centre - a bipolar slider's picture
        {"BG_PR_4_Channels.png", "HorizontalSlider", "Patch Common/Panorama", 53, 62, 123, 12, "FDR_PR_Pan_Bip.png"},
        // the classic delay's mode menu: wide enough for "Ping Pong 4:3" in the 6 px font beside its chevron (user,
        // 2026-11-29: it was cut off); 3 px from the box's edge, 6 px before the clock menu
        // (user 2026-12-11) the delay box's menus 20 px high, as the Common page's: at 13 px "Simple Delay" hung
        // out of its menu
        {Y, "Menu", "Delay/Mode", 3, 21, 106, 20, ""},
        {Y, "Menu", "Delay/Clock", 115, 21, 42, 20, ""},
        // a clocked tape delay's two menus as far apart as CLOCK LEFT and CLOCK RIGHT above them are wide
        {"DSP_BG_Delay_Tape_Clocked.png", "Menu", "Delay/Tape Delay Left Clock", 4, 21, 66, 20, ""},
        // (user 2026-12-12: the right one 4 px further left, CLOCK RIGHT centred above it inside the box)
        {"DSP_BG_Delay_Tape_Clocked.png", "Menu", "Delay/Tape Delay Right Clock", 88, 21, 66, 20, ""},
        // Names that stood 6 to 16 px beside their knobs (user 2026-12-12; the centre check of round 3 had listed
        // them as known): the knobs as far apart as their names are wide, like the Osc page's common row.
        // The tape delay's filter panel: CENTER FREQ, BANDWIDTH and MODULATION each centred, inside the panel
        {"BG_Delay_Tape.png", "Knob", "Delay/Tape Delay Center Frequency", 144, 38, 43, 43, ""},
        {"BG_Delay_Tape.png", "Knob", "Delay/Tape Delay Bandwidth", 232, 38, 43, 43, ""},
        {"BG_Delay_Tape.png", "Knob", "Delay/Tape Delay Modulation", 319, 38, 43, 43, ""},
        // the wavetable oscillators' knob rows: FORMANT-SHIFT and INTERPOLATION 102 px apart, PWM, DETUNE and
        // INTERPOL 57, both rows about their box's middle
        {"BG_Osc_Simple.png", "Knob", "Oscillator 1 Wavetable/FormantShift", 53, 5, 43, 43, ""},
        {"BG_Osc_Simple.png", "Knob", "Oscillator 2 Wavetable/FormantShift", 53, 5, 43, 43, ""},
        {"BG_Osc_Simple.png", "Knob", "Oscillator 1 Wavetable/Interpolation", 155, 5, 43, 43, ""},
        {"BG_Osc_Simple.png", "Knob", "Oscillator 2 Wavetable/Interpolation", 155, 5, 43, 43, ""},
        {"BG_Osc_Wave_PWM.png", "Knob", "Oscillator 1/Pulsewidth", 47, 5, 43, 43, ""},
        {"BG_Osc_Wave_PWM.png", "Knob", "Oscillator 2/Pulsewidth", 47, 5, 43, 43, ""},
        {"BG_Osc_Wave_PWM.png", "Knob", "Oscillator 1 Wavetable/Interpolation", 161, 5, 43, 43, ""},
        {"BG_Osc_Wave_PWM.png", "Knob", "Oscillator 2 Wavetable/Interpolation", 161, 5, 43, 43, ""},
        // the filter bank's second knob (RESONANCE, STEREO PHASE) 15 px further right in every type: its name
        // centred between FREQ and the third knob's; a third knob alone (STEREO PHASE, FILTER TYPE) 2 px with it,
        // where its name still ends inside the card with a wider typeface
        {"BG_Page_FX_FreqShifters_Vowel.png", "Knob", "Filter Bank/Stereo Phase", 153, 20, 43, 43, ""},
        {"BG_Page_FX_FreqShifters_Comb.png", "Knob", "Filter Bank/Stereo Phase", 153, 20, 43, 43, ""},
        {"BG_Page_FX_FreqShifters_XFade.png", "Knob", "Filter Bank/Filter Type", 153, 20, 43, 43, ""},
        {"BG_Page_FX_FreqShifters_Ringmod.png", "Knob", "Filter Bank/Stereo Phase", 68, 20, 43, 43, ""},
        {"BG_Page_FX_FreqShifters_FreqShifter.png", "Knob", "Filter Bank/Stereo Phase", 68, 20, 43, 43, ""},
        {"BG_Page_FX_FreqShifters_Vowel.png", "Knob", "Filter Bank/Resonance", 68, 20, 43, 43, ""},
        {"BG_Page_FX_FreqShifters_Comb.png", "Knob", "Filter Bank/Resonance", 68, 20, 43, 43, ""},
        {"BG_Page_FX_FreqShifters_XFade.png", "Knob", "Filter Bank/Resonance", 68, 20, 43, 43, ""},
        {"BG_Page_FX_FreqShifters_Varislope.png", "Knob", "Filter Bank/Resonance", 68, 20, 43, 43, ""},
    };
    return p;
}

} // namespace vti
