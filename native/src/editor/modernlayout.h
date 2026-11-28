// modernlayout.h - the Modern skin's own placement of some controls (skin-modern.md, review step 7): the original
// layout says where each control sits; with the skin on, these patches move or resize a few of them and may give
// them a bitmap name of their own, which tools/vtiskin draws at the new size. Applied once to a loaded layout.
#pragma once
#include "editor/editormodel.h"
#include <string>
#include <vector>

namespace vti {

struct LayoutPatch {
    std::string page;  // the page container's background (NormalBack), e.g. "BG_Page_Easy.png"
    std::string type;  // the control's element name, e.g. "MaskedKnob"
    std::string param; // its parameter path
    int x, y, w, h;    // the new rectangle, relative to the page container like the layout's own
    std::string back;  // a new bitmap name ("" = keep)
    std::string was = "";  // if set: only an element with this bitmap name (a group container has no parameter)
    std::string cond = ""; // if set: only an element whose show condition contains this
};

// applies every patch to the page's direct children of that type and parameter; returns how many controls changed
int apply_patches(EditorLayout &layout, const std::vector<LayoutPatch> &patches);

// the Modern skin's patches (TI and Snow share the pages they touch)
const std::vector<LayoutPatch> &modern_patches();

} // namespace vti
