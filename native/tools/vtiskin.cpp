// vtiskin - the Modern skin (prototype, design concept 5): a new bitmap for every bitmap name the user's editor layout
// uses, drawn here from the control's type, size, parameter and position, written to a folder. The plug-in and
// vtirender load them in place of the Access bitmaps when the skin is on (skin-modern.on). The layout only says
// where each control sits and what it controls; one Access picture is read, on the user's machine, for the REMOTE
// page's front panel (recoloured_panel) - the output folder is never part of the repository.
//   vtiskin OUTDIR
//   VTI_SKIN_MODERN=1 VTI_SKIN_DIR=OUTDIR vtirender EASY.png && vtiskin OUTDIR --mini EASY.png   (diagnostics picture)
#include "access/accessfiles.h"
#include "editor/editormodel.h"
#include "editor/modernlayout.h"
#include "editor/editorrender.h"
#include "model/remotedevice.h"
#include <algorithm>
#include <array>
#include <cairo.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace vti;

namespace {

#include "editor/modernskin.inc"

} // namespace

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: vtiskin OUTDIR [--mini EASY.png]\n");
        return 2;
    }
    std::string err;
    auto files = AccessFiles::open("", err);
    if (!files) {
        fprintf(stderr, "vtiskin: %s\n", err.c_str());
        return 1;
    }
    std::filesystem::create_directories(argv[1]);
    // --mini FILE: vtirender's picture of the Easy page in this skin (a second run: the first makes the bitmaps
    // that picture is drawn with); without it the diagnostics pages show a drawn outline of the editor
    cairo_surface_t *mini = nullptr;
    if (argc >= 4 && !strcmp(argv[2], "--mini")) {
        mini = cairo_image_surface_create_from_png(argv[3]);
        if (cairo_surface_status(mini) != CAIRO_STATUS_SUCCESS) {
            fprintf(stderr, "vtiskin: cannot read %s\n", argv[3]);
            return 1;
        }
    }
    std::set<std::string> done;
    // the TI's editor first, then the Snow's (editorPR.xml): names they share keep the TI's picture
    for (DeviceType type : {DeviceType::TI, DeviceType::Snow}) {
        const DeviceFiles df = files->files_for(type);
        RemoteDevice dev, ed;
        EditorLayout layout;
        if (!dev.load(files->get(df.remotedevice), err) || !ed.load(files->get(df.editordevice), err) ||
            !layout.load(files->get(df.editor), err)) {
            fprintf(stderr, "vtiskin: %s\n", err.c_str());
            return 1;
        }
        apply_modern(layout); // the skin's own placement: its bitmaps at their new sizes
        Conditions cond(dev, ed);
        EditorRenderer r(layout, cond, dev, ed);
        Skin skin(argv[1], layout, cond, r);
        skin.panel = recoloured_panel(files->get("BG_Page_Remote.png"));
        skin.mini = mini;
        skin.write_all(done);
        if (skin.panel)
            cairo_surface_destroy(skin.panel);
    }
    if (mini)
        cairo_surface_destroy(mini);
    printf("%zu bitmaps -> %s\n", done.size(), argv[1]);
    return 0;
}
