// modernvector.cpp - see modernvector.h. The skin's drawing code is the tool's (src/editor/modernskin.inc),
// compiled here against skincairo.h instead of <cairo.h>.
#include "modernvector.h"
#include "access/accessfiles.h"
#include "editor/modernlayout.h"
#include "model/remotedevice.h"
#include "skincairo.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#define VTI_SKIN_VECTOR 1

using namespace vti;

namespace {

#include "editor/modernskin.inc"

} // namespace

namespace vti {

struct ModernVector::Image {
    Drawing d;
    // a single picture (backgrounds, menus) is recorded at its first use and replayed: a page's label placement is
    // far too much work for every repaint. Strips (knobs, keys) draw their frame each time.
    mutable std::vector<cairo_op> ops;
    mutable bool recorded = false;
};

// draw(cr) with (0, 0) at (ox, oy), the picture pw x ph, clipped to `clip`
template <class F>
static void live(VSTGUI::CDrawContext *ctx, const VSTGUI::CRect &clip, double alpha, double ox, double oy, double pw,
                 double ph, F draw)
{
    VSTGUI::ConcatClip c(*ctx, clip);
    // smooth edges at fractions of a pixel: the editor's bitmap drawing leaves the context without anti-aliasing
    const VSTGUI::CDrawMode mode = ctx->getDrawMode();
    ctx->setDrawMode(VSTGUI::kAntiAliasing | VSTGUI::kNonIntegralMode);
    cairo_t cr;
    cr.ctx = ctx;
    cr.alpha = alpha;
    cairo_translate(&cr, ox, oy);
    cr.origin = cr.s.tm, cr.pw = pw, cr.ph = ph;
    draw(&cr);
    ctx->setDrawMode(mode);
}

struct ModernVector::Impl {
    std::unique_ptr<Skin> skin; // the recipes draw through it: it lives as long as they do
    std::map<std::string, std::unique_ptr<Image>> images;
    std::set<const void *> handles;
};

ModernVector::ModernVector(const EditorLayout &layout, const Conditions &cond, const EditorRenderer &renderer)
    : impl_(std::make_unique<Impl>())
{
    impl_->skin = std::make_unique<Skin>("", layout, cond, renderer);
    g_drawing_sink = [this](Drawing d) {
        auto img = std::make_unique<Image>();
        const std::string name = d.name;
        img->d = std::move(d);
        impl_->handles.insert(img.get());
        impl_->images[name] = std::move(img);
    };
    std::set<std::string> done;
    impl_->skin->write_all(done);
    g_drawing_sink = nullptr;
}

ModernVector::~ModernVector() = default;

const ModernVector::Image *ModernVector::find(const std::string &name) const
{
    auto it = impl_->images.find(name);
    return it == impl_->images.end() ? nullptr : it->second.get();
}
bool ModernVector::owns(const void *image) const { return impl_->handles.count(image) > 0; }
int ModernVector::width(const Image *i) const { return i->d.w; }
int ModernVector::height(const Image *i) const { return i->d.h * i->d.frames; }

void ModernVector::blit(const Image *i, VSTGUI::CDrawContext *ctx, int sx, int sy, int dx, int dy, int w, int h,
                        double alpha) const
{
    const int frame = std::clamp(sy / i->d.h, 0, i->d.frames - 1);
    live(ctx, VSTGUI::CRect(dx, dy, dx + w, dy + h), alpha * i->d.alpha, dx - sx, dy - (sy - frame * i->d.h), i->d.w,
         i->d.h, [&](cairo_t *cr) {
             cr->editor = &editor_picture;
             if (i->d.frames > 1)
                 return i->d.draw(cr, frame);
             if (!i->recorded) { // from the origin at alpha 1: replayed at any place and alpha
                 cairo_t rec;
                 rec.ctx = ctx, rec.pw = i->d.w, rec.ph = i->d.h, rec.rec = &i->ops;
                 i->d.draw(&rec, 0);
                 i->recorded = true;
             }
             for (const auto &op : i->ops)
                 cairo_draw_op(cr, op, cr->origin);
         });
}

bool ModernVector::draw_sized(const Image *i, VSTGUI::CDrawContext *ctx, int x, int y, int w, int h,
                              double alpha) const
{
    if (!i->d.sized || w <= 0 || h <= 0)
        return false;
    live(ctx, VSTGUI::CRect(x, y, x + w, y + h), alpha * i->d.alpha, x, y, w, h,
         [&](cairo_t *cr) { i->d.sized(cr, w, h); });
    return true;
}

bool ModernVector::draw_text(const Image *i, VSTGUI::CDrawContext *ctx, const std::string &text, int x, int y, int w,
                             int h, const std::string &align, double alpha) const
{
    if (!i->d.text)
        return false;
    // the clip as in vtirender: the overhang at both sides, and 2 px below the 9 px browser rows for a 10 px line
    const int o = (int)FIELD_OVERHANG;
    live(ctx, VSTGUI::CRect(x - o, y, x + w + o, y + h + (h <= 10 ? 2 : 0)), alpha * i->d.alpha, x, y, w, h,
         [&](cairo_t *cr) { i->d.text(cr, text, w, h, align); });
    return true;
}

} // namespace vti
