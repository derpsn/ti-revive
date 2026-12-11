// modernvector.h - the Modern skin drawn live: every picture as a drawing (recipe), through the context's transform,
// so it is sharp at every editor size (findings/skin-modern.md, vector pipeline). The skin has no PNG files.
#pragma once
#include "editor/editormodel.h"
#include "editor/editorrender.h"
#include "vstgui/lib/cdrawcontext.h"
#include <functional>
#include <memory>
#include <string>

namespace vti {

class ModernVector {
public:
    struct Image; // a recipe: w x h, `frames` pictures
    ModernVector(const EditorLayout &layout, const Conditions &cond, const EditorRenderer &renderer);
    ~ModernVector();
    const Image *find(const std::string &name) const; // nullptr: not drawn live
    bool owns(const void *image) const;               // a handle find() returned
    int width(const Image *i) const;
    int height(const Image *i) const; // of the whole strip it stands for: frames x the picture's height
    // the w x h region at (sx, sy) of the strip to (dx, dy), like Canvas::blit
    void blit(const Image *i, VSTGUI::CDrawContext *ctx, int sx, int sy, int dx, int dy, int w, int h,
              double alpha) const;
    // a drawing made for any size (tiled menus) drawn at w x h at (x, y); false: not one, blit its tiles
    bool draw_sized(const Image *i, VSTGUI::CDrawContext *ctx, int x, int y, int w, int h, double alpha) const;
    // a font's string drawn whole in the w x h field at (x, y), like Canvas::draw_text; false: `i` is not a font
    bool draw_text(const Image *i, VSTGUI::CDrawContext *ctx, const std::string &text, int x, int y, int w, int h,
                   const std::string &align, double alpha) const;
    // the diagnostics pages' picture of the editor: drawn by the editor into a w x h box at tm's origin (tm relative
    // to the context's transform), as the original shows a picture of its own plug-in there
    std::function<void(VSTGUI::CDrawContext *ctx, const VSTGUI::CGraphicsTransform &tm, double w, double h)>
        editor_picture;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace vti
