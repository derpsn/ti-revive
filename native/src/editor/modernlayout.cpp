// modernlayout.cpp - see modernlayout.h
#include "editor/modernlayout.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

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
        up->x = down->x = m.x + m.w;
        down->w = up->w; // one stepper: the Snow's layout has a down key 6 px wider than its up key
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
         {{204, 48, 262, 234, "Sources"},
          {482, 48, 284, 234, "Filter"},
          {782, 48, 107, 234, "Amp"},
          {204, 290, 406, 177, "Soft knobs"},
          {216, 422, 110, 20, "#"}, {352, 422, 110, 20, "#"}, {487, 422, 110, 20, "#"}, // the knobs' name fields
          {618, 290, 271, 177, "Effects"}}},
        // one card per patch list, its toolbar line on top (the bank menu is its title)
        {"BG_Page_Browser.png", {{204, 48, 685, 208, ""}, {204, 259, 685, 208, ""}}},
        {"BG_Page_Osc.png",
         // oscillator 1 and 2: the title on one line with the mode menu
         {{204, 48, 252, 248, "Osc 1", false, 17},
          {464, 48, 164, 248, "Common"},
          {636, 48, 253, 248, "Osc 2", false, 17},
          {204, 304, 252, 77, "Oscillator 3"},
          {204, 389, 252, 78, "Unison"},
          {464, 304, 66, 77, "Noise"},
          {464, 389, 66, 78, "Punch"},
          {538, 304, 351, 163, "Mixer"}}},
        {"BG_Page_Filter.png",
         // filter 1 and 2: the title on one line with the mode keys
         {{204, 48, 252, 248, "Filter 1", false, 17},
          {464, 48, 164, 248, "Common"},
          {636, 48, 253, 248, "Filter 2", false, 17},
          {204, 304, 252, 163, "Envelopes"},
          {464, 304, 164, 163, "Amplifier"},
          {636, 304, 253, 163, "Amp envelope"},
          {472, 104, 148, 146, "", true}}},
        {"BG_Page_LFO.png",
         {{204, 48, 364, 145, "LFO 1"},
          {576, 48, 313, 145, "LFO 1 modulation"},
          {204, 200, 364, 145, "LFO 2"},
          {576, 200, 313, 145, "LFO 2 modulation"},
          {204, 352, 444, 115, "LFO 3"},
          {656, 352, 233, 115, "LFO 3 modulation"}}},
        // a slot per card: title and source on the header line, three rows (amount, destination) below
        {"BG_Page_Matrix.png",
         {{204, 48, 338, 135, "Slot 1", false, 9}, {280, 67, 0, 0, "Source"},
          {204, 190, 338, 135, "Slot 2", false, 9}, {280, 209, 0, 0, "Source"},
          {204, 332, 338, 135, "Slot 3", false, 9}, {280, 351, 0, 0, "Source"},
          {550, 48, 339, 135, "Slot 4", false, 9}, {626, 67, 0, 0, "Source"},
          {550, 190, 339, 135, "Slot 5", false, 9}, {626, 209, 0, 0, "Source"},
          {550, 332, 339, 135, "Slot 6", false, 9}, {626, 351, 0, 0, "Source"}}},
        // the pattern editor's keys in a row at its bottom: shift, and "Randomize" before its three keys
        {"BG_Page_Arp.png",
         {{204, 48, 685, 86, "Arpeggiator"}, {204, 142, 685, 325, "Pattern editor"}, {656, 445, 0, 0, "Randomize"}}},
        // the EQ's bands are cards of their own; the distortion's filter panel comes with its container's bitmap
        {"BG_Page_FX.png",
         {{204, 48, 262, 98, "Characters"},
          {204, 154, 262, 136, "Distortion"},
          {204, 298, 262, 62, "Input"},
          {204, 368, 262, 99, "Envelope follower"},
          {474, 48, 415, 98, "Chorus"},
          {474, 154, 415, 100, "Phaser"},
          {474, 262, 415, 98, "Filter bank"},
          {474, 368, 110, 99, "EQ low"},
          {592, 368, 168, 99, "EQ mid"},
          {768, 368, 121, 99, "EQ high"},
          {776, 176, 107, 74, "LFO", true},
          {543, 228, 0, 0, "Stages"}}},
        // the delay's right-hand panel (LFO or filter, by its type) comes with its container's bitmap
        {"BG_Page_FX_2.png",
         {{204, 48, 685, 135, "Delay"},
          {204, 190, 685, 135, "Reverb"},
          {204, 332, 685, 135, "Vocoder"},
          {670, 218, 212, 86, "Predelay", true},
          {554, 362, 160, 100, "Carrier", true},
          {716, 362, 166, 100, "Modulator", true}}},
        // three rows over the page's height: settings, bender and category, a card per soft knob; the surround
        // slider's two ends named below it
        {"BG_Page_Common.png",
         {{204, 48, 338, 135, "Common"},
          {550, 48, 339, 135, "Output"},
          {204, 190, 338, 135, "Pitch bender"},
          {550, 190, 339, 135, "Category"},
          {204, 332, 223, 135, "Soft knob 1"},
          {435, 332, 223, 135, "Soft knob 2"},
          {666, 332, 223, 135, "Soft knob 3"},
          {568, 113, 0, 0, "Main"},
          {816, 113, 0, 0, "Second"}}},
        // REMOTE: the templates, the picked knob's name and MIDI string, and the Virus' front panel (remote_panel)
        {"BG_Page_Remote.png",
         {{204, 48, 685, 93, ""},
          {204, 144, 685, 24, ""},
          {211, 170, 671, 296, ""},
          {262, 148, 84, 16, "#"}, {436, 148, 414, 16, "#"}, {216, 151, 0, 0, "Knob"},
          {360, 151, 0, 0, "MIDI string"}, {684, 54, 0, 0, "Template name"}, {684, 100, 0, 0, "MIDI channel"},
          {684, 68, 118, 18, "#"}}},
        // Config: the audio settings in one card, the versions in another right below it
        {"BG_Page_Preferences.png", {{204, 48, 685, 104, "Audio"}, {204, 160, 685, 104, "Info"}}}};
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

} // namespace

namespace {

const Element *find_control(const Element &e, const char *type, const char *param)
{
    if (e.type == type && e.get("Parameter") == param)
        return &e;
    for (auto &c : e.children)
        if (const Element *f = find_control(c, type, param))
            return f;
    return nullptr;
}

Element *find_back(std::vector<Element> &in, const std::string &back)
{
    for (auto &e : in) {
        if (e.get("NormalBack") == back)
            return &e;
        if (Element *f = find_back(e.children, back))
            return f;
    }
    return nullptr;
}

// a copy of the control `src` at a new place; `back`: a picture of its own (it has another size than the row's,
// and the original's pressed / disabled pictures are for that size). Not enabled = shown only, clicks pass through.
Element put(const Element &src, int x, int y, int w, int h, const std::string &back, bool enabled = true)
{
    Element e = src;
    e.children.clear();
    e.x = x, e.y = y, e.w = w, e.h = h;
    if (!back.empty()) {
        e.attr["NormalBack"] = back;
        e.attr.erase("PressedBack"), e.attr.erase("DisabledBack");
        if (!e.get("NormalHandle").empty())
            e.attr["NormalHandle"] = back.substr(0, back.rfind('.')) + "_H.png";
    }
    if (!enabled)
        e.attr["Enabled"] = "false";
    return e;
}

// the value of `of`'s parameter as text, in the font of the part's name
Element value_text(const Element &of, const Element &name, int x, int y, int w, int h, const char *align)
{
    Element e;
    e.type = "TextSlider";
    e.attr["Parameter"] = of.get("Parameter"), e.attr["ControlFont"] = name.get("ControlFont"), e.attr["Align"] = align;
    if (!of.get("Part").empty())
        e.attr["Part"] = of.get("Part");
    e.x = x, e.y = y, e.w = w, e.h = h;
    return e;
}

// see PartList (modernlayout.h). A panel with a part row that lacks one of the controls stays as it is.
void build_part_list(EditorLayout &layout)
{
    Element *panel = find_back(layout.elements, "BG_Channels.png");
    if (!panel)
        return;
    Element layer;
    layer.type = "Container";
    layer.attr["PartList"] = "true";
    if (!panel->get("Condition").empty())
        layer.attr["Condition"] = panel->get("Condition");
    layer.w = layout.width, layer.h = layout.height;
    std::vector<Element> keep;
    int n = 0;
    for (const Element &row : panel->children) {
        const Element *radio = find_control(row, "RadioButton", "Multi Parameters/Panel Part");
        const Element *name = find_control(row, "NameEdit", "Single Patch Name/Name");
        const Element *load = find_control(row, "HierarchicMenu", "Repository Actions/Current Patch");
        const Element *save = find_control(row, "PatchSaveMenu", "Repository Actions/Current Patch Save Action");
        const Element *vu = find_control(row, "VUSlider", "Internal MIDI Standard Parameters/07 Volume");
        const Element *pan = find_control(row, "Knob", "Patch Common/Panorama");
        const Element *mute = find_control(row, "Button", "Multi Part Bits/Part Enable");
        const Element *direct = find_control(row, "Button", "VirusControl/Direct Monitoring");
        const Element *lock = find_control(row, "Button", "LockView/Part Lock Indicator");
        if (!radio) { // not a part's row
            keep.push_back(row);
            continue;
        }
        // all rows or none: with one row left in the old panel the lines after it showed the part before theirs
        // (audit 2026-11-29 #14). Nothing of the layout is changed yet.
        if (!name || !load || !save || !vu || !pan || !mute)
            return;
        char nn[16];
        snprintf(nn, sizeof nn, "%02d.png", n + 1);
        Element line = row, card = row; // the row's own attributes (its part)
        line.children.clear(), card.children.clear();
        line.x = card.x = PartList::X, line.y = card.y = PartList::PARKED;
        line.w = card.w = PartList::W, line.h = PartList::LINE, card.h = PartList::CARD;
        card.attr["Clip"] = "true"; // it grows and shrinks while the selection changes
        // the line: name, mute mark and level are only shown; the part's key lies over them and takes the click
        line.children.push_back(put(*name, 26, 4, 98, 12, "", false));
        line.children.push_back(put(*mute, 127, 5, 10, 10, "PRT_Min_Mute.png", false));
        line.children.push_back(put(*vu, 141, 7, 30, 6, "PRT_Min_VU.png", false));
        line.children.push_back(put(*radio, 0, 0, PartList::W, PartList::LINE, std::string("PRT_Min_") + nn));
        // the card: the part's key is its ground (number, name field, the words Vol and Pan), four rows of controls
        card.children.push_back(put(*radio, 0, 0, PartList::W, PartList::CARD, std::string("PRT_Card_") + nn));
        card.children.push_back(put(*name, 35, 6, 132, 20, ""));
        card.children.push_back(put(*load, 6, 32, 81, 20, "PRT_Load.png"));
        card.children.push_back(put(*save, 90, 32, 81, 20, "PRT_Save.png"));
        card.children.push_back(put(*vu, 30, 61, 112, 12, "PRT_VU.png"));
        card.children.push_back(value_text(*vu, *name, 145, 59, 26, 16, "Middle Right"));
        card.children.push_back(put(*pan, 28, 82, 24, 24, ""));
        card.children.push_back(value_text(*pan, *name, 54, 86, 46, 16, "Middle Left")); // room for "L< 100.0%"
        card.children.push_back(put(*mute, 103, 85, 32, 18, "PRT_Mute.png"));
        if (direct)
            card.children.push_back(put(*direct, 138, 85, 33, 18, "PRT_Direct.png"));
        if (lock)
            card.children.push_back(put(*lock, 173, 6, 3, 20, ""));
        layer.children.push_back(std::move(line));
        layer.children.push_back(std::move(card));
        n++;
    }
    if (!n)
        return;
    panel->children = std::move(keep);
    layout.elements.push_back(std::move(layer)); // last: `panel` is gone from here
    PartList start;
    start.n = n;
    place_part_list(layout, start);
}

// the rows' heights between two selections: one shrinks while the other grows (smoothstep)
double part_height(const PartList &s, int part)
{
    if (s.prev < 0 || s.prev == s.sel)
        return part == s.sel ? PartList::CARD : PartList::LINE;
    const double t = std::clamp(s.t, 0.0, 1.0), e = t * t * (3 - 2 * t), grow = PartList::CARD - PartList::LINE;
    return PartList::LINE + grow * (part == s.sel ? e : part == s.prev ? 1 - e : 0);
}

} // namespace

int PartList::top(int part) const
{
    double y = Y;
    for (int i = 0; i < part && i < n; i++)
        y += part_height(*this, i);
    return (int)std::lround(y);
}

int PartList::fly_top() const { return std::clamp(top(fly), Y, Y + (n - 1) * LINE); }

int PartList::line_at(int x, int y) const
{
    if (x < X || x >= X + W || y < Y)
        return -1;
    for (int i = 0; i < n; i++)
        if (y < top(i + 1))
            return top(i + 1) - top(i) > LINE ? -1 : i;
    return -1;
}

bool PartList::on_fly(int x, int y) const
{
    return fly >= 0 && x >= FLY_X && x < FLY_X + W && y >= fly_top() && y < fly_top() + CARD;
}

void PartHover::move(const PartList &s, int mx, int my, long long now_ms)
{
    x = mx, y = my;
    PartList t = s;
    t.fly = want;
    // the card lies over the right end of the lines below its own: there the mouse is on the card
    const int line = want >= 0 && t.on_fly(mx, my) ? want : s.line_at(mx, my);
    if (line != rest)
        rest = line, since = now_ms;
}

int PartHover::fly(const PartList &s, long long now_ms, bool busy)
{
    if (want == s.sel) // its part was selected: it has its card in the list now
        want = -1;
    if (rest >= 0 && rest != want && rest != s.sel && now_ms - since >= REST)
        want = rest;
    PartList t = s;
    t.fly = want;
    // decided here from where the mouse is now, not when it last moved: a mouse standing still on the new line
    // sends no more moves (the card closed and opened again with every tick)
    if (want < 0 || rest == want || t.on_fly(x, y))
        left = 0;
    else if (!left)
        left = now_ms;
    if (left && now_ms - left >= LEAVE && !busy)
        want = -1, left = 0;
    return want;
}

int part_list_parts(const EditorLayout &layout)
{
    if (layout.elements.empty() || layout.elements.back().get("PartList") != "true")
        return 0;
    return (int)layout.elements.back().children.size() / 2; // a line and a card per part
}

bool place_part_list(EditorLayout &layout, const PartList &s)
{
    if (layout.elements.empty() || layout.elements.back().get("PartList") != "true")
        return false;
    auto &c = layout.elements.back().children;
    int top = -1;
    for (int i = 0; i * 2 + 1 < (int)c.size(); i++) {
        Element &line = c[(size_t)i * 2], &card = c[(size_t)i * 2 + 1];
        const int y = s.top(i), h = s.top(i + 1) - y;
        const bool open = h > PartList::LINE; // selected, or growing / shrinking
        line.y = open ? PartList::PARKED : y;
        card.x = PartList::X, card.y = PartList::PARKED, card.h = PartList::CARD;
        if (open)
            card.y = y, card.h = h;
        else if (i == s.fly && s.fly_t > 0) { // beside the list, unfolding downwards from its line
            const double t = std::min(s.fly_t, 1.0), e = t * t * (3 - 2 * t);
            card.x = PartList::FLY_X, card.y = s.fly_top(), card.h = std::max(1, (int)std::lround(PartList::CARD * e));
            top = i * 2 + 1;
        }
    }
    // the card beside the list lies over the lines after it: drawn and hit above them (renderer, TopChild)
    if (top >= 0)
        layout.elements.back().attr["TopChild"] = std::to_string(top);
    else
        layout.elements.back().attr.erase("TopChild");
    return true;
}

void apply_modern(EditorLayout &layout)
{
    apply_patches(layout, modern_patches());
    join_menu_keys(layout);
    std::vector<Box> others;
    controls(layout.elements, 0, 0, "", others);
    place_headers(layout.elements, 0, 0, "", others);
    build_part_list(layout);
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
    static const std::vector<LayoutPatch> p = {
        {E, "MaskedKnob", "Oscillators/Volume+Saturation", 18, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Oscillators/Volume+Saturation", 41, 115, 34, 12, ""},
        {E, "MaskedKnob", "Suboscillator/Volume", 103, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Suboscillator/Volume", 126, 115, 34, 12, ""},
        {E, "MaskedKnob", "Ring Modulator/Volume", 189, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Ring Modulator/Volume", 212, 115, 34, 12, ""},
        {E, "MaskedKnob", "Filter 1/Cutoff", 298, 33, 176, 176, "KNB_Easy_Cutoff.png"},
        {E, "LP4Response", "Filter 1/Cutoff", 334, 87, 104, 72, ""},
        {E, "HP4Response", "Filter 1/Cutoff", 334, 87, 104, 72, ""},
        {E, "BP4Response", "Filter 1/Cutoff", 334, 87, 104, 72, ""},
        {E, "BS4Response", "Filter 1/Cutoff", 334, 87, 104, 68, ""},
        {E, "VerticalKnob", "Filter 1/Mode", 356, 69, 60, 12, "FDR_Easy_Filter_Mode.png"},
        {E, "TextSlider", "Filter 1/Cutoff", 370, 165, 32, 12, ""},
        {E, "MaskedKnob", "Filter 1/Resonance", 484, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Filter 1/Resonance", 507, 115, 34, 12, ""},
        {E, "Knob", "Amp Envelope/Attack", 617, 47, 52, 52, "KNB_Easy_Env.png"},
        {E, "Knob", "Amp Envelope/Decay", 617, 133, 52, 52, "KNB_Easy_Env.png"},
        {E, "Knob", "Softknobs/Softknob 1", 47, 291, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 1", 24, 380, 110, 14, ""},
        {E, "Knob", "Softknobs/Softknob 2", 183, 291, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 2", 160, 380, 110, 14, ""},
        {E, "Knob", "Softknobs/Softknob 3", 318, 291, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 3", 295, 380, 110, 14, ""},
        // the effects have no name fields: knob and label sit in the middle of the space below the title
        {E, "Knob", "Delay/Send", 439, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Reverb/Send", 529, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Chorus/Mix", 620, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Chorus/Mix2", 620, 303, 64, 64, "KNB_Easy_Soft.png"},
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
        {O, "Container", "", 275, 136, 158, 100, "", "BG_Osc_FM.png"},
        {O, "Container", "", 275, 136, 158, 100, "", "BG_Osc_HSaw_Sync.png"},
        // the narrow Noise and Punch cards: a smaller knob below the title
        {O, "Knob", "Noise Oscillator/Color", 288, 286, 34, 34, "KNB_Osc_Small.png"},
        {O, "Knob", "Patch Common/Punch Intensity", 288, 371, 34, 34, "KNB_Osc_Small.png"},
        {O, "Menu", "Oscillator 2/FM Mode", 287, 209, 117, 23, ""}, // its keys follow (join_menu_keys)
        {O, "Menu", "Oscillator 2 Wavetable/FM Mode WaveTable", 287, 209, 117, 23, ""},
        // oscillator 2's mode menu starts right of the card's title, like oscillator 1's
        {O, "Menu", "Oscillator 2/Mode", 506, 24, 124, 23, ""},
        // Osc round 3: the classic oscillators' box (wave select, pulse width, the HyperSaw's fields) over the
        // card's width at its bottom, its contents on one centre line
        {O, "Container", "", 20, 196, 236, 52, "", C, "Oscillator 1/uses Classic Display"},
        {O, "Container", "", 452, 196, 236, 52, "", C, "Oscillator 2/uses Classic Display"},
        {C, "Container", "", 0, 8, 236, 40, "", "", "is Classic Oscillator"},
        {C, "Container", "", 0, 0, 236, 40, "", "", "Shape < 64"},
        {C, "Container", "", 0, 0, 236, 40, "", "", "Shape > 63"},
        {C, "Container", "", 0, 8, 236, 40, "", "DSP_BG_Mode_Par_HSaw.png"},
        {C, "VerticalKnob", "Oscillator 1/WaveSelect", 6, 3, 64, 34, ""},
        {C, "VerticalKnob", "Oscillator 2/WaveSelect", 6, 3, 64, 34, ""},
        {C, "TextSlider", "Oscillator 1/WaveSelect", 78, 14, 120, 12, ""},
        {C, "TextSlider", "Oscillator 2/WaveSelect", 78, 14, 120, 12, ""},
        {C, "Menu", "Oscillator 1/WaveSelect", 210, 12, 16, 16, ""},
        {C, "Menu", "Oscillator 2/WaveSelect", 210, 12, 16, 16, ""},
        {C, "HorizontalKnob", "Oscillator 1/Pulsewidth", 72, 6, 158, 28, ""},
        {C, "HorizontalKnob", "Oscillator 2/Pulsewidth", 72, 6, 158, 28, ""},
        {C, "TextSlider", "Oscillator 1 HyperSaw/DetuneSpread", 58, 8, 56, 24, ""},
        {C, "TextSlider", "Oscillator 2 HyperSaw/DetuneSpread", 58, 8, 56, 24, ""},
        {C, "TextSlider", "Oscillator 2 HyperSaw/CrossOscillatorSyncFrequency", 172, 8, 56, 24, ""},
        // Filter (round 1): the mode keys right of the card's title, larger envelope keys (hard to hit before),
        // lower displays and amplifier knobs under the titles
        {F, "Container", "", 100, 28, 134, 22, "", "", "Filter 1/Analog Mode Off"},
        {F, "Container", "", 100, 28, 150, 25, "", "", "Filter 1/Analog Mode On"},
        {F, "RadioButton", "Filter 2/Mode", 520, 28, 31, 15, "", "BTN_Filter_Mode_LP.png"},
        {F, "RadioButton", "Filter 2/Mode", 552, 28, 31, 15, "", "BTN_Filter_Mode_HP.png"},
        {F, "RadioButton", "Filter 2/Mode", 584, 28, 31, 15, "", "BTN_Filter_Mode_BP.png"},
        {F, "RadioButton", "Filter 2/Mode", 616, 28, 31, 15, "", "BTN_Filter_Mode_BS.png"},
        {F, "RadioButton", "Envelope/Select", 24, 287, 26, 23, "BTN_Filter_Env_Key_F.png", "BTN_Filter_Env_Filter.png"},
        {F, "RadioButton", "Envelope/Select", 24, 311, 26, 23, "BTN_Filter_Env_Key_3.png", "BTN_Filter_Env_3.png"},
        {F, "RadioButton", "Envelope/Select", 24, 335, 26, 24, "BTN_Filter_Env_Key_4.png", "BTN_Filter_Env_4.png"},
        {F, "ADSTREnvelope", "Filter Envelope/Attack", 56, 287, 201, 72, ""},
        {F, "ADSTREnvelope", "Envelope 3/Attack", 56, 287, 201, 72, ""},
        {F, "ADSTREnvelope", "Envelope 4/Attack", 56, 287, 201, 72, ""},
        {F, "ADSTREnvelope", "Amp Envelope/Attack", 452, 287, 225, 72, ""},
        {F, "Knob", "Patch Common/Volume", 283, 288, 43, 43, ""},
        {F, "Knob", "Patch Common/Panorama", 333, 288, 43, 43, ""},
        {F, "Knob", "Delay/Send", 383, 288, 43, 43, ""},
        {F, "Knob", "Velocity Response/Volume", 283, 348, 43, 43, ""},
        {F, "Knob", "Velocity Response/Panorama", 333, 348, 43, 43, ""},
        {F, "Knob", "Reverb/Send", 383, 348, 43, 43, ""},
        // the envelope knobs a little closer and higher: rows and labels end inside their cards; key follow
        // too, centred under its filter's ring
        {F, "Knob", "Filter 1/Keyfollow", 123, 192, 43, 43, ""},
        {F, "Knob", "Filter 2/Keyfollow", 543, 192, 43, 43, ""},
        {F, "HorizontalSlider", "Filters/Balance", 288, 214, 133, 22, ""},
        {F, "Knob", "Filter Envelope/Attack", 20, 362, 43, 43, ""},
        {F, "Knob", "Filter Envelope/Decay", 69, 362, 43, 43, ""},
        {F, "Knob", "Filter Envelope/Sustain", 118, 362, 43, 43, ""},
        {F, "Knob", "Filter Envelope/Sustain Time", 167, 362, 43, 43, ""},
        {F, "Knob", "Filter Envelope/Release", 216, 362, 43, 43, ""},
        {F, "Knob", "Envelope 3/Attack", 20, 362, 43, 43, ""},
        {F, "Knob", "Envelope 3/Decay", 69, 362, 43, 43, ""},
        {F, "Knob", "Envelope 3/Sustain", 118, 362, 43, 43, ""},
        {F, "Knob", "Envelope 3/Sustain Time", 167, 362, 43, 43, ""},
        {F, "Knob", "Envelope 3/Release", 216, 362, 43, 43, ""},
        {F, "Knob", "Envelope 4/Attack", 20, 362, 43, 43, ""},
        {F, "Knob", "Envelope 4/Decay", 69, 362, 43, 43, ""},
        {F, "Knob", "Envelope 4/Sustain", 118, 362, 43, 43, ""},
        {F, "Knob", "Envelope 4/Sustain Time", 167, 362, 43, 43, ""},
        {F, "Knob", "Envelope 4/Release", 216, 362, 43, 43, ""},
        {F, "Knob", "Amp Envelope/Attack", 448, 362, 43, 43, ""},
        {F, "Knob", "Amp Envelope/Decay", 497, 362, 43, 43, ""},
        {F, "Knob", "Amp Envelope/Sustain", 546, 362, 43, 43, ""},
        {F, "Knob", "Amp Envelope/Sustain Time", 595, 362, 43, 43, ""},
        {F, "Knob", "Amp Envelope/Release", 644, 362, 43, 43, ""},
        // LFO (round 1): larger rate rings in the middle of their cards' height, the second knob row and the
        // sliders high enough for their labels, the modulation rows clear of the titles
        {L, "MaskedKnob", "LFO 1/Rate", 24, 34, 100, 100, "KNB_LFO_Rate_Big.png"},
        {L, "MaskedKnob", "LFO 1 Clock/Divider", 24, 34, 100, 100, "KNB_LFO_Rate_Big.png"},
        {L, "TextSlider", "LFO 1/Rate", 56, 78, 36, 12, ""},
        {L, "TextSlider", "LFO 1 Clock/Divider", 58, 78, 32, 12, ""},
        {L, "Knob", "LFO 1/Keyfollow", 134, 22, 43, 43, ""},
        {L, "Knob", "LFO 1/Trigger Phase", 134, 84, 43, 43, ""},
        {L, "HorizontalSlider", "LFO 1/Contour", 181, 110, 133, 22, ""},
        {L, "Button", "LFO 1/Envelope Mode", 334, 98, 29, 29, ""},
        {L, "Knob", "LFO 1/Dest Osc1", 395, 29, 43, 43, ""},
        {L, "Knob", "LFO 1/Dest Osc2", 455, 29, 43, 43, ""},
        {L, "Knob", "LFO 1/Dest Pulsewidth", 515, 29, 43, 43, ""},
        {L, "Knob", "LFO 1/Dest Reso1+2", 575, 29, 43, 43, ""},
        {L, "Knob", "LFO 1/Dest Filtergain", 635, 29, 43, 43, ""},
        {L, "Button", "VirusControl Links/LFO1 Mod Link", 435, 88, 24, 16, "BTN_LFO_Link.png"},
        {L, "Knob", "LFO 1/Dest Assign Amount", 485, 89, 43, 43, ""},
        {L, "Menu", "LFO 1/Dest Assign Target", 538, 99, 142, 23, ""},
        {L, "MaskedKnob", "LFO 2/Rate", 24, 186, 100, 100, "KNB_LFO_Rate_Big.png"},
        {L, "MaskedKnob", "LFO 2 Clock/Divider", 24, 186, 100, 100, "KNB_LFO_Rate_Big.png"},
        {L, "TextSlider", "LFO 2/Rate", 56, 230, 36, 12, ""},
        {L, "TextSlider", "LFO 2 Clock/Divider", 58, 230, 32, 12, ""},
        {L, "Knob", "LFO 2/Keyfollow", 134, 174, 43, 43, ""},
        {L, "Knob", "LFO 2/Trigger Phase", 134, 236, 43, 43, ""},
        {L, "HorizontalSlider", "LFO 2/Contour", 181, 262, 133, 22, ""},
        {L, "Button", "LFO 2/Envelope Mode", 334, 250, 29, 29, ""},
        {L, "Knob", "LFO 2/Dest Cutoff1", 395, 181, 43, 43, ""},
        {L, "Knob", "LFO 2/Dest Cutoff2", 455, 181, 43, 43, ""},
        {L, "Knob", "LFO 2/Dest Shape1+2", 515, 181, 43, 43, ""},
        {L, "Knob", "LFO 2/Dest Panorama", 575, 181, 43, 43, ""},
        {L, "Knob", "LFO 2/Dest FM Amount", 635, 181, 43, 43, ""},
        {L, "Button", "VirusControl Links/LFO2 Mod Link", 435, 240, 24, 16, "BTN_LFO_Link.png"},
        {L, "Knob", "LFO 2/Dest Assign Amount", 485, 241, 43, 43, ""},
        {L, "Menu", "LFO 2/Dest Assign Target", 538, 251, 142, 23, ""},
        {L, "MaskedKnob", "LFO 3/Rate", 32, 332, 83, 83, ""},
        {L, "MaskedKnob", "LFO 3 Clock/Divider", 32, 332, 83, 83, ""},
        {L, "TextSlider", "LFO 3/Rate", 56, 368, 36, 12, ""},
        {L, "TextSlider", "LFO 3 Clock/Divider", 58, 368, 32, 12, ""},
        {L, "Knob", "LFO 3/Keyfollow", 134, 349, 43, 43, ""},
        // Matrix: the source menu on the header line; per row the amount slider, then its destination menu (the
        // original's order: round 2, user "sliders first and then combobox"); the block in the middle of the card
        {M, "Menu", "Assign Slot 1/Source", 130, 16, 208, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 1/Amount 1", 48, 50, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 1/Destination 1", 178, 50, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 1/Amount 2", 48, 76, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 1/Destination 2", 178, 76, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 1/Amount 3", 48, 102, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 1/Destination 3", 178, 102, 160, 23, ""},
        {M, "Menu", "Assign Slot 2/Source", 130, 158, 208, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 2/Amount 1", 48, 192, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 2/Destination 1", 178, 192, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 2/Amount 2", 48, 218, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 2/Destination 2", 178, 218, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 2/Amount 3", 48, 244, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 2/Destination 3", 178, 244, 160, 23, ""},
        {M, "Menu", "Assign Slot 3/Source", 130, 300, 208, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 3/Amount 1", 48, 334, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 3/Destination 1", 178, 334, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 3/Amount 2", 48, 360, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 3/Destination 2", 178, 360, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 3/Amount 3", 48, 386, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 3/Destination 3", 178, 386, 160, 23, ""},
        {M, "Menu", "Assign Slot 4/Source", 476, 16, 208, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 4/Amount 1", 394, 50, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 4/Destination 1", 524, 50, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 4/Amount 2", 394, 76, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 4/Destination 2", 524, 76, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 4/Amount 3", 394, 102, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 4/Destination 3", 524, 102, 160, 23, ""},
        {M, "Menu", "Assign Slot 5/Source", 476, 158, 208, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 5/Amount 1", 394, 192, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 5/Destination 1", 524, 192, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 5/Amount 2", 394, 218, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 5/Destination 2", 524, 218, 160, 23, ""},
        {M, "HorizontalSlider", "Assign Slot 5/Amount 3", 394, 244, 120, 22, "FDR_Matrix_Bip.png"},
        {M, "Menu", "Assign Slot 5/Destination 3", 524, 244, 160, 23, ""},
        {M, "Menu", "Assign Slot 6/Source", 476, 300, 208, 23, ""},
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
        {A, "Button", "Arpeggiator/HoldEnable", 640, 41, 44, 23, ""},
        {A, "Knob", "Arpeggiator/NoteLength", 518, 26, 43, 43, ""},
        {A, "Knob", "Arpeggiator/Swing", 578, 26, 43, 43, ""},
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
        {X, "Container", "", 75, 126, 82, 79, "", "BG_Page_FX_DistortionIntensity.png"},
        {X, "Knob", "Patch Distortion/Tone64", 24, 20, 43, 43, ""},
        {X, "Button", "Chorus/Speed", 184, 31, 68, 24, ""},
        {X, "Menu", "Input/Mode", 33, 286, 66, 13, ""},
        {X, "Menu", "Input/Select", 114, 286, 67, 13, ""},
        {X, "Menu", "Input/Atomizer", 196, 286, 67, 13, ""},
        // FX 2 (round 1): the delay's and reverb's on / off lights beside their cards' titles, the vocoder's link
        // as the chain key between the two Q knobs it links
        {Y, "Button", "FX/Delay Switch", 84, 7, 20, 20, "BTN_FX_Switch_LED.png"},
        {Y, "Button", "FX/Reverb Switch", 94, 149, 20, 20, "BTN_FX_Switch_LED.png"},
        {Y, "Button", "VirusControl Links/Vocoder Link", 509, 397, 24, 16, "BTN_LFO_Link.png"},
        {Y, "TextSlider", "Vocoder/Bands", 62, 367, 52, 24, ""}, // wide enough for a field box with its marks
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
        {Y, "Menu", "Delay/Mode", 3, 21, 106, 13, ""},
    };
    return p;
}

} // namespace vti
