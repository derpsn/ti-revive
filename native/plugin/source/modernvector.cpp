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
};

struct ModernVector::Impl {
    std::unique_ptr<Skin> skin; // the recipes draw through it: it lives as long as they do
    std::map<std::string, std::unique_ptr<Image>> images;
    std::set<const void *> handles;
};

ModernVector::ModernVector(const EditorLayout &layout, const Conditions &cond, const EditorRenderer &renderer)
    : impl_(std::make_unique<Impl>())
{
    impl_->skin = std::make_unique<Skin>("", layout, cond, renderer);
    impl_->skin->live_only = true; // stage 1: only what is drawn live makes a recipe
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
    VSTGUI::ConcatClip clip(*ctx, VSTGUI::CRect(dx, dy, dx + w, dy + h));
    // smooth edges at fractions of a pixel: the editor's bitmap drawing leaves the context without anti-aliasing
    const VSTGUI::CDrawMode mode = ctx->getDrawMode();
    ctx->setDrawMode(VSTGUI::kAntiAliasing | VSTGUI::kNonIntegralMode);
    cairo_t cr;
    cr.ctx = ctx;
    cr.alpha = alpha * i->d.alpha;
    cairo_translate(&cr, dx - sx, dy - (sy - frame * i->d.h)); // the picture's top left
    i->d.draw(&cr, frame);
    ctx->setDrawMode(mode);
}

} // namespace vti
