// modernvector.cpp - see modernvector.h. The skin's drawing code is the tool's (src/editor/modernskin.inc),
// compiled here against skincairo.h instead of <cairo.h>.
#include "modernvector.h"
#include "access/accessfiles.h"
#include "editor/modernlayout.h"
#include "model/remotedevice.h"
#include "editor/stripcache.h"
#include "skincairo.h"
#include "vstgui/lib/coffscreencontext.h"
#include <algorithm>
#include <array>
#include <chrono>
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
    mutable bool text = false; // one of its pictures had text in it: none of them is kept as a bitmap (picture())
};

// draw(cr) with (0, 0) at (ox, oy), the picture pw x ph; true: it drew text
template <class F>
static bool paint(VSTGUI::CDrawContext *ctx, double alpha, double ox, double oy, double pw, double ph, F draw)
{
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
    return cr.text;
}

// the same, clipped to `clip`
template <class F>
static void live(VSTGUI::CDrawContext *ctx, const VSTGUI::CRect &clip, double alpha, double ox, double oy, double pw,
                 double ph, F draw)
{
    VSTGUI::ConcatClip c(*ctx, clip);
    paint(ctx, alpha, ox, oy, pw, ph, draw);
}

// Pictures larger than this many device pixels are not kept (page backgrounds: they are in the editor's static
// layer already); all kept ones together stay under KEEP_BYTES - a big wheel's 128 frames are 16 MB at 100 %, as
// the original's strip of it is.
constexpr double KEEP_PIXELS = 400000;
constexpr size_t KEEP_BYTES = 96u << 20;
// The editors open on this thread share KEEP_BYTES (two windows: 48 MB each), instead of 96 MB per window.
// shortcut: an editor takes its new share when it next draws a kept picture, a hidden one keeps its pictures
// until then; a registry of the instances if that memory ever matters
static thread_local int g_vectors = 0;

struct ModernVector::Impl {
    std::unique_ptr<Skin> skin; // the recipes draw through it: it lives as long as they do
    std::map<std::string, std::unique_ptr<Image>> images;
    std::set<const void *> handles;
    StripCache<VSTGUI::SharedPointer<VSTGUI::CBitmap>> kept{KEEP_BYTES};
    struct Cost {
        long n = 0;
        double ms = 0, max = 0;
    };
    std::map<std::string, Cost> cost; // per drawing, with `timing`
};

// adds up one drawing's time while it lives (VTI_NATIVE_DRAWTIME)
struct ModernVector::Timed {
    // `suffix` is joined only while timing: a name made per call cost an allocation for every text drawn
    Timed(const ModernVector &v, const std::string &name, const char *suffix = "")
        : c(v.timing ? &v.impl_->cost[*suffix ? name + suffix : name] : nullptr)
    {
        if (c)
            t0 = std::chrono::steady_clock::now();
    }
    ~Timed()
    {
        if (!c)
            return;
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        c->n++, c->ms += ms, c->max = std::max(c->max, ms);
    }
    Impl::Cost *c;
    std::chrono::steady_clock::time_point t0;
};

// live(), from a kept bitmap where that gives the same picture: at full alpha (a faded drawing fades each shape,
// a faded copy the whole), under a plain scale, and without text in it. Text drawn into a bitmap does not look
// like text drawn into the window: it is smoothed per colour stripe of the screen's pixels, and in a bitmap its
// edges came out stronger and tinted, on an empty ground and on a key's solid face alike (measured 2026-12-13,
// E658). A drawing found to have text is drawn live from then on (`text`, the Image's: a value's strip has a number
// in each frame, and trying each one first would double the work of a first sweep). The bitmap holds bw x bh from the picture's origin,
// drawn where it falls on the device's pixel grid: `key` gets the scale and that
// fraction of a pixel, so a copy is only used where drawing anew would give the same pixels.
template <class F>
void ModernVector::picture(VSTGUI::CDrawContext *ctx, const VSTGUI::CRect &clip, double alpha, double ox, double oy,
                           double pw, double ph, double bw, double bh, StripKey key,
                           bool &text, F draw) const
{
    using namespace VSTGUI;
    const CGraphicsTransform &tm = ctx->getCurrentTransform();
    const double sf = ctx->getScaleFactor(), s = sf * tm.m11;
    if (!keep || text || alpha != 1 || tm.m11 != tm.m22 || tm.m12 != 0 || tm.m21 != 0 || s <= 0 || bw * bh * s * s > KEEP_PIXELS)
        return live(ctx, clip, alpha, ox, oy, pw, ph, draw);
    // the bitmap's corner on the device, split into whole pixels and sixteenths
    const double dx = sf * (tm.m11 * ox + tm.dx), dy = sf * (tm.m22 * oy + tm.dy);
    const double qx = std::floor(dx * 16 + 0.5), qy = std::floor(dy * 16 + 0.5);
    const double px = std::floor(qx / 16), py = std::floor(qy / 16), fx = qx / 16 - px, fy = qy / 16 - py;
    const bool window = to_window && window_copy;
    std::get<2>(key) = (int)std::lround(s * 1000), std::get<3>(key) = (int)(qx - px * 16);
    std::get<4>(key) = (int)(qy - py * 16), std::get<6>(key) = window;
    const CPoint size(std::ceil(bw * s + fx), std::ceil(bh * s + fy));
    impl_->kept.set_budget(KEEP_BYTES / (size_t)std::max(1, g_vectors));
    SharedPointer<CBitmap> *b = impl_->kept.find(key);
    if (!b) {
        auto off = COffscreenContext::create(size);
        if (!off)
            return live(ctx, clip, alpha, ox, oy, pw, ph, draw);
        off->beginDraw();
        off->clearRect(CRect(0, 0, size.x, size.y)); // (see through where nothing is drawn, on every platform)
        {
            CDrawContext::Transform tr(*off, CGraphicsTransform().scale(s, s));
            // clipped to its bounds as live() clips: at 125 % those end inside a pixel, part of it covered
            ConcatClip bounds(*off, CRect(fx / s, fy / s, fx / s + bw, fy / s + bh));
            text = paint(off, 1, fx / s, fy / s, pw, ph, draw);
        }
        off->endDraw();
        if (text)
            return live(ctx, clip, alpha, ox, oy, pw, ph, draw);
        SharedPointer<CBitmap> made = off->getBitmap();
        if (s != 1) // after drawing: the Cairo bitmap context ignores it, Core Graphics applies it
            made->getPlatformBitmap()->setScaleFactor(s);
        if (window)
            if (auto w = window_copy(made))
                made = w;
        b = impl_->kept.put(key, made, (size_t)(size.x * size.y * 4));
    }
    // The bitmap has its bounds' part-covered edge pixels in it: clipping to the same edge again would cover them
    // twice (measured at 125 %: a panel's edge column darker than drawn live), so the clip steps back there.
    CRect within(clip);
    const double x0 = ox, y0 = oy;
    if (within.left <= x0)
        within.left = x0 - 1 / s;
    if (within.top <= y0)
        within.top = y0 - 1 / s;
    if (within.right >= x0 + bw)
        within.right = x0 + bw + 1 / s;
    if (within.bottom >= y0 + bh)
        within.bottom = y0 + bh + 1 / s;
    ConcatClip c(*ctx, within);
    const CDrawMode mode = ctx->getDrawMode();
    ctx->setDrawMode(kAntiAliasing | kNonIntegralMode); // (no rounding of the place: it is on the pixel grid)
    const double x = (px / sf - tm.dx) / tm.m11, y = (py / sf - tm.dy) / tm.m22;
    (*b)->draw(ctx, CRect(x, y, x + size.x / s, y + size.y / s), CPoint(0, 0), 1.f);
    ctx->setDrawMode(mode);
}

ModernVector::ModernVector(const EditorLayout &layout, const Conditions &cond, const EditorRenderer &renderer)
    : impl_(std::make_unique<Impl>())
{
    g_vectors++;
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

ModernVector::~ModernVector()
{
    if (--g_vectors == 0)
        cairo_fonts().clear(); // the last editor on this thread: its fonts go while VSTGUI is still up
    if (!timing)
        return;
    std::vector<std::pair<std::string, Impl::Cost>> all(impl_->cost.begin(), impl_->cost.end());
    std::sort(all.begin(), all.end(), [](const auto &a, const auto &b) { return a.second.ms > b.second.ms; });
    fprintf(stderr, "modern skin: %zu kept pictures, %.1f MB\n", impl_->kept.size(), impl_->kept.bytes() / 1048576.0);
    for (size_t i = 0; i < all.size() && i < 25; i++)
        fprintf(stderr, "modern skin: %8.2f ms in %5ld draws (%.3f each, longest %.2f) %s\n", all[i].second.ms,
                all[i].second.n, all[i].second.ms / all[i].second.n, all[i].second.max, all[i].first.c_str());
}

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
    const Timed timed(*this, i->d.name);
    const int frame = strip_frame(sy, i->d.h, i->d.frames);
    picture(ctx, VSTGUI::CRect(dx, dy, dx + w, dy + h), alpha * i->d.alpha, dx - sx, dy - (sy - frame * i->d.h),
            i->d.w, i->d.h, i->d.w, i->d.h, StripKey{i, frame, 0, 0, 0, 0, false}, i->text,
            [&](cairo_t *cr) {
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
    const Timed timed(*this, i->d.name);
    picture(ctx, VSTGUI::CRect(x, y, x + w, y + h), alpha * i->d.alpha, x, y, w, h, w, h,
            StripKey{i, w, 0, 0, 0, h, false}, i->text, [&](cairo_t *cr) { i->d.sized(cr, w, h); });
    return true;
}

bool ModernVector::draw_text(const Image *i, VSTGUI::CDrawContext *ctx, const std::string &text, int x, int y, int w,
                             int h, const std::string &align, double alpha) const
{
    if (!i->d.text)
        return false;
    const Timed timed(*this, i->d.name, " (text)");
    // the clip as in vtirender: the overhang at both sides, and 2 px below the 9 px browser rows for a 10 px line
    const int o = (int)FIELD_OVERHANG;
    live(ctx, VSTGUI::CRect(x - o, y, x + w + o, y + h + (h <= 10 ? 2 : 0)), alpha * i->d.alpha, x, y, w, h,
         [&](cairo_t *cr) { i->d.text(cr, text, w, h, align); });
    return true;
}

} // namespace vti
