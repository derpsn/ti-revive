// editorsize.cpp - see editorsize.h
#include "editor/editorsize.h"
#include <algorithm>
#include <cmath>

namespace vti {

EditorFit fit_editor(int w, int h, int cur_w, int cur_h, int base_w, int base_h, double display_scale)
{
    if (base_w <= 0 || base_h <= 0 || display_scale <= 0)
        return {1.0, w, h};
    const double bw = base_w * display_scale, bh = base_h * display_scale;
    // the edge the user drags leads: the dimension that moved further from the current size, each in its own
    // measure (a host asks with the other one unchanged, or both for a corner)
    const double dw = cur_w > 0 ? std::fabs(w - cur_w) / (double)cur_w : 1.0;
    const double dh = cur_h > 0 ? std::fabs(h - cur_h) / (double)cur_h : 1.0;
    const double zoom = std::clamp(dw >= dh ? w / bw : h / bh, kMinEditorZoom, kMaxEditorZoom);
    return {zoom, (int)std::lround(bw * zoom), (int)std::lround(bh * zoom)};
}

} // namespace vti
