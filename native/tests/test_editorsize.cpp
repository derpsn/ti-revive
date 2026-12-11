// The editor's free resizing (src/editor/editorsize.h): the size a host may give the window keeps the layout's
// proportions, follows the edge the user drags, and stays between 100 % and 300 % of the layout.
#include "check.h"
#include "editor/editorsize.h"

using namespace vti;

TEST(editorsize_keeps_the_proportions)
{
    // the layout is 907 x 513; from 100 % the user drags the right edge out: the width leads
    EditorFit f = fit_editor(1360, 513, 907, 513, 907, 513, 1.0);
    CHECK(f.w == 1360 && f.h == 769 && f.zoom > 1.499 && f.zoom < 1.5);
    // the bottom edge dragged: the height leads
    f = fit_editor(907, 770, 907, 513, 907, 513, 1.0);
    CHECK(f.h == 770 && f.w == 1361);
    // a corner: the dimension that changed more (in its own proportion) leads
    f = fit_editor(1000, 1026, 907, 513, 907, 513, 1.0);
    CHECK(f.h == 1026 && f.w == 1814 && f.zoom == 2.0);
}

TEST(editorsize_stays_within_its_limits)
{
    EditorFit f = fit_editor(300, 200, 907, 513, 907, 513, 1.0);
    CHECK(f.zoom == kMinEditorZoom && f.w == 907 && f.h == 513); // never below the layout's own size
    f = fit_editor(9000, 6000, 907, 513, 907, 513, 1.0);
    CHECK(f.zoom == kMaxEditorZoom && f.w == 2721 && f.h == 1539);
}

TEST(editorsize_counts_the_display_scale)
{
    // the host's display scale 1.5: the smallest window is the layout times 1.5, and that is zoom 1 (the user's)
    EditorFit f = fit_editor(1000, 600, 1361, 770, 907, 513, 1.5);
    CHECK(f.zoom == 1.0 && f.w == 1361 && f.h == 770);
    f = fit_editor(2721, 770, 1361, 770, 907, 513, 1.5);
    CHECK(f.w == 2721 && f.zoom > 1.999 && f.zoom < 2.001);
    // a broken layout or scale: the given size, zoom 1
    f = fit_editor(800, 600, 0, 0, 0, 0, 0);
    CHECK(f.zoom == 1.0 && f.w == 800 && f.h == 600);
}
