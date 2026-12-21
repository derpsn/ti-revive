// skincairo.h - the cairo calls the Modern skin's drawing code uses (src/editor/modernskin.inc), on VSTGUI's own
// drawing (CDrawContext, CGraphicsPath): the plug-in draws the skin live on every platform, without libcairo.
// Only one file includes it (modernvector.cpp); C++ names, so no clash with the libcairo VSTGUI links on Linux.
// Not a cairo port: only what the skin calls, with cairo's meaning.
// Paths are kept as our own commands and turned into a CGraphicsPath when drawn: a VSTGUI path belongs to the
// drawing device it was made for, and a recorded drawing (cairo_t::rec) is drawn again into later ones.
// Clips are rectangles: the bounds of the clip path (shortcut: a rounded clip has square corners; enough for the
// key follow display, the only clip the live drawing uses). Pictures are stand-ins: those stay PNG.
#pragma once
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cfont.h"
#include "vstgui/lib/cgradient.h"
#include "vstgui/lib/cgraphicspath.h"
#include "vstgui/lib/cgraphicstransform.h"
#include "vstgui/lib/clinestyle.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct cairo_pattern_t { // a linear gradient
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    std::vector<std::pair<double, VSTGUI::CColor>> stops;
};
struct cairo_text_extents_t {
    double x_advance = 0;
};
enum { CAIRO_FONT_SLANT_NORMAL = 0 };
enum { CAIRO_FONT_WEIGHT_NORMAL = 0, CAIRO_FONT_WEIGHT_BOLD = 1 };
enum { CAIRO_LINE_CAP_BUTT = 0, CAIRO_LINE_CAP_ROUND = 1 };
enum { CAIRO_LINE_JOIN_MITER = 0, CAIRO_LINE_JOIN_ROUND = 1 };

struct cairo_path_cmd {
    enum Kind { Move, Line, Arc, Rect, Ellipse, Close } k;
    double a = 0, b = 0, c = 0, d = 0, e = 0; // Move/Line x y; Arc xc yc r a1 a2 (degrees); Rect/Ellipse x y w h
};
struct cairo_state {
    VSTGUI::CGraphicsTransform tm;
    VSTGUI::CColor color{0, 0, 0, 255};
    std::shared_ptr<cairo_pattern_t> pattern; // set: fills use the gradient
    double line_width = 2;
    int cap = CAIRO_LINE_CAP_BUTT, join = CAIRO_LINE_JOIN_MITER;
    std::string face = "Sans";
    bool bold = false;
    double font_size = 10;
    int clips = 0; // cairo_clip calls so far: cairo_restore undoes those since its cairo_save
};
// one fill, stroke or text, as drawn: recorded drawings are lists of these
struct cairo_op {
    enum Kind { Fill, Stroke, Text, Clip, Unclip, Editor } k; // Editor: the editor's picture in the path's Rect
    std::vector<cairo_path_cmd> path;
    cairo_state s;
    std::string text;
    double x = 0, y = 0; // the text's baseline start
};

struct cairo_t {
    VSTGUI::CDrawContext *ctx = nullptr;
    double alpha = 1; // the whole drawing's (the disabled look, inactive controls)
    cairo_state s;
    std::vector<cairo_state> saved;
    std::vector<cairo_path_cmd> path;
    bool has_point = false; // the path has a current point (cairo: a line joins it to an arc's start)
    double px = 0, py = 0;  // that point: where text starts
    VSTGUI::CGraphicsTransform origin; // the picture's top left: what cairo_paint fills, pw x ph from there
    double pw = 0, ph = 0;
    std::vector<cairo_op> *rec = nullptr; // set: drawing is recorded (alpha 1, from origin) instead of drawn
    std::vector<VSTGUI::CRect> clips;     // the clip before each Clip op drawn
    bool text = false;                    // a text was drawn (such a picture is not kept as a bitmap: modernvector.cpp)
    // draws the editor's own picture (diagnostics pages) into a w x h box at tm's origin; null: nothing there
    const std::function<void(VSTGUI::CDrawContext *, const VSTGUI::CGraphicsTransform &, double, double)> *editor =
        nullptr;
};

// the fonts per UI thread, one per size step. The map itself is never destroyed: a static's fonts would be released
// when the module unloads, after VSTGUI has shut its platform layer down; ModernVector empties it when the last
// editor on its thread goes (VSTGUI still up then)
inline std::map<std::string, VSTGUI::SharedPointer<VSTGUI::CFontDesc>> &cairo_fonts()
{
    static thread_local auto &fonts = *new std::map<std::string, VSTGUI::SharedPointer<VSTGUI::CFontDesc>>();
    return fonts;
}

inline VSTGUI::CFontRef cairo_font(const cairo_state &s)
{
    auto &fonts = cairo_fonts();
    const std::string key = s.face + (s.bold ? "/b/" : "/n/") + std::to_string((int)std::lround(s.font_size * 4));
    auto it = fonts.find(key);
    if (it == fonts.end()) {
        // the skin's own typeface comes with the bundle (Contents/Resources/Fonts, which VSTGUI adds to the
        // system's on every platform, IBM Plex Mono included); DejaVu Sans Mono is a fontconfig name, Linux only
#if SMTG_OS_LINUX
        const std::string family = s.face;
#else
        const std::string family = s.face == "DejaVu Sans Mono" ? "Courier New" : s.face;
#endif
        const int style = s.bold ? VSTGUI::kBoldFace : VSTGUI::kNormalFace;
        it = fonts.emplace(key, VSTGUI::makeOwned<VSTGUI::CFontDesc>(family.c_str(), s.font_size, style)).first;
    }
    return it->second;
}

// draws a recorded or a just-made op through `base` (applied after the op's own transform), colours times alpha
inline void cairo_draw_op(cairo_t *out, const cairo_op &op, const VSTGUI::CGraphicsTransform &base)
{
    VSTGUI::CDrawContext *ctx = out->ctx;
    const double alpha = out->alpha;
    auto fade = [alpha](VSTGUI::CColor c) {
        c.alpha = (uint8_t)std::lround(c.alpha * alpha);
        return c;
    };
    VSTGUI::CGraphicsTransform tm = base * op.s.tm;
    if (op.k == cairo_op::Editor) {
        const cairo_path_cmd &r = op.path.at(0);
        if (out->editor && *out->editor)
            (*out->editor)(ctx, tm * VSTGUI::CGraphicsTransform().translate(r.a, r.b), r.c, r.d);
        return;
    }
    if (op.k == cairo_op::Unclip) {
        if (!out->clips.empty())
            ctx->setClipRect(out->clips.back()), out->clips.pop_back();
        return;
    }
    if (op.k == cairo_op::Clip) { // the path's bounds through its transform, inside the clip there is
        double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
        auto add = [&](double x, double y) {
            VSTGUI::CPoint p(x, y);
            tm.transform(p);
            x0 = std::min(x0, p.x), y0 = std::min(y0, p.y), x1 = std::max(x1, p.x), y1 = std::max(y1, p.y);
        };
        for (const auto &c : op.path)
            if (c.k == cairo_path_cmd::Move || c.k == cairo_path_cmd::Line)
                add(c.a, c.b);
            else if (c.k == cairo_path_cmd::Arc)
                add(c.a - c.c, c.b - c.c), add(c.a + c.c, c.b + c.c);
            else if (c.k != cairo_path_cmd::Close)
                add(c.a, c.b), add(c.a + c.c, c.b), add(c.a, c.b + c.d), add(c.a + c.c, c.b + c.d);
        VSTGUI::CRect was, now(x0, y0, x1, y1);
        ctx->getClipRect(was);
        out->clips.push_back(was);
        ctx->setClipRect(x1 > x0 ? now.bound(was) : VSTGUI::CRect());
        return;
    }
    if (op.k == cairo_op::Text) {
        ctx->setFont(cairo_font(op.s));
        ctx->setFontColor(fade(op.s.color));
        VSTGUI::CDrawContext::Transform t(*ctx, tm);
        ctx->drawString(op.text.c_str(), VSTGUI::CPoint(op.x, op.y), true);
        out->text = true;
        return;
    }
    auto p = VSTGUI::owned(ctx->createGraphicsPath());
    if (!p)
        return;
    for (const auto &c : op.path)
        switch (c.k) {
        case cairo_path_cmd::Move: p->beginSubpath(VSTGUI::CPoint(c.a, c.b)); break;
        case cairo_path_cmd::Line: p->addLine(VSTGUI::CPoint(c.a, c.b)); break;
        case cairo_path_cmd::Close: p->closeSubpath(); break;
        case cairo_path_cmd::Rect: p->addRect(VSTGUI::CRect(c.a, c.b, c.a + c.c, c.b + c.d)); break;
        case cairo_path_cmd::Ellipse: p->addEllipse(VSTGUI::CRect(c.a, c.b, c.a + c.c, c.b + c.d)); break;
        case cairo_path_cmd::Arc:
            p->addArc(VSTGUI::CRect(c.a - c.c, c.b - c.c, c.a + c.c, c.b + c.c), c.d, c.e, true);
            break;
        }
    if (op.k == cairo_op::Fill && op.s.pattern && !op.s.pattern->stops.empty()) {
        VSTGUI::GradientColorStopMap stops;
        for (const auto &st : op.s.pattern->stops)
            stops.emplace(st.first, fade(st.second));
        auto g = VSTGUI::owned(VSTGUI::CGradient::create(stops));
        const auto &pt = *op.s.pattern;
        // through the context's own transform: VSTGUI's cairo backend ignores fillLinearGradient's transform argument
        VSTGUI::CDrawContext::Transform t(*ctx, tm);
        ctx->fillLinearGradient(p, *g, VSTGUI::CPoint(pt.x0, pt.y0), VSTGUI::CPoint(pt.x1, pt.y1), false, nullptr);
    } else if (op.k == cairo_op::Fill) {
        ctx->setFillColor(fade(op.s.color));
        ctx->drawGraphicsPath(p, VSTGUI::CDrawContext::kPathFilled, &tm);
    } else {
        ctx->setFrameColor(fade(op.s.color));
        ctx->setLineWidth(op.s.line_width);
        ctx->setLineStyle(VSTGUI::CLineStyle(
            op.s.cap == CAIRO_LINE_CAP_ROUND ? VSTGUI::CLineStyle::kLineCapRound : VSTGUI::CLineStyle::kLineCapButt,
            op.s.join == CAIRO_LINE_JOIN_ROUND ? VSTGUI::CLineStyle::kLineJoinRound
                                               : VSTGUI::CLineStyle::kLineJoinMiter));
        ctx->drawGraphicsPath(p, VSTGUI::CDrawContext::kPathStroked, &tm);
    }
}

// the path ends in a fill, stroke or text: drawn now, or recorded
inline void cairo_emit(cairo_t *cr, cairo_op op)
{
    if (cr->rec)
        cr->rec->push_back(std::move(op));
    else
        cairo_draw_op(cr, op, VSTGUI::CGraphicsTransform());
    cr->path.clear(), cr->has_point = false;
}

inline void cairo_save(cairo_t *cr) { cr->saved.push_back(cr->s); }
inline void cairo_restore(cairo_t *cr)
{
    if (cr->saved.empty())
        return;
    const int undo = cr->s.clips - cr->saved.back().clips;
    cr->s = cr->saved.back(), cr->saved.pop_back();
    for (int i = 0; i < undo; i++)
        cairo_emit(cr, {cairo_op::Unclip, {}, cr->s, {}});
}
// user-space transforms: the new one applies first, like cairo's
inline void cairo_translate(cairo_t *cr, double x, double y)
{
    cr->s.tm = cr->s.tm * VSTGUI::CGraphicsTransform().translate(x, y);
}
inline void cairo_scale(cairo_t *cr, double x, double y)
{
    cr->s.tm = cr->s.tm * VSTGUI::CGraphicsTransform().scale(x, y);
}
inline void cairo_rotate(cairo_t *cr, double a)
{
    cr->s.tm = cr->s.tm * VSTGUI::CGraphicsTransform().rotate(a * 180.0 / M_PI);
}
inline uint8_t cairo_byte(double v) { return (uint8_t)std::lround(255 * std::min(1.0, std::max(0.0, v))); }
inline void cairo_set_source_rgba(cairo_t *cr, double r, double g, double b, double a)
{
    cr->s.color = VSTGUI::CColor(cairo_byte(r), cairo_byte(g), cairo_byte(b), cairo_byte(a));
    cr->s.pattern = nullptr;
}
inline void cairo_set_line_width(cairo_t *cr, double w) { cr->s.line_width = w; }
inline void cairo_set_line_cap(cairo_t *cr, int cap) { cr->s.cap = cap; }
inline void cairo_set_line_join(cairo_t *cr, int join) { cr->s.join = join; }

inline void cairo_new_sub_path(cairo_t *cr) { cr->has_point = false; }
inline void cairo_move_to(cairo_t *cr, double x, double y)
{
    cr->path.push_back({cairo_path_cmd::Move, x, y});
    cr->has_point = true, cr->px = x, cr->py = y;
}
inline void cairo_line_to(cairo_t *cr, double x, double y)
{
    if (!cr->has_point)
        return cairo_move_to(cr, x, y);
    cr->path.push_back({cairo_path_cmd::Line, x, y});
    cr->px = x, cr->py = y;
}
inline void cairo_close_path(cairo_t *cr)
{
    if (!cr->path.empty())
        cr->path.push_back({cairo_path_cmd::Close});
}
inline void cairo_rectangle(cairo_t *cr, double x, double y, double w, double h)
{
    cr->path.push_back({cairo_path_cmd::Rect, x, y, w, h});
    cr->has_point = false;
}
// angles in radians, growing clockwise on the screen, like cairo's
inline void cairo_arc(cairo_t *cr, double xc, double yc, double r, double a1, double a2)
{
    // no size: only its point. (A rounded bar of width 0 has corners of radius 0; VSTGUI's cairo path scales by the
    // arc's size, and a scale of 0 puts the whole drawing surface into cairo's error state: nothing more is drawn
    // into the window until a resize makes a new one - the editor looked hung after the Osc page's sliders.)
    if (!(r > 1e-3))
        return cairo_line_to(cr, xc, yc);
    if (a2 - a1 >= 2 * M_PI - 1e-6) { // a whole circle: its own figure (a 360 degree arc is nothing on Direct2D)
        cr->path.push_back({cairo_path_cmd::Ellipse, xc - r, yc - r, 2 * r, 2 * r});
        cr->has_point = false;
        return;
    }
    cairo_line_to(cr, xc + r * std::cos(a1), yc + r * std::sin(a1));
    cr->path.push_back({cairo_path_cmd::Arc, xc, yc, r, a1 * 180.0 / M_PI, a2 * 180.0 / M_PI});
    cr->px = xc + r * std::cos(a2), cr->py = yc + r * std::sin(a2);
}
inline void cairo_fill(cairo_t *cr)
{
    if (cr->path.empty())
        return void(cr->has_point = false);
    cairo_emit(cr, {cairo_op::Fill, std::move(cr->path), cr->s, {}});
}
inline void cairo_stroke(cairo_t *cr)
{
    if (cr->path.empty())
        return void(cr->has_point = false);
    cairo_emit(cr, {cairo_op::Stroke, std::move(cr->path), cr->s, {}});
}
// the whole picture (cairo: the whole clip, which is the picture here)
inline void cairo_paint(cairo_t *cr)
{
    cairo_state s = cr->s;
    s.tm = cr->origin;
    cairo_emit(cr, {cairo_op::Fill, {{cairo_path_cmd::Rect, 0, 0, cr->pw, cr->ph}}, s, {}});
}

inline void cairo_select_font_face(cairo_t *cr, const char *face, int, int weight)
{
    cr->s.face = face, cr->s.bold = weight == CAIRO_FONT_WEIGHT_BOLD;
}
inline void cairo_set_font_size(cairo_t *cr, double size) { cr->s.font_size = size; }
inline void cairo_text_extents(cairo_t *cr, const char *text, cairo_text_extents_t *ex)
{
    // A string's width in a font is the same at every draw, and the skin asks for it often: a key measures the
    // words of all keys in its row at every repaint to pick their common size (E658: 0.1 ms per key for that).
    static thread_local std::unordered_map<std::string, double> widths; // per UI thread
    std::string key = cr->s.face;
    key += cr->s.bold ? '\1' : '\2';
    key += std::to_string((int)std::lround(cr->s.font_size * 4));
    key += '\n';
    key += text;
    auto it = widths.find(key);
    if (it == widths.end()) {
        if (widths.size() > 20000) // (patch names and values come and go; the skin's own words are a few hundred)
            widths.clear();
        cr->ctx->setFont(cairo_font(cr->s));
        it = widths.emplace(std::move(key), cr->ctx->getStringWidth(text)).first;
    }
    ex->x_advance = it->second;
}
inline void cairo_show_text(cairo_t *cr, const char *text) // at the current point, which is its baseline's start
{
    cairo_emit(cr, {cairo_op::Text, {}, cr->s, text, cr->px, cr->py});
}

// gradients: kept by the state that sets them (cairo counts references; the skin destroys right after setting)
inline cairo_pattern_t *cairo_pattern_create_linear(double x0, double y0, double x1, double y1)
{
    return new cairo_pattern_t{x0, y0, x1, y1, {}};
}
inline void cairo_pattern_add_color_stop_rgb(cairo_pattern_t *p, double at, double r, double g, double b)
{
    p->stops.push_back({at, VSTGUI::CColor(cairo_byte(r), cairo_byte(g), cairo_byte(b), 255)});
}
inline void cairo_set_source(cairo_t *cr, cairo_pattern_t *p) { cr->s.pattern = std::make_shared<cairo_pattern_t>(*p); }
inline void cairo_pattern_destroy(cairo_pattern_t *p) { delete p; }

inline void cairo_clip(cairo_t *cr)
{
    cr->s.clips++;
    cairo_emit(cr, {cairo_op::Clip, std::move(cr->path), cr->s, {}});
}

// the editor's own picture in a w x h box at (x, y): drawn by the plug-in when the op is drawn (cairo_t::editor)
inline void cairo_live_editor(cairo_t *cr, double x, double y, double w, double h)
{
    cairo_emit(cr, {cairo_op::Editor, {{cairo_path_cmd::Rect, x, y, w, h}}, cr->s, {}});
}

