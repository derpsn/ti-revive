// viruseditor.cpp - see viruseditor.h.
#include "viruseditor.h"
#include "model/sysinfo.h"
#if SMTG_OS_WINDOWS
#include <windows.h>
#include <shellapi.h>
#else
#include <dlfcn.h>
#include <spawn.h>
#include <sys/wait.h>
#include <thread>
extern char **environ;
#endif
#include "virusplugin.h"
#include "vstgui/lib/cbitmap.h"
#include "vstgui/lib/cdrawcontext.h"
#include "vstgui/lib/cfileselector.h"
#include "vstgui/lib/coffscreencontext.h"
#include "vstgui/lib/cframe.h"
#include "vstgui/lib/controls/ctextedit.h"
#include "vstgui/lib/controls/itexteditlistener.h"
#include "vstgui/lib/cvstguitimer.h"
#include "vstgui/lib/events.h"
#include "vstgui/lib/platform/iplatformfont.h"
#include "vstgui/lib/platform/platformfactory.h"
#include "access/library.h"
#include "cc/diag.h"
#include "cc/settings.h"
#include "editor/hoverpoll.h"
#include "editor/settingspage.h"
#include "editor/soundschool.h"
#include "cc/updatecheck.h"
#include "editor/helptext.h"
#include "model/utf8.h"
#include "model/hostlog.h"
#include "editor/editormenus.h"
#include "editor/dragsend.h"
#include "editor/knobwheel.h"
#include "editor/ringdrag.h"
#include "editor/framepace.h"
#include "editor/textfield.h"
#include "editor/popupmenu.h"
#include "popupwindow.h"
#include "modernvector.h"
#if SMTG_OS_LINUX && VTI_WAYLAND
#include "pluginterfaces/gui/iwaylandframe.h"
#include "pluginterfaces/vst/ivsthostapplication.h"
#include "vstgui/lib/platform/platform_wayland.h"
#endif
#include "vstgui/lib/cfont.h"
#include "vstgui/lib/cgraphicspath.h"
#if SMTG_OS_WINDOWS
#include "vstgui/lib/platform/win32/win32factory.h"
#endif
#include <algorithm>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <functional>
#include <list>
#include <set>
#include <tuple>
#include <cmath>
#if SMTG_OS_LINUX
// server-side (X pixmap) copies of the bitmaps: VSTGUI keeps CPU image surfaces and uploads their pixels on every
// draw into the X back buffer (~67 ms per full repaint on a real X server / XWayland vs ~8 ms on Xvfb). Cairo::Bitmap
// takes another surface in its constructor, but reads the size from it with cairo_image_surface_get_width, which is 0
// for an X surface, and has no setter for it: its members are opened up for this file only, and only `size` is
// written through that (review B34: everything else goes through the public API). Dropping this needs a VSTGUI
// change (a size setter, or the constructor taking the size), not made here.
#define private public
#include "vstgui/lib/platform/linux/cairobitmap.h"
#undef private
#include "vstgui/lib/platform/linux/x11platform.h"
#include <cairo/cairo-xcb.h>
#include <xcb/xcb.h>
#include "public.sdk/source/vst/vstgui_linux_runloop_support.h"
#include "vstgui/lib/platform/platform_x11.h"
#include "vstgui/lib/platform/linux/linuxfactory.h"
#include "vstgui/lib/platform/iplatformframe.h"
#endif

using namespace VSTGUI;

// opens a link in the default browser, without a shell (INFO box)
static void open_url(const char *url)
{
#if SMTG_OS_WINDOWS
    ShellExecuteW(nullptr, L"open", vti::widen(url).c_str(), nullptr, nullptr, SW_SHOWNORMAL); // UTF-8 (#35)
#else
    const char *tool = SMTG_OS_MACOS ? "open" : "xdg-open";
    char *argv[] = {const_cast<char *>(tool), const_cast<char *>(url), nullptr};
    // reaped on a later call, not by a detached thread that could still run when the host unloads the plug-in
    // (review B34); shortcut: the last child stays a zombie until the next link or the host's exit (open/xdg-open
    // end within moments), a reaping SIGCHLD handler would be the host's business
    static std::vector<pid_t> children; // UI thread only
    children.erase(std::remove_if(children.begin(), children.end(),
                                  [](pid_t p) { return waitpid(p, nullptr, WNOHANG) != 0; }), // gone or reaped
                   children.end());
    pid_t pid;
    if (posix_spawnp(&pid, tool, nullptr, nullptr, argv, environ) == 0)
        children.push_back(pid);
#endif
}

// A font for the editor's own pages (Settings, the info pages, the help overlay): the Modern skin's typeface, which
// its drawings use too (IBM Plex Sans from the bundle's Resources/Fonts, skincairo.h); the system's with the
// original look, as before. Menus and text fields keep the system's font in both.
static VSTGUI::SharedPointer<VSTGUI::CFontDesc> page_font(VSTGUI::CFontRef base, bool modern)
{
    auto f = VSTGUI::makeOwned<VSTGUI::CFontDesc>(*base);
    if (modern)
        f->setName("IBM Plex Sans");
    return f;
}

// the path of this plug-in binary (inside its bundle), "" if unknown: the bundle's Resources hold the CC chart
static std::string own_binary_path()
{
#if SMTG_OS_WINDOWS
    HMODULE mod = nullptr;
    std::wstring buf(32768, L'\0'); // long paths
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&own_binary_path), &mod))
        return {};
    const DWORD n = GetModuleFileNameW(mod, buf.data(), (DWORD)buf.size());
    return n > 0 && n < buf.size() ? vti::narrow(buf.substr(0, n)) : std::string();
#else
    Dl_info info;
    return dladdr((const void *)&own_binary_path, &info) && info.dli_fname ? info.dli_fname : "";
#endif
}

namespace vti {

// the largest text size from `size` down to 8 at which `height(size)` fits between top and bottom (7.5: none does)
template <class F> static double fit_size(double size, double top, double bottom, F height)
{
    for (; size >= 8; size -= 0.5)
        if (top + height(size) <= bottom)
            break;
    return size;
}

static bool env_no_partial() // fallback / test reference: value changes repaint everything (as before 2026-10-14)
{
    static const bool on = getenv("VTI_NATIVE_NO_PARTIAL") != nullptr;
    return on;
}

static bool env_no_keep() // fallback / test reference: the Modern skin draws every picture anew (as before E658)
{
    static const bool on = getenv("VTI_NATIVE_NO_KEEP") != nullptr;
    return on;
}

static bool env_drawtime()
{
    static const bool on = getenv("VTI_NATIVE_DRAWTIME") != nullptr; // read once (called on hot paths)
    return on;
}


// Canvas on a VSTGUI draw context; bitmaps are created once from the user's PNGs.
#if SMTG_OS_LINUX
static cairo_surface_t *ref = nullptr; // a 1x1 surface on a frame's window: create_similar makes pixmaps
static int open_frames = 0;            // editors with an X11 frame in this process

// VSTGUI's X11 code reaches the host's run loop through the platform factory's current adapter on every call and keeps
// no reference of its own; the adapter owns the handler wrappers it registered with the host. The SDK installs a new
// adapter at every factory setHostContext, and open() did at every editor: with a second instance or editor the
// first one's adapter was freed with its wrappers, and hosts that keep plain pointers (REAPER) called a freed handler
// (crash at a duplicated track, E183). The adapter of the first open editor stays installed while editors are open.
static SharedPointer<IRunLoop> pinned_runloop;

static void keep_runloop() // UI thread: undo a replacement since the last call
{
    if (!pinned_runloop)
        return;
    if (auto lf = getPlatformFactory().asLinuxFactory(); lf && lf->getRunLoop() != pinned_runloop)
        lf->setRunLoop(pinned_runloop);
}

// VSTGUI closes its X connection when the last frame goes (X11::RunLoop::exit) without cairo_device_finish: cairo
// keeps that connection's data under its address, and the next editor's new connection often gets the same address
// - an assertion in cairo-xcb-screen.c (_get_screen_index) aborted the host on reopening the editor (REAPER,
// 2026-10-16; since 0.8.0). `ref` also belonged to the old connection. Called before the last frame is destroyed.
static void x11_last_frame_closing()
{
    if (ref) {
        cairo_surface_destroy(ref);
        ref = nullptr;
    }
    auto *conn = X11::RunLoop::instance().getXcbConnection();
    if (!conn)
        return;
    // the device belongs to the connection; a 1x1 surface on the root window gives it without a frame window
    xcb_screen_t *sc = xcb_setup_roots_iterator(xcb_get_setup(conn)).data;
    xcb_visualtype_t *vt = nullptr;
    for (auto d = xcb_screen_allowed_depths_iterator(sc); d.rem && !vt; xcb_depth_next(&d))
        for (auto v = xcb_depth_visuals_iterator(d.data); v.rem; xcb_visualtype_next(&v))
            if (v.data->visual_id == sc->root_visual) {
                vt = v.data;
                break;
            }
    if (!vt)
        return;
    cairo_surface_t *s = cairo_xcb_surface_create(conn, sc->root, vt, 1, 1);
    cairo_device_t *dev = cairo_device_reference(cairo_surface_get_device(s));
    cairo_surface_destroy(s);
    if (dev) {
        cairo_device_finish(dev); // flushes and forgets the connection; its surfaces left over are freed later
        cairo_device_destroy(dev);
    }
}

// an X pixmap copy of `bmp` for drawing into the frame's window (server-side composite, GPU with glamor)
static SharedPointer<CBitmap> server_bitmap(CFrame *frame, CBitmap *bmp)
{
    if (!frame || !bmp || getenv("VTI_NATIVE_NO_PIXMAPS") || !dynamic_cast<X11::IX11Frame *>(frame->getPlatformFrame()))
        return nullptr;
    auto *cb = dynamic_cast<Cairo::Bitmap *>(bmp->getPlatformBitmap().get());
    if (!cb || !cb->getSurface() || cairo_surface_get_type(cb->getSurface()) != CAIRO_SURFACE_TYPE_IMAGE)
        return nullptr;
    if (!ref) {
        auto *conn = X11::RunLoop::instance().getXcbConnection();
        auto win = (xcb_window_t)(uintptr_t)frame->getPlatformFrame()->getPlatformRepresentation();
        if (!conn || !win)
            return nullptr;
        auto *attr = xcb_get_window_attributes_reply(conn, xcb_get_window_attributes(conn, win), nullptr);
        if (!attr)
            return nullptr;
        xcb_visualtype_t *vt = nullptr;
        for (auto sc = xcb_setup_roots_iterator(xcb_get_setup(conn)); sc.rem && !vt; xcb_screen_next(&sc))
            for (auto d = xcb_screen_allowed_depths_iterator(sc.data); d.rem && !vt; xcb_depth_next(&d))
                for (auto v = xcb_depth_visuals_iterator(d.data); v.rem; xcb_visualtype_next(&v))
                    if (v.data->visual_id == attr->visual) {
                        vt = v.data;
                        break;
                    }
        free(attr);
        if (!vt)
            return nullptr;
        ref = cairo_xcb_surface_create(conn, win, vt, 1, 1);
    }
    int w = cairo_image_surface_get_width(cb->getSurface()), h = cairo_image_surface_get_height(cb->getSurface());
    cairo_surface_t *srv = cairo_surface_create_similar(ref, CAIRO_CONTENT_COLOR_ALPHA, w, h);
    if (cairo_surface_status(srv) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(srv);
        return nullptr;
    }
    cairo_t *cr = cairo_create(srv);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_surface(cr, cb->getSurface(), 0, 0);
    cairo_paint(cr);
    cairo_destroy(cr);
    cairo_surface_flush(srv);
    auto nb = makeOwned<Cairo::Bitmap>(Cairo::SurfaceHandle(srv));
    nb->size = CPoint(w, h); // the one private member used (see the #define above)
    nb->setScaleFactor(cb->getScaleFactor());
    return makeOwned<CBitmap>(nb);
}
#endif

// Images taller than this are split into tiles: Direct2D cannot create a bitmap over 16384 px on a side, and the
// big knob filmstrips are 16512 px tall (they stayed invisible on Windows). VTI_NATIVE_TILE overrides it (tests).
static int tile_limit()
{
    static int v = [] {
        const char *e = getenv("VTI_NATIVE_TILE");
        return e && atoi(e) > 0 ? atoi(e) : 16384;
    }();
    return v;
}

// rows [y0, y0 + h) of `bmp` as a new bitmap (same platform pixel format)
static SharedPointer<CBitmap> crop_rows(CBitmap *bmp, int y0, int h)
{
    auto src = bmp->getPlatformBitmap();
    int w = (int)bmp->getWidth();
    auto pb = getPlatformFactory().createBitmap(CPoint(w, h));
    if (!src || !pb)
        return nullptr;
    auto in = src->lockPixels(false);
    auto out = pb->lockPixels(false);
    if (!in || !out)
        return nullptr;
    for (int y = 0; y < h; y++)
        memcpy(out->getAddress() + (size_t)y * out->getBytesPerRow(),
               in->getAddress() + (size_t)(y0 + y) * in->getBytesPerRow(), (size_t)w * 4);
    return makeOwned<CBitmap>(pb);
}

// the skin's decoded pictures, one set per plug-in instance for its whole life like the original's KBitmapManager
// (E638): decoded once at 1x, reused by every editor the instance opens; the system scales them while drawing, as
// the original's pictures are (no enlarged copies, #37: those cost ~50 ms at every open at 200 %)
struct SkinPictures {
    struct Tiles {
        int h; // rows per tile
        std::vector<SharedPointer<CBitmap>> t;
    };
    std::map<std::string, SharedPointer<CBitmap>> bitmaps; // by Access file name; empty pointer = missing
    std::map<CBitmap *, Tiles> tiles;                       // of the pictures over tile_limit()
};

class VstguiCanvas : public Canvas {
public:
    VstguiCanvas(const AccessFiles &files, std::shared_ptr<SkinPictures> pictures)
        : files_(files), pics_(std::move(pictures))
    {
    }
    CDrawContext *ctx = nullptr;
    CFrame *frame = nullptr; // set: drawing into the window - use the server-side copies (Linux)
    bool modern = false;     // the Modern skin: every picture drawn live (vector), none from the Access files
    // the Modern skin's drawings (modernvector.h); a handle it owns is a drawing, every other one a bitmap
    vti::ModernVector *vector = nullptr;
    std::set<std::string> missing_; // names the Modern skin has no drawing for (debug log, once each)
    std::map<std::string, SharedPointer<CBitmap>> server_; // X pixmap copies, per window
    const SkinPictures &pictures() const { return *pics_; }

    void *image(const std::string &name) override
    {
        if (name.empty())
            return nullptr;
        if (vector) { // the Modern skin: drawn live or not at all, never from a PNG (ctest skin_live_complete_*)
            if (auto *v = vector->find(name))
                return (void *)v;
            if (env_debug() && missing_.insert(name).second)
                vti::errf("editor: no live drawing for %s\n", name.c_str());
            return nullptr;
        }
        auto &cache = pics_->bitmaps;
        auto it = cache.find(name);
        if (it == cache.end()) {
            SharedPointer<CBitmap> bmp;
            const auto &d = files_.get(name);
            if (!d.empty())
                if (auto pb = getPlatformFactory().createBitmapFromMemory(d.data(), (uint32_t)d.size()))
                    bmp = makeOwned<CBitmap>(pb);
            if (env_drawtime())
                vti::errf("editor: decoded %s\n", name.c_str());
            const int lim = tile_limit();
            if (bmp && bmp->getHeight() > lim) {
                std::vector<SharedPointer<CBitmap>> t;
                for (int y = 0; y < (int)bmp->getHeight(); y += lim)
                    t.push_back(crop_rows(bmp, y, std::min(lim, (int)bmp->getHeight() - y)));
                bool ok = true;
                for (auto &b : t)
                    ok = ok && b;
                if (env_debug())
                    vti::errf("editor: %s %dx%d split into %zu tiles%s\n", name.c_str(), (int)bmp->getWidth(),
                            (int)bmp->getHeight(), t.size(), ok ? "" : " - FAILED, drawn whole");
                if (ok)
                    pics_->tiles[bmp.get()] = {lim, std::move(t)};
            }
            it = cache.emplace(name, bmp).first;
        }
#if SMTG_OS_LINUX
        if (frame && it->second && !pics_->tiles.count(it->second.get())) {
            auto sv = server_.find(name);
            if (sv == server_.end())
                sv = server_.emplace(name, server_bitmap(frame, it->second.get())).first;
            if (sv->second)
                return sv->second.get();
        }
#endif
        return it->second.get();
    }
    int image_width(void *i) override
    {
        if (vector && vector->owns(i))
            return vector->width((const vti::ModernVector::Image *)i);
        return (int)((CBitmap *)i)->getWidth();
    }
    int image_height(void *i) override
    {
        if (vector && vector->owns(i))
            return vector->height((const vti::ModernVector::Image *)i);
        return (int)((CBitmap *)i)->getHeight();
    }
    // tells the Modern skin where the next drawing goes: its kept pictures are X pixmaps for the window (Linux)
    bool to(vti::ModernVector *v) const { return v->to_window = frame != nullptr, true; }
    bool draw_sized(void *img, int x, int y, int w, int h, double alpha) override
    {
        return vector && vector->owns(img) && to(vector) &&
               vector->draw_sized((const vti::ModernVector::Image *)img, ctx, x, y, w, h, alpha);
    }
    bool draw_text(void *font, const std::string &text, int x, int y, int w, int h, const std::string &align,
                   double alpha) override
    {
        return vector && vector->owns(font) && to(vector) &&
               vector->draw_text((const vti::ModernVector::Image *)font, ctx, text, x, y, w, h, align, alpha);
    }
    void blit(void *img, int sx, int sy, int dx, int dy, int w, int h, double alpha) override
    {
        if (vector && vector->owns(img) && to(vector))
            return vector->blit((const vti::ModernVector::Image *)img, ctx, sx, sy, dx, dy, w, h, alpha);
        auto t = pics_->tiles.find((CBitmap *)img);
        if (t == pics_->tiles.end()) {
            ((CBitmap *)img)->draw(ctx, CRect(dx, dy, dx + w, dy + h), CPoint(sx, sy), (float)alpha);
            return;
        }
        const int lim = t->second.h; // a source rectangle can straddle two tiles
        while (h > 0) {
            int i = sy / lim, off = sy - i * lim, n = std::min(h, lim - off);
            if (i >= (int)t->second.t.size())
                break;
            t->second.t[i]->draw(ctx, CRect(dx, dy, dx + w, dy + n), CPoint(sx, off), (float)alpha);
            sy += n, dy += n, h -= n;
        }
    }
    void fill(int x, int y, int w, int h, Rgba c) override
    {
        ctx->setFillColor(CColor(c.r, c.g, c.b, c.a));
        ctx->drawRect(CRect(x, y, x + w, y + h), kDrawFilled);
    }
    void label(int x, int y, int w, int h, const std::string &text, int size, Rgba c) override
    {
        auto font = makeOwned<CFontDesc>(kSystemFont->getName(), size);
        ctx->setFont(font);
        ctx->setFontColor(CColor(c.r, c.g, c.b, c.a));
        ctx->drawString(text.c_str(), CRect(x, y, x + w, y + h), kLeftText, true);
    }
    void line(double x0, double y0, double x1, double y1, Rgba c) override
    {
        ctx->setFrameColor(CColor(c.r, c.g, c.b, c.a));
        ctx->setLineWidth(1);
        ctx->drawLine(CPoint(x0, y0), CPoint(x1, y1));
    }
    void push_clip(int x, int y, int w, int h) override
    {
        CRect old;
        ctx->getClipRect(old);
        clips_.push_back(old);
        CRect r(x, y, x + w, y + h);
        r.bound(old);
        ctx->setClipRect(r);
    }
    void pop_clip() override
    {
        if (!clips_.empty()) {
            ctx->setClipRect(clips_.back());
            clips_.pop_back();
        }
    }

private:
    const AccessFiles &files_;
    std::shared_ptr<SkinPictures> pics_; // the instance's (an editor outliving terminate() keeps them alive)
    std::vector<CRect> clips_;
};

// runs `fn` once the frame has finished the current event (a view must not remove itself while handling it), or now
static void after_event(CFrame *frame, std::function<void()> fn)
{
    if (!frame->doAfterEventProcessing(fn))
        fn();
}

// draws one menu of a cascade with its top-left corner at (x0, y0) like the original's Windows 10 menus: with columns
// in the older look (E194), a single column in the themed look (E219); of its rows only those inside `update` (a hover
// repaints two rows, not 100 texts)
// `d`: the Modern skin's dark palette (the look of the editor that opened the menu)
static void draw_popup_menu(CDrawContext *ctx, CFontDesc *font, const CRect &update, const vti::PopupMenu &menu,
                            double x0, double y0, bool d)
{
    using vti::PopupMenu;
    const bool themed = menu.themed();
    const CColor back = d ? CColor(28, 31, 35, 255) : themed ? CColor(242, 242, 242, 255) : CColor(240, 240, 240, 255),
                 border = d ? CColor(58, 63, 71, 255) : themed ? CColor(204, 204, 204, 255) : CColor(160, 160, 160, 255),
                 gutter = d ? back : CColor(240, 240, 240, 255), line = d ? CColor(44, 48, 54, 255) : CColor(215, 215, 215, 255),
                 light = d ? back : CColor(255, 255, 255, 255), hot = d ? CColor(255, 90, 54, 255) : CColor(145, 201, 247, 255),
                 checkbox = d ? CColor(255, 90, 54, 255) : CColor(144, 200, 246, 255),
                 text = d ? CColor(242, 244, 246, 255) : CColor(0, 0, 0, 255),
                 grey = d ? CColor(125, 132, 143, 255) : CColor(109, 109, 109, 255),
                 mark = d ? CColor(255, 255, 255, 255) : CColor(51, 51, 51, 255),
                 chevron = d ? CColor(180, 186, 195, 255) : CColor(62, 62, 62, 255);
    if (!CRect(x0, y0, x0 + menu.width(), y0 + menu.height()).rectOverlap(update))
        return;
    ctx->setDrawMode(kAliasing);
    ctx->setLineWidth(1);
    ctx->setFillColor(border);
    ctx->drawRect(CRect(x0, y0, x0 + menu.width(), y0 + menu.height()), kDrawFilled);
    ctx->setFillColor(back);
    ctx->drawRect(CRect(x0 + 1, y0 + 1, x0 + menu.width() - 1, y0 + menu.height() - 1), kDrawFilled);
    if (themed) { // the check mark band left of the texts, as high as the rows, and a 3 px strip of its colour at the
                  // bottom of the last row (E220: in the original's menus and in Windows' own)
        const double f = PopupMenu::kThemedFrame;
        ctx->setFillColor(gutter);
        ctx->drawRect(CRect(x0 + f, y0 + f, x0 + f + PopupMenu::kThemedGutter, y0 + menu.height() - f), kDrawFilled);
        ctx->drawRect(CRect(x0 + f, y0 + menu.height() - f - 3, x0 + menu.width() - f, y0 + menu.height() - f),
                      kDrawFilled);
    }
    // between the columns a dark and a light line, the full height inside the border
    for (int c = 1; c < menu.columns(); c++) {
        const double sx = x0 + menu.column_x()[c] - PopupMenu::kSeparator;
        ctx->setFillColor(border);
        ctx->drawRect(CRect(sx, y0 + 1, sx + 1, y0 + menu.height() - 1), kDrawFilled);
        ctx->setFillColor(light);
        ctx->drawRect(CRect(sx + 1, y0 + 1, sx + 2, y0 + menu.height() - 1), kDrawFilled);
    }
    ctx->setFont(font);
    const auto &items = menu.items();
    for (int i = 0; i < (int)items.size(); i++) {
        auto r = menu.item_rect(i);
        if (r.h <= 0) // scrolled out of view
            continue;
        const CRect row(x0 + r.x, y0 + r.y, x0 + r.x + r.w, y0 + r.y + r.h);
        if (!row.rectOverlap(update))
            continue;
        if (items[i].separator) { // themed: one line after the band; columns: a dark and a light line
            if (themed) {
                ctx->setFillColor(line);
                ctx->drawRect(CRect(row.left + PopupMenu::kThemedGutter, row.top + 3, row.right, row.top + 4),
                              kDrawFilled);
            } else {
                ctx->setFillColor(border);
                ctx->drawRect(CRect(row.left + 1, row.top + 3, row.right - 1, row.top + 4), kDrawFilled);
                ctx->setFillColor(light);
                ctx->drawRect(CRect(row.left + 1, row.top + 4, row.right - 1, row.top + 5), kDrawFilled);
            }
            continue;
        }
        if (i == menu.hot) {
            ctx->setFillColor(hot);
            ctx->drawRect(row, kDrawFilled);
        }
        const CColor ink = items[i].enabled ? text : grey;
        if (i == menu.checked()) { // a tick before the text; themed: on a blue square filling the band's row
            ctx->setDrawMode(kAntiAliasing);
            ctx->setLineWidth(1.6);
            if (themed) {
                ctx->setFillColor(checkbox);
                ctx->drawRect(CRect(row.left, row.top, row.left + r.h, row.bottom), kDrawFilled);
                ctx->setFrameColor(mark);
                ctx->drawLine(CPoint(row.left + 6.5, row.top + 10), CPoint(row.left + 9.5, row.top + 13));
                ctx->drawLine(CPoint(row.left + 9.5, row.top + 13), CPoint(row.left + 16, row.top + 6.5));
            } else {
                ctx->setFrameColor(text);
                ctx->drawLine(CPoint(row.left + 6, row.top + 9.5), CPoint(row.left + 8.5, row.top + 12));
                ctx->drawLine(CPoint(row.left + 8.5, row.top + 12), CPoint(row.left + 13, row.top + 6));
            }
            ctx->setDrawMode(kAliasing);
            ctx->setLineWidth(1);
        }
        if (items[i].has_sub()) { // the submenu sign after the text: themed a chevron, columns a filled arrow
            ctx->setDrawMode(kAntiAliasing);
            if (themed) {
                const double ax = row.right - 13.5, ay = row.top + 7.5;
                ctx->setLineWidth(1);
                ctx->setFrameColor(items[i].enabled ? chevron : grey);
                ctx->drawLine(CPoint(ax, ay), CPoint(ax + 3.5, ay + 3.5));
                ctx->drawLine(CPoint(ax + 3.5, ay + 3.5), CPoint(ax, ay + 7));
            } else if (auto arrow = owned(ctx->createGraphicsPath())) {
                const double ax = row.right - 13, ay = row.top + 6;
                arrow->beginSubpath(CPoint(ax, ay));
                arrow->addLine(CPoint(ax + 4, ay + 3.5));
                arrow->addLine(CPoint(ax, ay + 7));
                arrow->closeSubpath();
                ctx->setFillColor(ink);
                ctx->drawGraphicsPath(arrow, CDrawContext::kPathFilled);
            }
            ctx->setDrawMode(kAliasing);
        }
        ctx->setFontColor(ink);
        CRect tr(row);
        tr.left += themed ? PopupMenu::kThemedTextLeft : PopupMenu::kTextLeft;
        ctx->drawString(items[i].text.c_str(), tr, kLeftText, true);
    }
    if (!menu.scrolls())
        return;
    // a long list's arrow rows (#82), grey at the end of the list
    for (int dir : {-1, 1}) {
        const double f = PopupMenu::kThemedFrame, h = PopupMenu::kScrollBand;
        const double top = dir < 0 ? y0 + f : y0 + menu.height() - f - h, mx = x0 + menu.width() / 2, my = top + h / 2;
        ctx->setFillColor(back);
        ctx->drawRect(CRect(x0 + f, top, x0 + menu.width() - f, top + h), kDrawFilled);
        ctx->setDrawMode(kAntiAliasing);
        ctx->setLineWidth(1.6);
        ctx->setFrameColor(menu.can_scroll(dir) ? text : line);
        ctx->drawLine(CPoint(mx - 5, my - 2.5 * dir), CPoint(mx, my + 2.5 * dir));
        ctx->drawLine(CPoint(mx, my + 2.5 * dir), CPoint(mx + 5, my - 2.5 * dir));
        ctx->setDrawMode(kAliasing);
        ctx->setLineWidth(1);
    }
}

class PopupView;

// one open menu (the root or a submenu) in its own window (popupwindow.h): draws it and passes the mouse to the
// PopupView it currently serves (none while its window is hidden in the pool); coordinates are the menu's own
class PopupLevelView : public CView {
public:
    PopupLevelView() : CView(CRect(0, 0, 1, 1)) {}
    void attach(PopupView *owner, int level)
    {
        owner_ = owner;
        level_ = level;
    }
    void draw(CDrawContext *ctx) override { drawRect(ctx, getViewSize()); }
    void drawRect(CDrawContext *ctx, const CRect &update) override;
    void onMouseMoveEvent(MouseMoveEvent &event) override;
    // not consumed: VSTGUI on X11 moves the keyboard focus to a frame whose view consumed the press (Windows: see
    // popupwindow_win.cpp)
    void onMouseDownEvent(MouseDownEvent &event) override;
    void onMouseUpEvent(MouseUpEvent &event) override { event.consumed = true; }
    void onMouseWheelEvent(MouseWheelEvent &event) override;
    void onKeyboardEvent(KeyboardEvent &event) override;

private:
    PopupView *owner_ = nullptr;
    int level_ = 0;
};

class EditorCanvasView;

// Sound School's window of its own beside the editor (popupwindow.h Kind::Panel): draws the lesson panel through the
// editor view it serves and passes clicks and title-bar drags to it; coordinates are the panel's own (0, 0 = corner)
class SchoolWindowView : public CView {
public:
    SchoolWindowView() : CView(CRect(0, 0, vti::kSchoolW, vti::kSchoolH)) {}
    EditorCanvasView *owner = nullptr; // none while the window is hidden (the editor view went: skin switch)
    void draw(CDrawContext *ctx) override { drawRect(ctx, getViewSize()); }
    void drawRect(CDrawContext *ctx, const CRect &update) override;
    // not consumed: VSTGUI on X11 moves the keyboard focus to a frame whose view consumed the press (as the menus)
    void onMouseDownEvent(MouseDownEvent &event) override;
    void onMouseMoveEvent(MouseMoveEvent &event) override;
    void onMouseUpEvent(MouseUpEvent &event) override;
};

// the menu windows of one editor and the timer of its menus, kept from the first menu until the editor closes
// (VirusEditor::close). Nothing of it is destroyed or stopped while the editor is open: REAPER on Linux keeps plain
// pointers to the timers it was given and called a freed one when a menu closed and destroyed its windows or timers
// from a timer callback (round 0.8.22, crash on choosing a preset; same host behaviour as E183). Windows of closed
// menus are hidden and reused.
struct PopupHost {
    struct Slot {
        std::unique_ptr<vti::PopupWindow> win;
        PopupLevelView *view = nullptr; // owned by the window's frame
        vti::PopupMenu::Rect at;        // the menu it shows now (menu pixels in the work area)
        int from = -2;                  // that menu's entry in its parent; -2: free (hidden)
    };
    std::vector<Slot> slots;
    SharedPointer<CVSTGUITimer> timer;
    PopupView *active = nullptr;
    // Sound School's window, kept the same way (hidden when closed); where it is and at which scale it was made
    std::unique_ptr<vti::PopupWindow> school;
    SchoolWindowView *school_view = nullptr; // owned by the window's frame
    vti::NativeRect school_at;
    double school_scale = 0;
    ~PopupHost()
    {
        if (timer)
            timer->stop();
        slots.clear();
        school.reset();
    }
    static std::map<CFrame *, std::shared_ptr<PopupHost>> &all()
    {
        static std::map<CFrame *, std::shared_ptr<PopupHost>> hosts;
        return hosts;
    }
    static std::shared_ptr<PopupHost> of(CFrame *frame)
    {
        auto &h = all()[frame];
        if (!h)
            h = std::make_shared<PopupHost>();
        return h;
    }
    static void close(CFrame *frame) { all().erase(frame); } // the editor closes: windows and timer go
    static PopupHost *find(CFrame *frame) // never makes one (a view going after the editor closed)
    {
        auto it = all().find(frame);
        return it == all().end() ? nullptr : it->second.get();
    }
};

// our popup menu (editor/popupmenu.h), drawn like the original's Windows menus with columns (E194) on every
// platform, submenus included (E195). Each open menu is a window of its own (popupwindow.h) placed on the screen like
// the original's (round 0.8.22 L4); this view is a modal, invisible view over the whole editor that takes the keys
// and a click into the editor (closes the menu). Without such windows (VTI_NATIVE_INLINE_POPUP, or the platform
// cannot make one) the menus are drawn inside the editor by this view, as before. A click on an entry or Return calls
// `chosen` with the entry's path (its index in each menu from the root); a click elsewhere or Esc on the root closes
// the menu without one.
class PopupView : public CView {
public:
    // `editor_zoom`: the user's editor size (1 = 100 %); the menus grow with it, as the editor's own controls;
    // `dark`: that editor shows the Modern skin (per editor: two instances may show different looks)
    static void open(CFrame *frame, const CRect &area, double content_scale, double editor_zoom, bool dark,
                     std::vector<vti::PopupItem> items, int checked, int per_column, CPoint at,
                     std::function<void(const std::vector<int> &)> chosen, bool inline_only = false)
    {
        if (!frame || items.empty())
            return;
        auto font = popup_font();
        auto width = [font](const std::string &s) {
            auto str = getPlatformFactory().createString(s.c_str());
            auto *painter = font->getPlatformFont() ? font->getPlatformFont()->getPainter() : nullptr;
            return painter ? (int)std::ceil(painter->getStringWidth(nullptr, str, true)) : 7 * (int)s.size();
        };
        static const bool env_inline = getenv("VTI_NATIVE_INLINE_POPUP") != nullptr;
        vti::PopupScreen scr, top_left, bottom_right;
        const bool windowed = !inline_only && !env_inline && popup_screen(frame, at, content_scale, scr) &&
                              popup_screen(frame, area.getTopLeft(), content_scale, top_left) &&
                              popup_screen(frame, area.getBottomRight(), content_scale, bottom_right);
        // menu pixels at the editor's size: a menu in a 200 % editor is twice as large (from 2026-11-29; before, menus
        // kept the monitor's scale whatever the editor's size). Inside the editor they scale with it anyway.
        scr.scale *= editor_zoom > 0 ? editor_zoom : 1.0;
        // the menus' area in menu pixels: the monitor's work area, or the editor
        int aw = (int)area.getWidth(), ah = (int)area.getHeight(), ax = (int)at.x, ay = (int)at.y;
        if (windowed) {
            aw = (int)std::floor(scr.work.w / scr.scale);
            ah = (int)std::floor(scr.work.h / scr.scale);
            ax = (int)std::lround((scr.anchor_x - scr.work.x) / scr.scale);
            ay = (int)std::lround((scr.anchor_y - scr.work.y) / scr.scale);
        }
        auto saved = windowed ? items : std::vector<vti::PopupItem>{}; // for the fallback below
        vti::PopupCascade menus(std::move(items), checked, width, per_column, aw, ah);
        if (windowed)
            menus.set_submenu_delay(vti::popup_submenu_delay());
        menus.open_at(ax, ay);
        auto *v = new PopupView(area, std::move(menus), chosen, font);
        v->dark_ = dark;
        if (windowed) {
            v->host_ = PopupHost::of(frame);
            v->screen_ = scr;
            v->editor_rect_ = {top_left.anchor_x, top_left.anchor_y, bottom_right.anchor_x - top_left.anchor_x,
                               bottom_right.anchor_y - top_left.anchor_y};
            v->focus_ = vti::popup_focus_token(frame);
        }
        if (auto id = frame->beginModalViewSession(v)) { // the frame owns the view until the session ends
            v->session_ = *id;
            v->in_session_ = true;
        } else {
            v->forget();
            return;
        }
        if (windowed && !v->start_windows()) { // no window for the root menu: inside the editor after all
            v->done_ = true;
            frame->endModalViewSession(v->session_);
            open(frame, area, content_scale, editor_zoom, dark, std::move(saved), checked, per_column, at,
                 std::move(chosen), true);
        }
    }
    // the editor closes: its menu windows and timer go (an open menu's view goes with the frame)
    static void close_windows(CFrame *frame) { PopupHost::close(frame); }

    ~PopupView() override { release_windows(); }

    void draw(CDrawContext *ctx) override { drawRect(ctx, getViewSize()); }
    // inside the editor: only the open menus (in windows the level views draw them)
    void drawRect(CDrawContext *ctx, const CRect &update) override
    {
        if (!windowed())
            for (int l = 0; l < menus_.levels(); l++)
                draw_popup_menu(ctx, font_, update, menus_.level(l), getViewSize().left + menus_.level(l).x,
                                getViewSize().top + menus_.level(l).y, dark_);
        setDirty(false);
    }

    void onMouseMoveEvent(MouseMoveEvent &event) override
    {
        if (!windowed())
            apply_dirty(menus_.hover(local_x(event.mousePosition), local_y(event.mousePosition), now_ms()));
        event.consumed = true;
    }
    void onMouseDownEvent(MouseDownEvent &event) override
    {
        if (windowed()) // a click into the editor: outside every menu window
            finish({}, true);
        else
            apply(menus_.click(local_x(event.mousePosition), local_y(event.mousePosition)), true);
        event.consumed = true;
    }
    void onMouseUpEvent(MouseUpEvent &event) override { event.consumed = true; }
    // also with the menus in windows: Windows can send the wheel to the window with the focus, the editor's
    void onMouseWheelEvent(MouseWheelEvent &event) override { wheel_event(event); }
    void onKeyboardEvent(KeyboardEvent &event) override { key_event(event, true); }

    // from the level views (menu `level`'s own coordinates)
    void draw_level(CDrawContext *ctx, const CRect &update, int level)
    {
        if (level < menus_.levels())
            draw_popup_menu(ctx, font_, update, menus_.level(level), 0, 0, dark_);
    }
    void level_move(int level, const CPoint &p)
    {
        if (done_ || level >= menus_.levels())
            return;
        const auto &m = menus_.level(level);
        apply_dirty(menus_.hover(m.x + (int)std::floor(p.x), m.y + (int)std::floor(p.y), now_ms()));
    }
    void level_down(int level, const CPoint &p)
    {
        if (done_ || level >= menus_.levels())
            return;
        const auto &m = menus_.level(level);
        apply(menus_.click(m.x + (int)std::floor(p.x), m.y + (int)std::floor(p.y)), false);
    }
    void wheel_event(MouseWheelEvent &event)
    {
        event.consumed = true;
        if (done_)
            return;
        double rows = 3; // per notch
#if SMTG_OS_MACOS
        if (event.flags & MouseWheelEvent::PreciseDeltas) // a trackpad: 1.0 is 10 px, the list follows the fingers
            rows = 10.0 / vti::PopupMenu::kThemedRow;
#endif
        wheel_ -= event.deltaY * rows;
        const int whole = (int)wheel_;
        wheel_ -= whole;
        if (whole)
            apply_dirty(menus_.wheel(whole));
    }
    void key_event(KeyboardEvent &event, bool own_event)
    {
        if (event.type != EventType::KeyDown || done_)
            return;
        using K = vti::PopupCascade::Key;
        switch (event.virt) {
        case VirtualKey::Escape: apply(menus_.key(K::Escape), own_event); break;
        case VirtualKey::Return:
        case VirtualKey::Enter: apply(menus_.key(K::Return), own_event); break;
        case VirtualKey::Up: apply(menus_.key(K::Up), own_event); break;
        case VirtualKey::Down: apply(menus_.key(K::Down), own_event); break;
        case VirtualKey::Left: apply(menus_.key(K::Left), own_event); break;
        case VirtualKey::Right: apply(menus_.key(K::Right), own_event); break;
        case VirtualKey::Home: apply(menus_.key(K::Home), own_event); break;
        case VirtualKey::End: apply(menus_.key(K::End), own_event); break;
        default: break;
        }
        event.consumed = true; // nothing reaches the editor while the menu is open
    }
    // the host's timer (every 15 ms while this menu is the active one)
    void on_timer()
    {
        if (done_)
            return;
        // what a native menu notices without an event of its own: a press outside the menus and the editor (another
        // window, the desktop) and a switch to another window
        int x = 0, y = 0;
        bool down = false;
        if (vti::popup_pointer(getFrame(), x, y, down)) {
            bool over = false;
            if (auto h = host_.lock())
                for (auto &s : h->slots)
                    over |= s.from != -2 && native(s.at).contains(x, y);
            if (!over)
                menus_.leave(); // an arrow row stops scrolling: no event tells that the pointer left the window
            if (!down)
                armed_ = true; // the press that opened the menu is over
            else if (armed_ && !over && !editor_rect_.contains(x, y)) {
                finish({}, false);
                return;
            }
        }
        apply_dirty(menus_.tick(now_ms()));
        if (focus_ && vti::popup_focus_token(getFrame()) != focus_)
            finish({}, false);
    }

private:
    PopupView(const CRect &area, vti::PopupCascade menus, std::function<void(const std::vector<int> &)> chosen,
              SharedPointer<CFontDesc> font)
        : CView(area), menus_(std::move(menus)), chosen_(std::move(chosen)), font_(std::move(font))
    {
    }
    // the menu font: Windows' own menu font, a sans serif of the same size elsewhere
    static SharedPointer<CFontDesc> popup_font()
    {
#if SMTG_OS_WINDOWS
        return makeOwned<CFontDesc>("Segoe UI", 12);
#elif SMTG_OS_MACOS
        return makeOwned<CFontDesc>("Helvetica Neue", 12);
#else
        return makeOwned<CFontDesc>(kSystemFont->getName(), 12);
#endif
    }

    bool windowed() const { return !host_.expired(); }
    vti::NativeRect native(const vti::PopupMenu::Rect &r) const
    {
        const double s = screen_.scale;
        return {screen_.work.x + (int)std::lround(r.x * s), screen_.work.y + (int)std::lround(r.y * s),
                (int)std::lround(r.w * s), (int)std::lround(r.h * s)};
    }
    // becomes the host's active menu, starts its timer once (it runs until the editor closes) and shows the root
    bool start_windows()
    {
        auto h = host_.lock();
        if (!h)
            return false;
        if (h->active && h->active != this)
            h->active->release_windows();
        h->active = this;
        if (!sync_windows())
            return false;
        if (!h->timer) {
            CFrame *frame = getFrame();
            h->timer = makeOwned<CVSTGUITimer>(
                [frame](CVSTGUITimer *) {
                    auto &all = PopupHost::all();
                    auto it = all.find(frame);
                    if (it != all.end() && it->second->active)
                        it->second->active->on_timer();
                },
                15);
        }
        return true;
    }
    // a window for each open menu, from the host's pool: kept while its menu stays (moved when it moved), given the
    // new menu when another submenu took its place (and then all below it); the rest hidden. false when the root
    // menu has no window.
    bool sync_windows()
    {
        auto h = host_.lock();
        if (!h)
            return false;
#if SMTG_OS_LINUX
        keep_runloop();
        X11::FrameConfig cfg;
        if (auto lf = getPlatformFactory().asLinuxFactory())
            cfg.runLoop = lf->getRunLoop();
        IPlatformFrameConfig *config = &cfg;
#else
        IPlatformFrameConfig *config = nullptr;
#endif
        bool anew = false;
        for (int l = 0; l < menus_.levels(); l++) {
            const auto b = menus_.level(l).bounds();
            const int from = menus_.from(l);
            if (l >= (int)h->slots.size()) {
                PopupHost::Slot s;
                s.view = new PopupLevelView();
                s.win = vti::PopupWindow::create(getFrame(), native(b), b.w, b.h, screen_.scale, s.view, config);
                if (!s.win)
                    return l > 0; // deeper menus without a window stay invisible; the root falls back
                h->slots.push_back(std::move(s));
            }
            auto &s = h->slots[l];
            if (!anew && s.from == from && s.at.w == b.w && s.at.h == b.h) {
                if (s.at.x != b.x || s.at.y != b.y) {
                    s.win->move(native(b));
                    s.at = b;
                }
                continue;
            }
            anew = true;
            s.view->attach(this, l);
            fit(s, b);
            s.from = from;
            s.win->show();
        }
        for (int l = menus_.levels(); l < (int)h->slots.size(); l++)
            hide(h->slots[l]);
        return true;
    }
    // the slot's window and frame to the menu's place and size, all of it repainted
    void fit(PopupHost::Slot &s, const vti::PopupMenu::Rect &b)
    {
        CFrame *f = s.win->frame();
        s.win->move(native(b));
        if (f->getZoom() != screen_.scale)
            f->setZoom(screen_.scale);
        f->setSize(std::lround(b.w * screen_.scale), std::lround(b.h * screen_.scale));
        s.view->setViewSize(CRect(0, 0, b.w, b.h));
        s.view->setMouseableArea(CRect(0, 0, b.w, b.h));
        s.view->invalid();
        s.at = b;
    }
    static void hide(PopupHost::Slot &s)
    {
        if (s.from == -2)
            return;
        s.win->hide();
        s.view->attach(nullptr, 0);
        s.from = -2;
    }
    // hides this menu's windows and gives them back to the pool (nothing is destroyed)
    void release_windows()
    {
        auto h = host_.lock();
        if (!h || h->active != this)
            return;
        for (auto &s : h->slots)
            hide(s);
        h->active = nullptr;
    }

    // the view lies over the whole editor, but only the menus need repainting: adding and removing the view call
    // invalid(), and a full-size area would repaint the whole editor below (slow on the Mac, E194)
    void invalid() override
    {
        setDirty(false);
        if (!windowed())
            for (int l = 0; l < menus_.levels(); l++)
                repaint(menus_.level(l).bounds());
    }
    void repaint(const vti::PopupMenu::Rect &r)
    {
        if (!windowed()) {
            const CRect &v = getViewSize();
            invalidRect(CRect(v.left + r.x, v.top + r.y, v.left + r.x + r.w, v.top + r.y + r.h));
            return;
        }
        auto h = host_.lock();
        if (!h)
            return;
        for (auto &s : h->slots) { // the part inside each menu window, in its coordinates
            if (s.from == -2)
                continue;
            const int x0 = std::max(r.x, s.at.x), y0 = std::max(r.y, s.at.y);
            const int x1 = std::min(r.x + r.w, s.at.x + s.at.w), y1 = std::min(r.y + r.h, s.at.y + s.at.h);
            if (x0 < x1 && y0 < y1)
                s.view->invalidRect(CRect(x0 - s.at.x, y0 - s.at.y, x1 - s.at.x, y1 - s.at.y));
        }
    }
    void apply_dirty(const std::vector<vti::PopupMenu::Rect> &dirty)
    {
        if (dirty.empty())
            return;
        if (windowed())
            sync_windows();
        for (auto &r : dirty)
            repaint(r);
    }
    int local_x(const CPoint &p) const { return (int)std::floor(p.x - getViewSize().left); }
    int local_y(const CPoint &p) const { return (int)std::floor(p.y - getViewSize().top); }
    // `own_event`: called while the editor frame handles an event addressed to this view
    void apply(const vti::PopupCascade::Result &res, bool own_event)
    {
        apply_dirty(res.dirty);
        if (res.kind != vti::PopupCascade::Result::None)
            finish(res.kind == vti::PopupCascade::Result::Chosen ? res.path : std::vector<int>{}, own_event);
    }
    // closes the menu: its windows go back to the pool at once, the frame removes this view when the session ends
    // (after the current event when the view is handling one of its own); empty = no choice
    void finish(const std::vector<int> &path, bool own_event)
    {
        if (done_)
            return;
        done_ = true;
        release_windows();
        auto chosen = chosen_; // this view may be gone below
        CFrame *frame = getFrame();
        if (frame && in_session_) {
            ModalViewSessionID id = session_;
            if (own_event) {
                SharedPointer<CFrame> f(frame);
                after_event(frame, [f, id]() { f->endModalViewSession(id); });
            } else
                frame->endModalViewSession(id); // from a menu window or the timer: not inside this view
        }
        if (!path.empty() && chosen)
            chosen(path);
    }

    vti::PopupCascade menus_;
    std::function<void(const std::vector<int> &)> chosen_;
    SharedPointer<CFontDesc> font_;
    ModalViewSessionID session_ = 0;
    double wheel_ = 0; // the wheel's part of a row not scrolled yet
    bool in_session_ = false, done_ = false, armed_ = false;
    bool dark_ = false; // drawn in the Modern skin's palette
    std::weak_ptr<PopupHost> host_; // set: the menus are windows of their own
    vti::PopupScreen screen_;
    vti::NativeRect editor_rect_;
    uintptr_t focus_ = 0;
};

void PopupLevelView::drawRect(CDrawContext *ctx, const CRect &update)
{
    if (owner_)
        owner_->draw_level(ctx, update, level_);
    setDirty(false);
}
void PopupLevelView::onMouseMoveEvent(MouseMoveEvent &event)
{
    if (owner_)
        owner_->level_move(level_, event.mousePosition);
    event.consumed = true;
}
void PopupLevelView::onMouseDownEvent(MouseDownEvent &event)
{
    if (owner_)
        owner_->level_down(level_, event.mousePosition);
}
void PopupLevelView::onKeyboardEvent(KeyboardEvent &event)
{
    if (owner_)
        owner_->key_event(event, false);
}
void PopupLevelView::onMouseWheelEvent(MouseWheelEvent &event)
{
    if (owner_)
        owner_->wheel_event(event);
    event.consumed = true;
}

// files dragged in from the desktop (Explorer, Finder, a file manager): VSTGUI hands them to the view under the
// cursor; the canvas decides what they mean (the browser's own drags never get here, they are mouse tracking)
class FileDropTarget : public IDropTarget, public NonAtomicReferenceCounted {
public:
    std::function<DragOperation(DragEventData)> move;
    std::function<void()> leave;
    std::function<bool(DragEventData)> drop;
    DragOperation onDragEnter(DragEventData d) override { return move(d); }
    DragOperation onDragMove(DragEventData d) override { return move(d); }
    void onDragLeave(DragEventData) override { leave(); }
    bool onDrop(DragEventData d) override { return drop(d); }
};

// the instance's picture set, made at its first editor (UI thread)
static std::shared_ptr<SkinPictures> pictures_of(VirusPlugin *plugin)
{
    if (!plugin->skin_pictures)
        plugin->skin_pictures = std::make_shared<SkinPictures>();
    return plugin->skin_pictures;
}

class EditorCanvasView : public CView, public IControlListener, public TextEditListenerAdapter, public IKeyboardHook,
                        public IMouseObserver {
public:
    // `options`: with the Options window open (the view that replaces one whose window changed the skin)
    EditorCanvasView(VirusPlugin *plugin, const CRect &r, VirusEditor *editor, bool options = false)
        : CView(r), plugin_(plugin), editor_(editor), renderer_(plugin->layout(), plugin->conditions(), plugin->device(), plugin->editor_device()),
          picture_(plugin->layout(), plugin->conditions(), plugin->device(), plugin->editor_device()),
          canvas_(plugin->files(), pictures_of(plugin))
    {
        canvas_.modern = plugin->modern_skin();
        if (canvas_.modern) {
            vector_ = std::make_unique<vti::ModernVector>(plugin->layout(), plugin->conditions(), renderer_);
            canvas_.vector = vector_.get();
#if SMTG_OS_LINUX
            vector_->window_copy = [this](CBitmap *b) { return server_bitmap(getFrame(), b); };
#endif
            // what vtirender draws without values (the parameters' defaults: the Easy page), so it is the same
            // picture whatever the Virus holds; live, so sharp at every size
            picture_.graph = EditorRenderer::modern_graph();
            picture_.osc_waves = plugin_->osc_waves();
            picture_.values = [this](const std::string &path, int) { return plugin_->conditions().default_value(path); };
            vector_->editor_picture = [this](CDrawContext *ctx, const CGraphicsTransform &tm, double w, double h) {
                if (in_picture_) // the defaults never show the diagnostics page; a guard in case they did
                    return;
                in_picture_ = true;
                CRect box(0, 0, w, h);
                tm.transform(box);
                ConcatClip clip(*ctx, box);
                const double s = w / plugin_->layout().width;
                CDrawContext::Transform t(*ctx, tm * CGraphicsTransform().scale(s, s));
                CDrawContext *was = canvas_.ctx;
                canvas_.ctx = ctx;
                picture_.render(canvas_);
                canvas_.ctx = was;
                in_picture_ = false;
            };
        }
        if (canvas_.modern)
            renderer_.graph = EditorRenderer::modern_graph();
        renderer_.values = [this](const std::string &path, int part) { return plugin_->ui_value(path, part); };
        renderer_.patch_name = [this](int part) { return plugin_->patch_name(part); };
        renderer_.bank_patch = [this](int bank, int prog) { return plugin_->bank_patch(bank, prog); };
        renderer_.live_text = [this](const std::string &p) { return plugin_->live_text(p); };
        renderer_.remote_name = [this](int t) { return plugin_->remote_name(t); };
        renderer_.proxy_target = [this](const std::string &p, int part) { return plugin_->softknob_target(p, part); };
        renderer_.meter = [this](int ch) { return plugin_->meter(ch); };
        renderer_.osc_waves = plugin_->osc_waves();
        if (options)
            open_options();
        // device changes (knobs on the Virus, automation) repaint the view
        timer_ = makeOwned<CVSTGUITimer>([this](CVSTGUITimer *t) {
            if (retire(t, retired_tick_))
                return;
#if SMTG_OS_LINUX // only where a host was seen to hold the moves back (Bitwig, E656): no query per tick elsewhere
            poll_hover();
#endif
            if (rescale_pending_ && !editor_->resize_settling()) { // the resize has ended: the static layers at the new scale
                rescale_pending_ = false;
                invalid();
            }
            if (!remove_later_.empty()) // text edits that ended outside event handling (remove_edit)
                if (auto *f = getFrame()) {
                    for (auto *te : remove_later_)
                        if (f->isChild(te)) // compares the pointer, never touches a removed view
                            f->removeView(te);
                    remove_later_.clear();
                }
#if SMTG_OS_LINUX
            keep_runloop(); // a new instance's setHostContext may have replaced it (E183)
#endif
            if (knob_wheel_.rested(now_ms()))
                end_wheel();
            plugin_->diag_report();
            plugin_->check_ram_files(); // a Control Center restore wrote a RAM bank's cache file (R11-2)
            tick_info();
            tick_tips();
            tick_alert();
            tick_school();
            if (!plugin_->gesture_timer_running()) // the plug-in's own timer does it; this only without a run loop
                plugin_->tick_timer(); // knob moves on the Virus -> host edits (E304), the latency check (#37)
            if (int kb, kp; key_load_.due(now_ms(), kb, kp)) // Up/Down in the browser stopped
                plugin_->load_patch_remembered(kb, kp, plugin_->ui_value(plugin_->layout().frame_parameter, -1));
            drop_switched_selections();
            if (plugin_->ui_changed() && !partial_) { // during a drag the drag repaints its own area
                plugin_->diag.dirty_ticks++;
                plugin_->lcd_changed();
                plugin_->values_changed();
                plugin_->take_changed();
                invalid();
            } else if (!partial_ && plugin_->values_changed()) {
                // automation / Virus panel: repaint the elements that read the changed values in the last full
                // repaint (deps_), and everything when a value decides what is shown (conditions, the panel part)
                bool overflow = false, full = deps_.rects.empty() || env_no_partial();
                auto changed = plugin_->take_changed(&overflow);
                for (auto &p : changed)
                    if (deps_.cond.count(p) || p == plugin_->layout().frame_parameter)
                        full = true;
                if (full || overflow) {
                    plugin_->diag.dirty_ticks++;
                    invalid();
                } else {
                    for (auto &p : changed) {
                        auto it = deps_.rects.find(p);
                        if (it != deps_.rects.end())
                            for (auto &rc : it->second)
                                mark(CRect(rc[0] - 2, rc[1] - 2, rc[0] + rc[2] + 2, rc[1] + rc[3] + 2));
                    }
                    if (plugin_->lcd_changed())
                        mark(lcd_rect());
                }
            } else if (plugin_->lcd_changed() && !partial_)
                mark(lcd_rect()); // the LCD only
            else if (!plugin_->meters_pending())
                preload_step();
            // the MIDI activity meters every tick, also while automation changes values each tick (they were the
            // last branch above and froze while a host automated a parameter - user, W block)
            if (int changed = plugin_->tick_meters(2)) { // the original: -1 per ~25 ms idle tick; 2 per 50 ms
                // repaint only the changed meters, merged into one area (a repaint per meter made hosts sluggish)
                if (meter_rects_.empty()) // the part meters: TI VU sliders or the Snow's MIDI Indicators (E509)
                    meter_rects_ = renderer_.meter_rects();
                CRect area; // part n listens on channel n (the plug-in's fixed multi)
                for (auto &m : meter_rects_)
                    if (m[0] >= 0 && m[0] < 16 && (changed & (1 << m[0]))) {
                        const CRect rc(m[1], m[2], m[1] + m[3], m[2] + m[4]);
                        if (area.isEmpty())
                            area = rc;
                        else
                            area.unite(rc);
                    }
                if (!area.isEmpty())
                    mark(area);
            }
        }, 50);
        // paced redraws (framepace.h, #37 E607): the areas waiting for the next frame go out once the pacer allows
        frame_timer_ = makeOwned<CVSTGUITimer>([this](CVSTGUITimer *t) {
            if (!retire(t, retired_frame_))
                flush_dirty();
        }, 16);
    }

    // Bitwig Studio 6.1 on Linux delivers one mouse move after the pointer came into the plug-in's window and then
    // none (user 2026-12-13: the help mode showed one note and followed no further; REAPER delivers them all). The
    // timer asks the system where the pointer is and hovers there when no event told (hoverpoll.h). One pointer
    // query per tick on the UI thread; nothing more while the pointer rests or is outside, none during a drag.
    vti::HoverPoll hover_poll_;
    void poll_hover()
    {
        // VTI_NATIVE_NO_HOVER_POLL: the poll off, to see in Bitwig whether the motion patch alone is enough (E656)
        static const bool off = getenv("VTI_NATIVE_NO_HOVER_POLL") != nullptr;
        CFrame *f = getFrame();
        CPoint p;
        if (off || !f || drag_.element || !f->getCurrentMouseLocation(p))
            return;
        // the system answers in window pixels; mouse events come through the frame's zoom, so this must too (at
        // 200 % the hover jumped to the control at twice the pointer's place once the mouse rested)
        f->getTransform().inverse().transform(p);
        p.offset(-getViewSize().left, -getViewSize().top);
        if (hover_poll_.moved(p.x, p.y, getViewSize().getWidth(), getViewSize().getHeight()))
            hover_at(p);
    }

    // idle ticks: decode the skin's bitmaps ahead of use (Linux: and upload them as pixmaps), so the first visit of a
    // page does not load its bitmaps while drawing
    void preload_step()
    {
        if (canvas_.vector) // the Modern skin draws live: no bitmaps to decode
            return;
        if (preload_pos_ == 0 && preload_.empty()) {
            std::set<std::string> names;
            std::function<void(const Element &)> walk = [&](const Element &e) {
                for (auto &kv : e.attr)
                    if (kv.second.size() > 4) {
                        if (vti::ascii_lower(kv.second.substr(kv.second.size() - 4)) == ".png")
                            names.insert(kv.second);
                    }
                for (auto &c : e.children)
                    walk(c);
            };
            for (auto &e : plugin_->layout().elements)
                walk(e);
            preload_.assign(names.begin(), names.end());
            if (preload_.empty())
                preload_pos_ = 1; // nothing to do
        }
        if (!getFrame() || preload_pos_ >= preload_.size())
            return;
        canvas_.frame = getFrame();
        for (int i = 0; i < 6 && preload_pos_ < preload_.size(); i++)
            canvas_.image(preload_[preload_pos_++]);
    }

    // the areas that show `param`: its own controls, plus every element that read it in the last full repaint (the
    // envelope display is bound to Attack but also draws Decay, Sustain, Slope and Release)
    std::vector<std::array<int, 4>> shown_rects(const std::string &param)
    {
        auto v = renderer_.param_rects(param);
        auto it = deps_.rects.find(param);
        if (it != deps_.rects.end())
            v.insert(v.end(), it->second.begin(), it->second.end());
        return v;
    }

    void draw(CDrawContext *ctx) override { drawRect(ctx, getViewSize()); }

    // Esc leaves the help mode (a frame hook: the view has no keyboard focus)
    bool attached(CView *parent) override
    {
        bool ok = CView::attached(parent);
        if (auto *f = getFrame()) {
            f->registerKeyboardHook(this);
            f->registerMouseObserver(this); // hover (LCD, help mode): views get moves only while a button is down
        }
        tips_seen_ = plugin_->tips_seen();
        return ok;
    }
    bool removed(CView *parent) override
    {
        end_wheel(); // the timer stops with the view (a skin switch)
        school_note_off();
        school_step_changed(); // the timer stops with the view: "before" must not stay on the part (review)
        school_window_hide(); // the window stays hidden (a skin switch drops the lesson, see school_); it goes at close
        if (auto *f = getFrame()) {
            f->unregisterKeyboardHook(this);
            f->unregisterMouseObserver(this);
        }
        return CView::removed(parent);
    }
    // IMouseObserver: every mouse event of the frame (frame coordinates, before its zoom transform)
    void onMouseEntered(CView *, CFrame *) override {}
    void onMouseExited(CView *, CFrame *) override {}
    void onMouseEvent(MouseEvent &event, CFrame *frame) override
    {
        if (event.type != EventType::MouseMove || event.buttonState.isLeft())
            return;
        (void)frame;
        CPoint p = static_cast<MousePositionEvent &>(event).mousePosition; // already through the frame's zoom
        p.offset(-getViewSize().left, -getViewSize().top);
        hover_poll_.seen(p.x, p.y);
        hover_at(p);
    }
    // what follows the mouse without a click: the options window's rows, the display's hover, the help mode's note
    void hover_at(const CPoint &p)
    {
        if (options_) { // the window's rows only: nothing beneath it follows the mouse
            settings_hover(p);
            return;
        }
        if (school_ && !school_float_ && school_box().window.has((int)p.x, (int)p.y))
            return; // the controls under Sound School's window are hidden: their names stay off the display
        lcd_hover(p);
        if (!help_)
            return;
        if (env_debug())
            vti::errf("help hover %.0f,%.0f\n", p.x, p.y);
        help_hover(p);
    }
    bool escape() // closes the topmost of our windows; false: none is open
    {
        if (info_ != vti::InfoStart::None)
            close_info(false); // as OK
        else if (alert_)
            close_alert();
        else if (options_)
            close_options();
        else if (tips_)
            close_tips();
        else if (help_)
            set_help(false);
        else if (school_)
            school_leave(true);
        else
            return false;
        return true;
    }
    void onKeyboardEvent(KeyboardEvent &event, CFrame *frame) override
    {
        if (event.type == EventType::KeyDown && event.virt == VirtualKey::Escape && escape()) {
            event.consumed = true;
            return;
        }
        if (browser_key(event, frame))
            return;
        // Ctrl+Z / Ctrl+Shift+Z / Ctrl+Y (Cmd on macOS: VSTGUI's Control) undo and redo editor edits - while the
        // editor has the keyboard (a host may keep these keys) and no text field is being edited (it has its own)
        if (event.type != EventType::KeyDown || !event.modifiers.has(ModifierKey::Control) ||
            event.modifiers.has(ModifierKey::Alt) || (frame && dynamic_cast<CTextEdit *>(frame->getFocusView())))
            return;
        if (event.isRepeat) { // a held key: one step per press (a group step can be ~100 parameter messages)
            event.consumed = true;
            return;
        }
        const char32_t c = event.character;
        const bool z = c == 'z' || c == 'Z' || c == 0x1A, y = c == 'y' || c == 'Y' || c == 0x19;
        if (z && !event.modifiers.has(ModifierKey::Shift))
            plugin_->undo_edit();
        else if ((z && event.modifiers.has(ModifierKey::Shift)) || y)
            plugin_->redo_edit();
        else
            return;
        invalid();
        event.consumed = true;
    }

    // Up/Down/Left/Right in the browser list that has the focus (#23, our own addition: the original has none): the
    // next or previous patch (Left/Right: the same row in the next or previous column), selected at once and loaded
    // into the current part like a double-click once the steps stop (BrowserKeyLoad: a held key runs through the
    // list, the Virus gets only the patch it stops on)
    static int browser_key_delta(VirtualKey k)
    {
        return k == VirtualKey::Down    ? 1
               : k == VirtualKey::Up    ? -1
               : k == VirtualKey::Right ? vti::BROWSER_ROWS
               : k == VirtualKey::Left  ? -vti::BROWSER_ROWS
                                        : 0;
    }
    bool browser_key(KeyboardEvent &event, CFrame *frame)
    {
        const int pane = renderer_.focused_pane;
        const int delta = browser_key_delta(event.virt);
        if (event.type != EventType::KeyDown || pane < 0 || delta == 0 ||
            event.modifiers.has(ModifierKey::Control) || event.modifiers.has(ModifierKey::Alt) ||
            event.modifiers.has(ModifierKey::Shift) || (frame && dynamic_cast<CTextEdit *>(frame->getFocusView())))
            return false;
        event.consumed = true;
        auto param = pane_param_.find(pane);
        if (param == pane_param_.end())
            return true;
        const int bank = plugin_->ui_value(param->second, -1);
        const int prog = browser_sel_.at(pane, bank).step(delta, [this, bank](int p) {
            return !plugin_->bank_patch(bank, p).empty();
        });
        if (prog >= 0) {
            show_selection(pane, bank);
            key_load_.step(bank, prog, now_ms());
            invalid();
        }
        return true;
    }

    void drawRect(CDrawContext *ctx, const CRect &update) override
    {
        renderer_.part = plugin_->ui_value(plugin_->layout().frame_parameter, -1);
        canvas_.ctx = ctx;
        CRect r(update);
        r.offset(-getViewSize().left, -getViewSize().top);
        renderer_.clip_x0 = (int)std::floor(r.left), renderer_.clip_y0 = (int)std::floor(r.top);
        renderer_.clip_x1 = (int)std::ceil(r.right), renderer_.clip_y1 = (int)std::ceil(r.bottom);
        auto t0 = std::chrono::steady_clock::now();
        // device pixels per editor pixel: the static layer is drawn at it, the 1x pictures scaled by the system
        const CGraphicsTransform &tm = ctx->getCurrentTransform();
        double scale = ctx->getScaleFactor() * (tm.m11 == tm.m22 && tm.m12 == 0 && tm.m21 == 0 ? tm.m11 : 1.0);
        if (scale < 1.01)
            scale = 1;
        // while the user drags the window's edge the size changes with every step: keep the static layers of the
        // last settled scale (drawn stretched) and rebuild them once the drag has ended (the view's timer)
        if (scale != scale_ && editor_->resize_settling())
            rescale_pending_ = true, scale = scale_;
        if (vector_) // the Modern skin's kept pictures: none made for the sizes passed through while resizing
            vector_->keep = !rescale_pending_ && !env_no_keep(), vector_->timing = env_drawtime();
        if (scale != scale_) { // the static layers are kept at device resolution
            scale_ = scale;
            statics_.clear();
        }
        // the static layer (backgrounds, panels, labels) lives in an offscreen bitmap, rebuilt only when the
        // visible structure changes (page, oscillator mode, ...); every repaint copies it and draws the controls
        // the structure can only change with full repaints (page switch, menus, state); partial ones (knob drags,
        // meters, LCD) reuse the cache without walking the conditions
        bool full_update = r.getWidth() >= getViewSize().getWidth() - 1 && r.getHeight() >= getViewSize().getHeight() - 1;
        std::vector<const Element *> sig;
        if (statics_.empty() || full_update)
            sig = renderer_.static_signature();
        bool rebuild = false;
        if (statics_.empty() || (full_update && sig != statics_.front().key)) {
            // the last pages' static layers stay cached: switching back is a copy instead of a rebuild
            auto hit = std::find_if(statics_.begin(), statics_.end(), [&](const StaticLayer &l) { return l.key == sig; });
            if (hit != statics_.end())
                statics_.splice(statics_.begin(), statics_, hit);
            else
                rebuild = true;
        }
        if (rebuild) {
            CRect full = getViewSize();
            // at device resolution: the offscreen has scale x the pixels and draws through a scale transform (the
            // Cairo bitmap context ignores a bitmap's scale factor, Core Graphics applies it - so set it afterwards)
            const CPoint px(std::ceil(full.getWidth() * scale), std::ceil(full.getHeight() * scale));
            if (auto off = COffscreenContext::create(px)) {
                off->beginDraw();
                canvas_.ctx = off;
                canvas_.frame = nullptr; // CPU images into the CPU offscreen
                int c0 = renderer_.clip_x0, c1 = renderer_.clip_y0, c2 = renderer_.clip_x1, c3 = renderer_.clip_y1;
                renderer_.clip_x0 = renderer_.clip_y0 = -100000;
                renderer_.clip_x1 = renderer_.clip_y1 = 100000;
                renderer_.layer = 1;
                {
                    CDrawContext::Transform tr(*off, CGraphicsTransform().scale(scale, scale));
                    renderer_.render(canvas_);
                }
                renderer_.clip_x0 = c0, renderer_.clip_y0 = c1, renderer_.clip_x1 = c2, renderer_.clip_y1 = c3;
                off->endDraw();
                SharedPointer<CBitmap> bg = off->getBitmap();
                if (scale != 1)
                    bg->getPlatformBitmap()->setScaleFactor(scale);
#if SMTG_OS_LINUX
                if (auto sb = server_bitmap(getFrame(), bg))
                    bg = sb; // the cache as an X pixmap too
#endif
                statics_.push_front({sig, bg});
                while (statics_.size() > (scale > 1.5 ? 3u : 8u)) // ~1.9 MB each at 1x, scale^2 x that
                    statics_.pop_back();
                canvas_.ctx = ctx;
                if (env_drawtime())
                    vti::errf("static layer rebuilt\n");
            }
        }
        canvas_.frame = getFrame(); // into the window: server-side bitmaps (Linux)
        // small areas: drawing their few elements directly is cheaper on X11 - but not under the Options window's
        // dim layer, which would darken what such a repaint leaves of the old picture once more
        // The Modern skin always copies: its statics are drawings, a page's background hundreds of shapes (E658)
        if (!statics_.empty() && (full_update || options_ || canvas_.modern)) {
            CRect dst(update);
            statics_.front().bg->draw(ctx, dst, CPoint(dst.left - getViewSize().left, dst.top - getViewSize().top));
            renderer_.layer = 2;
        } else
            renderer_.layer = 0;
        if (full_update) { // record what the controls read, for partial repaints of value changes
            deps_.cond.clear();
            deps_.rects.clear();
            renderer_.deps = &deps_;
        }
        const auto t1 = std::chrono::steady_clock::now(); // (VTI_NATIVE_DRAWTIME: layers | controls | the rest)
        renderer_.render(canvas_);
        const auto t2 = std::chrono::steady_clock::now();
        renderer_.deps = nullptr;
        // the sync page's notes, only while that page shows (since round 0.8.27 only when banks are really fetched;
        // a bank check paused for playing drew them over the EASY page - user, W block)
        const bool sync_page = plugin_->ui_value("VirusControl/InitialSyncProgress", -1) < 127;
        // under the page's bar: the original's place, the Modern skin's bar in the window's middle (modernlayout.h)
        const int sync_x = canvas_.modern ? vti::SYNC_X : 480, sync_dy = canvas_.modern ? vti::SYNC_NOTE_DY : 0;
        if (int eta = plugin_->sync_eta(); sync_page && eta >= 60) { // a first sync: tell how long, not "a couple of seconds"
            char t[64];
            snprintf(t, sizeof t, "READING THE VIRUS' BANKS: ABOUT %d MIN LEFT", (eta + 59) / 60);
            renderer_.status_text(canvas_, "FNT_LCD_5x7_Rot.png", t, sync_x, 290 + sync_dy, 381, 12);
        }
        // the patch just fetched, as the Virus display shows its entry (user 2026-11-11); the LCD is hidden here
        if (sync_page)
            if (const std::string item = plugin_->sync_item(); !item.empty())
                renderer_.status_text(canvas_, "FNT_LCD_5x7_Rot.png", item, sync_x, 304 + sync_dy, 381, 12);
        // "No Virus TI can be found": name another installed Virus driver under the page's text (our own, E366)
        if (plugin_->ui_value("SystemStatus/Error", -1) == 3) {
            const auto &lines = plugin_->other_driver_lines();
            // the page's container is at 520/62, its last line at 250; the Modern skin spaces the page's lines
            // for its larger text (modernlayout.h), ours follow
            const int y = canvas_.modern ? vti::DIAG_NOTE_Y : 332, pitch = canvas_.modern ? vti::LINE_PITCH : 10;
            for (size_t i = 0; i < lines.size(); i++)
                renderer_.status_text(canvas_, "FNT_LCD_5x7_Rot.png", lines[i], canvas_.modern ? vti::DIAG_X + 9 : 529,
                                      y + pitch * (int)i, 351, 12);
        }
        if (r.right > plugin_->layout().width - vti::kGripSize && r.bottom > plugin_->layout().height - vti::kGripSize)
            draw_grip(ctx);
        if (help_)
            draw_help(ctx);
        if (school_) { // the step's controls framed in the editor; the panel here only without a window of its own
            draw_school_frames(ctx);
            if (!school_float_)
                draw_school_panel(ctx);
        }
        if (options_)
            draw_settings(ctx);
        if (tips_)
            draw_tips(ctx);
        if (info_ != vti::InfoStart::None) // the log notice is shown once: no "Don't show again"
            draw_info(info_page_, info_ != vti::InfoStart::LogNotice);
        if (alert_) // over everything: the Virus' audio froze (E493)
            draw_info(alert_page_, false);
        {
            long us = (long)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
            plugin_->diag.draw_us += us;
            for (long m = plugin_->diag.draw_max_us.load(); us > m && !plugin_->diag.draw_max_us.compare_exchange_weak(m, us);) {
            }
            const int64_t end = now_us();
            pacer_.drawn(end - us, end); // the next frame waits for twice this frame's cost
            (r.getWidth() >= getViewSize().getWidth() - 1 ? plugin_->diag.full_draws : plugin_->diag.part_draws)++;
        }
        if (env_drawtime())
            vti::errf("editor draw %dx%d: %.2f ms (%.2f | %.2f)\n", (int)r.getWidth(), (int)r.getHeight(),
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(),
                    std::chrono::duration<double, std::milli>(t1 - t0).count(),
                    std::chrono::duration<double, std::milli>(t2 - t1).count());
        if (env_debug()) {
            int ok = 0, missing = 0;
            for (auto &b : canvas_.pictures().bitmaps)
                (b.second ? ok : missing)++;
            vti::errf("editor draw: %d bitmaps, %d missing\n", ok, missing);
        }
        setDirty(false);
    }

    void onMouseDownEvent(MouseDownEvent &event) override
    {
        end_wheel(); // before a drag begins its own gesture: the wheel's rest would end that one
        if (info_ != vti::InfoStart::None) { // only its buttons act, as on the original's Info page
            const int mx = (int)event.mousePosition.x, my = (int)event.mousePosition.y;
            if (info_scroll_.active() && info_track_.contains(mx, my)) { // the scrollbar of a long page (InfoScroll)
                double ty, th;
                info_scroll_.thumb(ty, th);
                const double at = my - info_track_.y;
                if (at >= ty && at < ty + th)
                    info_grab_ = at - ty; // drag the thumb
                else
                    info_scroll_.click_track(at);
                invalid();
            } else if (vti::kInfoOk.contains(mx, my))
                close_info(false);
            else if (info_ != vti::InfoStart::LogNotice && vti::kInfoDontShow.contains(mx, my))
                close_info(true);
            event.consumed = true;
            return;
        }
        if (alert_) { // any click closes the alert page and does nothing else
            close_alert();
            event.consumed = true;
            return;
        }
        if (tips_) { // any click closes the setup page and does nothing else
            close_tips();
            event.consumed = true;
            return;
        }
        if (options_) { // the Options window: its dropdowns and its close button act, nothing beneath it
            const int mx = (int)event.mousePosition.x, my = (int)event.mousePosition.y;
            if (vti::options_closes(settings_page_, mx, my)) // the button, or a click beside the window
                close_options();
            else if (event.buttonState.isLeft() && vti::settings_hit(settings_page_, mx, my).on_box)
                settings_click(event.mousePosition);
            event.consumed = true;
            return;
        }
        if (school_ && !school_float_) { // its window takes the clicks on it; beside it the editor works as usual
            const vti::SchoolHit sh =
                vti::school_hit(school_box(), (int)event.mousePosition.x, (int)event.mousePosition.y);
            if (sh.what != vti::SchoolHit::Outside) {
                if (event.buttonState.isLeft())
                    school_click(sh, event.mousePosition);
                event.consumed = true;
                return;
            }
        }
        if (event.buttonState.isLeft() && vti::in_resize_grip(event.mousePosition.x, event.mousePosition.y,
                                                              plugin_->layout().width, plugin_->layout().height)) {
            grip_ = true; // the resize grip (#37): the window's corner follows the mouse until the release
            editor_->grip_start(event.mousePosition.x, event.mousePosition.y);
            if (auto *f = getFrame())
                f->setCursor(kCursorNWSESize);
            event.consumed = true;
            return;
        }
        Hit h = renderer_.hit_test((int)event.mousePosition.x, (int)event.mousePosition.y);
        // a handle of a filter / envelope display wins over the control drawn above it (the cutoff knob, #19)
        if (Hit g = renderer_.graph_hit_test((int)event.mousePosition.x, (int)event.mousePosition.y); g.element && !help_)
            h = g;
        if (env_debug())
            vti::errf("mouse down %.0f,%.0f -> %s %s\n", event.mousePosition.x, event.mousePosition.y,
                    h.element ? h.element->type.c_str() : "-", h.element ? h.element->get("Parameter").c_str() : "");
        // the browser list clicked last has the focus: its selection filled, the other's framed; any other click takes
        // the focus away, like the original's focus view (E318)
        const int focus = h.element && h.element->type == "PatchBrowser"
                              ? EditorRenderer::browser_pane(h.element->get("Parameter")) : -1;
        if (focus != renderer_.focused_pane) {
            renderer_.focused_pane = focus;
            invalid();
        }
        // right button: a menu under the point takes it, even under another control (the wavetable menu inside the
        // oscillator ring); knobs and buttons ignore it like in the original (VSTGUI: left button only)
        if (event.buttonState.isRight() && !help_) {
            Hit m = renderer_.menu_hit_test((int)event.mousePosition.x, (int)event.mousePosition.y);
            if (m.element && renderer_.param_active(m.element->get("Parameter"), m.part)) {
                open_menu(m);
                event.consumed = true;
                return;
            }
        }
        // right-click on a section header or on the padlock next to "?" (shown while a part has locks): the
        // original's lock menus (0x1800684d0, E378); the padlock is a disabled control, so it needs its own hit test
        if (event.buttonState.isRight() && !help_) {
            Hit l = h;
            if (!l.element || l.element->get("Parameter").rfind("Locks/", 0) != 0)
                l = renderer_.hit_test((int)event.mousePosition.x, (int)event.mousePosition.y, true);
            const std::string lp = l.element ? l.element->get("Parameter") : std::string();
            if (lp.rfind("Locks/", 0) == 0 || (lp == kGlobalLock && plugin_->any_part_locked())) {
                lock_menu(l, event.mousePosition);
                event.consumed = true;
                return;
            }
        }
        // right-click on the user pattern: the original's pattern menu (0x1800684d0, E371) - shift, randomize, reset,
        // fill up for the steps up to the pattern length
        if (event.buttonState.isRight() && !help_ && h.element &&
            h.element->get("Parameter").rfind("Arpeggiator User Pattern/", 0) == 0) {
            std::vector<vti::PopupItem> items;
            for (int a = 0; a < VirusPlugin::ARP_ACTION_COUNT; a++)
                items.push_back({VirusPlugin::arp_action_name(a), true});
            const int part = h.part;
            show_list(std::move(items), -1, 0, event.mousePosition, [this, part](int a) {
                plugin_->arp_action(part, a);
                invalid();
            });
            event.consumed = true;
            return;
        }
        // right-click on a browser entry: the original's browser menu (E294 (4))
        if (event.buttonState.isRight() && !help_ && h.element && h.element->type == "PatchBrowser") {
            browser_menu(h, event.mousePosition);
            event.consumed = true;
            return;
        }
        // right-click where there is no control: Undo/Redo, Panic and the editor's size (the original has no such
        // menu, editormenus.h)
        if (event.buttonState.isRight() && (!h.element || h.element->get("Parameter").empty())) {
            edit_menu(event.mousePosition);
            event.consumed = true;
            return;
        }
        // "?" (the original's help menu of manuals): our "?" menu (editormenus.h), its first entry our help mode; in
        // help mode a click pins a control's note and changes nothing - only the page/part/envelope selectors still
        // work, so every page can be read - and "?" ends it
        if (h.element && h.element->get("Parameter") == "VirusControl/Help Menu") {
            if (help_)
                set_help(false);
            else
                help_menu(event.mousePosition);
            event.consumed = true;
            return;
        }
        if (help_ && !(h.element && help_navigates(h.element->get("Parameter")))) {
            h = renderer_.help_hit_test((int)event.mousePosition.x, (int)event.mousePosition.y); // disabled too
            HelpText t;
            help_pin_ = h.element && help_for(help_key(*h.element), t) ? h : Hit{}; // an empty spot: none
            help_hit_ = help_pin_;
            invalid();
            event.consumed = true;
            return;
        }
        if (!h.element)
            return;
        const Element &e = *h.element;
        const std::string &param = e.get("Parameter");
        if (!param.empty() && !renderer_.param_active(param, h.part)) { // greyed out: locked like in the original
            event.consumed = true;
            return;
        }
        // knobs and sliders: Ctrl+click or double click = back to the parameter's default value
        if ((e.type.find("Knob") != std::string::npos || e.type.find("Slider") != std::string::npos) &&
            (event.modifiers.has(ModifierKey::Control) || event.clickCount >= 2)) {
            std::string t = plugin_->softknob_target(param, h.part); // a soft knob: its target's default
            plugin_->ui_set(param, h.part, plugin_->conditions().default_value(t.empty() ? param : t));
            invalid();
            event.consumed = true;
            return;
        }
        drag_ = h;
        drag_sent_.reset();
        plugin_->take_changed(); // start collecting the changes of this drag
        drag_y_ = event.mousePosition.y;
        drag_x_ = event.mousePosition.x;
        dnd_ = false, dnd_prog_ = -1;
        drag_value_ = plugin_->ui_value(param, h.part);
        ring_grab_ = false;
        if (canvas_.modern && e.type == "MaskedKnob") { // the Modern skin's ring: its dot can be led around
            const std::string target = plugin_->softknob_target(param, h.part);
            const Parameter *p = plugin_->conditions().find(target.empty() ? param : target);
            const int lo = p ? p->min : 0, hi = p ? p->max : 127;
            ring_grab_ = hi > lo && vti::ring_on_dot(e.w, (drag_value_ - lo) / (double)(hi - lo),
                                                     event.mousePosition.x - h.x, event.mousePosition.y - h.y);
        }
        if (e.type == "NameEdit" && event.clickCount >= 2) { // rename the part's patch
            edit_name(h);
            event.consumed = true;
            return;
        }
        // filter / envelope displays: drag a handle or a line segment like the original's KEnvelope (E371, E372) -
        // relative, the handle stays under the mouse, Shift = 4x finer; Ctrl+click puts the grabbed parameters back
        // to the middle (resonance to 0)
        if (e.type == "ADSTREnvelope" || EditorRenderer::is_filter_display(e)) {
            const auto hs = renderer_.graph_grabs(e, h.x, h.y, h.part);
            graph_handle_ = renderer_.graph_grab(e, h.x, h.y, h.part, (int)event.mousePosition.x,
                                                 (int)event.mousePosition.y);
            if (graph_handle_ >= 0 && hs[(size_t)graph_handle_].xparam.empty() &&
                hs[(size_t)graph_handle_].yparam.empty())
                graph_handle_ = -1; // a segment that moves nothing (the filter's fall)
            if (graph_handle_ >= 0) {
                const auto &gh = hs[(size_t)graph_handle_];
                if (event.modifiers.has(ModifierKey::Control)) {
                    for (const std::string *pp : {&gh.xparam, &gh.yparam})
                        if (!pp->empty())
                            plugin_->ui_set(*pp, h.part, pp->find("/Resonance") != std::string::npos ? 0 : 64);
                    graph_handle_ = -1;
                    invalid();
                } else
                    graph_anchor(gh, event.mousePosition, event.modifiers.has(ModifierKey::Shift));
            }
            event.consumed = true;
            return;
        }
        if (e.type == "ArpEdit") { // user pattern, like the original's KStepSequencer (E371)
            arp_grab_ = {};
            const int px = (int)event.mousePosition.x, py = (int)event.mousePosition.y;
            if (event.modifiers.has(ModifierKey::Alt)) { // Alt+click switches the step under the mouse on or off
                const std::string bf = "Arpeggiator User Pattern/Step " +
                                       std::to_string(EditorRenderer::arp_cell(e, h.x, px) + 1) + " Bitfield";
                plugin_->ui_set(bf, h.part, plugin_->ui_value(bf, h.part) ? 0 : 1);
                invalid();
            } else if (auto g = renderer_.arp_grab(e, h.x, h.y, h.part, px, py); g.step >= 0 && (g.length || g.velocity)) {
                // length near / right of the bar end, velocity near its top; relative, on this step only
                arp_grab_ = g;
                const std::string st = "Arpeggiator User Pattern/Step " + std::to_string(g.step + 1) + " ";
                arp_len0_ = plugin_->ui_value(st + "Length", h.part);
                arp_vel0_ = plugin_->ui_value(st + "Velocity", h.part);
            }
            event.consumed = true;
            return;
        }
        // click selects (Shift: a range, Ctrl: one more), double click loads into the current part; the selection
        // may be dragged onto a part strip or a RAM slot of the other pane (E294)
        if (e.type == "PatchBrowser") {
            int prog = EditorRenderer::browser_entry(h, (int)event.mousePosition.x, (int)event.mousePosition.y);
            int bank = plugin_->ui_value(e.get("Parameter"), -1);
            if (prog >= 0 && event.modifiers.has(ModifierKey::Alt)) { // Alt+Click: rename (RAM or a library)
                if ((bank >= 0 && bank < 4) || is_library(bank))
                    edit_browser_name(h, bank, prog);
                event.consumed = true;
                return;
            }
            if (prog >= 0) {
                const bool shift = event.modifiers.has(ModifierKey::Shift), ctrl = event.modifiers.has(ModifierKey::Control);
                const int pane = EditorRenderer::browser_pane(e.get("Parameter"));
                pane_param_[pane] = e.get("Parameter");
                dnd_bank_ = bank, dnd_prog_ = prog, dnd_pane_ = pane;
                browser_sel_.at(pane, bank).press(prog, shift, ctrl);
                show_selection(pane, bank);
                if (event.clickCount >= 2 && !shift && !ctrl)
                    plugin_->load_patch_remembered(bank, prog, plugin_->ui_value(plugin_->layout().frame_parameter, -1));
                invalid();
            }
            event.consumed = true;
            return;
        }
        if (e.type == "IncButton" || e.type == "DecButton") { // step the value (browser banks, categories ...)
            int lo = 0, hi = plugin_->bank_count() - 1;
            if (const Parameter *p = plugin_->conditions().find(param))
                lo = p->min, hi = p->max;
            else if (param == "Repository Actions/Category Filter")
                hi = 22;
            if (drag_value_ == VirusPlugin::SEARCH_BANK) { // the arrows page through the search results
                plugin_->results_step(e.type == "IncButton" ? 1 : -1);
                renderer_.pressed = &e;
                invalid();
                event.consumed = true;
                return;
            }
            int v = drag_value_ + (e.type == "IncButton" ? 1 : -1);
            if (param.rfind("Browser ", 0) == 0 && param.find("/Selected Bank") != std::string::npos)
                v = vti::browser_bank_step(bank_menu_order(), drag_value_, e.type == "IncButton" ? 1 : -1);
            else
                v = std::max(lo, std::min(hi, v));
            plugin_->ui_set(param, h.part, v);
            renderer_.pressed = &e;
            invalid();
            event.consumed = true;
            return;
        }
        if (e.type == "SearchEdit" && param.rfind("Remote Templates/", 0) == 0) { // REMOTE page fields (E196)
            if (param != "Remote Templates/MIDI String Info") // the info is a display
                edit_name(h, param);
            event.consumed = true;
            return;
        }
        if (e.type == "SearchEdit" || (e.type == "RadioButton" && param == "Repository Actions/Search")) {
            edit_search(h);
            event.consumed = true;
            return;
        }
        if (e.type == "URLButton") { // INFO box link: the TI Revive website (the original's points to access-music.de)
            open_url(website_url());
            event.consumed = true;
            return;
        }
        if (e.type == "RemoteBrowser") { // REMOTE page: a click selects, a double-click chooses and sends (E199)
            int t = EditorRenderer::remote_entry(h, (int)event.mousePosition.x, (int)event.mousePosition.y);
            if (t >= 0 && event.clickCount >= 2)
                plugin_->choose_remote_template(t);
            else if (t >= 0)
                plugin_->ui_set(param, -1, t);
            invalid();
            event.consumed = true;
            return;
        }
        if (e.type == "Menu" || e.type == "HierarchicMenu" || e.type == "PatchSaveMenu") {
            open_menu(h);
            event.consumed = true;
            return;
        }
        if (e.type == "DblClkButton") { // a section header (E378): a double-click toggles the lock, one click nothing
            if (event.clickCount >= 2)
                plugin_->ui_set(param, h.part, drag_value_ ? 0 : 1);
            drag_ = {};
            invalid();
            event.consumed = true;
            return;
        }
        if (e.type == "RadioButton")
            plugin_->ui_set(param, h.part, atoi(e.get("OnValue").c_str()));
        else if (e.type == "Button" || e.type == "KickButton")
            plugin_->ui_set(param, h.part, drag_value_ ? 0 : 1);
        renderer_.pressed = &e;
        invalid();
        event.consumed = true;
    }

    void onMouseMoveEvent(MouseMoveEvent &event) override
    {
        if (grip_) {
            if (event.buttonState.isLeft())
                editor_->grip_move(event.mousePosition.x, event.mousePosition.y);
            event.consumed = true;
            return;
        }
        if (school_grab_ && event.buttonState.isLeft()) { // Sound School's window by its title bar
            int x = (int)(event.mousePosition.x - school_dx_), y = (int)(event.mousePosition.y - school_dy_);
            vti::school_clamp(x, y);
            if (x != school_x_ || y != school_y_) {
                school_x_ = x, school_y_ = y;
                invalid();
            }
            event.consumed = true;
            return;
        }
        if (info_ != vti::InfoStart::None && info_grab_ >= 0 && event.buttonState.isLeft()) {
            info_scroll_.drag_thumb_to(event.mousePosition.y - info_track_.y - info_grab_);
            invalid();
            event.consumed = true;
            return;
        }
        if (help_ && !event.buttonState.isLeft()) {
            help_hover(event.mousePosition);
            return;
        }
        if (!drag_.element || !event.buttonState.isLeft())
            return;
        const Element &e = *drag_.element;
        if (graph_handle_ >= 0) { // a filter / envelope handle or segment (mouse down)
            auto hs = renderer_.graph_grabs(e, drag_.x, drag_.y, drag_.part);
            if ((size_t)graph_handle_ >= hs.size())
                return;
            const auto &gh = hs[(size_t)graph_handle_];
            const bool fine = event.modifiers.has(ModifierKey::Shift);
            if (fine != graph_fine_) // the modifier changed: go on from here, no jump (like the original)
                graph_anchor(gh, event.mousePosition, fine);
            const double f = graph_fine_ ? 4.0 : 1.0;
            const double tx = graph_hx_ + (event.mousePosition.x - graph_mx_) / f;
            const double ty = graph_hy_ + (event.mousePosition.y - graph_my_) / f;
            for (const std::string *pp : {&gh.xparam, &gh.yparam})
                if (!pp->empty())
                    drag_set(*pp, drag_.part, renderer_.graph_value(e, drag_.x, drag_.y, drag_.part, *pp, tx, ty));
            mark(CRect(drag_.x - 4, drag_.y - 4, drag_.x + e.w + 4, drag_.y + e.h + 4));
            for (auto &other : plugin_->take_changed()) // the knobs of these parameters move along
                for (auto &rc : shown_rects(other))
                    mark(CRect(rc[0] - 2, rc[1] - 2, rc[0] + rc[2] + 2, rc[1] + rc[3] + 2));
            mark(lcd_rect());
            partial_ = true;
            event.consumed = true;
            return;
        }
        if (e.type == "ArpEdit") {
            if (arp_grab_.step < 0)
                return;
            const std::string st = "Arpeggiator User Pattern/Step " + std::to_string(arp_grab_.step + 1) + " ";
            auto clamp = [](double v) { return (int)std::lround(std::max(0.0, std::min(127.0, v))); };
            if (arp_grab_.length) // the step's whole area (its span) is the full length, like the original
                drag_set(st + "Length", drag_.part,
                         clamp(arp_len0_ + (event.mousePosition.x - drag_x_) * 127.0 /
                                               std::max(1, arp_grab_.span * (e.w / 32))));
            if (arp_grab_.velocity) // the bar's height is the velocity in px
                drag_set(st + "Velocity", drag_.part, clamp(arp_vel0_ - (event.mousePosition.y - drag_y_)));
            invalid();
            event.consumed = true;
            return;
        }
        // drag and drop like the original: a part's patch name (or a browser entry) onto another part strip
        if (e.type == "NameEdit" || (e.type == "PatchBrowser" && dnd_prog_ >= 0)) {
            if (!dnd_ && std::hypot(event.mousePosition.x - drag_x_, event.mousePosition.y - drag_y_) > 4) {
                dnd_ = true;
                if (auto *f = getFrame())
                    f->setCursor(kCursorCopy);
            }
            if (dnd_)
                drag_highlight((int)event.mousePosition.x, (int)event.mousePosition.y);
            event.consumed = true;
            return;
        }
        if (e.type.find("Knob") == std::string::npos && e.type.find("Slider") == std::string::npos)
            return;
        const std::string &param = e.get("Parameter");
        const std::string target = plugin_->softknob_target(param, drag_.part); // a soft knob: its target's range
        const Parameter *p = plugin_->conditions().find(target.empty() ? param : target);
        int lo = p ? p->min : 0, hi = p ? p->max : 127;
        // knobs and text sliders: full range over 200 pixels upwards, like a VSTGUI knob; sliders follow the mouse
        // 1:1 along their track (the handle stays under the cursor)
        double delta = (drag_y_ - event.mousePosition.y) * (hi - lo) / 200.0;
        if (e.type == "HorizontalSlider" || e.type == "VUSlider") {
            int hw = 0;
            if (void *hd = canvas_.image(e.get("NormalHandle")))
                hw = canvas_.image_width(hd);
            delta = (event.mousePosition.x - drag_x_) * (hi - lo) / std::max(1.0, (double)(e.w - hw));
        } else if (e.type == "VerticalSlider") {
            int hh = 0;
            if (void *hd = canvas_.image(e.get("NormalHandle")))
                hh = canvas_.image_height(hd);
            delta = (drag_y_ - event.mousePosition.y) * (hi - lo) / std::max(1.0, (double)(e.h - hh));
        }
        int v = (int)std::lround(drag_value_ + delta);
        if (ring_grab_) { // the dot follows the mouse around the ring (ringdrag.h)
            const double prev = (plugin_->ui_value(param, drag_.part) - lo) / (double)(hi - lo);
            v = lo + (int)std::lround(vti::ring_value(prev, e.w, event.mousePosition.x - drag_.x,
                                                      event.mousePosition.y - drag_.y) * (hi - lo));
        }
        drag_set(param, drag_.part, std::max(lo, std::min(hi, v)));
        // repaint only the control and the LCD (bottom info panel); value-dependent layouts change on release
        if (drag_rects_.empty())
            drag_rects_ = shown_rects(param);
        for (auto &rc : drag_rects_) // every control of this parameter (knob + value display ...)
            mark(CRect(rc[0] - 2, rc[1] - 2, rc[0] + rc[2] + 2, rc[1] + rc[3] + 2));
        for (auto &other : plugin_->take_changed()) // linked parameters (LFO/filter links) move along
            if (other != param)
                for (auto &rc : shown_rects(other))
                    mark(CRect(rc[0] - 2, rc[1] - 2, rc[0] + rc[2] + 2, rc[1] + rc[3] + 2));
        mark(lcd_rect());
        partial_ = true;
        event.consumed = true;
    }

    void onMouseWheelEvent(MouseWheelEvent &event) override
    {
        if (info_ != vti::InfoStart::None && info_scroll_.active()) { // a long What's New page scrolls
            info_scroll_.scroll_by(-event.deltaY * 40);
            invalid();
            event.consumed = true;
        }
        if (drag_.element) { // a drag holds a control: the wheel would fight it over the value
            event.consumed = true;
            return;
        }
        if (options_) // not to a host that scrolls its own window with it
            event.consumed = true;
        else if (!help_ && info_ == vti::InfoStart::None && !alert_ && !tips_) {
            const int mx = (int)event.mousePosition.x, my = (int)event.mousePosition.y;
            const bool school = school_ && !school_float_ &&
                                vti::school_hit(school_box(), mx, my).what != vti::SchoolHit::Outside;
            const Hit h = renderer_.hit_test(mx, my);
            if (!school && h.element && (h.element->type.find("Knob") != std::string::npos ||
                                         h.element->type.find("Slider") != std::string::npos) &&
                renderer_.param_active(h.element->get("Parameter"), h.part)) {
                knob_wheel(h, event);
                event.consumed = true;
            }
        }
    }
    // the wheel over the hovered knob/slider: one step per notch, one host gesture per turn (knobwheel.h)
    void knob_wheel(const Hit &h, const MouseWheelEvent &event)
    {
        const std::string &param = h.element->get("Parameter");
        const std::string target = plugin_->softknob_target(param, h.part);
        const Parameter *p = plugin_->conditions().find(target.empty() ? param : target);
        const int lo = p ? p->min : 0, hi = p ? p->max : 127;
        const int cur = plugin_->ui_value(param, h.part);
        if (!knob_wheel_.on(param, h.part))
            end_wheel();
        const int v = std::max(lo, std::min(hi, cur + knob_wheel_.steps(param, h.part, event.deltaY)));
        if (v != cur) {
            plugin_->ui_drag_begin();
            plugin_->ui_set(param, h.part, v);
            knob_wheel_.turned(now_ms());
            invalid();
        }
    }
    void end_wheel()
    {
        if (knob_wheel_.release())
            plugin_->ui_drag_end();
    }
    // a drag VSTGUI breaks off (the window lost the mouse): no mouse up follows, so the drag's host gesture stayed
    // open until the next click and Logic kept the parameter as touched (#37: one lane froze in Read). Nothing drops.
    void onMouseCancelEvent(MouseCancelEvent &event) override
    {
        info_grab_ = -1;
        school_grab_ = false;
        end_grip();
        if (dnd_ && drag_.element) // the copy hand of a drop that never comes goes back, as at mouse up
            if (auto *f = getFrame(); f && !f->doAfterEventProcessing([f]() { f->setCursor(kCursorDefault); }))
                f->setCursor(kCursorDefault);
        if (drag_.element && drag_.element->type == "PatchBrowser" && dnd_prog_ >= 0) // no click: selection kept
            browser_sel_.at(dnd_pane_, dnd_bank_).release(dnd_prog_, true);
        dnd_ = false;
        renderer_.highlighted.clear();
        graph_handle_ = -1;
        arp_grab_ = {};
        plugin_->ui_drag_end();
        drag_ = {};
        drag_rects_.clear();
        renderer_.pressed = nullptr;
        partial_ = false;
        invalid();
        event.consumed = true;
    }
    void onMouseUpEvent(MouseUpEvent &event) override
    {
        info_grab_ = -1;
        school_grab_ = false;
        if (grip_) {
            end_grip();
            event.consumed = true;
            return;
        }
        const bool dragged = dnd_;
        if (dnd_ && drag_.element) { // dropped: onto a part strip (the part panel, its width) or a browser slot?
            // the cursor goes back after this event: X11 VSTGUI still holds the pointer grab here and releases it
            // after the mouse-up, a cursor set inside the grab stayed on screen (the copy hand, user 2026-10-21)
            if (auto *f = getFrame(); f && !f->doAfterEventProcessing([f]() { f->setCursor(kCursorDefault); }))
                f->setCursor(kCursorDefault);
            const int x = (int)event.mousePosition.x, y = (int)event.mousePosition.y;
            Hit t = renderer_.hit_test(x, y);
            bool strip = t.element && event.mousePosition.x < (canvas_.modern ? vti::PARTS_W : 192) && t.part >= 0 &&
                         t.part < 16;
            if (strip && drag_.element->type == "NameEdit")
                plugin_->copy_part(drag_.part, t.part);
            else if (strip && dnd_prog_ >= 0)
                plugin_->load_patch_remembered(dnd_bank_, dnd_prog_, t.part);
            else if (dnd_prog_ >= 0 && t.element && t.element->type == "PatchBrowser")
                drop_on_browser(t, x, y);
            else if (drag_.element->type == "NameEdit" && t.element && t.element->type == "PatchBrowser") {
                // a part's patch dropped on a RAM slot: stored there, like SAVE (the original's Tutorial); on a personal
                // library's position: written into its file, as a drop from the other pane (#37)
                const int bank = plugin_->ui_value(t.element->get("Parameter"), -1), slot = EditorRenderer::browser_entry(t, x, y);
                if (bank >= 0 && bank < 4 && slot >= 0)
                    plugin_->store_patch(drag_.part, bank, slot);
                else if (is_library(bank) && slot >= 0)
                    plugin_->part_to_library(drag_.part, bank - VirusPlugin::LIB_BASE, slot);
            }
            dnd_ = false;
        }
        if (drag_.element && drag_.element->type == "PatchBrowser" && dnd_prog_ >= 0) {
            browser_sel_.at(dnd_pane_, dnd_bank_).release(dnd_prog_, dragged);
            show_selection(dnd_pane_, dnd_bank_);
        }
        renderer_.highlighted.clear();
        graph_handle_ = -1;
        arp_grab_ = {};
        plugin_->ui_drag_end(); // the drag's host gesture ends with the mouse
        drag_ = {};
        drag_rects_.clear();
        renderer_.pressed = nullptr;
        partial_ = false;
        invalid();
        event.consumed = true;
    }

    // IControlListener: the name edit was committed
    void valueChanged(CControl *c) override
    {
        if (auto *te = dynamic_cast<CTextEdit *>(c)) {
            std::string t = te->getText().getString();
            if (editing_search_) { // live search: every change filters; the field goes away with the focus
                plugin_->set_search(t);
                invalid();
                return;
            }
            if (is_library(edit_bank_))
                plugin_->rename_in_library(edit_bank_ - VirusPlugin::LIB_BASE, edit_prog_, t);
            else if (edit_bank_ >= 0)
                plugin_->rename_in_ram(edit_bank_, edit_prog_, t);
            else if (edit_param_.empty())
                plugin_->rename_part(edit_part_, t);
            else // a REMOTE page field: saved with the templates and sent like the original's
                plugin_->set_remote_text(edit_param_, t);
            edit_param_.clear();
            edit_bank_ = -1;
            invalid(); // the field goes away with the focus (below)
        }
    }

    // ITextEditListener: a text field lost the focus (return, escape, click elsewhere). VSTGUI reports a commit
    // (valueChanged above) only for a changed text, so the field is removed here: before, a name confirmed unchanged
    // stayed on the part bar as a white field and hid every later name (issue #18).
    void onTextEditPlatformControlLostFocus(CTextEdit *te) override
    {
        te->unregisterTextEditListener(this);
        editing_search_ = false;
        edit_param_.clear();
        edit_bank_ = -1;
        remove_edit(te);
        invalid();
    }

    // A text edit removes itself after the event that ended it. Outside the frame's event handling (a native Win32 or
    // Cocoa edit may commit or lose the focus there) doAfterEventProcessing refuses, and removing it at once inside
    // its own callback is unsafe: the 50 ms timer removes it then (review 2026-10-19; before, it stayed).
    void remove_edit(CTextEdit *te)
    {
        auto *f = getFrame();
        if (f && !f->doAfterEventProcessing([f, te]() { f->removeView(te); }))
            remove_later_.push_back(te);
    }
    std::vector<CTextEdit *> remove_later_;
    std::unique_ptr<vti::ModernVector> vector_; // the Modern skin's live drawings (canvas_.vector)
    bool rescale_pending_ = false; // the window was resized: the static layers are rebuilt when the drag has ended

    // a library file dropped on the browser becomes a personal library (TI Revive's own addition, E357)
    SharedPointer<IDropTarget> getDropTarget() override
    {
        auto t = makeOwned<FileDropTarget>();
        t->move = [this](DragEventData d) { return file_drag(d); };
        t->leave = [this]() { file_drag_end(); };
        t->drop = [this](DragEventData d) { return file_drop(d); };
        return t;
    }

private:
    // the .mid/.midi/.syx paths in a drag from outside (anything else is ignored)
    static std::vector<std::string> dropped_libraries(IDataPackage *p)
    {
        std::vector<std::string> out;
        for (uint32_t i = 0; p && i < p->getCount(); i++) {
            const void *buf = nullptr;
            IDataPackage::Type type = IDataPackage::kError;
            const uint32_t n = p->getData(i, buf, type);
            if (type != IDataPackage::kFilePath || !buf || n == 0)
                continue;
            std::string path((const char *)buf, n);
            while (!path.empty() && path.back() == '\0')
                path.pop_back();
            // VSTGUI gives UTF-8, the plug-in's own path format on every platform (#35, model/utf8.h)
            if (importable_library(path))
                out.push_back(path);
        }
        return out;
    }
    const Element *browser_at(const CPoint &p)
    {
        Hit t = renderer_.hit_test((int)p.x, (int)p.y);
        return t.element && t.element->type == "PatchBrowser" ? t.element : nullptr;
    }
    // over a browser with a library file: the copy cursor and a hint in the LCD (a drop takes the whole file, so no
    // slot is highlighted); anywhere else, or other files: no drop
    DragOperation file_drag(const DragEventData &d)
    {
        const bool ok = browser_at(d.pos) && !dropped_libraries(d.drag).empty();
        plugin_->lcd_hint(ok, "Drop to add a library", "(Personal Libraries)"); // off: the LCD as it was
        return ok ? DragOperation::Copy : DragOperation::None;
    }
    void file_drag_end() { plugin_->lcd_hint(false); }
    bool file_drop(const DragEventData &d)
    {
        plugin_->lcd_hint(false);
        const Element *browser = browser_at(d.pos);
        const auto files = dropped_libraries(d.drag);
        if (!browser || files.empty())
            return false;
        int shown = -1, added = 0, there = 0, failed = 0;
        LibraryImport one;
        for (auto &f : files) {
            int lib = -1;
            one = plugin_->import_library_file(f, lib);
            if (lib < 0)
                failed++;
            else {
                shown = lib;
                (one.existed ? there : added)++;
            }
        }
        if (shown >= 0) // the pane it was dropped on shows the (last) library
            plugin_->ui_set(browser->get("Parameter"), -1, VirusPlugin::LIB_BASE + shown);
        // the LCD's second line holds 20 characters, the first a few more: the library's name goes below
        if (files.size() == 1 && failed)
            plugin_->lcd_message("Library not added", one.error);
        else if (files.size() == 1) {
            std::string what = one.existed ? "Library already there" : "Library added";
            if (!one.existed && one.skipped) // damaged patches left out (E356)
                what = "Added (" + std::to_string(one.skipped) + " damaged)";
            plugin_->lcd_message(what, one.name);
        } else {
            std::string more;
            if (there)
                more = std::to_string(there) + (failed ? " there" : " already there");
            if (failed)
                more += (more.empty() ? "" : ", ") + std::to_string(failed) + " not added";
            plugin_->lcd_message(std::to_string(added) + " libraries added", more);
        }
        invalid();
        return shown >= 0;
    }
    // help mode ("?"): frames around the explained controls, a note for the one under the mouse and one for the
    // clicked one (kept until the next click; the note under the mouse is drawn over it)
    bool help_ = false;
    Hit help_hit_, help_pin_;
    Hit lcd_hit_; // the control lcd_hover last told the plug-in about
    void set_help(bool on)
    {
        help_ = on;
        help_hit_ = help_pin_ = {};
        invalid();
    }
    // E493: the Virus' audio froze (FreezeWatch in the plug-in) - a page in the welcome page's look that says what to do;
    // it opens for each new freeze the plug-in reports, any click or Esc closes it
    bool alert_ = false;
    int freeze_seen_ = 0;
    vti::InfoPage alert_page_;
    void tick_alert()
    {
        const int n = plugin_->audio_freezes();
        if (n <= freeze_seen_)
            return;
        freeze_seen_ = n;
        alert_page_ = {};
        alert_page_.title = "The Virus stopped sending audio";
        alert_page_.paras = {
            {"TI Revive receives only one constant value from the Virus, and notes no longer come back. MIDI and USB "
             "still work.", false, true},
            {"Switch the Virus off, wait a few seconds and switch it on again. Restarting the DAW or the plug-in does "
             "not help: in our tests only switching the Virus off and on cleared it."},
            {"If this happens more than once, please open an issue on GitHub with the plug-in's log (Control Center, "
             "Nerd mode, Save logs, or the ? menu, Prepare a Bug Report)."},
            {"Click anywhere or press Esc to close."}};
        alert_ = true;
        invalid();
    }
    void close_alert()
    {
        alert_ = false;
        invalid();
    }
    // the setup page (setuptips.h): over the editor, any click or Esc closes it, and what it showed counts as read
    bool tips_ = false;
    vti::TipsPage tips_page_;
    void open_tips()
    {
        tips_page_ = vti::setup_tips(plugin_->tips_facts());
        tips_ = true;
        invalid();
    }
    void close_tips()
    {
        tips_ = false;
        tips_seen_ = vti::tips_seen_after(tips_page_, tips_seen_);
        plugin_->tips_save_seen(tips_seen_);
        invalid();
    }
    // TI Revive's settings (settingspage.h): the Options window of the "?" menu, over the editor like the setup
    // page; the values are read from the settings file when it opens and after each change
    vti::SettingsPage settings_page_;
    vti::SettingsHit settings_hover_;
    bool options_ = false;
    void read_settings()
    {
        settings_page_ = vti::settings_page(plugin_->modern_skin(), [](const std::string &n) { return vti::cc::plugin_option(n); });
    }
    void open_options()
    {
        if (tips_) // as open_info: the setup page under the menu goes away as if read
            close_tips();
        set_help(false); // its notes would follow the mouse under the window
        read_settings();
        settings_hover_ = {};
        options_ = true;
        invalid();
    }
    void close_options()
    {
        options_ = false;
        invalid();
    }
    // Sound School (soundschool.h): lessons in a window of its own beside the editor (school_window_show), or where the
    // platform has none in a window over the editor, dragged by its title bar; clicks beside it reach the editor as usual, so the user turns the knobs the step is about. It frames the step's controls and
    // brings their page up when none of them is on the one shown. Set steps put values in on a click
    // (VirusPlugin::lesson_set: one dump to the part's edit buffer, one undo step); the part's sound as it was when the
    // lesson started is kept here and offered back when a lesson that changed it ends.
    // shortcut: open state, position and the copy are this view's; a skin switch (rebuild_view) drops them
    bool school_ = false;
    vti::SchoolSession school_s_;
    std::vector<vti::Lesson> lessons_;
    int school_x_ = vti::school_default_x(), school_y_ = vti::school_default_y();
    bool school_grab_ = false;
    bool grip_ = false; // the resize grip is held (#37)
    void end_grip()
    {
        if (!grip_)
            return;
        grip_ = false; // the cursor goes back after this event, as the drop's copy hand (X11 pointer grab)
        if (auto *f = getFrame(); f && !f->doAfterEventProcessing([f]() { f->setCursor(kCursorDefault); }))
            f->setCursor(kCursorDefault);
    }
    // the resize grip's marks in the bottom-right corner (editorsize.h): three short diagonals, each a dark and a
    // light line, readable on the original's dark frame and on the Modern skin's panels
    void draw_grip(CDrawContext *ctx)
    {
        const double w = plugin_->layout().width, h = plugin_->layout().height;
        ctx->setLineWidth(1);
        ctx->setDrawMode(kAntiAliasing);
        for (int i : {3, 7, 11})
            for (int light = 0; light < 2; light++) {
                ctx->setFrameColor(light ? CColor(200, 200, 200, 170) : CColor(0, 0, 0, 150));
                const double d = i + light;
                ctx->drawLine(CPoint(w - d, h - 1), CPoint(w - 1, h - d));
            }
    }
    double school_dx_ = 0, school_dy_ = 0;
    std::vector<uint8_t> school_copy_; // the lesson's part as it sounded when the lesson started
    std::pair<int, int> school_set_at_{-1, -1}; // lesson and step whose values were just set (the window says so)
    int school_set_kept_ = 0;                   // of those, how many a locked section kept as they were
    int school_set_total_ = 0;                  // of how many
    bool school_close_after_ = false;  // the question at the end came from closing the window
    bool school_float_ = false;        // the panel is a window of its own (school_window_show), not drawn here
    std::vector<std::string> school_secs_; // the index's topics (the lessons' sections)
    bool school_win_drag_ = false;         // the own window follows the pointer (its title bar was pressed)
    int school_drag_px_ = 0, school_drag_py_ = 0;
    vti::NativeRect school_drag_at_;
    std::tuple<int, int, int, bool, bool, int, int, int> school_seen_; // what the own window shows (tick_school)
    std::vector<int> school_section_lessons() const
    {
        const int sec = school_s_.section;
        return sec >= 0 && sec < (int)school_secs_.size() ? vti::school_lessons_of(lessons_, school_secs_[(size_t)sec])
                                                           : std::vector<int>{};
    }
    vti::SchoolLayout school_box()
    {
        const bool paused = school_s_.paused(plugin_->selected_part());
        const vti::Step *s = school_step();
        const vti::SchoolView view = school_s_.ending ? vti::SchoolView::Ending
                                     : !s || paused   ? vti::SchoolView::Read
                                     : s->kind == vti::Step::Set  ? vti::SchoolView::Set
                                     : s->kind == vti::Step::Try  ? vti::SchoolView::Try
                                     : s->kind == vti::Step::Show ? vti::SchoolView::Show
                                                                  : vti::SchoolView::Read;
        const bool index = !school_s_.in_lesson(), topics = school_s_.section < 0;
        const int rows = !index ? 0 : topics ? (int)school_secs_.size() : (int)school_section_lessons().size();
        return vti::school_layout(school_float_ ? 0 : school_x_, school_float_ ? 0 : school_y_, index, paused, rows, view,
                                  index && !topics);
    }
    std::string school_label(const std::string &what) const
    {
        return "Sound School: " + what + " (Part " + std::to_string(school_s_.part + 1) + ")";
    }
    // Lessons, Finish, the close button, Esc: a lesson that changed the sound asks first
    void school_leave(bool close)
    {
        if (school_s_.ending) { // asked already: closing now keeps the sound (Undo still has it)
            school_answer(false, close);
            return;
        }
        school_close_after_ = close;
        if (school_s_.leave()) {
            if (close)
                close_school();
        }
        invalid();
    }
    void school_answer(bool restore, bool close)
    {
        if (restore && !plugin_->lesson_restore(school_s_.part, school_copy_, school_label("your sound back")))
            plugin_->lcd_message("Sound School", "sound not put back (see the log)");
        school_s_.done();
        school_copy_.clear();
        school_set_at_ = {-1, -1};
        if (close || school_close_after_)
            close_school();
        school_close_after_ = false;
        invalid();
    }
    const vti::Step *school_step() const
    {
        if (!school_s_.in_lesson() || school_s_.lesson >= (int)lessons_.size())
            return nullptr;
        const auto &steps = lessons_[(size_t)school_s_.lesson].steps;
        return school_s_.step < (int)steps.size() ? &steps[(size_t)school_s_.step] : nullptr;
    }
    void open_school()
    {
        if (lessons_.empty()) {
            std::string err;
            lessons_ = vti::parse_lessons(vti::builtin_lessons(), err);
            if (!err.empty())
                vti::errf("sound school: %s\n", err.c_str());
        }
        school_secs_ = vti::school_sections(lessons_);
        if (tips_)
            close_tips();
        set_help(false); // its frames and notes would mix with the lesson's
        school_ = true;
        school_float_ = school_window_show();
        invalid();
    }
    void close_school() // the sound stays as it is (school_leave asks first)
    {
        school_note_off();
        school_ = false;
        school_grab_ = false;
        school_window_hide();
        invalid();
    }
    // Sound School's own window beside the editor, never over it while the monitor has room (user 2026-12-16), made
    // at the first open and kept, hidden, until the editor closes (as the menus' windows, PopupHost: REAPER); made
    // anew only when the editor's size changed. false: none (Wayland, VTI_NATIVE_INLINE_POPUP): the panel is drawn
    // over the editor instead.
    bool school_window_show()
    {
        static const bool env_inline = getenv("VTI_NATIVE_INLINE_POPUP") != nullptr;
        CFrame *frame = getFrame();
        vti::PopupScreen tl, br;
        const CRect v = getViewSize();
        if (env_inline || !frame || !vti::popup_screen(frame, v.getTopLeft(), editor_->content_scale(), tl) ||
            !vti::popup_screen(frame, v.getBottomRight(), editor_->content_scale(), br))
            return false;
        const double scale = tl.scale * (editor_->user_zoom() > 0 ? editor_->user_zoom() : 1.0);
        const int w = (int)std::lround(vti::kSchoolW * scale), h = (int)std::lround(vti::kSchoolH * scale);
        auto host = PopupHost::of(frame);
        if (!host->school || host->school_scale != scale) {
            const vti::NativeRect ed{tl.anchor_x, tl.anchor_y, br.anchor_x - tl.anchor_x, br.anchor_y - tl.anchor_y};
            // a window made anew for another size stays where the user put the old one
            const vti::NativeRect at = host->school ? vti::NativeRect{host->school_at.x, host->school_at.y, w, h}
                                                    : vti::school_place(ed, tl.work, w, h);
            host->school.reset();
            host->school_view = nullptr;
#if SMTG_OS_LINUX
            keep_runloop();
            X11::FrameConfig cfg;
            if (auto lf = getPlatformFactory().asLinuxFactory())
                cfg.runLoop = lf->getRunLoop();
            IPlatformFrameConfig *config = &cfg;
#else
            IPlatformFrameConfig *config = nullptr;
#endif
            auto *view = new SchoolWindowView();
            host->school = vti::PopupWindow::create(frame, at, vti::kSchoolW, vti::kSchoolH, scale, view, config,
                                                    vti::PopupWindow::Kind::Panel);
            if (!host->school)
                return false;
            CFrame *f = host->school->frame(); // as the menus' fit(): the frame at the window's size
            f->setSize(w, h);
            view->setViewSize(CRect(0, 0, vti::kSchoolW, vti::kSchoolH));
            view->setMouseableArea(CRect(0, 0, vti::kSchoolW, vti::kSchoolH));
            host->school_view = view;
            host->school_at = at;
            host->school_scale = scale;
        }
        host->school_view->owner = this;
        host->school_view->invalid();
        host->school->show();
        return true;
    }
    void school_window_hide() // also when this view goes (removed): the window waits for the next one
    {
        school_win_drag_ = false;
        school_float_ = false;
        if (auto *h = PopupHost::find(getFrame()); h && h->school) {
            h->school->hide();
            h->school_view->owner = nullptr;
        }
    }
    void school_repaint() // the frames in the editor and the panel, wherever it is
    {
        invalid();
        if (auto *h = PopupHost::find(getFrame()); school_float_ && h && h->school_view)
            h->school_view->invalid();
    }
    // the own window's title bar pressed: the window follows the pointer (screen coordinates, so moving the window
    // under it does not feed back) until the button is up; the timer catches up when moves stop coming
public:
    void school_panel_down(MouseDownEvent &event)
    {
        const vti::SchoolHit h = vti::school_hit(school_box(), (int)event.mousePosition.x, (int)event.mousePosition.y);
        if (!event.buttonState.isLeft())
            return;
        if (h.what == vti::SchoolHit::Title) {
            bool down = false;
            auto *host = PopupHost::find(getFrame());
            if (host && host->school && vti::popup_pointer(getFrame(), school_drag_px_, school_drag_py_, down)) {
                school_win_drag_ = true;
                school_drag_at_ = host->school_at;
            }
            return;
        }
        if (h.what != vti::SchoolHit::Outside && h.what != vti::SchoolHit::Inside)
            school_click(h, event.mousePosition);
        school_repaint();
    }
    void school_drag_move()
    {
        auto *host = PopupHost::find(getFrame());
        int x = 0, y = 0;
        bool down = false;
        if (!school_win_drag_ || !host || !host->school || !vti::popup_pointer(getFrame(), x, y, down) || !down) {
            school_win_drag_ = false;
            return;
        }
        const vti::NativeRect at{school_drag_at_.x + x - school_drag_px_, school_drag_at_.y + y - school_drag_py_,
                                 school_drag_at_.w, school_drag_at_.h};
        if (at.x != host->school_at.x || at.y != host->school_at.y) {
            host->school_at = at;
            host->school->move(at);
        }
    }
    void school_drag_end() { school_win_drag_ = false; }

private:
    // the timer: a drag whose moves stopped coming (the pointer left the window), and what the own window shows
    // changed by the editor (another part shown pauses the lesson, a page switch shows the step's controls)
    void tick_school()
    {
        // the note ends with what it was for: the lesson left, another part shown, the question at the end
        if (school_note_ && (!school_ || !school_s_.in_lesson() || school_s_.ending ||
                             school_s_.paused(plugin_->selected_part())))
            school_note_off();
        if (!school_note_)
            school_restart_at_ = 0;
        tick_school_steps();
        // after a Set step: the note again once the dump is written (2 s at most, a busy queue never holds it back)
        if (school_restart_at_ && (plugin_->lesson_settled() || now_ms() - school_restart_at_ > 2000)) {
            school_restart_at_ = 0;
            plugin_->lesson_note(school_s_.part, true);
        }
        if (!school_ || !school_float_)
            return;
        school_drag_move();
        static const std::string page = "VirusControl/SelectedPage";
        const auto seen = std::make_tuple(school_s_.lesson, school_s_.step, school_s_.section, school_s_.ending,
                                          school_s_.paused(plugin_->selected_part()), school_set_at_.second,
                                          school_set_kept_, plugin_->ui_value(page, -1));
        if (seen != school_seen_) {
            school_seen_ = seen;
            school_repaint();
        }
    }
    int school_on_page(const vti::Step &s) // how many of the step's controls the page shown has
    {
        std::set<std::string> seen;
        for (const Hit &c : renderer_.visible_controls(true))
            if (std::find(s.params.begin(), s.params.end(), c.element->get("Parameter")) != s.params.end())
                seen.insert(c.element->get("Parameter"));
        return (int)seen.size();
    }
    // the step's controls on screen: the page and tabs that show the most of them, the ones shown on a tie (as a click
    // on a tab; a step setting the oscillators and the filter cutoff belongs on OSC, though EASY has the cutoff too;
    // Env 3 needs the envelope tab, EditorRenderer::best_view). A control the sound itself hides (Shape in the
    // HyperSaw model) is on no page: the window says so instead.
    void school_show_step()
    {
        // the part a click just selected ("Back to Part N"): the renderer learns it only at the next draw
        renderer_.part = plugin_->selected_part();
        if (const vti::Step *s = school_step(); s && !s->params.empty()) {
            int shown = 0;
            const auto view = renderer_.best_view(s->params, [this](const std::string &p) {
                // the editor's own switches only: never the patch, nor status values
                return !plugin_->patch_param(p) && p.rfind("SystemStatus/", 0) != 0 &&
                       p.rfind("Internal System Info/", 0) != 0 && p.find("Progress") == std::string::npos;
            }, shown);
            for (const auto &kv : view)
                plugin_->ui_set(kv.first, -1, kv.second);
        }
        school_repaint();
    }
    // Sound School's note (VirusPlugin::lesson_note): sounds until pressed again, and stops whenever the lesson
    // cannot go on with it (the list, another part shown, the window closed, the editor gone)
    bool school_note_ = false;
    int64_t school_restart_at_ = 0; // a Set step's dump is on its way: our note starts again when it is written
    // phase 3, per shown step (reset when another step is shown, school_step_changed): Try's range seen, Show's turn,
    // Listen's sounds before and after the step's first Set
    std::pair<int, int> school_step_at_{-1, -1};
    vti::SchoolTry school_try_;
    int school_try_pct_ = -1; // the progress drawn last (a repaint when it moves)
    int64_t school_show_at_ = 0;
    int school_show_last_ = -1;
    std::vector<uint8_t> school_before_, school_after_;
    bool school_hearing_before_ = false;
    void school_step_changed()
    {
        if (school_hearing_before_) // the lesson goes on from the step's sound, not the one before it
            plugin_->lesson_hear(school_s_.part, school_after_);
        school_hearing_before_ = false;
        school_before_.clear(), school_after_.clear();
        school_try_ = {};
        school_try_pct_ = -1;
        school_show_at_ = 0;
    }
    std::pair<int, int> school_range(const std::string &path) const
    {
        const Parameter *p = plugin_->device().find(path);
        return p ? std::make_pair(p->min, p->max) : std::make_pair(0, 127);
    }
    // Try, Show and Listen, from the 50 ms timer
    void tick_school_steps()
    {
        const auto at = school_s_.in_lesson() && !school_s_.ending ? std::make_pair(school_s_.lesson, school_s_.step)
                                                                   : std::make_pair(-1, -1);
        if (at != school_step_at_) {
            school_step_changed();
            school_step_at_ = at;
        }
        const vti::Step *st = school_step();
        if (!st || school_s_.ending || school_s_.paused(plugin_->selected_part())) {
            school_show_at_ = 0; // Show stops with a pause
            return;
        }
        if (st->kind == vti::Step::Try && !st->params.empty()) {
            const auto r = school_range(st->params[0]);
            school_try_.see(plugin_->ui_value(st->params[0], school_s_.part));
            if (const int pct = (int)(school_try_.part(r.first, r.second) * 100); pct != school_try_pct_) {
                school_try_pct_ = pct;
                school_repaint();
            }
        }
        if (school_show_at_ && st->kind == vti::Step::Show && !st->params.empty()) {
            const int v = vti::school_show_value(st->show_from, st->show_to, now_ms() - school_show_at_);
            if (v != school_show_last_) { // one message a tick at most (rule 2)
                school_show_last_ = v;
                plugin_->lesson_turn(school_s_.part, st->params[0], v);
            }
            if (v == st->show_to) { // the end value sent: the turn is over
                school_show_at_ = 0;
                school_repaint();
            }
        }
    }
    void school_note_off()
    {
        if (school_note_)
            plugin_->lesson_note(school_s_.part, false);
        school_note_ = false;
    }
    void school_click(const vti::SchoolHit &h, const CPoint &at)
    {
        const int n = school_s_.in_lesson() ? (int)lessons_[(size_t)school_s_.lesson].steps.size() : 0;
        switch (h.what) {
        case vti::SchoolHit::Close:
            school_leave(true);
            return;
        case vti::SchoolHit::Title: // the window follows the mouse until the button is up
            school_grab_ = true;
            school_dx_ = at.x - school_x_, school_dy_ = at.y - school_y_;
            return;
        case vti::SchoolHit::Row:
            if (school_s_.section < 0) { // a topic: its lessons
                if (h.row >= 0 && h.row < (int)school_secs_.size())
                    school_s_.section = h.row;
                break;
            }
            if (const auto ids = school_section_lessons(); h.row >= 0 && h.row < (int)ids.size()) {
                school_s_.start(ids[(size_t)h.row], std::max(0, plugin_->selected_part()));
                school_copy_ = plugin_->lesson_copy(school_s_.part);
                school_set_at_ = {-1, -1}; // a "Done" from an earlier run of this lesson is not this one's
            }
            break;
        case vti::SchoolHit::Lessons: // in a lesson: back to its topic's lessons; there: back to the topics
            if (!school_s_.in_lesson())
                school_s_.section = -1;
            else
                school_leave(false);
            break;
        case vti::SchoolHit::Set:
            if (const vti::Step *st = school_step(); st && st->kind == vti::Step::Show) { // "Show me" (again)
                school_show_at_ = now_ms();
                school_show_last_ = -1;
                school_s_.changed = true; // the turn changed the sound: the end asks
                school_repaint();
                return;
            }
            if (const vti::Step *st = school_step(); st && !st->sets.empty()) {
                const std::vector<uint8_t> before = plugin_->lesson_copy(school_s_.part);
                bool changed = false;
                int total = 0; // the lesson's sound up to this step, from the init patch (soundschool.h school_values)
                const int have =
                    plugin_->lesson_set(school_s_.part, vti::school_values(lessons_[(size_t)school_s_.lesson], school_s_.step),
                                        school_label(st->title), changed, total);
                if (have >= 0) {
                    school_s_.changed = school_s_.changed || changed; // nothing new: no question at the end
                    school_set_at_ = {school_s_.lesson, school_s_.step};
                    school_set_kept_ = total - have;
                    school_set_total_ = total;
                    if (school_before_.empty()) // Listen: the sound before this step's first Set
                        school_before_ = before;
                    school_after_ = plugin_->lesson_copy(school_s_.part);
                    school_hearing_before_ = false;
                    // a dump to the edit buffer reaches new notes only: a sounding note keeps its old voice until it
                    // starts again (user 2026-12-16 on the TI2, E669), while a knob's parameter message changes it
                    // live. Our own note starts again once the dump is written (tick_school): sent at once it went
                    // out between the dump's pieces and still met the old sound (user, second try)
                    if (school_note_)
                        school_restart_at_ = now_ms();
                }
                else
                    plugin_->lcd_message("Sound School", "not set (see the log)");
            }
            break;
        case vti::SchoolHit::Extra: // Before / After of a Set step (Try's row is no button)
            if (const vti::Step *st = school_step(); st && st->kind == vti::Step::Set && !school_before_.empty()) {
                if (!school_hearing_before_) // "after" = the sound now, with the user's own turns since the Set (review)
                    school_after_ = plugin_->lesson_copy(school_s_.part);
                school_hearing_before_ = !school_hearing_before_;
                plugin_->lesson_hear(school_s_.part, school_hearing_before_ ? school_before_ : school_after_);
                if (school_note_) // a dump reaches new notes only (E669)
                    school_restart_at_ = now_ms();
            }
            school_repaint();
            return;
        case vti::SchoolHit::Note:
            if (school_note_)
                school_note_off();
            else if (plugin_->lesson_note(school_s_.part, true))
                school_note_ = true;
            else
                plugin_->lcd_message("Sound School", "no Virus to play on");
            school_repaint();
            return;
        case vti::SchoolHit::Restore:
            school_answer(true, false);
            return;
        case vti::SchoolHit::Keep:
            school_answer(false, false);
            return;
        case vti::SchoolHit::Back:
            school_s_.back();
            break;
        case vti::SchoolHit::Next:
            if (!school_s_.next(n)) { // Finish
                school_leave(false);
                return;
            }
            break;
        case vti::SchoolHit::Resume: // the editor back on the lesson's part
            plugin_->ui_set(plugin_->layout().frame_parameter, -1, school_s_.part);
            break;
        default:
            return;
        }
        school_show_step();
    }
    void draw_school_frames(CDrawContext *ctx) // the step's controls, framed like the help mode's but bolder
    {
        const vti::Step *step = school_step();
        if (!step || school_s_.paused(plugin_->selected_part()))
            return;
        const HelpLook look = help_look();
        ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);
        ctx->setLineWidth(2);
        ctx->setFrameColor(look.hot);
        for (const Hit &c : renderer_.visible_controls(true))
            if (std::find(step->params.begin(), step->params.end(), c.element->get("Parameter")) != step->params.end())
                help_frame(ctx, CRect(c.x - 1.5, c.y - 1.5, c.x + c.element->w + 1.5, c.y + c.element->h + 1.5),
                           look.radius > 0 ? 4 : 0);
    }
    // Sound School's look, design B of the "Sound School window designs" canvas (user 2026-12-16): a light card in
    // both skins (the window is its own, beside the editor), dark ink, one orange accent; buttons are pills, the
    // index's topics tiles and a topic's lessons list rows
    enum class SchoolBtn { Primary, Dark, Outline, Text, Tile, Row };
    struct SchoolInk {
        CColor paper{255, 255, 255, 255}, bar{0xf1, 0xf3, 0xf6, 255}, rule{0xe1, 0xe5, 0xea, 255},
            edge{0xd5, 0xd9, 0xe0, 255}, line{0xdf, 0xe3, 0xe9, 255}, ink{0x1d, 0x24, 0x33, 255},
            dim{0x5b, 0x64, 0x74, 255}, accent{0xc2, 0x41, 0x0c, 255}, tint{0xff, 0xf4, 0xee, 255};
    };
    void school_button(CDrawContext *ctx, const vti::SetRect &r, const std::string &label, SchoolBtn kind, bool enabled,
                       CFontDesc *font)
    {
        const SchoolInk c;
        const CRect box(r.x + 0.5, r.y + 0.5, r.x + r.w - 0.5, r.y + r.h - 0.5);
        const bool pill = kind == SchoolBtn::Primary || kind == SchoolBtn::Dark || kind == SchoolBtn::Outline;
        CColor ink = c.ink;
        if (kind != SchoolBtn::Text)
            if (auto path = owned(ctx->createRoundRectGraphicsPath(box, pill ? box.getHeight() / 2 : 7))) {
                const CColor fill = kind == SchoolBtn::Primary ? c.accent : kind == SchoolBtn::Dark ? c.ink : c.paper;
                ctx->setFillColor(fill);
                ctx->drawGraphicsPath(path, CDrawContext::kPathFilled);
                ctx->setFrameColor(kind == SchoolBtn::Primary || kind == SchoolBtn::Dark ? fill
                                   : kind == SchoolBtn::Outline                         ? c.edge
                                                                                        : c.line);
                ctx->setLineWidth(1);
                ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
                if (kind == SchoolBtn::Primary || kind == SchoolBtn::Dark)
                    ink = c.paper;
            }
        if (kind == SchoolBtn::Text)
            ink = c.dim;
        if (!enabled)
            ink.alpha = 90;
        ctx->setFont(font);
        ctx->setFontColor(ink);
        if (kind != SchoolBtn::Tile && kind != SchoolBtn::Row) {
            ctx->drawString(label.c_str(), box, kCenterText);
            return;
        }
        // a tile's name may take two lines (Patches and Browser), a row's stays on one
        const CRect text(box.left + 9, box.top, box.right - 6, box.bottom);
        std::vector<std::string> lines = kind == SchoolBtn::Tile ? wrap(ctx, label, text.getWidth())
                                                                 : std::vector<std::string>{label};
        if (lines.size() > 2)
            lines.resize(2);
        const double lh = font->getSize() + 2, y0 = text.top + (text.getHeight() - lh * lines.size()) / 2;
        for (size_t i = 0; i < lines.size(); i++)
            ctx->drawString(lines[i].c_str(), CRect(text.left, y0 + lh * i, text.right, y0 + lh * (i + 1)), kLeftText);
    }

public:
    // the panel: over the editor (editor coordinates), or in its own window (SchoolWindowView, the window's)
    void draw_school_panel(CDrawContext *ctx)
    {
        const SchoolInk c;
        const int shown_part = plugin_->selected_part();
        const vti::SchoolLayout l = school_box();
        const vti::Step *step = school_step();
        const bool paused = school_s_.paused(shown_part);
        ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);
        const bool on_page = step && !paused && school_on_page(*step) > 0;
        const CRect box(l.window.x, l.window.y, l.window.x + l.window.w, l.window.y + l.window.h);
        const double bar_bottom = box.top + vti::kSchoolTitle;
        // the card, its title bar (rounded at the top only) and their edges
        if (auto path = owned(ctx->createRoundRectGraphicsPath(box, 10))) {
            ctx->setFillColor(c.paper);
            ctx->drawGraphicsPath(path, CDrawContext::kPathFilled);
        }
        if (auto path = owned(ctx->createRoundRectGraphicsPath(CRect(box.left, box.top, box.right, bar_bottom + 10), 10))) {
            ctx->setFillColor(c.bar);
            ctx->drawGraphicsPath(path, CDrawContext::kPathFilled);
        }
        ctx->setFillColor(c.paper);
        ctx->drawRect(CRect(box.left + 1, bar_bottom, box.right - 1, bar_bottom + 11), kDrawFilled);
        ctx->setFrameColor(c.rule);
        ctx->setLineWidth(1);
        ctx->drawLine(CPoint(box.left + 1, bar_bottom + 0.5), CPoint(box.right - 1, bar_bottom + 0.5));
        if (auto path = owned(ctx->createRoundRectGraphicsPath(CRect(box.left + 0.5, box.top + 0.5, box.right - 0.5,
                                                                     box.bottom - 0.5), 10))) {
            ctx->setFrameColor(c.edge);
            ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
        }
        auto face = [](double size, bool bold) {
            SharedPointer<CFontDesc> f = page_font(kNormalFont, true); // the bundle's IBM Plex Sans in both skins
            f->setSize(size);
            if (bold)
                f->setStyle(kBoldFace);
            return f;
        };
        SharedPointer<CFontDesc> small = face(12, false), small_bold = face(12, true), font = face(12.5, false),
                                 button = face(12.5, true);
        ctx->setFont(small_bold);
        ctx->setFontColor(c.ink);
        ctx->drawString("Sound School", CRect(box.left + 14, box.top, box.left + 110, bar_bottom), kLeftText);
        if (l.lessons.w > 0 && l.lessons.y < bar_bottom && school_s_.in_lesson()) { // the topic: back to its lessons
            ctx->setFont(small);
            ctx->setFontColor(c.accent);
            const std::string &topic = lessons_[(size_t)school_s_.lesson].section;
            const CRect at(l.lessons.x, l.lessons.y, l.lessons.x + l.lessons.w, l.lessons.y + l.lessons.h);
            ctx->drawString(topic.c_str(), at, kLeftText);
            const double w = std::min(ctx->getStringWidth(topic.c_str()), at.getWidth()), base = at.top + at.getHeight() / 2 + 7.5;
            ctx->drawLine(CPoint(at.left, base), CPoint(at.left + w, base));
        }
        { // close button
            ctx->setFrameColor(c.dim);
            ctx->setLineWidth(1.6);
            const double cx = l.close.x + l.close.w / 2.0, cy = l.close.y + l.close.h / 2.0;
            ctx->drawLine(CPoint(cx - 4, cy - 4), CPoint(cx + 4, cy + 4));
            ctx->drawLine(CPoint(cx - 4, cy + 4), CPoint(cx + 4, cy - 4));
        }
        const CRect body(l.body.x, l.body.y, l.body.x + l.body.w, l.body.y + l.body.h);
        auto heading = [&](const std::string &head, const std::string &sub) {
            ctx->setFont(face(16, true));
            ctx->setFontColor(c.ink);
            ctx->drawString(head.c_str(), CRect(body.left, body.top - 4, body.right, body.top + 18), kLeftText);
            ctx->setFont(small);
            ctx->setFontColor(c.dim);
            ctx->drawString(sub.c_str(), CRect(body.left, body.top + 19, body.right, body.top + 36), kLeftText);
        };
        if (!school_s_.in_lesson()) { // the topics, or one topic's lessons
            const bool topics = school_s_.section < 0;
            std::vector<std::string> names = topics ? school_secs_ : std::vector<std::string>{};
            if (!topics)
                for (int i : school_section_lessons())
                    names.push_back(lessons_[(size_t)i].title);
            if (topics)
                heading("What do you want to learn?", "Lessons work on the part the editor shows.");
            else
                heading(school_secs_[(size_t)school_s_.section], "Pick a lesson.");
            SharedPointer<CFontDesc> tile = face(11.5, false), row = face(12, false);
            for (size_t i = 0; i < l.rows.size() && i < names.size(); i++)
                school_button(ctx, l.rows[i], names[i], topics ? SchoolBtn::Tile : SchoolBtn::Row, true,
                              topics ? tile : row);
            if (l.lessons.w > 0)
                school_button(ctx, l.lessons, "All topics", SchoolBtn::Outline, true, button);
            if (lessons_.empty()) {
                ctx->setFont(font);
                ctx->setFontColor(c.ink);
                ctx->drawString("No lessons could be read (see the plug-in's log).",
                                CRect(body.left, body.top + 46, body.right, body.top + 66), kLeftText);
            }
            return;
        }
        const vti::Lesson &lesson = lessons_[(size_t)school_s_.lesson];
        const int n = (int)lesson.steps.size();
        const std::string part = std::to_string(school_s_.part + 1);
        std::vector<std::pair<std::string, bool>> paras; // text, dim
        std::string title, sub;
        if (school_s_.ending) {
            title = "Keep this sound?";
            sub = lesson.title + ", Part " + part;
            paras = {{"This lesson changed the sound of Part " + part +
                          ". Put back the sound it had when the lesson started, or keep what you have now.", false},
                     {"Nothing is stored on the Virus either way, and Undo still has every step.", true}};
        } else if (paused) {
            title = "Paused";
            sub = lesson.title + ", Part " + part;
            paras = {{"This lesson works on Part " + part + ", and the editor now shows Part " +
                          std::to_string(shown_part + 1) + ". The steps are about Part " + part + "'s sound.", false}};
        } else if (step) {
            title = step->title;
            sub = "Step " + std::to_string(school_s_.step + 1) + " of " + std::to_string(n) + " on Part " + part;
            paras = {{step->text, false}};
            if (school_set_at_ == std::make_pair(school_s_.lesson, school_s_.step))
                paras.push_back({school_set_kept_ <= 0 ? "Done: the lesson's sound so far is set, from a plain start sound."
                                 : school_set_kept_ == school_set_total_
                                     ? "Nothing changed: these controls are in locked sections. Unlock them to try this step."
                                     : "Partly done: " + std::to_string(school_set_kept_) +
                                           " of these values are in locked sections and stayed as they were.",
                                 true});
            if (!step->listen.empty())
                paras.push_back({"Listen for: " + step->listen, false});
            if (!step->params.empty() && !on_page)
                paras.push_back({"This control is not shown now: the sound's settings hide it (for example another "
                                 "oscillator model).", true});
        }
        { // the step's number in a circle (the question at the end and a pause: none to show)
            const CRect badge(body.left, body.top, body.left + vti::kSchoolBadge, body.top + vti::kSchoolBadge);
            const bool number = !school_s_.ending && !paused;
            ctx->setFillColor(number ? c.accent : c.bar);
            ctx->drawEllipse(badge, kDrawFilled);
            ctx->setFont(face(18, true));
            ctx->setFontColor(number ? c.paper : c.dim);
            ctx->drawString(number ? std::to_string(school_s_.step + 1).c_str() : "?", badge, kCenterText);
        }
        const double tx = body.left + vti::kSchoolBadge + 12;
        double title_size = 18; // a long title gets smaller before it is cut
        for (; title_size > 13; title_size -= 0.5) {
            ctx->setFont(face(title_size, true));
            if (ctx->getStringWidth(title.c_str()) <= body.right - tx)
                break;
        }
        ctx->setFont(face(title_size, true));
        ctx->setFontColor(c.ink);
        ctx->drawString(title.c_str(), CRect(tx, body.top + 1, body.right, body.top + 24), kLeftText);
        ctx->setFont(small);
        ctx->setFontColor(c.dim);
        ctx->drawString(sub.c_str(), CRect(tx, body.top + 24, body.right, body.top + 40), kLeftText);
        // the largest size whose text fits (as the Options window's note), above a Set step's button
        const double top = body.top + vti::kSchoolBadge + 12,
                     bottom = l.extra.w > 0    ? l.extra.y - 10
                              : l.action.w > 0 ? l.action.y - 10
                              : l.note.w > 0   ? l.note.y - 10
                                               : body.bottom;
        std::vector<std::vector<std::string>> lines;
        const double size = fit_size(13.5, top, bottom, [&](double s) {
            font->setSize(s);
            ctx->setFont(font);
            lines.clear();
            double h = 0;
            for (const auto &p : paras) {
                lines.push_back(wrap(ctx, p.first, body.getWidth()));
                h += lines.back().size() * (s * 1.45) + 6;
            }
            return h;
        });
        double y = top;
        for (size_t i = 0; i < paras.size(); i++) {
            const bool listen = paras[i].first.rfind("Listen for: ", 0) == 0; // design B's tinted box
            if (listen) {
                const double h = lines[i].size() * (size * 1.45);
                ctx->setFillColor(c.tint);
                ctx->drawRect(CRect(body.left - 6, y - 3, body.right, std::min(y + h + 3, bottom)), kDrawFilled);
                ctx->setFillColor(c.accent);
                ctx->drawRect(CRect(body.left - 6, y - 3, body.left - 3, std::min(y + h + 3, bottom)), kDrawFilled);
            }
            ctx->setFontColor(listen ? c.accent : paras[i].second ? c.dim : CColor(0x2f, 0x37, 0x47, 255));
            for (const std::string &t : lines[i]) {
                if (y + size * 1.45 <= bottom + 1)
                    ctx->drawString(t.c_str(), CRect(body.left, y, body.right, y + size * 1.45), kLeftText);
                y += size * 1.45;
            }
            y += 6;
        }
        if (school_s_.ending) {
            school_button(ctx, l.restore, "Put my sound back", SchoolBtn::Primary, true, button);
            school_button(ctx, l.keep, "Keep this sound", SchoolBtn::Outline, true, button);
            return;
        }
        if (l.action.w > 0 && step && step->kind == vti::Step::Show)
            school_button(ctx, l.action, school_show_at_ ? "Turning..." : "Show me", SchoolBtn::Primary, !school_show_at_,
                          face(13, true));
        else if (l.action.w > 0)
            school_button(ctx, l.action,
                          school_set_at_ == std::make_pair(school_s_.lesson, school_s_.step) ? "Set it again" : "Set it for me",
                          SchoolBtn::Primary, true, face(13, true));
        if (l.extra.w > 0 && step && step->kind == vti::Step::Set)
            school_button(ctx, l.extra, school_hearing_before_ ? "Hear it after" : "Hear it before",
                          school_hearing_before_ ? SchoolBtn::Dark : SchoolBtn::Outline, !school_before_.empty(),
                          face(13, true));
        if (l.extra.w > 0 && step && step->kind == vti::Step::Try && !step->params.empty()) { // the range turned
            const auto r = school_range(step->params[0]);
            const double part_done = school_try_.part(r.first, r.second);
            const bool done = school_try_.done(r.first, r.second);
            const CRect bar(l.extra.x, l.extra.y + l.extra.h - 8, l.extra.x + l.extra.w, l.extra.y + l.extra.h - 2);
            ctx->setFillColor(c.bar);
            ctx->drawRect(bar, kDrawFilled);
            ctx->setFillColor(done ? CColor(0x15, 0x80, 0x3d, 255) : c.accent);
            ctx->drawRect(CRect(bar.left, bar.top, bar.left + bar.getWidth() * part_done, bar.bottom), kDrawFilled);
            ctx->setFont(face(12, true));
            ctx->setFontColor(done ? CColor(0x15, 0x80, 0x3d, 255) : c.ink);
            const std::string say = done ? "Done: you turned it through its range."
                                         : "Turn it yourself: " + std::to_string((int)(part_done * 100)) +
                                               " % of its range so far";
            ctx->drawString(say.c_str(), CRect(l.extra.x, l.extra.y, l.extra.x + l.extra.w, bar.top - 2), kLeftText);
        }
        if (l.note.w > 0)
            school_button(ctx, l.note, school_note_ ? "Stop the note" : "Play a note",
                          school_note_ ? SchoolBtn::Dark : SchoolBtn::Outline, true, face(13, true));
        if (l.resume.w > 0)
            school_button(ctx, l.resume, "Back to Part " + part, SchoolBtn::Primary, true, button);
        if (l.next.w == 0)
            return;
        // the steps as dots, done ones and this one in the accent (only while they fit left of Back)
        const double dot = 7, gap = 6, dy = l.next.y + (l.next.h - dot) / 2;
        if (body.left + n * (dot + gap) <= l.back.x - 8)
            for (int i = 0; i < n; i++) {
                ctx->setFillColor(i <= school_s_.step ? c.accent : c.edge);
                ctx->drawEllipse(CRect(body.left + i * (dot + gap), dy, body.left + i * (dot + gap) + dot, dy + dot),
                                 kDrawFilled);
            }
        school_button(ctx, l.back, "Back", SchoolBtn::Text, school_s_.step > 0, button);
        school_button(ctx, l.next, school_s_.last(n) ? "Finish" : "Next", SchoolBtn::Dark, true, button);
    }

private:
    void settings_hover(const CPoint &p)
    {
        const vti::SettingsHit h = vti::settings_hit(settings_page_, (int)p.x, (int)p.y);
        if (h.card != settings_hover_.card || h.row != settings_hover_.row) {
            settings_hover_ = h;
            invalid();
        }
    }
    void settings_click(const CPoint &where)
    {
        const vti::SettingsHit h = vti::settings_hit(settings_page_, (int)where.x, (int)where.y);
        if (h.card < 0)
            return;
        const vti::SettingRow &r = settings_page_.cards[(size_t)h.card].rows[(size_t)h.row];
        std::vector<vti::PopupItem> items;
        for (const auto &c : r.choices)
            items.push_back({c, true});
        const std::string key = r.key;
        const CPoint at(r.box.x, r.box.y + r.box.h);
        show_list(std::move(items), r.value, 0, at, [this, key](int i) { settings_choose(key, i); });
    }
    // The skin changed: this view goes and a new one comes (VirusEditor::rebuild_view). Never from inside another
    // handler's callback that would unregister a timer (REAPER called a freed handler, round 0.8.22; nativehost aborts
    // on it): each of the two timers stops itself in its own tick, and the second to stop replaces the view, whose
    // timers are then stopped already. True when `t` is done; nothing may touch the view after a rebuild.
    bool rebuild_pending_ = false, retired_tick_ = false, retired_frame_ = false;
    bool retire(CVSTGUITimer *t, bool &done)
    {
        if (!rebuild_pending_)
            return false;
        t->stop(); // its own: allowed
        done = true;
        if (retired_tick_ && retired_frame_) {
            rebuild_pending_ = false;
            editor_->rebuild_view(options_); // deletes this view; its timer objects live on until their fire() returns
        }
        return true;
    }
    void settings_choose(const std::string &key, int i)
    {
        std::string err;
        if (key == "skin") {
            const bool modern = i == 1;
            if (modern == plugin_->modern_skin())
                return;
            if (!vti::cc::set_skin_modern(modern, err))
                plugin_->lcd_message("Skin", "not saved: " + err); // this editor still switches
            plugin_->set_modern_skin(modern);
            // never from inside this view's own event: the frame replaces the view once the event is done
            rebuild_pending_ = true; // the view's two timers retire it (retire)
            invalid();
            return;
        }
        const bool on = i == 1;
        const bool ok = key == "plugin-log" ? vti::cc::set_plugin_log(on, err) : vti::cc::set_plugin_option(key, on, err);
        if (!ok)
            plugin_->lcd_message("Setting not saved", err);
        read_settings(); // the values as the file has them now
        invalid();
    }
    // a card in the original's Config page look: grey title bar, a dark frame around a light blue panel; the Modern skin's cards
    void settings_card(CDrawContext *ctx, const vti::SetRect &r, const std::string &title, bool m)
    {
        const CRect box(r.x, r.y, r.x + r.w, r.y + r.h);
        SharedPointer<CFontDesc> f = page_font(kNormalFont, m);
        f->setStyle(kBoldFace);
        f->setSize(m ? 12 : 11);
        ctx->setFont(f);
        if (m) {
            if (auto path = owned(ctx->createRoundRectGraphicsPath(box, 6))) {
                ctx->setFillColor(CColor(0x1c, 0x1f, 0x24, 255));
                ctx->drawGraphicsPath(path, CDrawContext::kPathFilled);
                ctx->setFrameColor(CColor(0x2b, 0x30, 0x37, 255));
                ctx->setLineWidth(1);
                ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
            }
            // the skin's card title (AUDIO, INFO) as modernskin.inc draws its own: an accent mark, then spaced
            // capitals (SIZE_TEXT bold, TITLE_TRACK, the title colour)
            ctx->setFillColor(CColor(0xff, 0x5a, 0x36, 255));
            ctx->drawRect(CRect(box.left + 12, box.top + 10, box.left + 15, box.top + 20), kDrawFilled);
            f->setSize(11);
            f->setStyle(kBoldFace);
            ctx->setFont(f);
            ctx->setFontColor(CColor(0xf5, 0xf6, 0xf8, 255));
            double x = box.left + 21;
            for (char ch : title) {
                const char c[2] = {(char)toupper((unsigned char)ch), 0};
                ctx->drawString(c, CPoint(x, box.top + 19));
                x += ctx->getStringWidth(c) + 1.0;
            }
            return;
        }
        if (auto path = owned(ctx->createRoundRectGraphicsPath(box, 4))) {
            ctx->setFillColor(CColor(162, 163, 162, 255));
            ctx->drawGraphicsPath(path, CDrawContext::kPathFilled);
        }
        ctx->setFillColor(CColor(138, 139, 136, 255));
        ctx->drawRect(CRect(box.left + 2, box.top + 2, box.right - 2, box.top + vti::kSettingsTitle), kDrawFilled);
        std::string caps = title;
        for (auto &c : caps)
            c = (char)toupper((unsigned char)c);
        ctx->setFontColor(CColor(232, 234, 236, 255));
        ctx->drawString(caps.c_str(), CRect(box.left, box.top + 2, box.right, box.top + vti::kSettingsTitle), kCenterText);
        const CRect panel(box.left + 5, box.top + vti::kSettingsTitle + 3, box.right - 5, box.bottom - 5);
        if (auto path = owned(ctx->createRoundRectGraphicsPath(panel, 0.1)))
            if (auto g = owned(CGradient::create(0, 1, CColor(244, 247, 252, 255), CColor(229, 236, 247, 255))))
                ctx->fillLinearGradient(path, *g, CPoint(panel.left, panel.top), CPoint(panel.left, panel.bottom));
        ctx->setFrameColor(CColor(53, 54, 53, 255));
        ctx->setLineWidth(2);
        ctx->drawRect(panel, kDrawStroked);
    }
    void draw_settings(CDrawContext *ctx)
    {
        const bool m = canvas_.modern;
        ctx->setDrawMode(kAntiAliasing | kNonIntegralMode);
        SharedPointer<CFontDesc> font = page_font(kNormalFont, m), bold = page_font(kNormalFont, m);
        font->setSize(11);
        bold->setSize(11);
        bold->setStyle(kBoldFace);
        { // the editor dimmed (it takes no clicks meanwhile), the window with its title and close button
            const vti::SetRect &w = settings_page_.window, &x = settings_page_.close;
            const CRect box(w.x, w.y, w.x + w.w, w.y + w.h);
            ctx->setFillColor(CColor(0, 0, 0, 120));
            ctx->drawRect(getViewSize(), kDrawFilled);
            if (auto path = owned(ctx->createRoundRectGraphicsPath(box, 6))) {
                ctx->setFillColor(m ? CColor(0x14, 0x16, 0x1a, 255) : CColor(88, 90, 92, 255));
                ctx->drawGraphicsPath(path, CDrawContext::kPathFilled);
                ctx->setFrameColor(m ? CColor(0x3a, 0x3f, 0x47, 255) : CColor(30, 31, 32, 255));
                ctx->setLineWidth(1);
                ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
            }
            SharedPointer<CFontDesc> head = page_font(kNormalFont, m);
            head->setSize(13);
            head->setStyle(kBoldFace);
            ctx->setFont(head);
            ctx->setFontColor(m ? CColor(0xf5, 0xf6, 0xf8, 255) : CColor(232, 234, 236, 255));
            ctx->drawString("TI Revive Options", CRect(box.left + 14, box.top, x.x, box.top + vti::kOptionsTitle), kLeftText);
            ctx->setFrameColor(m ? CColor(0xb4, 0xba, 0xc3, 255) : CColor(232, 234, 236, 255));
            ctx->setLineWidth(1.5);
            const double cx = x.x + x.w / 2.0, cy = x.y + x.h / 2.0;
            ctx->drawLine(CPoint(cx - 4, cy - 4), CPoint(cx + 4, cy + 4));
            ctx->drawLine(CPoint(cx - 4, cy + 4), CPoint(cx + 4, cy - 4));
        }
        const CColor ink = m ? CColor(0xf2, 0xf4, 0xf6, 255) : CColor(28, 32, 40, 255);
        const CColor dim = m ? CColor(0xb4, 0xba, 0xc3, 255) : CColor(70, 74, 82, 255);
        for (size_t c = 0; c < settings_page_.cards.size(); c++) {
            const vti::SettingCard &card = settings_page_.cards[c];
            settings_card(ctx, card.r, card.title, m);
            for (size_t i = 0; i < card.rows.size(); i++) {
                const vti::SettingRow &r = card.rows[i];
                const CRect row(r.row.x, r.row.y, r.row.x + r.row.w, r.row.y + r.row.h);
                if (settings_hover_.card == (int)c && settings_hover_.row == (int)i) {
                    ctx->setFillColor(m ? CColor(0x2b, 0x30, 0x36, 255) : CColor(210, 220, 238, 255));
                    ctx->drawRect(row, kDrawFilled);
                }
                ctx->setFont(font);
                ctx->setFontColor(ink);
                ctx->drawString(r.title.c_str(), CRect(row.left + 6, row.top, r.box.x - 6, row.bottom), kLeftText);
                // the dropdown: a field with the value and an arrow key, like the Config page's menus
                const CRect box(r.box.x, r.box.y, r.box.x + r.box.w, r.box.y + r.box.h);
                if (auto path = owned(ctx->createRoundRectGraphicsPath(box, m ? 4 : 3))) {
                    ctx->setFillColor(m ? CColor(0x2c, 0x30, 0x36, 255) : CColor(216, 221, 229, 255));
                    ctx->drawGraphicsPath(path, CDrawContext::kPathFilled);
                    ctx->setFrameColor(m ? CColor(0x3a, 0x3f, 0x47, 255) : CColor(36, 57, 92, 255));
                    ctx->setLineWidth(1);
                    ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
                }
                const double kx = box.right - 16;
                ctx->drawLine(CPoint(kx, box.top + 1), CPoint(kx, box.bottom - 1));
                if (auto arrow = owned(ctx->createGraphicsPath())) {
                    const double cx = kx + 8, cy = box.top + box.getHeight() / 2;
                    arrow->beginSubpath(CPoint(cx - 4, cy - 2));
                    arrow->addLine(CPoint(cx + 4, cy - 2));
                    arrow->addLine(CPoint(cx, cy + 3));
                    arrow->closeSubpath();
                    ctx->setFillColor(m ? dim : CColor(20, 30, 50, 255));
                    ctx->drawGraphicsPath(arrow, CDrawContext::kPathFilled);
                }
                ctx->setFontColor(m ? ink : CColor(20, 30, 50, 255));
                ctx->drawString(r.choices[(size_t)r.value].c_str(), CRect(box.left + 6, box.top, kx - 2, box.bottom),
                                kLeftText);
            }
        }
        // what the setting under the mouse does, and when it applies
        const vti::SetRect &n = settings_page_.note;
        std::vector<std::pair<std::string, bool>> paras; // text, bold
        std::string title = "TI Revive";
        if (settings_hover_.card >= 0) { // the row is marked: its name is the card's title
            const vti::SettingRow &r = settings_page_.cards[(size_t)settings_hover_.card].rows[(size_t)settings_hover_.row];
            title = r.title;
            paras = {{r.hint, false}, {vti::applies_text(vti::setting_applies(r.key)), true}};
        } else
            paras = {{"TI Revive's settings. Point at one to read what it does. The Control Center's Options page has "
                      "the same; each reads them when it opens. Esc or a click beside this window closes it.", false}};
        settings_card(ctx, n, title, m);
        // the largest size whose text fits the card (as the welcome page's fit_info_page)
        const double tx = n.x + 12, tw = n.w - 24, top = n.y + vti::kSettingsTitle + (m ? 10 : 5), bottom = n.y + n.h - 5;
        std::vector<std::vector<std::string>> lines;
        const double size = fit_size(11, top, bottom, [&](double s) {
            font->setSize(s), bold->setSize(s);
            lines.clear();
            double h = 0;
            for (const auto &p : paras) {
                ctx->setFont(p.second ? bold : font);
                lines.push_back(wrap(ctx, p.first, tw));
                h += lines.back().size() * (s + 2) + 2;
            }
            return h;
        });
        double y = top;
        for (size_t i = 0; i < paras.size(); i++) {
            ctx->setFont(paras[i].second ? bold : font);
            ctx->setFontColor(ink);
            for (const std::string &l : lines[i]) {
                if (y + size + 2 <= bottom + 1)
                    ctx->drawString(l.c_str(), CRect(tx, y, tx + tw, y + size + 2), kLeftText);
                y += size + 2;
            }
            y += 2;
        }
    }
    // Once a second. The page follows this setup: a DAW may tell its block size and rate only after the editor opened, and
    // Logic's Process Buffer Range can change them later. It opens the first time for this DAW and for a new warning.
    std::vector<std::string> tips_seen_;
    int64_t tips_next_ms_ = 0;
    void tick_tips()
    {
        const int64_t now = now_ms();
        if (now < tips_next_ms_)
            return;
        tips_next_ms_ = now + 1000;
        vti::TipsPage page = vti::setup_tips(plugin_->tips_facts());
        if (tips_) {
            tips_page_ = std::move(page);
            invalid();
        } else if (!help_ && !options_ && start_pages_done() && info_checked_ && info_ == vti::InfoStart::None &&
                   !getenv("VTI_NO_SETUP_TIPS") && vti::tips_open_at_start(page, tips_seen_)) {
            // one page after the other: the start pages, then the welcome / What's New page, then these tips
            tips_page_ = std::move(page);
            tips_ = true;
            invalid();
        }
    }
    // the setup page in the same look as the welcome page: the tips as paragraphs, warnings in red; any click closes it
    void draw_tips(CDrawContext *ctx)
    {
        (void)ctx;
        vti::InfoPage p;
        p.title = tips_page_.title;
        for (const vti::Tip &t : tips_page_.tips)
            p.paras.push_back({t.text, false, t.warn});
        p.paras.push_back({"Click anywhere or press Esc to close. This page is in the ? menu."});
        draw_info(p, false);
    }

    // the welcome / What's New pages (infopage.h): the original's Info page background and buttons from the user's
    // Access files, our text where the original's text image sits. Opens with the editor once the start pages are
    // gone (never over "Syncing memory"); only its buttons (or Esc = OK) close it.
    vti::InfoStart info_ = vti::InfoStart::None;
    vti::InfoPage info_page_;
    bool info_checked_ = false;
    vti::InfoScroll info_scroll_;  // a page taller than its room (fit_info_page's scroll)
    vti::InfoRect info_track_{};   // where draw_info put the scrollbar, for the mouse
    double info_grab_ = -1;        // dragging the thumb: where it was grabbed, -1 = not
    static const char *tirevive_version() { return VTI_NATIVE_VERSION; }
    void open_info(vti::InfoStart which, bool from_menu)
    {
        const vti::InfoState st = plugin_->info_state();
        info_page_ = which == vti::InfoStart::Welcome     ? vti::welcome_page(tirevive_version())
                     : which == vti::InfoStart::LogNotice ? vti::log_notice_page()
                     : from_menu ? vti::whats_new_page("", tirevive_version()) // the menu: all notes up to this one
                                 : vti::whats_new_page(st.last_version, tirevive_version());
        if (which == vti::InfoStart::WhatsNew && info_page_.paras.empty())
            return; // nothing written for this version
        if (which == vti::InfoStart::WhatsNew && from_menu) { // #71: a newer release found, with its "New in" text
            const vti::cc::UpdateState us = vti::cc::read_update_state(); // a file read, no network
            vti::add_update_news(info_page_, vti::cc::update_available(TIREVIVE_RELEASE, us), us.newin);
        }
        if (which == vti::InfoStart::Welcome && st.last_version.empty()) {
            vti::InfoState s = st; // a new install: this version's news count as seen, the welcome stays on
            s.last_version = tirevive_version();
            plugin_->info_save_state(s);
        }
        if (tips_) // the open setup page goes away as if read (from the menu over it), so it does not come back
            close_tips();
        info_ = which;
        info_scroll_ = vti::InfoScroll(); // a new page starts at its top
        info_grab_ = -1;
        invalid();
    }
    bool start_pages_done() const
    {
        return plugin_->ui_value("VirusControl/RecallProgress", -1) >= 127 &&
               plugin_->ui_value("VirusControl/InitialSyncProgress", -1) >= 127;
    }
    void close_info(bool dont_show_again)
    {
        plugin_->info_save_state(vti::info_closed(plugin_->info_state(), info_, tirevive_version(), dont_show_again));
        info_ = vti::InfoStart::None;
        invalid();
    }
    void tick_info()
    {
        if (info_checked_ || getenv("VTI_NO_SETUP_TIPS")) // test hosts: as the setup page
            return;
        if (!start_pages_done())
            return; // after the start pages, as the original's welcome lies under them
        info_checked_ = true;
        const vti::InfoStart which = vti::info_at_start(plugin_->info_state(), tirevive_version(), plugin_->has_history());
        if (which != vti::InfoStart::None)
            open_info(which, false);
    }
    void draw_info(const vti::InfoPage &page, bool dont_show_button)
    {
        if (void *bg = canvas_.image("BG_Page_Info.png"))
            canvas_.blit(bg, 0, 0, vti::kInfoPage.x, vti::kInfoPage.y, vti::kInfoPage.w, vti::kInfoPage.h, 1.0);
        else
            canvas_.fill(vti::kInfoPage.x, vti::kInfoPage.y, vti::kInfoPage.w, vti::kInfoPage.h, {170, 172, 176, 255});
        CDrawContext *ctx = canvas_.ctx;
        const vti::InfoRect &a = vti::kInfoText;
        SharedPointer<CFontDesc> title = page_font(kNormalFont, canvas_.modern),
                                 body = page_font(kNormalFont, canvas_.modern),
                                 bold = page_font(kNormalFont, canvas_.modern);
        title->setStyle(kBoldFace);
        bold->setStyle(kBoldFace);
        title->setSize(18);
        // the largest body size whose text fits above the buttons; with several versions on What's New the older ones
        // go first (fit_info_page: they overflowed the page into the footer, 2026-11-10)
        auto measure = [&](const std::vector<vti::InfoPara> &paras, double sz) {
            body->setSize(sz), bold->setSize(sz);
            double h = 18 + 4 + sz * 0.6 * 2;
            for (const vti::InfoPara &p : paras) {
                ctx->setFont(p.bold || p.warn ? bold : body);
                h += wrap(ctx, p.text, a.w).size() * (sz + 4) + sz * 0.6;
            }
            return h;
        };
        const vti::InfoFit fit = vti::fit_info_page(page, vti::kInfoOk.y - 8 - a.y, measure);
        const double size = fit.size, lh = size + 4, gap = size * 0.6;
        const int bar = 10, text_w = fit.scroll ? a.w - bar - 8 : a.w; // a scrollbar takes the right edge
        body->setSize(size), bold->setSize(size);
        std::vector<std::vector<std::string>> lines;
        double content = 0;
        for (const vti::InfoPara &p : fit.page.paras) {
            ctx->setFont(p.bold || p.warn ? bold : body);
            lines.push_back(wrap(ctx, p.text, text_w));
            content += lines.back().size() * lh + gap;
        }
        ctx->setDrawMode(kAntiAliasing);
        double y = a.y;
        ctx->setFont(title);
        const bool m = canvas_.modern; // the Modern skin: light text on its dark page
        ctx->setFontColor(m ? CColor(242, 244, 246, 255) : CColor(20, 20, 20, 255));
        ctx->drawString(page.title.c_str(), CRect(a.x, y, a.x + a.w, y + 22), kLeftText);
        y += 22 + gap * 2;
        const double top = y, bottom = vti::kInfoOk.y - 8; // the text's room under the title, above the buttons
        if (fit.scroll && &page == &info_page_) {
            info_scroll_.set(content, bottom - top);
            info_track_ = {a.x + a.w - bar, (int)top, bar, (int)(bottom - top)};
            y -= info_scroll_.offset;
        }
        CRect old_clip;
        ctx->getClipRect(old_clip);
        ctx->setClipRect(CRect(a.x, top, a.x + a.w, bottom)); // scrolled lines end at the room's edges
        for (size_t i = 0; i < fit.page.paras.size(); i++) {
            const vti::InfoPara &p = fit.page.paras[i];
            ctx->setFont(p.bold || p.warn ? bold : body);
            ctx->setFontColor(p.warn ? (m ? CColor(255, 120, 90, 255) : CColor(150, 25, 15, 255))
                                     : (m ? CColor(214, 219, 226, 255) : CColor(25, 25, 25, 255)));
            for (const std::string &l : lines[i]) {
                if (y + lh > top && y < bottom)
                    ctx->drawString(l.c_str(), CRect(a.x, y, a.x + text_w, y + lh), kLeftText);
                y += lh;
            }
            y += gap;
        }
        ctx->setClipRect(old_clip);
        if (fit.scroll && &page == &info_page_ && info_scroll_.active()) { // track and thumb, in the page's greys
            const vti::InfoRect &t = info_track_;
            double ty, th;
            info_scroll_.thumb(ty, th);
            ctx->setFillColor(m ? CColor(48, 53, 60, 255) : CColor(140, 142, 146, 255));
            ctx->drawRect(CRect(t.x, t.y, t.x + t.w, t.y + t.h), kDrawFilled);
            ctx->setFillColor(m ? CColor(125, 132, 143, 255) : CColor(70, 72, 76, 255));
            ctx->drawRect(CRect(t.x + 1, t.y + ty, t.x + t.w - 1, t.y + ty + th), kDrawFilled);
        }
        SharedPointer<CFontDesc> foot = page_font(kNormalFont, canvas_.modern); // its own size on every page
        foot->setSize(11);
        ctx->setFont(foot);
        ctx->setFontColor(m ? CColor(180, 186, 195, 255) : CColor(60, 60, 60, 255));
        const vti::InfoRect &f = vti::kInfoFooter;
        ctx->drawString(vti::kInfoNotice, CRect(f.x, f.y, f.x + f.w, f.y + f.h), kLeftText);
        if (void *ok = canvas_.image("BTN_Ok_Red.png"))
            canvas_.blit(ok, 0, 0, vti::kInfoOk.x, vti::kInfoOk.y, vti::kInfoOk.w, vti::kInfoOk.h, 1.0);
        if (dont_show_button)
            if (void *ds = canvas_.image("BTN_Dont_Show_Again.png"))
                canvas_.blit(ds, 0, 0, vti::kInfoDontShow.x, vti::kInfoDontShow.y, vti::kInfoDontShow.w,
                             vti::kInfoDontShow.h, 1.0);
    }
    // the note follows the mouse; a pinned (clicked) one stays while the mouse is over no explained control
    // the LCD shows the control under the mouse like the original (E353); the plug-in only hears of a new one
    void lcd_hover(const CPoint &p)
    {
        const Hit h = renderer_.hit_test((int)p.x, (int)p.y);
        if (h.element == lcd_hit_.element && h.part == lcd_hit_.part)
            return;
        lcd_hit_ = h;
        plugin_->hover(h.element ? h.element->get("Parameter") : std::string(), h.part); // the timer repaints the LCD
    }
    void help_hover(const CPoint &p)
    {
        Hit h = renderer_.help_hit_test((int)p.x, (int)p.y); // disabled controls too (with the reason)
        HelpText t;
        if (!(h.element && help_for(help_key(*h.element), t)))
            h = Hit{};
        if (h.element != help_hit_.element || h.part != help_hit_.part) {
            help_hit_ = h;
            invalid();
        }
    }
    // the note of a control: its parameter's, the filter and envelope displays their own (they share the parameter
    // with the knob around them)
    static std::string help_key(const Element &e)
    {
        if (EditorRenderer::is_filter_display(e))
            return "VirusControl/Filter Display";
        if (e.type == "ADSTREnvelope")
            return "VirusControl/Envelope Display";
        return e.get("Parameter");
    }
    static bool help_navigates(const std::string &param)
    {
        return param == "VirusControl/SelectedPage" || param == "VirusControl/SelectedUtilityPage" ||
               param == "VirusControl/Selected Section" || param == "Multi Parameters/Panel Part" ||
               param == "Envelope/Select";
    }
    static std::vector<std::string> wrap(CDrawContext *ctx, const std::string &text, double width)
    {
        std::vector<std::string> lines;
        std::string line, word;
        auto flush_word = [&]() {
            if (word.empty())
                return;
            std::string tryline = line.empty() ? word : line + " " + word;
            if (!line.empty() && ctx->getStringWidth(tryline.c_str()) > width) {
                lines.push_back(line);
                line = word;
            } else
                line = tryline;
            word.clear();
        };
        for (char ch : text) {
            if (ch == ' ')
                flush_word();
            else
                word += ch;
        }
        flush_word();
        if (!line.empty())
            lines.push_back(line);
        return lines;
    }
    CRect help_hint_r_; // where draw_help put the hint (draw_note keeps clear of it)
    // the help mode's colours: the original look's blue, or the Modern skin's accent on its dark cards
    struct HelpLook {
        CColor frame, hot, box, box_edge, hint_text, title, text;
        double radius; // of the controls' frames (0: square, the original look)
    };
    HelpLook help_look() const
    {
        if (canvas_.modern)
            return {CColor(255, 90, 54, 110), CColor(255, 90, 54, 255), CColor(28, 31, 36, 245),
                    CColor(58, 63, 71, 255),  CColor(242, 244, 246, 255), CColor(255, 255, 255, 255),
                    CColor(200, 205, 212, 255), 3};
        return {CColor(120, 190, 255, 150), CColor(120, 190, 255, 255), CColor(24, 26, 32, 240),
                CColor(20, 22, 28, 230),    CColor(220, 230, 240, 255), CColor(255, 255, 255, 255),
                CColor(215, 222, 232, 255), 0};
    }
    // a control's frame in the help mode: square in the original look, rounded with the Modern skin
    void help_frame(CDrawContext *ctx, const CRect &r, double radius)
    {
        if (radius > 0)
            if (auto path = owned(ctx->createRoundRectGraphicsPath(r, radius))) {
                ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
                return;
            }
        ctx->drawRect(r, kDrawStroked);
    }
    void draw_help(CDrawContext *ctx)
    {
        const HelpLook look = help_look();
        ctx->setLineWidth(1);
        ctx->setDrawMode(look.radius > 0 ? CDrawMode(kAntiAliasing | kNonIntegralMode) : CDrawMode(kAntiAliasing));
        HelpText t;
        for (auto &c : renderer_.visible_controls(true))
            if (help_for(help_key(*c.element), t)) {
                ctx->setFrameColor(look.frame);
                help_frame(ctx, CRect(c.x + 0.5, c.y + 0.5, c.x + c.element->w - 0.5, c.y + c.element->h - 0.5),
                           look.radius);
            }
        const CRect view(0, 0, getViewSize().getWidth(), getViewSize().getHeight());
        // the hint, above the "?" button
        auto q = renderer_.param_rects("VirusControl/Help Menu");
        SharedPointer<CFontDesc> font = page_font(kNormalFontSmall, canvas_.modern);
        SharedPointer<CFontDesc> bold = page_font(kNormalFontSmall, canvas_.modern);
        bold->setStyle(kBoldFace);
        ctx->setFont(font);
        const char *hint = "Help: point at a control, click to keep the note. Esc or ? to leave.";
        double hw = ctx->getStringWidth(hint) + 12;
        double hx = q.empty() ? view.right - hw - 4 : std::min<double>(view.right - hw - 4, q[0][0] + q[0][2] - hw);
        double hy = q.empty() ? view.bottom - 40 : q[0][1] - 20;
        // the Modern skin: in the bottom bar's free space, between its last control (the display) and the padlock
        // beside "?", on two lines if one does not fit (it covered the display's controls); without room above "?"
        // as in the original look
        std::vector<std::string> lines{hint};
        double lh = 16;
        if (canvas_.modern && !q.empty()) {
            auto lock = renderer_.param_rects(kGlobalLock);
            const double right = (lock.empty() ? q[0][0] : lock[0][0]) - 8, top = q[0][1], bottom = q[0][1] + q[0][3];
            double left = 0;
            for (const Hit &c : renderer_.visible_controls(true)) {
                const double cr = c.x + c.element->w;
                if (c.y < bottom && c.y + c.element->h > top && cr <= right && cr > left)
                    left = cr;
            }
            left += 8;
            const std::string one = "Help: point at a control,", two = "click to keep the note. Esc or ? to leave.";
            const double w2 = std::max(ctx->getStringWidth(one.c_str()), ctx->getStringWidth(two.c_str())) + 16;
            if (hw <= right - left)
                hx = right - hw, hy = top + (q[0][3] - 18) / 2.0, lh = 18;
            else if (w2 <= right - left) // 30 px high, centred on "?": inside the 34 px bar
                lines = {one, two}, hw = w2, hx = right - hw, lh = 13, hy = top + (q[0][3] - 2 * lh - 4) / 2.0;
        }
        CRect hint_r(hx, hy, hx + hw, hy + lh * lines.size() + (lines.size() > 1 ? 4 : 0));
        help_hint_r_ = hint_r; // the notes keep clear of it
        if (canvas_.modern) {
            if (auto path = owned(ctx->createRoundRectGraphicsPath(hint_r, lines.size() > 1 ? 7 : lh / 2))) {
                ctx->setFillColor(look.box);
                ctx->drawGraphicsPath(path, CDrawContext::kPathFilled);
                ctx->setFrameColor(look.box_edge);
                ctx->setLineWidth(1);
                ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
            }
        } else {
            ctx->setFillColor(look.box_edge);
            ctx->drawRect(hint_r, kDrawFilled);
        }
        ctx->setFontColor(look.hint_text);
        for (size_t i = 0; i < lines.size(); i++) {
            const double ly = hint_r.top + (lines.size() > 1 ? 2 : 0) + lh * i;
            ctx->drawString(lines[i].c_str(), CRect(hint_r.left, ly, hint_r.right, ly + lh), kCenterText);
        }
        if (!q.empty()) {
            ctx->setFrameColor(look.hot);
            ctx->setLineWidth(2);
            help_frame(ctx, CRect(q[0][0], q[0][1], q[0][0] + q[0][2], q[0][1] + q[0][3]),
                       look.radius ? q[0][2] / 2.0 : 0); // the Modern "?" key is round
        }
        draw_note(ctx, help_pin_, font, bold);
        if (help_hit_.element != help_pin_.element || help_hit_.part != help_pin_.part)
            draw_note(ctx, help_hit_, font, bold); // over the clicked one
    }
    // one control's frame and note: title + wrapped text, below the control if it fits, else above
    void draw_note(CDrawContext *ctx, const Hit &n, CFontDesc *font, CFontDesc *bold)
    {
        HelpText t;
        if (!n.element || !help_for(help_key(*n.element), t))
            return;
        const HelpLook look = help_look();
        const CRect view(0, 0, getViewSize().getWidth(), getViewSize().getHeight());
        const Element &e = *n.element;
        CRect cr(n.x, n.y, n.x + e.w, n.y + e.h);
        ctx->setFrameColor(look.hot);
        ctx->setLineWidth(2);
        help_frame(ctx, cr, look.radius);
        // kept inside the editor
        const double w = 260, pad = 8, lh = 14;
        ctx->setFont(font);
        auto lines = wrap(ctx, t.text, w - 2 * pad);
        if (n.inactive) { // why it is greyed out now: the condition of the page that shows it, or the parameters
                          // its own condition tests
            std::string why = n.disabled ? inactive_reason(n.why) : depends_reason(n.depends);
            for (auto &l : wrap(ctx, why.empty() ? "Inactive with the current settings." : "Inactive now: " + why + ".",
                                w - 2 * pad))
                lines.push_back(l);
        }
        double h = pad * 2 + lh * (1 + lines.size()) + 2;
        double x = std::max(4.0, std::min(view.right - w - 4, cr.left));
        double y = cr.bottom + 6 + h <= view.bottom - 4 ? cr.bottom + 6 : std::max(4.0, cr.top - 6 - h);
        CRect box(x, y, x + w, y + h);
        if (box.rectOverlap(help_hint_r_)) // above the hint in the bottom bar, not over it
            box.offset(0, std::max(4.0, help_hint_r_.top - 4 - h) - y), y = box.top;
        if (auto path = owned(ctx->createRoundRectGraphicsPath(box, 6))) {
            ctx->setFillColor(look.box);
            ctx->drawGraphicsPath(path, CDrawContext::kPathFilled);
            ctx->setFrameColor(look.hot);
            ctx->setLineWidth(1);
            ctx->drawGraphicsPath(path, CDrawContext::kPathStroked);
        }
        ctx->setFont(bold);
        ctx->setFontColor(look.title);
        ctx->drawString(t.title.c_str(), CRect(x + pad, y + pad, x + w - pad, y + pad + lh), kLeftText);
        ctx->setFont(font);
        ctx->setFontColor(look.text);
        for (size_t i = 0; i < lines.size(); i++) {
            double ly = y + pad + lh * (i + 1) + 2;
            ctx->drawString(lines[i].c_str(), CRect(x + pad, ly, x + w - pad, ly + lh), kLeftText);
        }
    }
    EditorRenderer::ArpGrab arp_grab_; // ArpEdit: the grabbed step and what is dragged (E371)
    int arp_len0_ = 0, arp_vel0_ = 0;  // its length and velocity when grabbed
    // filter / envelope display drag (E371, E372): the grab (renderer graph_grabs index), where its handle and the
    // mouse were at the (re)anchor
    int graph_handle_ = -1;
    double graph_hx_ = 0, graph_hy_ = 0, graph_mx_ = 0, graph_my_ = 0;
    bool graph_fine_ = false;
    void graph_anchor(const EditorRenderer::GraphHandle &gh, const CPoint &m, bool fine)
    {
        graph_hx_ = gh.x, graph_hy_ = gh.y, graph_mx_ = m.x, graph_my_ = m.y, graph_fine_ = fine;
    }
    bool ring_grab_ = false;   // this drag holds a ring knob's dot (ringdrag.h)
    DragSend drag_sent_;       // a drag sends a value once, not on every mouse move (dragsend.h)
    KnobWheel knob_wheel_;     // wheel over the hovered control (knobwheel.h)
    void drag_set(const std::string &path, int part, int value)
    {
        if (drag_sent_.changed(path, part, value)) {
            plugin_->ui_drag_begin(); // a real drag: one host gesture until the mouse up (audit #10)
            plugin_->ui_set(path, part, value);
        }
    }
    int edit_part_ = 0;
    std::string edit_param_; // edit_name: the REMOTE page field being edited, empty for a patch name
    int edit_bank_ = -1, edit_prog_ = -1; // edit_browser_name: the RAM slot being renamed (-1: none)
    std::vector<std::array<int, 5>> meter_rects_; // the part strips' meters, {part, x, y, w, h}
    EditorRenderer::Deps deps_;      // what the controls read (filled by full repaints)
    struct StaticLayer {
        std::vector<const Element *> key; // the visible conditional static elements (page, modes, ...)
        SharedPointer<CBitmap> bg;        // the static layer drawn with them
    };
    std::list<StaticLayer> statics_;   // front = current; the last 8 pages
    std::vector<std::string> preload_; // the skin's bitmaps, loaded a few per idle tick (first page visits)
    size_t preload_pos_ = 0;
    bool editing_search_ = false;
    CRect search_rect_;

    // the last entry under "Personal Libraries" in the patch and bank menus, as in the original (E217)
    static constexpr const char *kCreateLibrary = "Create Empty Library";
    static constexpr const char *kGlobalLock = "VirusControl/Global Section Lock Indicator"; // the padlock next to "?"

    // the original's save dialog for it: title, filter, the library folder and "New Library.mid"; the file is written
    // when the dialog ends with a name
    void create_library_dialog()
    {
        auto *fs = CNewFileSelector::create(getFrame(), CNewFileSelector::kSelectSaveFile);
        if (!fs)
            return;
        fs->setTitle("Save empty library as...");
        fs->addFileExtension(CFileExtension("Virus TI Patch Libraries", "mid"));
        const std::string dir = vti::library_dir(), name = "New Library.mid";
        std::error_code ec;
        std::filesystem::create_directories(vti::u8path(dir), ec);
#if defined(_WIN32) || defined(__APPLE__)
        fs->setInitialDirectory(dir.c_str());
        fs->setDefaultSaveName(name.c_str());
#else
        fs->setInitialDirectory(vti::u8str(vti::u8path(dir) / vti::u8path(name)).c_str()); // zenity/kdialog: a full path
#endif
        Steinberg::IPtr<VirusPlugin> plugin(plugin_); // the macOS sheet ends later: the instance stays until then
        fs->run([plugin](CNewFileSelector *sel) {
            if (sel->getNumSelectedFiles() == 1)
                plugin->create_library(sel->getSelectedFile(0));
        });
        fs->forget();
    }

    // LOAD / SAVE like the original: "<device> > RAM A.. (SAVE: RAM only) > 000 Name" and "Personal Libraries"
    void patch_menu(const Hit &h, const CPoint &where, bool save)
    {
        std::vector<vti::PopupItem> dev;
        for (int b = 0; b < (save ? 4 : plugin_->bank_count()); b++) {
            std::vector<vti::PopupItem> patches;
            for (int p = 0; p < 128; p++) {
                char t[40];
                snprintf(t, sizeof t, "%03d %s", p, plugin_->bank_patch(b, p).c_str());
                patches.push_back({t});
            }
            dev.push_back({VirusPlugin::bank_name(b), true, std::move(patches)});
        }
        // the library menus (E307): "Personal Libraries", and "User" / "Public Libraries" when they hold one; SAVE
        // can also append. libs: the path below a library menu (menu's position first) -> library
        const auto menus = plugin_->library_menus();
        std::vector<std::vector<vti::PopupItem>> lib;
        auto libs = std::make_shared<std::map<std::vector<int>, int>>(library_tree(menus, lib, [this, save](int i) {
            std::vector<vti::PopupItem> patches;
            for (int p = 0; p < plugin_->library_size(i); p++) {
                char t[40];
                snprintf(t, sizeof t, "%03d %s", p, plugin_->bank_patch(VirusPlugin::LIB_BASE + i, p).c_str());
                patches.push_back({t});
            }
            if (save && plugin_->library_size(i) < 128) {
                char t[40];
                snprintf(t, sizeof t, "%03d (new)", plugin_->library_size(i));
                patches.push_back({t});
            }
            if (patches.empty()) // an empty library: a greyed placeholder keeps it a submenu
                patches.push_back({"(empty)", false});
            return vti::PopupItem("", true, std::move(patches));
        }));
        int create = -1; // only SAVE has it, last in "Personal Libraries" after a separator (0x180041a10, E297 (C))
        if (save) {
            lib[0].push_back(vti::PopupItem::line());
            create = (int)lib[0].size();
            lib[0].push_back({kCreateLibrary});
        }
        std::vector<vti::PopupItem> items;
        int part = h.part;
        // LOAD only: "Init Patch" (our own), then like the original (E220) "Revert to "<name>"" after a load,
        // "Recently Used" > "<n> <name>" (n = the entry's position in this menu), then a separator
        int revert = -1, recent = -1, init = -1;
        if (!save) {
            // TI Revive's own addition (#14): start a sound from scratch
            if (plugin_->has_init_patch()) {
                init = (int)items.size();
                items.push_back({"Init Patch"});
            }
            const std::string rn = plugin_->revert_name(part);
            if (!rn.empty()) {
                revert = (int)items.size();
                items.push_back({"Revert to \"" + rn + "\""});
            }
            std::vector<vti::PopupItem> used;
            auto names = plugin_->recent_names(part);
            for (size_t i = 0; i < names.size(); i++)
                used.push_back({std::to_string(i + (revert >= 0 ? 1 : 0)) + " " + names[i]});
            if (!used.empty()) {
                recent = (int)items.size();
                items.push_back({"Recently Used", true, std::move(used)});
            }
            if (!items.empty())
                items.push_back(vti::PopupItem::line());
        }
        const int devi = (int)items.size(), libi = devi + 1;
        items.push_back({plugin_->device_name(), true, std::move(dev)});
        for (size_t m = 0; m < menus.size(); m++)
            items.push_back({menus[m], true, std::move(lib[m])});
        show_popup(std::move(items), -1, 0, where,
                   [this, part, save, libs, create, revert, recent, init, devi, libi](const std::vector<int> &path) {
            if (path.empty())
                return;
            if (path.size() == 1 && path[0] == init) {
                plugin_->init_patch(part);
                invalid();
                return;
            }
            if (path == std::vector<int>{libi, create}) {
                create_library_dialog();
                return; // as after save_logs_dialog: this view may be gone
            }
            if (path.size() == 1 && path[0] == revert) {
                plugin_->revert_patch(part);
                invalid();
                return;
            }
            if (path.size() == 2 && path[0] == recent) {
                plugin_->load_recent(part, path[1]);
                invalid();
                return;
            }
            if (path.size() < 3)
                return;
            int bank = -1, slot = path.back();
            if (path[0] == devi && path.size() == 3)
                bank = path[1];
            else if (path[0] >= libi) {
                std::vector<int> at(path.begin() + 1, path.end() - 1);
                at.insert(at.begin(), path[0] - libi);
                auto it = libs->find(at);
                if (it != libs->end())
                    bank = VirusPlugin::LIB_BASE + it->second;
            }
            if (bank < 0)
                return;
            if (save && bank >= VirusPlugin::LIB_BASE)
                plugin_->store_to_library(part, bank - VirusPlugin::LIB_BASE, slot);
            else if (save)
                plugin_->store_patch(part, bank, slot);
            else
                plugin_->load_patch_remembered(bank, slot, part);
            invalid();
        });
    }

    // the libraries of the patch and bank menus: their submenus per library menu (Personal Libraries, ...) and menu's
    // position + index path -> library; `entry` makes library i's item. Entries are only appended, so the map's order
    // is the order the menu lists them in
    std::map<std::vector<int>, int> library_tree(const std::vector<std::string> &menus,
                                                 std::vector<std::vector<vti::PopupItem>> &lib,
                                                 const std::function<vti::PopupItem(int)> &entry)
    {
        std::map<std::vector<int>, int> libs;
        lib.assign(menus.size(), {});
        std::vector<std::map<std::string, std::vector<int>>> folders(menus.size());
        for (int i = 0; i < plugin_->library_count(); i++) {
            const int m = (int)(std::find(menus.begin(), menus.end(), plugin_->library_root(i)) - menus.begin());
            if (m >= (int)menus.size())
                continue;
            auto at = vti::popup_add_path(lib[m], plugin_->library_name(i), entry(i), folders[m]);
            at.insert(at.begin(), m);
            libs[at] = i;
        }
        return libs;
    }

    // the banks in the bank menu's order: the Virus' banks, then the libraries (the arrows step through it, #19)
    std::vector<int> bank_menu_order()
    {
        std::vector<int> order;
        for (int b = 0; b < plugin_->bank_count(); b++)
            order.push_back(b);
        std::vector<std::vector<vti::PopupItem>> lib;
        for (auto &kv : library_tree(plugin_->library_menus(), lib, [](int) { return vti::PopupItem(""); }))
            order.push_back(VirusPlugin::LIB_BASE + kv.second);
        return order;
    }

    // the browser's bank selector: "<device> > RAM A .. ROM Z" and the library menus (E307)
    void bank_menu(const Hit &h, const CPoint &where)
    {
        std::vector<vti::PopupItem> dev;
        for (int b = 0; b < plugin_->bank_count(); b++)
            dev.push_back({VirusPlugin::bank_name(b)});
        const auto menus = plugin_->library_menus();
        std::vector<std::vector<vti::PopupItem>> lib;
        auto libs = std::make_shared<std::map<std::vector<int>, int>>(
            library_tree(menus, lib, [](int) { return vti::PopupItem(""); }));
        // the browser's bank menu has no "Create Empty Library" (only SAVE has, E297 (C))
        std::vector<vti::PopupItem> items;
        items.push_back({plugin_->device_name(), true, std::move(dev)});
        for (size_t m = 0; m < menus.size(); m++)
            items.push_back({menus[m], true, std::move(lib[m])});
        std::string param = h.element->get("Parameter");
        show_popup(std::move(items), -1, 0, where, [this, param, libs](const std::vector<int> &path) {
            if (path.size() == 2 && path[0] == 0)
                plugin_->ui_set(param, -1, path[1]);
            else if (path.size() >= 2 && path[0] >= 1) {
                std::vector<int> at(path.begin() + 1, path.end());
                at.insert(at.begin(), path[0] - 1);
                auto it = libs->find(at);
                if (it != libs->end())
                    plugin_->ui_set(param, -1, VirusPlugin::LIB_BASE + it->second);
            }
            invalid();
        });
    }

    void category_menu(const CPoint &where)
    {
        // the original's list: "All" + the categories in alphabetical order (editordevice "Val Name Category Filter")
        std::vector<vti::PopupItem> items;
        auto vl = plugin_->editor_device().valuelists.find("Val Name Category Filter");
        if (vl != plugin_->editor_device().valuelists.end())
            for (auto &en : vl->second.entries)
                items.push_back({en.text, true});
        else
            items.push_back({"All", true});
        int cur = plugin_->ui_value("Repository Actions/Category Filter", -1);
        const int per_column = EditorRenderer::menu_items_per_column(items.size());
        show_list(std::move(items), cur, per_column, where, [this](int i) {
            plugin_->ui_set("Repository Actions/Category Filter", -1, i);
            invalid();
        });
    }

    // our popup (PopupView) at the editor point `where`; `chosen` gets the entry's path (one index
    // for a list without submenus)
    void show_popup(std::vector<vti::PopupItem> items, int checked, int per_column, const CPoint &where,
                    std::function<void(const std::vector<int> &)> chosen)
    {
        CRect area = getViewSize();
        PopupView::open(getFrame(), area, editor_->content_scale(), editor_->user_zoom(), canvas_.modern,
                        std::move(items), checked, per_column, where, std::move(chosen));
    }
    void show_list(std::vector<vti::PopupItem> items, int checked, int per_column, const CPoint &where,
                   std::function<void(int)> chosen)
    {
        show_popup(std::move(items), checked, per_column, where,
                   [chosen](const std::vector<int> &path) { chosen(path.front()); });
    }

    void edit_search(const Hit &h)
    {
        auto *f = getFrame();
        if (!f)
            return;
        if (editing_search_)
            return;
        editing_search_ = true;
        // the field of the layout (the magnifier button left of it opens the same field)
        const Element *field = h.element;
        if (field->type != "SearchEdit")
            for (auto &rc : renderer_.param_rects("Repository Actions/Search"))
                if (rc[2] > rc[3] * 2) { // the wide one is the text field
                    search_rect_ = CRect(rc[0], rc[1], rc[0] + rc[2], rc[1] + rc[3]);
                    field = nullptr;
                }
        CRect r = field ? CRect(h.x, h.y, h.x + field->w, h.y + field->h) : search_rect_;
        auto *te = new CTextEdit(r, this, 0, plugin_->search().c_str());
        te->setBackColor(CColor(224, 232, 240, 255)); // close to the LCD field, system font like the name edit
        te->setFrameColor(CColor(224, 232, 240, 255));
        te->setFontColor(CColor(20, 40, 120, 255));
        te->setFont(kNormalFontSmall);
        te->setHoriAlign(kLeftText);
        te->setImmediateTextChange(true);
        te->registerTextEditListener(this);
        f->addView(te);
        te->takeFocus();
    }
    // the part's patch name, or with `param` a REMOTE page text field (Template Name, Knob Name, MIDI String)
    void edit_name(const Hit &h, const std::string &param = {})
    {
        auto *f = getFrame();
        if (!f)
            return;
        edit_part_ = h.part;
        edit_param_ = param;
        edit_bank_ = -1;
        editing_search_ = false;
        CRect r(h.x, h.y, h.x + h.element->w, h.y + h.element->h);
        std::string text = param.empty() ? plugin_->patch_name(h.part) : plugin_->live_text(param);
        auto *te = new CTextEdit(r, this, 0, text.c_str());
        te->setBackColor(CColor(255, 255, 255, 255)); // the original: white field, system font
        te->setFontColor(CColor(0, 0, 0, 255));
        te->setFrameColor(CColor(255, 255, 255, 255));
        // a font that fits the field: the patch name's is 10 px high, 12 pt overflowed it on macOS (textfield.h)
        te->setFont(makeOwned<CFontDesc>(kSystemFont->getName(), text_field_font(r.getHeight())));
        if (!param.empty()) { // the REMOTE page's fields (10-13 px): the text from the left
            te->setHoriAlign(kLeftText);
            te->setTextInset(CPoint(1, 0));
        }
        te->registerTextEditListener(this);
        f->addView(te);
        te->takeFocus();
    }

    // Alt+Click on a RAM entry in the browser: a field over the entry (the browser table's geometry,
    // EditorRenderer::patch_browser), committed like the part name's
    void edit_browser_name(const Hit &h, int bank, int prog)
    {
        auto *f = getFrame();
        if (!f)
            return;
        edit_bank_ = bank, edit_prog_ = prog;
        edit_param_.clear();
        editing_search_ = false;
        const int nx = h.x + 21 + (prog / 16) * 84, ny = h.y + 1 + (prog % 16) * 11;
        CRect r(nx - 2, ny - 1, nx + 61, ny + 11);
        std::string text = plugin_->bank_patch(bank, prog);
        auto *te = new CTextEdit(r, this, 0, text.c_str());
        te->setBackColor(CColor(255, 255, 255, 255));
        te->setFontColor(CColor(0, 0, 0, 255));
        te->setFrameColor(CColor(255, 255, 255, 255));
        te->setFont(makeOwned<CFontDesc>(kSystemFont->getName(), text_field_font(r.getHeight())));
        te->setHoriAlign(kLeftText);
        te->setTextInset(CPoint(1, 0));
        te->registerTextEditListener(this);
        f->addView(te);
        te->takeFocus();
    }

    // a menu control's popup, anchored at the control like the original's (not at the mouse)
    void open_menu(const Hit &h)
    {
        const std::string &param = h.element->get("Parameter");
        auto [ax, ay] = EditorRenderer::menu_anchor(h);
        CPoint at(ax, ay);
        if (param == "Repository Actions/Current Patch" || param == "Repository Actions/Current Patch Save Action")
            patch_menu(h, at, param == "Repository Actions/Current Patch Save Action");
        else if (param.rfind("Browser ", 0) == 0)
            bank_menu(h, at);
        else if (param == "Repository Actions/Category Filter")
            category_menu(at);
        else if (param == "Remote Templates/Knob Template")
            knob_template_menu(at);
        else if (param == "Repository Actions/Load Template File" || param == "Repository Actions/Save Template File")
            template_file_menu(at, param == "Repository Actions/Save Template File");
        else if (param == "Remote Templates/MIDI Channel Behaviour") // code-defined in the original (E196)
            show_list({{"Disable MIDI channel"}, {"Enable MIDI Channel"}}, plugin_->ui_value(param, -1), 0, at,
                      [this, param](int i) {
                          plugin_->ui_set(param, -1, i);
                          invalid();
                      });
        else
            popup_menu(h, at);
    }

    // REMOTE page: the original's knob templates ("/" = submenu, E197); a choice fills the selected knob's MIDI string
    // like the original's (0x18008b020) and sends that knob's record
    void knob_template_menu(const CPoint &where)
    {
        auto list = std::make_shared<std::vector<KnobTemplate>>(plugin_->knob_templates());
        if (list->empty())
            return;
        std::vector<vti::PopupItem> items;
        std::map<std::string, std::vector<int>> folders;
        auto index = std::make_shared<std::map<std::vector<int>, int>>(); // menu path -> entry
        for (int i = 0; i < (int)list->size(); i++)
            (*index)[vti::popup_add_path(items, (*list)[i].name, {""}, folders)] = i;
        show_popup(std::move(items), -1, 0, where, [this, list, index](const std::vector<int> &path) {
            auto it = index->find(path);
            if (it == index->end())
                return;
            plugin_->set_remote_text("Remote Templates/MIDI String", (*list)[it->second].midi);
            invalid();
        });
    }

    // REMOTE page LOAD / SAVE like the original's (E198): "Personal Libraries" and "Personal Remote Templates" with
    // their template files (sub folders as submenus, only folders with templates); SAVE also offers a new file under
    // Personal Remote Templates (" Save as new Template.." in the original). LOAD sends the template (E200).
    void template_file_menu(const CPoint &where, bool save)
    {
        auto files = std::make_shared<std::vector<std::string>>(); // full paths; "" = a new file
        std::vector<vti::PopupItem> items;
        std::map<std::string, std::vector<int>> folders;
        auto index = std::make_shared<std::map<std::vector<int>, int>>(); // menu path -> entry of `files`
        for (auto &[name, dir] : plugin_->remote_template_folders()) {
            const bool own = name == "Personal Remote Templates";
            auto list = vti::remote_template_files(dir);
            if (list.empty() && !(save && own))
                continue;
            if (save && own) {
                files->push_back("");
                (*index)[vti::popup_add_path(items, name + "/Save as new Template..", {""}, folders)] =
                    (int)files->size() - 1;
            }
            for (auto &f : list) {
                files->push_back(vti::u8str(vti::u8path(dir) / vti::u8path(f)));
                (*index)[vti::popup_add_path(items, name + "/" + vti::remote_template_name(f), {""}, folders)] =
                    (int)files->size() - 1;
            }
        }
        if (items.empty())
            items.push_back({"(none)", false});
        show_popup(std::move(items), -1, 0, where, [this, files, index, save](const std::vector<int> &path) {
            auto it = index->find(path);
            if (it == index->end())
                return;
            if (save)
                plugin_->save_remote_template((*files)[it->second]);
            else
                plugin_->load_remote_template((*files)[it->second]);
            invalid();
        });
    }

    // a parameter's valuelist as a popup at the control; the choice sets the parameter
    void popup_menu(const Hit &h, const CPoint &where)
    {
        const std::string param = h.element->get("Parameter");
        const Parameter *p = plugin_->conditions().find(param);
        if (!p)
            return;
        std::vector<vti::PopupItem> items;
        std::vector<int> values;
        int current = plugin_->ui_value(param, h.part), index = -1;
        for (auto &[v, t] : renderer_.menu_entries(param)) { // the list's order (mapped lists: index, not value)
            if (v == current)
                index = (int)values.size();
            // "-G": the original's marker for an entry shown greyed (e.g. "-GUSB3 L+R" while the third USB output is
            // off, E158) - disabled here, without the marker
            const bool grey = t.rfind("-G", 0) == 0;
            items.push_back({grey ? t.substr(2) : t, !grey});
            values.push_back(v);
        }
        int part = h.part;
        const int per_column = EditorRenderer::menu_items_per_column(values.size()); // 4 x 25 wavetables
        show_list(std::move(items), index, per_column, where, [this, param, part, values](int r) {
            if (r >= 0 && r < (int)values.size()) {
                plugin_->ui_set(param, part, values[r]);
                invalid();
            }
        });
    }

    VirusPlugin *plugin_;
    VirusEditor *editor_;

    // a pane's selection as the renderer frames it (only while the pane shows `bank`)
    void show_selection(int pane, int bank) { renderer_.selected[pane] = {bank, browser_sel_.framed(pane, bank)}; }

    // a pane that switched banks (its dropdown, up/down) loses its selection: the original keeps none per bank (E318)
    void drop_switched_selections()
    {
        for (auto &[pane, param] : pane_param_) {
            const int bank = plugin_->ui_value(param, -1);
            auto it = renderer_.selected.find(pane);
            if (it != renderer_.selected.end() && it->second.first != bank) {
                browser_sel_.at(pane, bank);
                show_selection(pane, bank);
            }
        }
    }

    static bool is_library(int bank) { return bank >= VirusPlugin::LIB_BASE && bank != VirusPlugin::SEARCH_BANK; }

    // while dragging: the dragged browser entries and the slot under the cursor (if it takes the drop) drawn
    // highlighted like the original's (E298 (L7)); a part's patch name only highlights its target slot
    void drag_highlight(int x, int y)
    {
        std::map<int, std::set<int>> hl;
        const bool from_browser = drag_.element && drag_.element->type == "PatchBrowser" && dnd_prog_ >= 0;
        if (from_browser) {
            auto items = browser_sel_.at(dnd_pane_, dnd_bank_).items();
            hl[dnd_bank_] = items.empty() ? std::set<int>{dnd_prog_} : std::set<int>(items.begin(), items.end());
        }
        Hit t = renderer_.hit_test(x, y);
        if (t.element && t.element->type == "PatchBrowser") {
            const int bank = plugin_->ui_value(t.element->get("Parameter"), -1), slot = EditorRenderer::browser_entry(t, x, y);
            if (slot >= 0 && ((bank >= 0 && bank < 4) || is_library(bank)))
                hl[bank].insert(slot);
        }
        if (hl != renderer_.highlighted) {
            renderer_.highlighted = std::move(hl);
            invalid();
        }
    }

    // the dragged selection dropped on a browser slot: onto a RAM bank or a personal library it is written into the
    // positions from there on (E294, E298), within the same bank/library it swaps places with them (E297, E298);
    // ROM and the search results take no drop
    void drop_on_browser(const Hit &t, int x, int y)
    {
        const int bank = plugin_->ui_value(t.element->get("Parameter"), -1), slot = EditorRenderer::browser_entry(t, x, y);
        const bool ram = bank >= 0 && bank < 4;
        if ((!ram && !is_library(bank)) || slot < 0)
            return;
        auto programs = browser_sel_.at(dnd_pane_, dnd_bank_).items();
        if (programs.empty())
            programs = {dnd_prog_};
        if (ram && bank == dnd_bank_)
            plugin_->swap_in_ram(bank, programs, slot);
        else if (ram)
            plugin_->drop_to_ram(dnd_bank_, programs, bank, slot);
        else if (bank == dnd_bank_)
            plugin_->swap_in_library(bank - VirusPlugin::LIB_BASE, programs, slot);
        else
            plugin_->drop_to_library(dnd_bank_, programs, bank - VirusPlugin::LIB_BASE, slot);
    }

    // the original's browser menu (E294 (4), E297, E302): "Undo last operation" when there is something to undo,
    // then for RAM "Download entire bank from Virus TI" and "Sort alphabetically", for a personal library "Delete
    // selection" (with a selection) and "Sort alphabetically". Entries that do not apply are left out, not greyed
    void browser_menu(const Hit &h, const CPoint &where)
    {
        const int bank = plugin_->ui_value(h.element->get("Parameter"), -1);
        const int pane = EditorRenderer::browser_pane(h.element->get("Parameter"));
        const bool lib = is_library(bank), ram = bank >= 0 && bank < 4;
        auto selection = browser_sel_.at(pane, bank).items();
        enum Act { Undo, Download, Delete, Sort, UnlockAll };
        std::vector<vti::PopupItem> items;
        std::vector<Act> acts;
        auto add = [&](const char *t, Act a) { items.push_back({t}), acts.push_back(a); };
        if (plugin_->can_undo_drop())
            add("Undo last operation", Undo);
        if (ram && !plugin_->downloading())
            add("Download entire bank from Virus TI", Download);
        if (lib && !selection.empty())
            add("Delete selection", Delete);
        if ((ram && !plugin_->downloading()) || lib)
            add("Sort alphabetically", Sort);
        // like the original's bank menu (E378): the browser page has no headers, but locks can be released here
        if (!items.empty())
            items.push_back(vti::PopupItem::line()), acts.push_back(Undo); // a separator is never chosen
        add("Unlock all parts", UnlockAll);
        show_popup(std::move(items), -1, 0, where, [this, bank, pane, lib, selection, acts](const std::vector<int> &path) {
            if (path.empty() || path.front() < 0 || path.front() >= (int)acts.size())
                return;
            bool done = false;
            switch (acts[path.front()]) {
            case Undo:
                done = plugin_->undo_drop();
                break;
            case Download:
                done = plugin_->download_bank(bank);
                break;
            case Delete:
                done = plugin_->delete_from_library(bank - VirusPlugin::LIB_BASE, selection);
                break;
            case Sort:
                done = lib ? plugin_->sort_library(bank - VirusPlugin::LIB_BASE) : plugin_->sort_ram_bank(bank);
                break;
            case UnlockAll:
                plugin_->unlock_all_parts();
                done = true;
                break;
            }
            if (acts[path.front()] == Delete || acts[path.front()] == Sort) {
                browser_sel_.at(pane, bank).clear();
                show_selection(pane, bank);
            }
            if (done)
                invalid();
        });
    }

    // the original's lock menus (E378), for the panel part: on a header the section's own entry, the part, all
    // parts and the presets; on the padlock only the part and all parts
    void lock_menu(const Hit &h, const CPoint &where)
    {
        const std::string sec = h.element->get("Parameter");
        const bool header = sec.rfind("Locks/", 0) == 0;
        const int part = h.part;
        enum Act { LockSec, UnlockSec, LockAll, UnlockAll, UnlockParts, None };
        std::vector<vti::PopupItem> items;
        std::vector<Act> acts;
        if (header) {
            const bool locked = plugin_->ui_value(sec, part) == 1;
            items.push_back({locked ? "Lock" : "Lock Section", !locked}), acts.push_back(LockSec);
            items.push_back({"Unlock Section", locked}), acts.push_back(UnlockSec);
            items.push_back({"Lock all Sections for this Part"}), acts.push_back(LockAll);
            items.push_back({"Unlock all Sections for this Part"}), acts.push_back(UnlockAll);
        } else {
            items.push_back({"Lock all Sections"}), acts.push_back(LockAll);
            items.push_back({"Unlock all Sections"}), acts.push_back(UnlockAll);
        }
        items.push_back({"Unlock all Parts"}), acts.push_back(UnlockParts);
        int presets = -1;
        if (header) {
            items.push_back(vti::PopupItem::line()), acts.push_back(None);
            std::vector<vti::PopupItem> sub;
            for (int p = 0; p < vti::SectionLock::PRESET_COUNT; p++)
                sub.push_back({vti::SectionLock::preset_name(p)});
            presets = (int)items.size();
            items.push_back({"Presets", true, std::move(sub)}), acts.push_back(None);
        }
        show_popup(std::move(items), -1, 0, where, [this, sec, part, acts, presets](const std::vector<int> &path) {
            if (path.empty() || path[0] < 0 || path[0] >= (int)acts.size())
                return;
            const auto &ed = plugin_->editor_device();
            if (path[0] == presets && path.size() == 2)
                plugin_->set_locks(part, vti::SectionLock::preset_values(ed, path[1]));
            else if (path.size() == 1)
                switch (acts[(size_t)path[0]]) {
                case LockSec:
                    plugin_->set_locks(part, {{sec, 1}});
                    break;
                case UnlockSec:
                    plugin_->set_locks(part, {{sec, 0}});
                    break;
                case LockAll:
                    plugin_->set_locks(part, vti::SectionLock::all_values(ed, 1));
                    break;
                case UnlockAll:
                    plugin_->set_locks(part, vti::SectionLock::all_values(ed, 0));
                    break;
                case UnlockParts:
                    plugin_->unlock_all_parts();
                    break;
                case None:
                    break;
                }
            invalid();
        });
    }

    void help_menu(const CPoint &where)
    {
        vti::HelpMenuState st;
        st.connected = plugin_->virus_connected();
        st.diag_log = vti::cc::plugin_log_enabled();
        st.snow = plugin_->is_snow();
        st.update = vti::cc::update_available(TIREVIVE_RELEASE, vti::cc::read_update_state()); // a file read, no network
        manual_paths_.assign(vti::kManualCount, std::string());
        const auto dirs = vti::manual_dirs(plugin_->files().source(), vti::u8env("ProgramFiles(x86)"));
        for (int k = 0; k < vti::kManualCount; k++) { // only the PDFs the user's Access setup put on disk
            manual_paths_[(size_t)k] = vti::find_manual(dirs, k, st.snow, [](const std::string &p) {
                std::error_code ec;
                return std::filesystem::is_regular_file(std::filesystem::u8path(p), ec);
            });
            if (!manual_paths_[(size_t)k].empty())
                st.manuals.push_back(k);
        }
        chart_path_ = vti::bundle_resource(own_binary_path(), vti::kChartFile); // in every release package
        std::error_code ec;
        st.chart = !chart_path_.empty() && std::filesystem::is_regular_file(std::filesystem::u8path(chart_path_), ec);
        vti::BuiltMenu m = vti::help_menu(st);
        const int checked = m.checked;
        auto items = std::move(m.items); // before m moves into the callback (argument order is unspecified)
        show_list(std::move(items), checked, 0, where,
                  [this, m = std::move(m)](int i) { menu_action(m.action_at(i), m.arg_at(i)); });
    }
    std::vector<std::string> manual_paths_; // the manuals found when the "?" menu last opened, by kManual*
    std::string chart_path_;                 // the CC chart PDF in the plug-in bundle (enabled only when it is there)

    // what a TI Revive menu entry does (editormenus.h); `arg`: the entry's argument (Randomize: its amount)
    void menu_action(vti::MenuAction a, int arg)
    {
        std::string err;
        switch (a) {
        case vti::MenuAction::HelpMode:
            if (school_) // the two would frame different controls at once
                close_school();
            set_help(true);
            break;
        case vti::MenuAction::SoundSchool:
            open_school();
            break;
        case vti::MenuAction::SetupTips:
            open_tips();
            break;
        case vti::MenuAction::Welcome:
            open_info(vti::InfoStart::Welcome, true);
            break;
        case vti::MenuAction::WhatsNew:
            open_info(vti::InfoStart::WhatsNew, true);
            break;
        case vti::MenuAction::Options:
            open_options();
            break;
        case vti::MenuAction::Manual: // the system's PDF viewer, as for a link
            if (arg >= 0 && arg < (int)manual_paths_.size() && !manual_paths_[(size_t)arg].empty())
                open_url(manual_paths_[(size_t)arg].c_str());
            break;
        case vti::MenuAction::Chart: // the system's PDF viewer, as for the manuals
            if (!chart_path_.empty())
                open_url(chart_path_.c_str());
            break;
        case vti::MenuAction::Website:
            open_url(vti::website_url());
            break;
        case vti::MenuAction::Report:
            open_url(vti::issues_url());
            break;
        case vti::MenuAction::SaveLogs:
            save_logs_dialog();
            return; // not this view any more: the Windows dialog is modal, the host may have closed the editor meanwhile
        case vti::MenuAction::Update: // an rc (#71: "update-check-rc") opens its own release page
            open_url(vti::cc::release_page_url(
                         vti::cc::update_available(TIREVIVE_RELEASE, vti::cc::read_update_state()))
                         .c_str());
            break;
        case vti::MenuAction::DiagLog:
            if (!vti::cc::set_plugin_log(!vti::cc::plugin_log_enabled(), err))
                plugin_->lcd_message("Detailed log", "not changed: " + err);
            else
                plugin_->lcd_message("Detailed log", vti::cc::plugin_log_enabled() ? "on from the next start" : "off");
            break;
        case vti::MenuAction::Panic:
            plugin_->panic();
            break;
        case vti::MenuAction::Undo:
            plugin_->undo_edit();
            break;
        case vti::MenuAction::Redo:
            plugin_->redo_edit();
            break;
        case vti::MenuAction::Compare:
            plugin_->compare(plugin_->selected_part());
            break;
        case vti::MenuAction::Randomize:
            plugin_->randomize(plugin_->selected_part(), arg);
            break;
        case vti::MenuAction::ResetSize:
            editor_->reset_zoom();
            break;
        case vti::MenuAction::None:
            break;
        }
        invalid();
    }

    // "Prepare a Bug Report...": the Control Center's collection (diag.h: system, versions, the ends of the
    // plug-in and broker logs, home folder and user name replaced) into a file the user chooses
    void save_logs_dialog()
    {
        auto *fs = CNewFileSelector::create(getFrame(), CNewFileSelector::kSelectSaveFile);
        if (!fs)
            return;
        const std::string name = "TI-Revive-logs-" + vti::cc::local_time("%Y-%m-%d-%H%M", time(nullptr)) + ".txt";
        fs->setTitle("Save logs for a bug report");
        fs->setDefaultExtension(CFileExtension("Text", "txt"));
#if defined(_WIN32) || defined(__APPLE__)
        fs->setDefaultSaveName(name.c_str());
#else
        fs->setInitialDirectory(vti::u8str(vti::u8path(vti::cc::plugin_dir()).parent_path() / name).c_str());
#endif
        Steinberg::IPtr<VirusPlugin> plugin(plugin_); // see create_library_dialog
        fs->run([plugin](CNewFileSelector *sel) {
            if (sel->getNumSelectedFiles() != 1)
                return;
            std::string err;
            plugin->flush_log();
            if (vti::cc::collect_logs(sel->getSelectedFile(0), VTI_NATIVE_VERSION, err)) {
                plugin->lcd_message("Logs saved", "look through them, then attach");
                // GitHub's form with the version filled in; the user attaches the file, nothing is sent by us
                open_url(vti::cc::bug_report_url(VTI_NATIVE_VERSION, vti::cc::os_family()).c_str());
            } else {
                plugin->lcd_message("Logs not saved", err);
            }
        });
        fs->forget();
    }

    void edit_menu(const CPoint &where)
    {
        vti::EditMenuState st;
        st.undo = plugin_->undo_label();
        st.redo = plugin_->redo_label();
        st.connected = plugin_->virus_connected();
        st.part = plugin_->selected_part();
        st.comparing = st.part >= 0 && plugin_->comparing(st.part);
        st.zoomed = std::abs(editor_->user_zoom() - 1.0) > 1e-3;
        vti::BuiltMenu m = vti::edit_menu(st);
        const int checked = m.checked;
        auto items = std::move(m.items); // before m moves into the callback (argument order is unspecified)
        show_list(std::move(items), checked, 0, where,
                  [this, m = std::move(m)](int i) { menu_action(m.action_at(i), m.arg_at(i)); });
    }
    EditorRenderer renderer_;
    double scale_ = 1; // device pixels per editor pixel of the static layers in statics_
    EditorRenderer picture_; // the diagnostics pages' picture of the editor: the Easy page at the defaults
    bool in_picture_ = false;
    VstguiCanvas canvas_;
    SharedPointer<CVSTGUITimer> timer_;
    SharedPointer<CVSTGUITimer> frame_timer_; // 16 ms: draws what waits for the pacer (flush_dirty)
    vti::FramePacer pacer_;
    vti::DirtyRects dirty_;
    static int64_t now_us()
    {
        return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count();
    }
    // the bottom display's place, repainted when its text changes: the original's, or the Modern skin's box right
    // of Live (modernlayout place_parts: 60 px inside the bar's card, the alert's box 332 px wide; the original's
    // rectangle ended before the part number at the box's right end there)
    CRect lcd_rect() const
    {
        return canvas_.modern ? CRect(vti::PAGE_X0, 470, vti::PAGE_X0 + 60 + 332 + 4, 512) : CRect(200, 470, 560, 512);
    }
    // a partial repaint: collected and drawn with the next frame the pacer allows (#37 E607: a repaint per mouse move
    // kept a slow Mac's main thread busy and Logic got fewer values); the values themselves went out already
    void mark(const CRect &r)
    {
        dirty_.add((int)std::floor(r.left), (int)std::floor(r.top), (int)std::ceil(r.right), (int)std::ceil(r.bottom));
        flush_dirty();
    }
    void flush_dirty()
    {
        if (dirty_.empty())
            return;
        if (!pacer_.due(now_us())) {
            plugin_->diag.paced++; // the log shows how often a slow machine waits (#37)
            return;
        }
        for (const auto &d : dirty_.take())
            invalidRect(CRect(d.x0, d.y0, d.x1, d.y1));
    }
    Hit drag_;
    bool partial_ = false;
    std::vector<std::array<int, 4>> drag_rects_;
    double drag_y_ = 0, drag_x_ = 0;
    bool dnd_ = false;             // a patch is being dragged
    int dnd_bank_ = 0, dnd_prog_ = -1, dnd_pane_ = 0;
    vti::PaneSelections browser_sel_;      // one selection per browser pane (E318)
    std::map<int, std::string> pane_param_; // pane -> its "Browser N/Selected Bank" parameter
    int drag_value_ = 0;
    vti::BrowserKeyLoad key_load_;
};

void SchoolWindowView::drawRect(CDrawContext *ctx, const CRect &)
{
    if (owner)
        owner->draw_school_panel(ctx);
    setDirty(false);
}
void SchoolWindowView::onMouseDownEvent(MouseDownEvent &event)
{
    if (owner)
        owner->school_panel_down(event);
}
void SchoolWindowView::onMouseMoveEvent(MouseMoveEvent &event)
{
    if (owner)
        owner->school_drag_move();
    event.consumed = true;
}
void SchoolWindowView::onMouseUpEvent(MouseUpEvent &event)
{
    if (owner)
        owner->school_drag_end();
    event.consumed = true;
}

// the user's size choice, kept for every editor (not per project): ui-zoom=1.5 in the settings file;
// VTI_NATIVE_ZOOM overrides it (tests)
static double load_zoom()
{
    const char *e = getenv("VTI_NATIVE_ZOOM");
    const std::string s = e ? e : vti::cc::setting("ui-zoom");
    const double z = s.empty() ? 1.0 : atof(s.c_str());
    return z >= vti::kMinEditorZoom && z <= vti::kMaxEditorZoom ? z : 1.0;
}

VirusEditor::VirusEditor(VirusPlugin *plugin) : VSTGUIEditor(plugin), plugin_(plugin), user_zoom_(load_zoom())
{
    saved_zoom_ = user_zoom_;
    apply_zoom(); // no frame yet: only the size the host asks for before open()
}

Steinberg::tresult PLUGIN_API VirusEditor::queryInterface(const Steinberg::TUID iid, void **obj)
{
    QUERY_INTERFACE(iid, obj, Steinberg::IPlugViewContentScaleSupport::iid, Steinberg::IPlugViewContentScaleSupport)
    return VSTGUIEditor::queryInterface(iid, obj);
}

void VirusEditor::apply_zoom()
{
    if (!frame) {
        rect = Steinberg::ViewRect(0, 0, (int)std::lround(plugin_->layout().width * zoom()),
                                   (int)std::lround(plugin_->layout().height * zoom()));
        return;
    }
    // scales drawing and mouse events; the new size goes to the host through beforeSizeChange (resizeView); if the
    // host refuses, VSTGUI keeps the old zoom
    frame->setZoom(zoom());
}

Steinberg::tresult PLUGIN_API VirusEditor::setContentScaleFactor(ScaleFactor factor)
{
    content_scale_ = factor > 0 ? factor : 1.0;
    apply_zoom();
    return Steinberg::kResultTrue;
}

void VirusEditor::reset_zoom() { set_zoom(1.0); }

void VirusEditor::set_zoom(double z)
{
    const double was = user_zoom_;
    user_zoom_ = z;
    if (!frame)
        return apply_zoom();
    last_resize_ = std::chrono::steady_clock::now(); // a grip drag: the static layers wait for its end
    // the new size goes to the host through beforeSizeChange (resizeView); a host that refuses keeps the old one
    if (!frame->setZoom(zoom()))
        user_zoom_ = was;
}

void VirusEditor::grip_start(double mx, double my)
{
    grip_off_x_ = rect.getWidth() - mx * zoom(), grip_off_y_ = rect.getHeight() - my * zoom();
}

void VirusEditor::grip_move(double mx, double my)
{
    const vti::EditorFit f = vti::grip_fit(mx, my, zoom(), grip_off_x_, grip_off_y_, rect.getWidth(), rect.getHeight(),
                                           plugin_->layout().width, plugin_->layout().height, content_scale_);
    if (f.zoom != user_zoom_)
        set_zoom(f.zoom);
}

// the size the user left the window at, for the next editor (written when the editor closes, not per drag step)
void VirusEditor::save_zoom()
{
    if (user_zoom_ == saved_zoom_ || getenv("VTI_NATIVE_ZOOM")) // a test's size is never the user's
        return;
    char v[32];
    snprintf(v, sizeof v, "%g", user_zoom_);
    std::string err; // not saved: the next editor opens at the old size
    if (vti::cc::set_settings({{"ui-zoom", v}}, err))
        saved_zoom_ = user_zoom_;
}

vti::EditorFit VirusEditor::fit(const Steinberg::ViewRect &r) const
{
    return vti::fit_editor(r.getWidth(), r.getHeight(), rect.getWidth(), rect.getHeight(), plugin_->layout().width,
                           plugin_->layout().height, content_scale_);
}

// the host asks while the user drags the window: the nearest size with the layout's proportions
Steinberg::tresult PLUGIN_API VirusEditor::checkSizeConstraint(Steinberg::ViewRect *r)
{
    if (!r)
        return Steinberg::kInvalidArgument;
    const vti::EditorFit f = fit(*r);
    r->right = r->left + f.w, r->bottom = r->top + f.h;
    return Steinberg::kResultTrue;
}

bool VirusEditor::resize_settling() const
{
    return std::chrono::steady_clock::now() - last_resize_ < std::chrono::milliseconds(300);
}

bool VirusEditor::beforeSizeChange(const CRect &newSize, const CRect &)
{
    if (resizing_ || !plugFrame)
        return true;
    resizing_ = true; // the host answers with onSize, which sets the frame size again
    Steinberg::ViewRect vr(0, 0, (int)std::lround(newSize.getWidth()), (int)std::lround(newSize.getHeight()));
    bool ok = plugFrame->resizeView(this, &vr) == Steinberg::kResultTrue;
    resizing_ = false;
    return ok;
}

Steinberg::tresult PLUGIN_API VirusEditor::onSize(Steinberg::ViewRect *newSize)
{
    bool was = resizing_;
    resizing_ = true;
    if (!was && newSize && frame) { // the host's own resize (the window's handle): the editor fills the new size
        const vti::EditorFit f = fit(*newSize);
        if (f.zoom != user_zoom_) {
            user_zoom_ = f.zoom;
            last_resize_ = std::chrono::steady_clock::now();
            frame->setZoom(zoom());
        }
    }
    auto r = VSTGUIEditor::onSize(newSize);
    resizing_ = was;
    return r;
}

#if SMTG_OS_LINUX && VTI_WAYLAND
namespace {
// the host's Wayland interfaces in VSTGUI's form, for its Wayland frame (as the SDK's VST3Editor does)
class WaylandHostLink : public Wayland::IWaylandHost, public AtomicReferenceCounted {
public:
    explicit WaylandHostLink(Steinberg::IPtr<Steinberg::IWaylandHost> h) : host_(std::move(h)) {}
    wl_display *openWaylandConnection() override { return host_->openWaylandConnection(); }
    bool closeWaylandConnection(wl_display *d) override
    {
        return host_->closeWaylandConnection(d) == Steinberg::kResultOk;
    }

private:
    Steinberg::IPtr<Steinberg::IWaylandHost> host_;
};

class WaylandFrameLink : public Wayland::IWaylandFrame, public AtomicReferenceCounted {
public:
    explicit WaylandFrameLink(Steinberg::IPtr<Steinberg::IWaylandFrame> f) : frame_(std::move(f)) {}
    wl_surface *getWaylandSurface(wl_display *d) override { return frame_->getWaylandSurface(d); }
    xdg_surface *getParentSurface(CRect &parent, wl_display *d) override
    {
        Steinberg::ViewRect r;
        xdg_surface *s = frame_->getParentSurface(r, d);
        parent = CRect(r.left, r.top, r.right, r.bottom);
        return s;
    }
    xdg_toplevel *getParentToplevel(wl_display *d) override { return frame_->getParentToplevel(d); }

private:
    Steinberg::IPtr<Steinberg::IWaylandFrame> frame_;
};
} // namespace

// the host's IWaylandHost on one host object: the object itself, or IHostApplication::createInstance (the SDK's docs)
static Steinberg::IPtr<Steinberg::IWaylandHost> wayland_host_of(Steinberg::FUnknown *context)
{
    if (Steinberg::FUnknownPtr<Steinberg::IWaylandHost> h{context})
        return Steinberg::IPtr<Steinberg::IWaylandHost>(h.getInterface());
    if (Steinberg::FUnknownPtr<Steinberg::Vst::IHostApplication> app{context}) {
        Steinberg::TUID iid;
        Steinberg::IWaylandHost::iid.toTUID(iid);
        void *obj = nullptr;
        if (app->createInstance(iid, iid, &obj) == Steinberg::kResultOk && obj)
            return Steinberg::owned(static_cast<Steinberg::IWaylandHost *>(obj));
    }
    return nullptr;
}

// where hosts put it: the factory's host context (the SDK's EditorHost), the plug frame (the SDK's VST3Editor asks
// there; not set yet when a host first asks isPlatformTypeSupported), the component's host context
static Steinberg::IPtr<Steinberg::IWaylandHost> wayland_host(Steinberg::IPlugFrame *plug_frame,
                                                             Steinberg::FUnknown *context)
{
    for (Steinberg::FUnknown *c : {VirusEditor::factory_context, (Steinberg::FUnknown *)plug_frame, context})
        if (auto h = wayland_host_of(c))
            return h;
    return nullptr;
}
#endif

Steinberg::FUnknown *VirusEditor::factory_context = nullptr;

Steinberg::tresult PLUGIN_API VirusEditor::isPlatformTypeSupported(Steinberg::FIDString type)
{
#if SMTG_OS_LINUX
    if (std::strcmp(type, Steinberg::kPlatformTypeWaylandSurfaceID) == 0) {
#if VTI_WAYLAND
        // hosts may set the plug frame (where the SDK's EditorHost offers IWaylandHost) only after asking: then the
        // option decides; with a frame set and no IWaylandHost anywhere, no
        if (vti::cc::wayland_editor() &&
            (!plugFrame || wayland_host(plugFrame, getController() ? getController()->getHostContext() : nullptr)))
            return Steinberg::kResultTrue;
#endif
        return Steinberg::kInvalidArgument;
    }
#endif
    return VSTGUIEditor::isPlatformTypeSupported(type);
}

bool PLUGIN_API VirusEditor::open(void *parent, const PlatformType &platformType)
{
    if (frame)
        return false;
    // the skin as saved now: another instance's Options window may have changed it since this one loaded, and
    // its window would keep the old look until the project is reopened (UI thread; the layout is built once)
    plugin_->set_modern_skin(vti::cc::skin_modern());
    CRect size(0, 0, plugin_->layout().width, plugin_->layout().height);
    frame = new CFrame(size, this);
    // VSTGUI's own text field (Linux) marks selected text in the frame's focus colour, red by default: a light blue
    // like the system selection on Windows and macOS (the black name stays readable); focus frames are not drawn
    frame->setFocusColor(CColor(179, 215, 255, 255));
#if SMTG_OS_WINDOWS
    // The Modern skin's typeface (the bundle's Resources\Fonts): VSTGUI looks for fonts in "<resource path>Fonts\",
    // and the SDK hands it "...\Resources" without the last backslash (vstgui_win32_bundle_support.cpp), so it
    // would look in "...\ResourcesFonts". VSTGUI keeps the path with the backslash added: set that once more,
    // before the first font is made. Once per process.
    static bool fonts = false;
    if (!fonts)
        if (const auto *factory = getPlatformFactory().asWin32Factory())
            if (auto path = factory->getResourceBasePath()) {
                factory->setResourceBasePath(*path);
                fonts = true;
            }
#endif
#if SMTG_OS_LINUX
    // VSTGUI on X11 needs the host's run loop (IRunLoop from the plug frame or the host context)
    if (open_frames == 0) {
        if (plugFrame)
            Steinberg::Linux::setupVSTGUIRunloop(plugFrame); // hosts offer IRunLoop on the frame or the host context
        if (auto lf = getPlatformFactory().asLinuxFactory())
            pinned_runloop = lf->getRunLoop();
    }
    keep_runloop();
    X11::FrameConfig x11;
    IPlatformFrameConfig *cfg = &x11;
    if (auto lf = getPlatformFactory().asLinuxFactory())
        x11.runLoop = lf->getRunLoop();
#if VTI_WAYLAND
    Wayland::FrameConfig wl;
    if (platformType == PlatformType::kWaylandSurfaceID) {
        // VSTGUI's Wayland frame makes its own subsurface from IWaylandFrame and ignores `parent` (the host's surface)
        auto host = wayland_host(plugFrame, getController() ? getController()->getHostContext() : nullptr);
        Steinberg::FUnknownPtr<Steinberg::IWaylandFrame> wf{plugFrame};
        if (!host || !wf) {
            plugin_->editor_event("no Wayland host interfaces");
            frame->forget();
            frame = nullptr;
            return false;
        }
        wl.runLoop = x11.runLoop;
        wl.waylandHost = makeOwned<WaylandHostLink>(host);
        wl.waylandFrame = makeOwned<WaylandFrameLink>(Steinberg::IPtr<Steinberg::IWaylandFrame>(wf.getInterface()));
        cfg = &wl;
        // CFrame::open needs a parent, and hosts may pass none for Wayland (the SDK's EditorHost): any non-null value,
        // as the SDK's VST3Editor does with its config
        parent = cfg;
    }
#endif
    if (!x11.runLoop || !frame->open(parent, platformType, cfg)) { // no run loop or no window: no editor
        plugin_->editor_event(!x11.runLoop ? "not opened: no run loop from the host" : "not opened: no window");
        frame->forget();                                              // (server_bitmap needs the platform frame)
        frame = nullptr;
        return false;
    }
    open_frames++;
#else
    if (!frame->open(parent, platformType)) {
        frame->forget();
        frame = nullptr;
        return false;
    }
#endif
    frame->addView(new EditorCanvasView(plugin_, size, this));
    if (zoom() != 1.0) { // the host already got the scaled size from getSize()
        resizing_ = true;
        frame->setZoom(zoom());
        resizing_ = false;
    }
    plugin_->editor_event("opened");
    plugin_->editor_opened(); // only now: the early returns above leave no editor
    // the opt-in update check's answer (the Control Center wrote it, updatecheck.h): a note once per new release
    vti::cc::UpdateState us = vti::cc::read_update_state();
    if (vti::cc::show_update_note(TIREVIVE_RELEASE, us)) {
        us.seen = us.latest;
        vti::cc::write_update_state(us);
        plugin_->lcd_message("TI Revive " + us.latest + " is out", "? menu: Download");
    }
    return true;
}

void VirusEditor::rebuild_view(bool options)
{
    if (!frame)
        return;
    // not PopupView::close_windows: it stops the frame's menu timer, from inside the old view's timer (REAPER); a
    // menu view still open goes with removeAll and hides its windows. The old view unregisters its hooks in removed().
    frame->removeAll();
    CRect size(0, 0, plugin_->layout().width, plugin_->layout().height);
    frame->addView(new EditorCanvasView(plugin_, size, this, options)); // the same page again: it is a plug-in value
    frame->invalid();
}

VirusEditor::~VirusEditor()
{
    close(); // a host that releases the view without removed(): the frame, its 50 ms timer and open_frames go too
}

Steinberg::tresult PLUGIN_API VirusEditor::removed()
{
#if SMTG_OS_LINUX
    keep_runloop(); // the SDK stops its timer before close(): through the adapter that registered it (E183)
#endif
    return VSTGUIEditor::removed();
}

void PLUGIN_API VirusEditor::close()
{
    if (frame) {
        save_zoom();
        plugin_->editor_closed(); // open host edits end now (no more timer ticks)
#if SMTG_OS_LINUX
        keep_runloop(); // first: the menu frames and the frame unregister their handlers through the adapter that
                        // registered them (E183; review 2026-10-19: the menu frames went before this)
#endif
        PopupView::close_windows(frame); // an open menu's own frames go first
#if SMTG_OS_LINUX
        if (--open_frames == 0)
            x11_last_frame_closing();
        else if (ref) { // `ref` may live on this editor's window: the next pixmap is made on a remaining one
            cairo_surface_destroy(ref);
            ref = nullptr;
        }
#endif
        frame->forget();
        frame = nullptr;
#if SMTG_OS_LINUX
        if (open_frames == 0)
            pinned_runloop = nullptr; // nothing registered any more: the next editor sets up a fresh one
#endif
        plugin_->editor_event("closed");
    }
}

} // namespace vti
