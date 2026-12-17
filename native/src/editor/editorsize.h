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

// the resize grip in the editor's bottom-right corner (both skins): Logic never resizes an AU view from its own
// window corner (#37), so the plug-in asks for the size itself, as JUCE's corner resizer does
inline constexpr int kGripSize = 12; // layout px

inline bool in_resize_grip(double x, double y, int base_w, int base_h)
{
    return x >= base_w - kGripSize && y >= base_h - kGripSize && x < base_w && y < base_h;
}

// a grip drag step: `mx`/`my` = the mouse in layout units, `zoom` = window units per layout unit now (user zoom x
// display scale), `off_x`/`off_y` = the window's corner minus the mouse at the press, in window units
EditorFit grip_fit(double mx, double my, double zoom, double off_x, double off_y, int cur_w, int cur_h, int base_w,
                   int base_h, double display_scale);

} // namespace vti
