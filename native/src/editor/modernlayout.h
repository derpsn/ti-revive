// modernlayout.h - the Modern skin's own placement of some controls (skin-modern.md, review step 7): the original
// layout says where each control sits; with the skin on, these patches move or resize a few of them and may give
// them a bitmap name of their own, which tools/vtiskin draws at the new size. Applied once to a loaded layout.
#pragma once
#include <cstddef>
#include "editor/editormodel.h"
#include <cmath>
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

// applies every patch to the elements below its root that it names, at any depth; returns how many changed.
// `unmatched`: the rows (indexes) that changed nothing - a typo in a row is silent otherwise
int apply_patches(EditorLayout &layout, const std::vector<LayoutPatch> &patches,
                  std::vector<size_t> *unmatched = nullptr);

// the Modern skin's patches (TI and Snow share the pages they touch)
const std::vector<LayoutPatch> &modern_patches();

// every menu with up / down keys (same parameter, same parent; at its right edge, or the layout's own stepper keys
// wherever a patch left them) becomes one control: the keys
// flush with the menu and together as high as it; menu and keys get bitmap names of their own
// (DSP_Menu_Keys_<h>.png with the menu's tiling, DSP_Key_Up_<h>.png, DSP_Key_Down_<h>.png). Returns the number joined.
int join_menu_keys(EditorLayout &layout);
// the width of a joined menu's keys, right of the menu's own element (the skin names the pair, not the menu alone)
constexpr int MENU_KEYS_W = 20;

// all of the Modern skin's layout changes, in their order: the patches, then the joined menus. Returns the rows of
// modern_patches() that found nothing in this layout (the TI's and the Snow's differ: vtirender's live check
// fails on a row that neither has)
std::vector<size_t> apply_modern(EditorLayout &layout);

// The frame's columns (user 2026-12-11, round 3: tab bar, cards and bottom bar had three right edges, and the part
// panel stood 12 px from the pages): the part panel's card ends at PARTS_W; the tab bar, every page's cards and the
// bottom bar span PAGE_X0..PAGE_X1, one card gap right of it. The pages stand PAGE_DX right of the original's.
constexpr int PARTS_W = 208, CARD_GAP = 8, PAGE_X0 = PARTS_W + CARD_GAP, PAGE_X1 = 901, PAGE_DX = PAGE_X0 - 204;

// The least distance between two text lines below each other (the skin's 11 px text times its line height): the
// diagnostics pages' lines, 10 px apart in the layout, are moved to it. DIAG_NOTE_Y: where the editor's own lines
// under the "No Virus TI can be found" page begin (page coordinates): 20 px under that page's last line, which
// the spacing moves from 250 to 282 in its container at y 62.
constexpr int LINE_PITCH = 14, DIAG_NOTE_Y = 62 + 282 + 20;
// The start pages (user 2026-12-13): "TI Revive" in the middle of the start page's ring (the layout's, 191 px at
// 358,158: its baseline), and above the sync page's bar, which stands in the middle of the window's width - the
// editor's own notes under it (viruseditor) follow: SYNC_X instead of the original's 480, SYNC_NOTE_DY further down.
constexpr int FRAME_W = 907, START_TITLE_Y = 262, SYNC_TITLE_Y = 150, SYNC_X = (FRAME_W - 381) / 2, SYNC_NOTE_DY = 10;
// A filter wheel's display: its outer horizontal grid lines stand this share of the window's radius (the wheel's
// half width less 10) above and below the middle; the response curve's level and its peak at full resonance stand
// on them (modernlayout scope_curves, skin scope_row).
constexpr double SCOPE_ROWS = 0.4;
// the pixel row of the upper (-1), middle (0) or lower (1) of these lines: cy the wheel's middle, r that radius
inline int scope_row(double cy, double r, int which) { return (int)std::round(cy + which * SCOPE_ROWS * r - 0.5); }
// a diagnostics page's text block (386 px wide, the layout has it at 520) in the middle of the window's width
constexpr int DIAG_X = (FRAME_W - 386) / 2;

// A card's header line: this far under the card's top and this high, the same in every card (user 2026-12-13,
// round 6k: OSC 1/2 and FILTER 1/2 had their titles 17 px lower, beside a menu or keys of the full height). A
// OSC 1/2's model menu beside the title begins at HEADER_TOP, where the title's bar and capitals begin, and hangs
// down from there (user, same day: not centred on the title); keys beside a title stand inside the header on its
// middle line (the filters' mode keys: "Filter was correct"). FX 1's Distortion menu stays as it was (user: only
// what was asked for).
const int HEADER_Y = 5, HEADER_H = 20, HEADER_TOP = 10;
// a card with its title, or (w == 0) a caption alone (with sub: right-aligned, it ends at x)
struct Card {
    int x, y, w, h;
    const char *title;
    bool sub = false; // a group inside a card (the original's inner panels): lighter, small title
};
// cards and titles per page background, in frame coordinates, in the original's arrangement (concept 5); a page
// without an entry gets one card
const std::map<std::string, std::vector<Card>> &page_cards();

// the titled card of `page` that a section header (Locks/..., E378) at x, y, w, h belongs to: the one it overlaps
// most (nullptr: none)
const Card *section_card(const std::string &page, int x, int y, int w, int h);

} // namespace vti
