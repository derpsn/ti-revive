// editorsize.h - the editor's free resizing: the window keeps the layout's proportions (the original has one fixed
// size; TI Revive had five steps in a menu until the resize handle replaced them).
#pragma once

namespace vti {

inline constexpr double kMinEditorZoom = 1.0, kMaxEditorZoom = 3.0; // the user's zoom, without the display scale

struct EditorFit {
    double zoom; // the user's zoom for that size
    int w, h;    // the window size to use
};

EditorFit fit_editor(int w, int h, int cur_w, int cur_h, int base_w, int base_h, double display_scale);

} // namespace vti
