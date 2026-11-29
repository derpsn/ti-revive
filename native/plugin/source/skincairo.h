// skincairo.h - the cairo calls the Modern skin's drawing code uses (src/editor/modernskin.inc), on VSTGUI's own
// drawing (CDrawContext, CGraphicsPath): the plug-in draws the skin live on every platform, without libcairo.
// Everything here has internal linkage (anonymous namespace of the including file): no clash with the libcairo
// that VSTGUI itself links on Linux. Not a cairo port: only what the skin calls, with cairo's meaning.
// Stage 1 (controls): paths, fill, stroke, colours, line styles, transforms, text. Gradients and pictures are
// placeholders until the backgrounds are drawn live (stage 2).
#pragma once
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cfont.h"
#include "vstgui/lib/cgraphicspath.h"
#include "vstgui/lib/cgraphicstransform.h"
#include "vstgui/lib/clinestyle.h"
#include <cmath>
#include <map>
#include <string>
#include <vector>

struct cairo_surface_t; // pictures: not in the live drawing yet
struct cairo_pattern_t {
    double r = 0, g = 0, b = 0;
};
struct cairo_text_extents_t {
    double x_advance = 0;
};
enum { CAIRO_FONT_SLANT_NORMAL = 0 };
enum { CAIRO_FONT_WEIGHT_NORMAL = 0, CAIRO_FONT_WEIGHT_BOLD = 1 };
enum { CAIRO_LINE_CAP_BUTT = 0, CAIRO_LINE_CAP_ROUND = 1 };
enum { CAIRO_LINE_JOIN_MITER = 0, CAIRO_LINE_JOIN_ROUND = 1 };
enum { CAIRO_FILTER_BEST = 0 };

struct cairo_t {
    struct State {
        VSTGUI::CGraphicsTransform tm;
        VSTGUI::CColor color{0, 0, 0, 255};
        double line_width = 2;
        int cap = CAIRO_LINE_CAP_BUTT, join = CAIRO_LINE_JOIN_MITER;
        std::string face = "Sans";
        bool bold = false;
        double font_size = 10;
    };
    VSTGUI::CDrawContext *ctx = nullptr;
    double alpha = 1; // the whole drawing's (the disabled look)
    State s;
    std::vector<State> saved;
    VSTGUI::SharedPointer<VSTGUI::CGraphicsPath> path;
    bool has_point = false; // the path has a current point (cairo: a line joins it to an arc's start)
    double px = 0, py = 0;  // that point: where text starts

    VSTGUI::CGraphicsPath *p()
    {
        if (!path)
            path = VSTGUI::owned(ctx->createGraphicsPath());
        return path;
    }
    void done() { path = nullptr, has_point = false; }
    VSTGUI::CFontRef font()
    {
        static std::map<std::string, VSTGUI::SharedPointer<VSTGUI::CFontDesc>> fonts;
        const std::string key = s.face + (s.bold ? "/b/" : "/n/") + std::to_string((int)std::lround(s.font_size * 4));
        auto it = fonts.find(key);
        if (it == fonts.end()) {
#if SMTG_OS_LINUX
            const std::string family = s.face; // fontconfig names, as the skin was designed with
#else
            const std::string family = s.face.find("Mono") != std::string::npos
                                           ? "Courier New"
                                           : VSTGUI::kSystemFont->getName().getString();
#endif
            const int style = s.bold ? VSTGUI::kBoldFace : VSTGUI::kNormalFace;
            it = fonts.emplace(key, VSTGUI::makeOwned<VSTGUI::CFontDesc>(family.c_str(), s.font_size, style)).first;
        }
        return it->second;
    }
};

inline void cairo_save(cairo_t *cr) { cr->saved.push_back(cr->s); }
inline void cairo_restore(cairo_t *cr)
{
    if (!cr->saved.empty())
        cr->s = cr->saved.back(), cr->saved.pop_back();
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
inline void cairo_set_source_rgba(cairo_t *cr, double r, double g, double b, double a)
{
    auto c = [](double v) { return (uint8_t)std::lround(255 * std::min(1.0, std::max(0.0, v))); };
    cr->s.color = VSTGUI::CColor(c(r), c(g), c(b), c(a * cr->alpha));
}
inline void cairo_set_line_width(cairo_t *cr, double w) { cr->s.line_width = w; }
inline void cairo_set_line_cap(cairo_t *cr, int cap) { cr->s.cap = cap; }
inline void cairo_set_line_join(cairo_t *cr, int join) { cr->s.join = join; }

inline void cairo_new_sub_path(cairo_t *cr) { cr->has_point = false; }
inline void cairo_move_to(cairo_t *cr, double x, double y)
{
    cr->p()->beginSubpath(VSTGUI::CPoint(x, y));
    cr->has_point = true, cr->px = x, cr->py = y;
}
inline void cairo_line_to(cairo_t *cr, double x, double y)
{
    if (!cr->has_point)
        return cairo_move_to(cr, x, y);
    cr->p()->addLine(VSTGUI::CPoint(x, y));
    cr->px = x, cr->py = y;
}
inline void cairo_close_path(cairo_t *cr)
{
    if (cr->path)
        cr->path->closeSubpath();
}
inline void cairo_rectangle(cairo_t *cr, double x, double y, double w, double h)
{
    cr->p()->addRect(VSTGUI::CRect(x, y, x + w, y + h));
    cr->has_point = false;
}
// angles in radians, growing clockwise on the screen, like cairo's
inline void cairo_arc(cairo_t *cr, double xc, double yc, double r, double a1, double a2)
{
    // no size: only its point. (A rounded bar of width 0 has corners of radius 0; VSTGUI's cairo path scales by the
    // arc's size, and a scale of 0 puts the whole drawing surface into cairo's error state: nothing more is drawn
    // into the window until a resize makes a new one - the editor looked hung after the Osc page's sliders.)
    if (!(r > 1e-3)) {
        if (cr->has_point)
            cr->p()->addLine(VSTGUI::CPoint(xc, yc));
        else
            cr->p()->beginSubpath(VSTGUI::CPoint(xc, yc));
        cr->has_point = true, cr->px = xc, cr->py = yc;
        return;
    }
    const VSTGUI::CRect box(xc - r, yc - r, xc + r, yc + r);
    if (a2 - a1 >= 2 * M_PI - 1e-6) { // a whole circle: its own figure (a 360 degree arc is nothing on Direct2D)
        cr->p()->addEllipse(box);
        cr->has_point = false;
        return;
    }
    const double sx = xc + r * std::cos(a1), sy = yc + r * std::sin(a1);
    if (cr->has_point)
        cr->p()->addLine(VSTGUI::CPoint(sx, sy));
    else
        cr->p()->beginSubpath(VSTGUI::CPoint(sx, sy));
    cr->p()->addArc(box, a1 * 180.0 / M_PI, a2 * 180.0 / M_PI, true);
    cr->has_point = true, cr->px = xc + r * std::cos(a2), cr->py = yc + r * std::sin(a2);
}
inline void cairo_fill(cairo_t *cr)
{
    if (cr->path) {
        cr->ctx->setFillColor(cr->s.color);
        cr->ctx->drawGraphicsPath(cr->path, VSTGUI::CDrawContext::kPathFilled, &cr->s.tm);
    }
    cr->done();
}
inline void cairo_stroke(cairo_t *cr)
{
    if (cr->path) {
        cr->ctx->setFrameColor(cr->s.color);
        cr->ctx->setLineWidth(cr->s.line_width);
        cr->ctx->setLineStyle(VSTGUI::CLineStyle(
            cr->s.cap == CAIRO_LINE_CAP_ROUND ? VSTGUI::CLineStyle::kLineCapRound : VSTGUI::CLineStyle::kLineCapButt,
            cr->s.join == CAIRO_LINE_JOIN_ROUND ? VSTGUI::CLineStyle::kLineJoinRound
                                                : VSTGUI::CLineStyle::kLineJoinMiter));
        cr->ctx->drawGraphicsPath(cr->path, VSTGUI::CDrawContext::kPathStroked, &cr->s.tm);
    }
    cr->done();
}

inline void cairo_select_font_face(cairo_t *cr, const char *face, int, int weight)
{
    cr->s.face = face, cr->s.bold = weight == CAIRO_FONT_WEIGHT_BOLD;
}
inline void cairo_set_font_size(cairo_t *cr, double size) { cr->s.font_size = size; }
inline void cairo_text_extents(cairo_t *cr, const char *text, cairo_text_extents_t *ex)
{
    cr->ctx->setFont(cr->font());
    ex->x_advance = cr->ctx->getStringWidth(text);
}
inline void cairo_show_text(cairo_t *cr, const char *text) // at the current point, which is its baseline's start
{
    cr->ctx->setFont(cr->font());
    cr->ctx->setFontColor(cr->s.color);
    {
        VSTGUI::CDrawContext::Transform t(*cr->ctx, cr->s.tm);
        cr->ctx->drawString(text, VSTGUI::CPoint(cr->px, cr->py), true);
    }
    cr->done();
}

// --- not in the live drawing yet (stage 2: backgrounds): harmless stand-ins so the shared code compiles ---
inline void cairo_clip(cairo_t *cr) { cr->done(); }
inline void cairo_paint(cairo_t *) {}
inline cairo_pattern_t *cairo_pattern_create_linear(double, double, double, double) { return new cairo_pattern_t; }
inline void cairo_pattern_add_color_stop_rgb(cairo_pattern_t *p, double, double r, double g, double b)
{
    p->r = r, p->g = g, p->b = b;
}
inline void cairo_set_source(cairo_t *cr, cairo_pattern_t *p) { cairo_set_source_rgba(cr, p->r, p->g, p->b, 1); }
inline void cairo_pattern_destroy(cairo_pattern_t *p) { delete p; }
inline void cairo_pattern_set_filter(cairo_pattern_t *, int) {}
inline cairo_pattern_t *cairo_get_source(cairo_t *) { return nullptr; }
inline void cairo_set_source_surface(cairo_t *, cairo_surface_t *, double, double) {}
inline int cairo_image_surface_get_width(cairo_surface_t *) { return 1; }
inline int cairo_image_surface_get_height(cairo_surface_t *) { return 1; }
