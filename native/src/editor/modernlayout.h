// modernlayout.h - the Modern skin's own placement of some controls (skin-modern.md, review step 7): the original
// layout says where each control sits; with the skin on, these patches move or resize a few of them and may give
// them a bitmap name of their own, which tools/vtiskin draws at the new size. Applied once to a loaded layout.
#pragma once
#include "editor/editormodel.h"
#include <map>
#include <string>
#include <vector>

namespace vti {

struct LayoutPatch {
    std::string page;  // the root: a container's background (NormalBack), a page ("BG_Page_Easy.png") or a group
    std::string type;  // the control's element name, e.g. "MaskedKnob"
    std::string param; // its parameter path
    int x, y, w, h;    // the new rectangle, relative to the element's own parent like the layout's own
    std::string back;  // a new bitmap name ("" = keep); a disabled-state bitmap becomes <name>_Trs.png
    std::string was = "";  // if set: only an element with this bitmap name (a group container has no parameter)
    std::string cond = ""; // if set: only an element whose show condition contains this
    int from_x = -1, from_y = -1; // if set: only the element standing there in the layout (texts without a name)
};

// applies every patch to the elements below its root that it names, at any depth; returns how many changed
int apply_patches(EditorLayout &layout, const std::vector<LayoutPatch> &patches);

// the Modern skin's patches (TI and Snow share the pages they touch)
const std::vector<LayoutPatch> &modern_patches();

// every menu with up / down keys (same parameter, same parent; at its right edge, or the layout's own stepper keys
// wherever a patch left them) becomes one control: the keys
// flush with the menu and together as high as it; menu and keys get bitmap names of their own
// (DSP_Menu_Keys_<h>.png with the menu's tiling, DSP_Key_Up_<h>.png, DSP_Key_Down_<h>.png). Returns the number joined.
int join_menu_keys(EditorLayout &layout);

// all of the Modern skin's layout changes, in their order: the patches, then the joined menus
void apply_modern(EditorLayout &layout);

// The TI's part list as an accordion (user 2026-11-29): the selected part is a card with everything at a readable
// size, the other parts are slim lines, and resting on a line shows that part's card beside the list. apply_modern
// replaces the 16 rows of BG_Channels.png by a line and a card per part, in a layer of their own that is the
// layout's last element (drawn over the pages; marked PartList="true"). place_part_list moves them for a state;
// what is not shown is parked above the frame (never drawn, never hit). The Snow keeps its panel.
struct PartList {
    static constexpr int X = 13, Y = 52, W = 177; // the list in the frame, as the original's rows
    static constexpr int LINE = 20, CARD = 116;   // 15 lines + 1 card = the original's 16 rows of 26 px
    // the card beside the list starts over the lines' right end (mute mark, level): close to the line it belongs to
    static constexpr int FLY_X = 150, PARKED = -10000;
    int n = 16;             // parts in the list
    int sel = 0, prev = -1; // the selected part; the one before it while the change is animated (-1: none)
    double t = 1;           // 0..1 of that animation
    int fly = -1;           // the part whose card shows beside the list (-1: none)
    double fly_t = 1;       // 0..1: how far that card has unfolded (it unfolds downwards and folds away again)
    int top(int part) const;         // the y of the part's line or card in the list (part n: the list's end)
    int fly_top() const;             // the y of the card beside the list: at its line, inside the list's height
    int line_at(int x, int y) const; // the part whose slim line is under the point (-1: none, also on the card)
    bool on_fly(int x, int y) const; // the point is on the card beside the list
};
// which card shows beside the list: the line the mouse has rested on for REST ms, until the mouse has been off that
// line and the card for LEAVE ms (not while `busy`: a drag or a menu of that card is under way)
struct PartHover {
    static constexpr int REST = 120, LEAVE = 150;
    int x = -1, y = -1, rest = -1; // the mouse, and the line under it since `since`
    int want = -1;                 // the part whose card should show (what fly() last returned)
    long long since = 0, left = 0; // left: when the mouse was first seen off line and card (0: on them)
    void move(const PartList &s, int mx, int my, long long now_ms);
    int fly(const PartList &s, long long now_ms, bool busy); // the part whose card should show from now on (-1: none)
};
// false: this layout has no such part list (the Snow, the original look)
bool place_part_list(EditorLayout &layout, const PartList &state);
// how many parts the list has (PartList::n for this layout), 0 without a list
int part_list_parts(const EditorLayout &layout);

// a card with its title, or (w == 0) a caption alone
struct Card {
    int x, y, w, h;
    const char *title;
    bool sub = false; // a group inside a card (the original's inner panels): lighter, small title
    int ty = 0;       // the title this much lower: on one line with the card's first control (reworked pages)
};
// cards and titles per page background, in frame coordinates, in the original's arrangement (concept 5); a page
// without an entry gets one card
const std::map<std::string, std::vector<Card>> &page_cards();

// the titled card of `page` that a section header (Locks/..., E378) at x, y, w, h belongs to: the one it overlaps
// most (nullptr: none)
const Card *section_card(const std::string &page, int x, int y, int w, int h);

} // namespace vti
