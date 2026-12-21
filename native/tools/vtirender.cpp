// vtirender - render the original editor's layout offscreen from the user's Access files (R4 check): backgrounds,
// knob filmstrips at the current values, buttons by state, conditions evaluated. Text is not drawn yet.
//   vtirender out.png [--state FILE] [--part N] [--set PATH=VALUE]... [--outline]
// --state takes a plug-in state (formats.md, or vtihost's VTISTATE file) for the device values of the parts.
// With the Modern skin ($VTI_SKIN_MODERN) every picture is drawn live, as in the plug-in (src/editor/modernskin.inc).
// VTIRENDER_LIVE_CHECK=1: list every picture the layout and the plug-in name that the Modern skin cannot draw, exit 1
// if there is one (ctest skin_live_complete).
#include "access/accessfiles.h"
#include "editor/helptext.h"
#include "editor/editormodel.h"
#include "editor/modernlayout.h"
#include "editor/editorrender.h"
#include "cc/diag.h"
#include "device/memsync.h"
#include "model/remotedevice.h"
#include "model/remotetemplates.h"
#include <algorithm>
#include <array>
#include <cairo.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fontconfig/fontconfig.h>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace vti;

namespace {

#include "editor/modernskin.inc"

} // namespace

// The file fontconfig gives cairo for the skin's typeface at a weight ("" = none): the live check wants the
// repository's own files (VTI_FONT_DIR, the ones the plug-in's bundle carries), not a system face that only
// answers to the name, or the checks would measure a typeface the plug-in does not draw with.
static std::string font_file(const char *family, bool bold)
{
    FcPattern *want = FcPatternBuild(nullptr, FC_FAMILY, FcTypeString, family, FC_WEIGHT, FcTypeInteger,
                                     bold ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR, nullptr);
    FcConfigSubstitute(nullptr, want, FcMatchPattern);
    FcDefaultSubstitute(want);
    FcResult res;
    FcPattern *got = FcFontMatch(nullptr, want, &res);
    FcChar8 *file = nullptr;
    std::string path = got && FcPatternGetString(got, FC_FILE, 0, &file) == FcResultMatch ? (const char *)file : "";
    if (got)
        FcPatternDestroy(got);
    FcPatternDestroy(want);
    return path;
}

struct PngCache {
    const AccessFiles &files;
    std::map<std::string, cairo_surface_t *> cache;
    cairo_surface_t *get(const std::string &name)
    {
        if (name.empty())
            return nullptr;
        auto it = cache.find(name);
        if (it != cache.end())
            return it->second;
        const auto &d = files.get(name);
        cairo_surface_t *s = nullptr;
        if (!d.empty()) {
            struct Reader {
                const std::vector<uint8_t> *d;
                size_t pos;
            } rd{&d, 0};
            s = cairo_image_surface_create_from_png_stream(
                [](void *c, unsigned char *out, unsigned int n) {
                    auto *r = (Reader *)c;
                    if (r->pos + n > r->d->size())
                        return CAIRO_STATUS_READ_ERROR;
                    memcpy(out, r->d->data() + r->pos, n);
                    r->pos += n;
                    return CAIRO_STATUS_SUCCESS;
                },
                &rd);
            if (cairo_surface_status(s) != CAIRO_STATUS_SUCCESS) {
                cairo_surface_destroy(s);
                s = nullptr;
            }
        }
        if (!s)
            fprintf(stderr, "vtirender: missing bitmap %s\n", name.c_str());
        cache[name] = s;
        return s;
    }
};

// the Modern skin's drawings by bitmap name, as the plug-in draws them (modernskin.inc, real cairo here): no PNG
struct LiveSkin {
    std::map<std::string, Drawing> drawings;
    std::unique_ptr<Skin> skin; // the drawings draw through it
    LiveSkin(const EditorLayout &layout, const Conditions &cond, const EditorRenderer &r)
        : skin(std::make_unique<Skin>("", layout, cond, r))
    {
        g_drawing_sink = [this](Drawing d) {
            const std::string n = d.name;
            drawings[n] = std::move(d);
        };
        std::set<std::string> done;
        skin->write_all(done);
        g_drawing_sink = nullptr;
        for (auto &kv : drawings)
            handles.insert(&kv.second);
    }
    std::set<const void *> handles;
    const Drawing *find(const std::string &name) const
    {
        auto it = drawings.find(name);
        return it == drawings.end() ? nullptr : &it->second;
    }
};

struct CairoCanvas : Canvas {
    cairo_t *cr;
    PngCache &png;
    const LiveSkin *live = nullptr; // set: the Modern skin, every picture drawn live (none from PNG)
    std::set<std::string> missing;  // names the Modern skin has no drawing for (reported once)
    CairoCanvas(cairo_t *c, PngCache &p) : cr(c), png(p) {}
    bool is_live(void *i) const
    {
        return live && live->handles.count(i);
    }
    void *image(const std::string &name) override
    {
        if (!live)
            return png.get(name);
        if (name.empty())
            return nullptr;
        if (const Drawing *d = live->find(name))
            return (void *)d;
        if (missing.insert(name).second)
            fprintf(stderr, "vtirender: no live drawing for %s\n", name.c_str());
        return nullptr;
    }
    int image_width(void *i) override
    {
        return is_live(i) ? ((const Drawing *)i)->w : cairo_image_surface_get_width((cairo_surface_t *)i);
    }
    int image_height(void *i) override
    {
        if (is_live(i))
            return ((const Drawing *)i)->h * ((const Drawing *)i)->frames;
        return cairo_image_surface_get_height((cairo_surface_t *)i);
    }
    // a drawing at (ox, oy), clipped to the destination, faded like the PNG strips were
    template <class F> void draw_live(const Drawing &d, int dx, int dy, int w, int h, double ox, double oy,
                                      double alpha, F draw)
    {
        cairo_save(cr);
        cairo_rectangle(cr, dx, dy, w, h);
        cairo_clip(cr);
        cairo_translate(cr, ox, oy);
        alpha *= d.alpha;
        if (alpha < 1)
            cairo_push_group(cr);
        draw();
        if (alpha < 1) {
            cairo_pop_group_to_source(cr);
            cairo_paint_with_alpha(cr, alpha);
        }
        cairo_restore(cr);
    }
    bool draw_sized(void *img, int x, int y, int w, int h, double alpha) override
    {
        if (!is_live(img) || !((const Drawing *)img)->sized || w <= 0 || h <= 0)
            return false;
        const Drawing &d = *(const Drawing *)img;
        draw_live(d, x, y, w, h, x, y, alpha, [&] { d.sized(cr, w, h); });
        return true;
    }
    // the Modern skin's fonts draw a string whole; a 10 px line in the 9 px browser rows may reach 2 px lower
    bool draw_text(void *font, const std::string &text, int x, int y, int w, int h, const std::string &align,
                   double alpha) override
    {
        if (!is_live(font) || !((const Drawing *)font)->text)
            return false;
        const Drawing &d = *(const Drawing *)font;
        const int o = (int)FIELD_OVERHANG;
        draw_live(d, x - o, y, w + 2 * o, h + (h <= 10 ? 2 : 0), x, y, alpha, [&] { d.text(cr, text, w, h, align); });
        return true;
    }
    void blit(void *img, int sx, int sy, int dx, int dy, int w, int h, double alpha) override
    {
        if (is_live(img)) {
            const Drawing &d = *(const Drawing *)img;
            const int frame = std::clamp(sy / d.h, 0, d.frames - 1);
            draw_live(d, dx, dy, w, h, dx - sx, dy - (sy - frame * d.h), alpha, [&] { d.draw(cr, frame); });
            return;
        }
        cairo_save(cr);
        cairo_rectangle(cr, dx, dy, w, h);
        cairo_clip(cr);
        cairo_set_source_surface(cr, (cairo_surface_t *)img, dx - sx, dy - sy);
        cairo_paint_with_alpha(cr, alpha);
        cairo_restore(cr);
    }
    void fill(int x, int y, int w, int h, Rgba c) override
    {
        cairo_set_source_rgba(cr, c.r / 255., c.g / 255., c.b / 255., c.a / 255.);
        cairo_rectangle(cr, x, y, w, h);
        cairo_fill(cr);
    }
    void push_clip(int x, int y, int w, int h) override
    {
        cairo_save(cr);
        cairo_rectangle(cr, x, y, w, h);
        cairo_clip(cr);
    }
    void pop_clip() override { cairo_restore(cr); }
    void line(double x0, double y0, double x1, double y1, Rgba c) override
    {
        cairo_set_source_rgba(cr, c.r / 255., c.g / 255., c.b / 255., c.a / 255.);
        cairo_set_line_width(cr, 1);
        cairo_move_to(cr, x0, y0);
        cairo_line_to(cr, x1, y1);
        cairo_stroke(cr);
    }
};

static std::vector<std::vector<uint8_t>> read_state(const char *path)
{
    std::vector<uint8_t> d;
    if (FILE *f = fopen(path, "rb")) {
        for (int c; (c = fgetc(f)) != EOF;)
            d.push_back((uint8_t)c);
        fclose(f);
    }
    if (d.size() > 12 && !memcmp(d.data(), "VTISTATE", 8)) {
        uint32_t n;
        memcpy(&n, d.data() + 8, 4);
        d = std::vector<uint8_t>(d.begin() + 12, d.begin() + 12 + std::min<size_t>(n, d.size() - 12));
    }
    std::vector<std::vector<uint8_t>> recs;
    if (d.size() < 8 || memcmp(d.data(), "MIDI", 4))
        return recs;
    for (size_t pos = 8; pos + 4 <= d.size();) {
        size_t n = (size_t)d[pos] << 24 | d[pos + 1] << 16 | d[pos + 2] << 8 | d[pos + 3];
        pos += 4;
        if (pos + n > d.size())
            break;
        recs.emplace_back(d.begin() + pos, d.begin() + pos + n);
        pos += n;
    }
    return recs;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: vtirender out.png [--state FILE] [--cache DIR] [--part N] [--set PATH=VALUE]...\n");
        return 2;
    }
    std::string err;
    auto files = AccessFiles::open("", err);
    RemoteDevice dev, ed;
    EditorLayout layout;
    // VTIRENDER_SNOW: the Snow's own editor and device description (accessfiles.h device_files)
    const DeviceFiles df = files ? files->files_for(getenv("VTIRENDER_SNOW") ? DeviceType::Snow : DeviceType::TI)
                                 : device_files(DeviceType::TI);
    if (!files || !dev.load(files->get(df.remotedevice), err) || !ed.load(files->get(df.editordevice), err) ||
        !layout.load(files->get(df.editor), err)) {
        fprintf(stderr, "vtirender: %s\n", err.c_str());
        return !files && getenv("VTIRENDER_LIVE_CHECK") ? 77 : 1; // 77: ctest's skip (no Access files on CI)
    }
    std::vector<size_t> no_match; // the skin's table rows that found nothing in this layout (the live check)
    if (cc::skin_modern()) {
        no_match = apply_modern(layout);
        // the skin's typeface from the repository, as the plug-in gets it from its bundle (installed here or not)
        for (const char *f : {"IBMPlexSans-Regular.ttf", "IBMPlexSans-Bold.ttf", "IBMPlexMono-Regular.ttf"})
            FcConfigAppFontAddFile(nullptr, (const FcChar8 *)(std::string(VTI_FONT_DIR "/") + f).c_str());
    }
    Conditions cond(dev, ed);
    int part = 0;
    bool outline = false;
    std::map<std::string, int> set;
    std::map<int, std::map<std::string, int>> parts; // part -> decoded single dump
    std::map<int, Bank> banks;                        // RAM A..D from a cache directory (--cache)
    for (int i = 2; i < argc; i++) {
        if (!strcmp(argv[i], "--part") && i + 1 < argc)
            part = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--cache") && i + 1 < argc) {
            std::string dir = argv[++i];
            for (int b = 0; b < 4; b++)
                load_bank_file(dir + "/RAM " + (char)('A' + b), banks[b]);
        } else if (!strcmp(argv[i], "--outline"))
            outline = true;
        else if (!strcmp(argv[i], "--set") && i + 1 < argc) {
            std::string a = argv[++i];
            size_t eq = a.find('=');
            if (eq != std::string::npos)
                set[a.substr(0, eq)] = atoi(a.c_str() + eq + 1);
        } else if (!strcmp(argv[i], "--state") && i + 1 < argc) {
            const MidiMessage *t = dev.message("VirusTI_Singledump");
            for (auto &r : read_state(argv[++i])) {
                if (t && r.size() == 524 && r[6] == 0x10 && r[7] == 0)
                    dev.decode_dump(*t, r, parts[r[8]], err);
                else // controllers / parameter SysEx of the state (e.g. CC7 volume per channel)
                    for (auto &c : dev.decode(r))
                        parts[c.part][c.path] = c.value;
            }
        }
    }
    ValueFn values = [&](const std::string &path, int pt) {
        auto s = set.find(path);
        if (s != set.end())
            return s->second;
        if (path == "Remote Templates/Selected Template") // nothing selected at the start, like the original
            return -1;
        if (pt >= 0) {
            auto p = parts.find(pt);
            if (p != parts.end()) {
                auto v = p->second.find(path);
                if (v != p->second.end())
                    return v->second;
            }
        }
        return cond.default_value(path);
    };
    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, layout.width, layout.height);
    cairo_t *cr = cairo_create(surf);
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);
    PngCache png{*files, {}};
    CairoCanvas canvas(cr, png);
    EditorRenderer r(layout, cond, dev, ed);
    if (cc::skin_modern())
        r.graph = EditorRenderer::modern_graph();
    r.osc_waves = files->osc_waves();
    r.values = values;
    r.part = part;
    if (getenv("VTIRENDER_ALPHA"))
        r.disabled_alpha = atof(getenv("VTIRENDER_ALPHA"));
    RemoteTemplates remote; // REMOTE page (read-only defaults, E193)
    r.remote_name = [&](int t) { return remote.name(t); };
    r.live_text = [&](const std::string &p) {
        return remote_text(p, remote, values("Remote Templates/Selected Template", -1),
                           values("Remote Templates/MIDI Channel Behaviour", -1));
    };
    r.patch_name = [&](int pt) {
        std::string n;
        auto p = parts.find(pt);
        if (p == parts.end())
            return n;
        for (int i = 1; i <= 10; i++) {
            char k[48];
            snprintf(k, sizeof k, "Single Patch Name/Character %02d", i);
            auto c = p->second.find(k);
            n += c == p->second.end() ? ' ' : (char)c->second;
        }
        while (!n.empty() && n.back() == ' ')
            n.pop_back();
        return n;
    };
    r.bank_patch = [&](int bank, int prog) {
        auto b = banks.find(bank);
        if (b == banks.end() || b->second[prog].size() != 524)
            return std::string();
        std::string n(b->second[prog].begin() + 249, b->second[prog].begin() + 259);
        return n;
    };
    std::unique_ptr<LiveSkin> live;
    EditorRenderer picture(layout, cond, dev, ed); // the diagnostics pages' picture: the Easy page at the defaults
    if (cc::skin_modern()) {
        live = std::make_unique<LiveSkin>(layout, cond, r);
        canvas.live = live.get();
        cairo_font_options_t *fo = cairo_font_options_create(); // grey edges: no coloured subpixel fringes
        cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_GRAY);
        cairo_set_font_options(cr, fo);
        cairo_font_options_destroy(fo);
        picture.graph = r.graph;
        picture.osc_waves = r.osc_waves;
        picture.values = [&](const std::string &path, int) { return cond.default_value(path); };
        g_live_editor = [&](cairo_t *c, double w, double h) {
            static bool inside = false; // the defaults never show the diagnostics page; a guard in case they did
            if (inside)
                return;
            inside = true;
            cairo_save(c);
            cairo_scale(c, w / layout.width, w / layout.width);
            (void)h;
            picture.render(canvas);
            cairo_restore(c);
            inside = false;
        };
    }
    if (getenv("VTIRENDER_LIVE_CHECK")) { // every picture the layout and the plug-in name, drawn live?
        if (!live) {
            fprintf(stderr, "vtirender: VTIRENDER_LIVE_CHECK needs the Modern skin (VTI_SKIN_MODERN=1)\n");
            return 2;
        }
        // the renderer's own pictures and the plug-in's (viruseditor.cpp: info pages, sync notes) beside the layout's
        std::set<std::string> names = {"BG_Page_Browser.png", "BG_Page_Info.png", "BTN_Ok_Red.png",
                                       "BTN_Dont_Show_Again.png", "FNT_LCD_5x7_Rot.png"};
        std::map<std::string, std::string> where; // a layout picture -> the element naming it first
        // the attributes the renderer draws (editorrender.cpp); others name pictures nothing draws
        std::function<void(const Element &)> walk = [&](const Element &e) {
            for (const char *a : {"NormalBack", "DisabledBack", "PressedBack", "NormalHandle", "ControlFont",
                                  "DisabledFont", "SelectedFont"})
                if (e.w > 0 && e.h > 0 && !e.get(a).empty() && names.insert(e.get(a)).second) // 0 x 0: never drawn
                    where[e.get(a)] = e.type + " " + a + " " + e.get("Parameter") + " (" + std::to_string(e.w) + "x" +
                                     std::to_string(e.h) + ")";
            for (auto &c : e.children)
                walk(c);
        };
        for (auto &e : layout.elements)
            walk(e);
        for (auto &n : names)
            if (!canvas.image(n) && where.count(n))
                fprintf(stderr, "vtirender:   %s is the %s\n", n.c_str(), where[n].c_str());
        printf("%zu pictures, %zu without a live drawing\n", names.size(), canvas.missing.size());
        // the controls' names as the original prints them: upper case, its words (user 2026-12-11). Every
        // background drawn once collects them; a few samples guard the per-page words.
        // Once with the skin's own typeface (IBM Plex Sans from the bundle, loaded above from the same files), then
        // with three a system may give the plug-in instead should the bundle's fonts not load (Noto as "Sans", an
        // Arial-like one, DejaVu): a name has to find its place with each. A name not installed falls back to the
        // default, which only repeats the "Sans" run.
        int bad = 0;
        { // a table row that moves nothing in the TI's layout nor in the Snow's: a typo or a control long gone.
          // Rows for one of the two are fine (the pages they share differ in a few controls).
            EditorLayout other;
            const DeviceFiles of = files->files_for(getenv("VTIRENDER_SNOW") ? DeviceType::TI : DeviceType::Snow);
            if (other.load(files->get(of.editor), err)) {
                const std::vector<size_t> there = apply_modern(other);
                for (size_t i : no_match)
                    if (std::find(there.begin(), there.end(), i) != there.end()) {
                        const LayoutPatch &p = modern_patches()[i];
                        bad++, fprintf(stderr, "vtirender: layout: table row %zu (%s %s \"%s\" %s) matches no control\n",
                                       i, p.page.c_str(), p.type.c_str(), p.param.c_str(), p.was.c_str());
                    }
            } else
                bad++, fprintf(stderr, "vtirender: the other model's layout: %s\n", err.c_str());
        }
        size_t count = 0;
        // the skin's typeface is the bundled one, in both weights the skin draws with
        for (const bool bold : {false, true})
            if (const std::string f = font_file(SANS, bold),
                want = std::string(VTI_FONT_DIR "/IBMPlexSans-") + (bold ? "Bold.ttf" : "Regular.ttf");
                f != want)
                bad++, fprintf(stderr, "vtirender: the skin's typeface %s%s comes from %s, not from %s\n", SANS,
                               bold ? " bold" : "", f.c_str(), want.c_str());
        if (const std::string f = font_file(LIST_FACE, false), want = VTI_FONT_DIR "/IBMPlexMono-Regular.ttf"; f != want)
            bad++, fprintf(stderr, "vtirender: the browser's list face %s comes from %s, not from %s\n", LIST_FACE,
                           f.c_str(), want.c_str());
        // Every field's text in its box (user 2026-12-11: a part's name sat low in its field, a 13 px menu's
        // descenders hung out of it): drawn once per text element as the renderer does, inside the picture's
        // tile insets; the line from the capitals' top to the descenders' end has to stay in the element's box,
        // and a middle-aligned one has its capitals within 1 px of the box's middle.
        {
            std::set<std::string> said;
            cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 8, 8);
            cairo_t *c = cairo_create(sf);
            std::function<void(const Element &, const std::string &)> fields = [&](const Element &e,
                                                                                  const std::string &page) {
                static const std::set<std::string> types = {"StaticText", "NameEdit",   "TextSlider", "Menu",
                                                            "HierarchicMenu", "SearchEdit", "URLButton"};
                const std::string &bg = e.get("NormalBack");
                const Drawing *d = canvas.live->find(e.get("ControlFont"));
                const std::string &align = e.get("Align");
                int tl = 0, tr = 0, tt = 0, tb = 0;
                if (auto t = layout.tiles.find(bg); t != layout.tiles.end())
                    tl = t->second.left, tr = t->second.right, tt = t->second.top, tb = t->second.bottom;
                const int fw = e.w - tl - tr, fh = e.h - tt - tb;
                if (types.count(e.type) && d && d->text && align != "No Label" && fw > 0 && fh > 0) {
                    double size = 0;
                    g_text_sink = [&](const std::string &, double s, Col, bool) { size = s; };
                    cairo_save(c);
                    cairo_translate(c, tl, tt);
                    d->text(c, "Ag", fw, fh, align);
                    double bx = 0, base = 0; // the pen after the string: its baseline
                    cairo_get_current_point(c, &bx, &base);
                    cairo_restore(c);
                    g_text_sink = nullptr;
                    base += tt;
                    // (an 18 px field is a ring's value: figures, nothing below the baseline; a line of up to
                    // 10 px without a face of its own may reach 2 px lower, the canvases let that through)
                    const double top = base - 0.72 * size, bottom = base + (fh == 18 ? 0 : 0.24 * size),
                                 room = e.h + (bg.empty() && fh <= 10 ? 2 : 0);
                    char where[200];
                    snprintf(where, sizeof where, "%s %s (%dx%d) on %s", e.type.c_str(), e.get("Parameter").c_str(),
                             e.w, e.h, page.c_str());
                    char f[400] = "";
                    if (top < -0.5 || bottom > room + 0.5)
                        snprintf(f, sizeof f, "the %g px text of %s reaches out of its box: %.1f to %.1f", size, where,
                                 top, bottom);
                    else if (align.find("Top") == std::string::npos && align.find("Bottom") == std::string::npos &&
                             std::abs(base - 0.36 * size - e.h / 2.0) > 1)
                        snprintf(f, sizeof f, "the %g px text of %s is not vertically centred: capitals %.1f to %.1f",
                                 size, where, top, base);
                    if (*f && said.insert(f).second)
                        bad++, fprintf(stderr, "vtirender: layout: %s\n", f);
                }
                for (auto &ch : e.children)
                    fields(ch, bg.rfind("BG_", 0) == 0 ? bg : page);
            };
            for (auto &e : layout.elements)
                fields(e, "");
            cairo_destroy(c);
            cairo_surface_destroy(sf);
        }
        // A container's box is drawn once, at the size of the first container naming it: a smaller one shows
        // only its top left part (user 2026-12-11 round 3: the LFO display had one round corner, the others cut
        // off, its box was drawn for an oscillator's 226 x 40 one). Each size needs a name of its own.
        {
            std::set<std::string> said;
            std::function<void(const Element &)> boxes = [&](const Element &e) {
                const std::string &bg = e.get("NormalBack");
                const Drawing *d = e.type.find("Container") != std::string::npos ? canvas.live->find(bg) : nullptr;
                // (the Snow's part headers are fields of a fixed size at fixed places, not a box)
                if (d && !d->sized && !layout.tiles.count(bg) && e.w > 0 && e.h > 0 && (e.w != d->w || e.h != d->h) &&
                    bg.rfind("DSP_Channel_PR_BG", 0) != 0 &&
                    said.insert(bg + std::to_string(e.w) + "x" + std::to_string(e.h)).second)
                    bad++, fprintf(stderr, "vtirender: layout: %s is drawn %dx%d, a container with it is %dx%d\n",
                                   bg.c_str(), d->w, d->h, e.w, e.h);
                for (auto &ch : e.children)
                    boxes(ch);
            };
            for (auto &e : layout.elements)
                boxes(e);
        }
        // Text lines below each other (user 2026-12-11: lines 2 and 3 of "Virus unavailable" stood in each other,
        // 11 px text on the layout's 10 px line pitch): two texts of one container that share a column stand at
        // least a line's height apart (LINE_HEIGHT times SIZE_TEXT).
        {
            const int pitch = (int)std::round(SIZE_TEXT * LINE_HEIGHT);
            std::set<std::string> said;
            std::function<void(const Element &, const std::string &)> lines = [&](const Element &e,
                                                                                 const std::string &page) {
                const std::string &bg = e.get("NormalBack");
                const std::string here = bg.rfind("BG_", 0) == 0 ? bg : page;
                for (auto &a : e.children)
                    for (auto &b : e.children)
                        if (a.type == "StaticText" && b.type == "StaticText" && a.h <= 14 && b.h <= 14 &&
                            b.y > a.y && b.y - a.y < pitch && a.x < b.x + b.w && b.x < a.x + a.w &&
                            a.get("Condition") == b.get("Condition") &&
                            said.insert(here + std::to_string(a.x) + "," + std::to_string(a.y)).second)
                            bad++, fprintf(stderr, "vtirender: layout: %s: the text lines at %d,%d and %d,%d stand %d px "
                                                   "apart, under a line's %d\n",
                                           here.c_str(), a.x, a.y, b.x, b.y, b.y - a.y, pitch);
                for (auto &ch : e.children)
                    lines(ch, here);
            };
            for (auto &e : layout.elements)
                lines(e, "");
        }
        // A menu with up / down keys is at least 20 px high (user 2026-12-11 round 4: the saturation type's was
        // 13, its keys 7 and 6). And what an oscillator's display holds keeps LABEL_GAP below the title's
        // baseline (round 4: the HyperSaw's bars reached up to the word HYPERSAW).
        {
            std::function<void(const Element &)> sizes = [&](const Element &e) {
                const std::string &bg = e.get("NormalBack");
                if (bg.rfind("DSP_Menu_Keys_", 0) == 0 && e.h < 20)
                    bad++, fprintf(stderr, "vtirender: layout: the menu %s with its keys is %d px high, under 20\n",
                                   e.get("Parameter").c_str(), e.h);
                for (auto &ch : e.children) {
                    if (bg.rfind("DSP_BG_Osc_View", 0) == 0 && ch.y < OSC_VIEW_TITLE + LABEL_GAP)
                        bad++, fprintf(stderr, "vtirender: layout: %s: the %s begins %d px under the title's baseline\n",
                                       bg.c_str(), ch.type.c_str(), ch.y - OSC_VIEW_TITLE);
                    sizes(ch);
                }
            };
            for (auto &e : layout.elements)
                sizes(e);
        }
        // Round 6 (user 2026-12-13), read off the pictures themselves: one frame of a drawing as pixels.
        {
            struct Shot {
                cairo_surface_t *sf;
                int w, h;
                Shot(const Drawing &d, int frame) : w(d.w), h(d.h)
                {
                    sf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
                    cairo_t *c = cairo_create(sf);
                    d.draw(c, frame);
                    cairo_destroy(c);
                    cairo_surface_flush(sf);
                }
                ~Shot() { cairo_surface_destroy(sf); }
                uint32_t at(int x, int y) const // premultiplied ARGB
                {
                    uint32_t v;
                    memcpy(&v, cairo_image_surface_get_data(sf) + y * cairo_image_surface_get_stride(sf) + x * 4, 4);
                    return v;
                }
                bool is(int x, int y, uint32_t rgb) const // that colour, opaque
                {
                    const uint32_t v = at(x, y);
                    auto near = [](uint32_t a, uint32_t b) { return a > b ? a - b <= 3 : b - a <= 3; };
                    return (v >> 24) >= 252 && near((v >> 16) & 255, (rgb >> 16) & 255) &&
                           near((v >> 8) & 255, (rgb >> 8) & 255) && near(v & 255, rgb & 255);
                }
                bool accent(int x, int y) const // the accent or a blend that reads as it
                {
                    const uint32_t v = at(x, y), a = v >> 24;
                    return a >= 128 && ((v >> 16) & 255) * 255 / a > 200 && ((v >> 8) & 255) * 255 / a < 150 &&
                           (v & 255) * 255 / a < 120;
                }
            };
            // Wheels and knobs (item 2; user 2026-12-13 after seeing it: only a knob with its value inside is a
            // wheel). A wheel - the layout's MaskedKnobs and the send wheels in the LFO rate ring's picture - and
            // the knobs the original draws without a ring have no value arc: their only accent is a wheel's pointer
            // mark, and any accent pixel more than 15 degrees beside where the knob points is an arc. Every other
            // knob keeps the arc it had (bug caught both ways: an arc left on a wheel, the arc taken from a knob
            // that has no value inside).
            std::set<std::string> wheels;
            std::function<void(const Element &)> masked = [&](const Element &e) {
                if (e.type == "MaskedKnob")
                    wheels.insert(e.get("NormalBack")), wheels.insert(e.get("DisabledBack"));
                for (auto &ch : e.children)
                    masked(ch);
            };
            for (auto &e : layout.elements)
                masked(e);
            for (auto &kv : canvas.live->drawings) {
                const Drawing &d = kv.second;
                if (kv.first.rfind("KNB_", 0) != 0 || d.frames < 2 || d.w != d.h)
                    continue;
                std::string base = kv.first.substr(0, kv.first.find_first_of("."));
                if (const size_t on_sub = base.find("_Sub"); on_sub != std::string::npos) // (lighter, on a sub panel)
                    base.erase(on_sub, 4);
                bool none = wheels.count(kv.first) || kv.first.rfind("KNB_LFO_Rate", 0) == 0;
                for (const char *plain : {"KNB_Standard", "KNB_Klein", "KNB_Semi", "KNB_Easy_Env", "KNB_Osc_Small"})
                    none = none || base == plain || base == std::string(plain) + "_Trs";
                // Rule 0 (round 6j): a name's gap counts from the knob's visible lower edge, knob_inset above its
                // element's. Bug caught: a recipe whose body ends elsewhere than the gap assumes.
                if (base.size() < 4 || base.compare(base.size() - 4, 4, "_Trs") != 0) {
                    const Shot shot(d, d.frames / 2);
                    int low = -1;
                    for (int y = 0; y < d.h; y++)
                        for (int x = 0; x < d.w; x++)
                            if ((shot.at(x, y) >> 24) >= 128)
                                low = y;
                    const bool wheel = wheels.count(kv.first) || kv.first.rfind("KNB_LFO_Rate", 0) == 0;
                    const double inset = knob_inset(d.w, wheel);
                    if (std::abs(d.h - (low + 1) - inset) > 1.5) // (a plain face: up to 1.4 px lower)
                        bad++, fprintf(stderr, "vtirender: the knob %s (%d px) ends %d px above its lower edge, the name gap counts with %.1f\n",
                                       kv.first.c_str(), d.w, d.h - (low + 1), inset);
                }
                // shortcut: the faded pictures ("_Trs", the same recipe at 37 %) are not read: their accent blends
                // with the track under it and is no longer told by colour; check them when they get a recipe of
                // their own
                if (!none && base.size() > 4 && base.compare(base.size() - 4, 4, "_Trs") == 0)
                    continue;
                if (!none) { // at its full value the arc reaches far from the pointer's end, also a bipolar one
                    const int f = d.frames - 1;
                    const Shot shot(d, f);
                    const double c = d.w / 2.0;
                    bool arc = false;
                    for (int y = 0; y < d.h; y++)
                        for (int x = 0; x < d.w; x++)
                            arc = arc || (shot.accent(x, y) &&
                                          std::abs(std::remainder(std::atan2(y + 0.5 - c, x + 0.5 - c) - 2.25 * M_PI,
                                                                  2 * M_PI)) > M_PI / 2);
                    if (!arc)
                        bad++, fprintf(stderr, "vtirender: the knob %s has lost its value arc\n", kv.first.c_str());
                    continue;
                }
                for (const int f : {d.frames - 1, d.frames / 4}) {
                    const Shot shot(d, f);
                    const double c = d.w / 2.0, points = (0.75 + 1.5 * f / (d.frames - 1)) * M_PI;
                    double worst = 0;
                    for (int y = 0; y < d.h; y++)
                        for (int x = 0; x < d.w; x++)
                            if (shot.accent(x, y) && std::hypot(x + 0.5 - c, y + 0.5 - c) > 4)
                                worst = std::max(worst, std::abs(std::remainder(
                                                            std::atan2(y + 0.5 - c, x + 0.5 - c) - points, 2 * M_PI)));
                    if (worst > 15 * M_PI / 180) {
                        bad++, fprintf(stderr, "vtirender: the knob %s has a value arc: accent %.0f degrees beside its "
                                               "pointer (frame %d)\n", kv.first.c_str(), worst * 180 / M_PI, f);
                        break;
                    }
                }
            }
            // Faders (user 2026-12-13, round 6c). A balance fader - its parameter is bipolar: it shows a negative
            // (or left) value at its lowest, as the oscillator volume with the saturation above its middle, the
            // balances, an LFO's contour, a matrix amount, the Snow's part pan - is filled from its middle
            // to the thumb (nothing when centred) and has a small mark at the middle. A level fader is filled from
            // its left end. Bugs caught: a bipolar parameter on a level fader (the vocoder's two balances were), a
            // balance filled from the left or not at all, a level without its fill, the middle mark missing.
            // Sub-card step (same round): a knob, key or menu on a sub panel (#2b3036) must show a body or edge
            // colour - not text, pointer or accent; on at least 3 % of its opaque pixels - that is as much lighter
            // than the panel as a control's body (#2c3036) is lighter than a card (#1c1f24). Bug caught: a control
            // whose body has the panel's colour and whose edge is weaker than that step (hard to see).
            // The on/off keys (K4): every one a 17 x 13 key, at rest face #2b3036 with a 1 px edge #3d434b, on a
            // solid accent face without an edge (they were round lights); an LFO's clock key has the same faces.
            std::set<std::string> said;
            auto luma = [](uint32_t v) { return (((v >> 16) & 255) * 299 + ((v >> 8) & 255) * 587 + (v & 255) * 114) / 1000.0; };
            const double step = luma(0x2c3036) - luma(0x1c1f24);
            std::function<void(const Element &, const std::string &, int, int, bool)> looks =
                [&](const Element &e, const std::string &page, int ox, int oy, bool on_sub) {
                const std::string &bg = e.get("NormalBack"), &par = e.get("Parameter");
                const std::string here = bg.rfind("BG_Page_", 0) == 0 && e.w >= 690 ? bg : page;
                const Drawing *d = canvas.live->find(bg);
                const int fx = ox + e.x, fy = oy + e.y;
                // on a sub panel: one the page lists, or the distortion's FILTER panel, which is its container
                bool sub = on_sub;
                if (auto pc = page_cards().find(here); pc != page_cards().end())
                    for (const Card &c : pc->second)
                        sub = sub || (c.sub && fx >= c.x && fy >= c.y && fx + e.w <= c.x + c.w && fy + e.h <= c.y + c.h);
                const bool ctl = e.type == "Knob" || e.type == "Button" || e.type == "RadioButton" || e.type == "Menu" ||
                                 e.type == "HierarchicMenu" || e.type == "IncButton" || e.type == "DecButton";
                if (sub && ctl && d && e.w > 0 && e.h > 0 && said.insert("step|" + bg).second) {
                    cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, e.w, e.h);
                    cairo_t *c = cairo_create(sf);
                    if (d->sized)
                        d->sized(c, e.w, e.h);
                    else
                        d->draw(c, 0);
                    cairo_destroy(c);
                    cairo_surface_flush(sf);
                    std::map<uint32_t, int> seen;
                    int opaque = 0;
                    for (int y = 0; y < e.h; y++)
                        for (int x = 0; x < e.w; x++) {
                            uint32_t v;
                            memcpy(&v, cairo_image_surface_get_data(sf) + y * cairo_image_surface_get_stride(sf) + x * 4, 4);
                            if ((v >> 24) >= 250)
                                opaque++, seen[v & 0xffffff]++;
                        }
                    cairo_surface_destroy(sf);
                    double best = -1000;
                    for (auto &kv : seen) {
                        const uint32_t v = kv.first;
                        const int hi = std::max({(v >> 16) & 255, (v >> 8) & 255, v & 255});
                        if (kv.second * 100 >= opaque * 3 && hi < 150) // (text, pointers and the accent are brighter)
                            best = std::max(best, luma(v) - luma(0x2b3036));
                    }
                    if (opaque && best < step - 0.5)
                        bad++, fprintf(stderr, "vtirender: sub-card step: %s (%s on %s) stands out from its panel by %.0f, "
                                               "a control from its card by %.0f\n", bg.c_str(), par.c_str(), here.c_str(),
                                       best, step);
                }
                // A value strip is as large as every control that shows it (user 2026-12-13, round 6d: the balance
                // faders jumped while dragged). The renderer finds a strip's frame by the control's height, so a
                // 22 px high strip on a 14 px high fader showed frames of other values. Bug caught: one bitmap
                // name on controls of two sizes.
                if ((e.type.find("Knob") != std::string::npos || e.type.find("Slider") != std::string::npos) && d &&
                    d->frames > 1 && e.w > 0 && e.h > 0 && (d->w != e.w || d->h != e.h) && said.insert("size|" + bg + par).second)
                    bad++, fprintf(stderr, "vtirender: the strip %s is %dx%d, its control %s on %s %dx%d: wrong frames "
                                           "while it moves\n", bg.c_str(), d->w, d->h, par.c_str(), here.c_str(), e.w, e.h);
                const Parameter *prm = par.empty() ? nullptr : cond.find(par);
                // bipolar by what it shows (every range is 0..127): a minus or "L<" at its lowest value
                const std::string lowest = r.value_text(par, prm ? prm->min : 0);
                const bool balance = lowest.rfind("-", 0) == 0 || lowest.rfind("L<", 0) == 0;
                if (e.type == "HorizontalSlider" && d && d->frames > 2 && e.x >= 0 && bg.rfind("FDR_", 0) == 0 &&
                    bg.find("Pattern_Length") == std::string::npos && said.insert(bg + "|" + par).second) {
                    if (getenv("VTIRENDER_FADERS"))
                        printf("fader %-8s %-40s %-28s on %s (shows %s | %s | %s)\n", balance ? "balance" : "level",
                               par.c_str(), bg.c_str(), here.c_str(), r.value_text(par, prm ? prm->min : 0).c_str(),
                               r.value_text(par, prm ? (prm->min + prm->max + 1) / 2 : 64).c_str(),
                               r.value_text(par, prm ? prm->max : 127).c_str());
                    // where the accent stands in a frame: its left and right end (-1: none)
                    auto span = [&](int f) {
                        const Shot shot(*d, f);
                        std::pair<int, int> at{-1, -1};
                        for (int y = 0; y < d->h; y++)
                            for (int x = 0; x < d->w; x++)
                                if (shot.accent(x, y))
                                    at = {at.first < 0 ? x : std::min(at.first, x), std::max(at.second, x)};
                        return at;
                    };
                    // the thumb (the value colour) follows the value evenly from end to end: its middle in every
                    // frame where the control's 1:1 drag expects it, 7 px inside both ends (bug caught: a thumb
                    // that stands still, jumps or runs backwards between two values)
                    for (int fr = 0; fr < d->frames; fr++) {
                        const Shot shot(*d, fr);
                        double sum = 0, n = 0;
                        for (int x = 0; x < d->w; x++)
                            if (shot.is(x, d->h / 2, 0xf2f4f6))
                                sum += x + 0.5, n++;
                        const double want = 7 + (double)fr / (d->frames - 1) * (d->w - 14);
                        if (!n || std::abs(sum / n - want) > 1) {
                            bad++, fprintf(stderr, "vtirender: the slider %s (%s on %s): its thumb at frame %d stands at "
                                                   "%.1f, not %.1f\n", bg.c_str(), par.c_str(), here.c_str(), fr,
                                           n ? sum / n : -1, want);
                            break;
                        }
                    }
                    // a disabled slider's thumb covers its track: nothing else is drawn where the thumb is. The plug-in
                    // draws a disabled picture shape by shape at 37 %, so the track's line showed through the thumb
                    // (user 2026-12-13, a Matrix slot without a source). Drawn here with every shape added to what
                    // is under it: the thumb's middle, on the track, must be as bright as the thumb 4 px above it.
                    // (the same day, the vocoder's balance sliders while the vocoder is off: a control that cannot
                    // be used now is its normal picture at 37 %, so that one too)
                    for (const Drawing *dd : {canvas.live->find(e.get("DisabledBack")), d}) {
                        if (!dd || dd->frames != d->frames)
                            continue;
                        cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, dd->w, dd->h);
                        cairo_t *c = cairo_create(sf);
                        cairo_set_operator(c, CAIRO_OPERATOR_ADD);
                        const int fr = dd->frames / 4, tx = (int)(7 + (double)fr / (dd->frames - 1) * (dd->w - 14));
                        dd->draw(c, fr);
                        cairo_destroy(c);
                        cairo_surface_flush(sf);
                        auto px = [&](int y) {
                            uint32_t v;
                            memcpy(&v, cairo_image_surface_get_data(sf) + y * cairo_image_surface_get_stride(sf) + tx * 4, 4);
                            return v;
                        };
                        if (px(dd->h / 2) != px(dd->h / 2 - 4))
                            bad++, fprintf(stderr, "vtirender: the dimmed slider %s (%s on %s): its track shows through "
                                                   "the thumb (%08x on the track, %08x above it)\n",
                                           dd->name.c_str(), par.c_str(), here.c_str(), px(dd->h / 2),
                                           px(dd->h / 2 - 4));
                        cairo_surface_destroy(sf);
                    }
                    const auto low = span(0), mid = span(d->frames / 2), high = span(d->frames - 1);
                    const int m = d->w / 2;
                    const char *f = nullptr;
                    if (balance && (low.first < 0 || low.second > m + 1 || low.first > 14))
                        f = "a balance, is not filled from its middle to the thumb at its left end";
                    else if (balance && (high.first < m - 1 || high.second < d->w - 14))
                        f = "a balance, is not filled from its middle to the thumb at its right end";
                    else if (balance && mid.first >= 0 && mid.second - mid.first > 2)
                        f = "a balance, shows a fill when centred";
                    else if (balance && (Shot(*d, 0).at(m, std::max(0, d->h / 2 - 4)) >> 24) < 128)
                        f = "a balance, has no mark at its middle";
                    else if (!balance && (low.first >= 0 || high.first < 0 || high.first > 12 || mid.first > 12))
                        f = "a level, is not filled from its left end to the thumb";
                    if (f)
                        bad++, fprintf(stderr, "vtirender: the slider %s (%s on %s), %s\n", bg.c_str(), par.c_str(),
                                       here.c_str(), f);
                }
                const bool key = e.type == "Button" && (bg.find("LED") != std::string::npos || par == "Arpeggiator/HoldEnable"),
                           clock = bg.rfind("BTN_Clock", 0) == 0;
                if ((key || clock) && e.w > 0 && e.h > 0 && !sub) { // (on a sub panel: lighter, the sub-card step)
                    char f[300] = "";
                    if (key && (e.w != 17 || e.h != 13))
                        snprintf(f, sizeof f, "the on/off key %s (%s) is %dx%d, not 17x13", par.c_str(), bg.c_str(), e.w, e.h);
                    else if (!d || d->frames < 2)
                        snprintf(f, sizeof f, "the on/off key %s has no picture of two states", bg.c_str());
                    else if (const Shot off(*d, 0), on(*d, 1); !off.is(0, d->h / 2, 0x3d434b) || !off.is(2, d->h / 2, 0x2b3036))
                        snprintf(f, sizeof f, "the on/off key %s at rest: not a #2b3036 face with a #3d434b edge", bg.c_str());
                    else if (!on.is(0, d->h / 2, 0xff5a36) || !on.is(2, d->h / 2, 0xff5a36))
                        snprintf(f, sizeof f, "the on/off key %s switched on: not a solid #ff5a36 face", bg.c_str());
                    if (*f && said.insert(f).second)
                        bad++, fprintf(stderr, "vtirender: %s\n", f);
                }
                for (auto &ch : e.children)
                    looks(ch, here, fx, fy, on_sub || bg == "BG_Page_FX_DistortionFilter.png" ||
                                                bg == "BG_Page_FX_DistortionStomps.png");
            };
            for (auto &e : layout.elements)
                looks(e, "", 0, 0, false);
        }
        for (const char *face : {"IBM Plex Sans", "Sans", "Liberation Sans", "DejaVu Sans"}) {
            SANS = face;
            std::map<std::string, std::string> labels; // "page|parameter" -> text
            std::set<std::string> shown;                // "page|text" of the labels drawn
            std::map<std::string, std::string> dropped; // without a free place, not drawn: "page|parameter" -> text
            std::set<std::string> small;                // words drawn at the last-resort size
            g_label_sink = [&](const std::string &page, const std::string &param, const std::string &text, int lines,
                               double size) {
                labels[page + "|" + param] = text;
                if (lines)
                    shown.insert(page + "|" + text);
                else
                    dropped[page + "|" + param] = text;
                if (getenv("VTIRENDER_LABEL_REPORT") && !strcmp(face, "IBM Plex Sans") &&
                    (lines > 1 || size == SIZE_LAST) && text.find('\n') == std::string::npos)
                    printf("label %s|%s: %d lines, %g px\n", page.c_str(), param.c_str(), lines, size);
            };
            // The type scale (user 2026-12-11): every text is 11, 13 or 16 px (the logo larger) in a colour of the
            // roles. Smaller only where listed here, each a case the user knows: 10 px as the last resort, the
            // browser's program numbers (SIZE_NUMBER), and three pictures whose print has no room for more yet.
            // The words at the last-resort size (SIZE_LAST), each for want of room at SIZE_TEXT: the names of the
            // Osc page's small cards and of FX 2's delay and reverb (a card's names share a size), the wavetable
            // oscillators' knob row, and keys narrower than their word. A new one fails here: find it room first.
            static const std::set<std::string> ten = {
                "LENGTH", "STEP", "VEL", // keys: the arpeggiator's randomize keys
                "LOAD", "SAVE", // the part rows' 32 x 13 keys (user 2026-12-11 round 4)
                "DETUNE", "F-SHIFT", "F-SPREAD", "FORMANT-SHIFT", "INTERPOL", "INTERPOLATION", // wavetable boxes
                // with the wider typefaces only (Liberation Sans, DejaVu Sans)
                "LINK", "PAR4", "SER4", "SER6", "SPLIT",
                // the filter routing diagram's boxes (user 2026-12-13, round 6e: 8 px was too small to read)
                "2 POLE", "4 POLE", "SAT", "OSC 1 + SUB", "OSC 2 + NSE"};
            static const std::map<std::string, double> pictures = {
                {"OSC 1 + 2", 8}, {"NOISE", 8}, {"SUB", 8}, {"OSC", 8},
                // FILTER COMMON's three titles in its routing panel (user 2026-12-13: 2 px smaller than a name)
                {"ROUTING", 9}, {"SATURATION", 9}, {"KEYBASE", 9}};
            auto is = [](Col c, uint32_t v) { return c.r == hex(v).r && c.g == hex(v).g && c.b == hex(v).b; };
            g_layout_sink = [&](const std::string &fault) { // once per fault: the faces repeat most of them
                static std::set<std::string> said;
                if (said.insert(fault).second)
                    bad++, fprintf(stderr, "vtirender: layout (%s): %s\n", face, fault.c_str());
            };
            // (user 2026-12-11: the Filter page said SATURATION twice, under the slider's right half and under the
            // saturation type's menu)
            const std::string *drawing = nullptr; // the picture being drawn
            int saturation = 0;
            g_text_sink = [&](const std::string &t, double size, Col c, bool bold) {
                if (drawing && *drawing == "BG_Page_Filter.png" && t == "SATURATION")
                    saturation++;
                const bool scale = size == SIZE_TEXT || size == SIZE_VALUE || size >= SIZE_RING;
                const auto pic = pictures.find(t);
                const bool octave = size == 6 && t.size() <= 3 && t[0] >= 'A' && t[0] <= 'G'; // key base marks
                const bool number = size == SIZE_NUMBER && !t.empty() && // the browser's program numbers, 18 px wide
                                    std::all_of(t.begin(), t.end(), [](char ch) { return ch >= '0' && ch <= '9'; });
                if (size == SIZE_LAST)
                    small.insert(t);
                if (!scale && !number && !(size == SIZE_LAST && ten.count(t)) &&
                    !(pic != pictures.end() && pic->second == size) && !octave)
                    bad++, fprintf(stderr, "vtirender: text off the type scale: \"%s\" at %g px\n", t.c_str(), size);
                // the colours the roles replaced; secondary only bold or large; the accent only as large type
                if (is(c, 0xeceef1) || is(c, 0xa3a9b3) || is(c, 0x6c737e) || is(c, 0xc3c8cf) ||
                    (is(c, 0xb4bac3) && size < 12 && !bold) || (is(c, 0xff5a36) && size < SIZE_RING))
                    bad++, fprintf(stderr, "vtirender: text colour outside the roles: \"%s\" at %g px\n", t.c_str(),
                                   size);
            };
            for (auto &kv : canvas.live->drawings) // every frame: keys and displays have their words in them
                if (kv.second.draw && kv.second.w > 0 && kv.second.h > 0) {
                    cairo_surface_t *sf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, kv.second.w, kv.second.h);
                    cairo_t *c = cairo_create(sf);
                    drawing = &kv.first;
                    for (int f = 0; f < kv.second.frames; f++)
                        kv.second.draw(c, f);
                    cairo_destroy(c);
                    cairo_surface_destroy(sf);
                }
            g_text_sink = nullptr;
            // (user 2026-12-13: twice, like the original - the OSC VOL / SATURATION slider's half and the title of the
            // saturation type's menu; no third one)
            if (saturation != 2)
                bad++, fprintf(stderr, "vtirender: the Filter page says SATURATION %d times (%s), not twice\n",
                               saturation, face);
            g_layout_sink = nullptr;
            if (getenv("VTIRENDER_LABEL_REPORT") && !strcmp(face, "IBM Plex Sans"))
                for (auto &t : small)
                    printf("10 px: \"%s\"\n", t.c_str());
            g_label_sink = nullptr;
            count = labels.size();
            for (auto &[k, t] : labels)
                if (std::any_of(t.begin(), t.end(), [](char ch) { return ch >= 'a' && ch <= 'z'; }))
                    bad++, fprintf(stderr, "vtirender: label not in upper case: %s = %s\n", k.c_str(), t.c_str());
            if (!getenv("VTIRENDER_SNOW"))
                for (auto [k, t] :
                     std::map<std::string, std::string>{{"BG_Page_LFO.png|LFO 1/Keyfollow", "KEY FLW"},
                                                        {"BG_Page_Filter.png|Amp Envelope/Attack", "A"},
                                                        {"BG_Page_Easy.png|Amp Envelope/Attack", "ATTACK"},
                                                        {"BG_Page_LFO.png|LFO 1/Dest Assign Target", "ASSIGN"}})
                    if (labels[k] != t)
                        bad++, fprintf(stderr, "vtirender: label %s = \"%s\", the original's is \"%s\"\n", k.c_str(),
                                       labels[k].c_str(), t.c_str());
            // named by their cards instead: the FX 2 switches (title line), the arp's length row (its key)
            static const std::set<std::string> by_card = {"BG_Page_FX_2.png|FX/Delay Switch",
                                                          "BG_Page_FX_2.png|FX/Reverb Switch",
                                                          "BG_Arp_User_Pattern.png|Arpeggiator/UserPatternLength"};
            if (!getenv("VTIRENDER_SNOW")) // drawn, not only named: a label two controls share at one place (chorus
                // Mix / Mix2 by type) shows only when both have the same words; oscillator 1's own entries
                for (const char *pt : {"BG_Page_Easy.png|CHORUS MIX", "BG_Page_Osc.png|SYNC 1▸2"})
                    if (!shown.count(pt))
                        bad++, fprintf(stderr, "vtirender: label not drawn: %s\n", pt);
            // every name needs its own place: the same word elsewhere on the page is no excuse (the LFO page lost
            // KEY FLW of LFO 1 and 2 behind LFO 3's)
            for (auto &[k, t] : dropped)
                if (!by_card.count(k))
                    bad++, fprintf(stderr, "vtirender: label without a place (%s): %s = %s\n", face, k.c_str(),
                                   t.c_str());
        }
        // K4 keys are small (17 x 13): a click up to 6 px beside or 8 px above or below one still counts for it
        // (29 x 29, the old round light's area), except where another control stands (round 6f). Bugs caught: a
        // key one has to aim at; its larger area taking a neighbour's clicks.
        for (int p = 0; p <= 11; p++) {
            set["VirusControl/SelectedPage"] = p;
            const std::vector<Hit> all = r.visible_controls();
            for (const Hit &k : all) {
                const Element &e = *k.element;
                if ((e.type != "Button" && e.type != "RadioButton") || e.w != 17 || e.h != 13 ||
                    (e.get("NormalBack").find("LED") == std::string::npos && e.get("Parameter") != "Arpeggiator/HoldEnable"))
                    continue;
                for (int dy = -12; dy <= 12; dy += 12)
                    for (int dx = -12; dx <= 12; dx += 12) {
                        const int x = k.x + 8 + dx, y = k.y + 6 + dy;
                        bool taken = false; // another control's own area
                        for (const Hit &o : all)
                            taken |= o.element != &e && x >= o.x && x < o.x + o.element->w && y >= o.y && y < o.y + o.element->h;
                        const Hit h = r.hit_test(x, y);
                        if (taken ? h.element == &e || !h.element : h.element != &e)
                            bad++, fprintf(stderr, "vtirender: page %d: a click at %d,%d (%+d,%+d from the middle of the key %s) %s\n",
                                           p, x, y, dx, dy, e.get("Parameter").c_str(),
                                           taken ? "does not reach the control standing there" : "does not reach the key");
                    }
            }
        }
        SANS = "IBM Plex Sans";
        printf("%zu labels, %d wrong\n", count, bad);
        return canvas.missing.empty() && !bad ? 0 : 1;
    }
    if (getenv("VTIRENDER_LAYERS")) { // static layer, then the controls on top (checks the editor's cache order)
        r.layer = 1;
        r.render(canvas);
        r.layer = 2;
        r.render(canvas);
        r.layer = 0;
    } else
        r.render(canvas);
    // the sync page's two notes as the plug-in draws them there (viruseditor: time left, the patch just read):
    // VTIRENDER_SYNC_NOTES="first|second"
    if (const char *sn = getenv("VTIRENDER_SYNC_NOTES")) {
        const std::string n = sn, first = n.substr(0, n.find('|')), second = n.find('|') == std::string::npos ? "" : n.substr(n.find('|') + 1);
        const int x = live ? vti::SYNC_X : 480, dy = live ? vti::SYNC_NOTE_DY : 0;
        r.status_text(canvas, "FNT_LCD_5x7_Rot.png", first, x, 290 + dy, 381, 12);
        r.status_text(canvas, "FNT_LCD_5x7_Rot.png", second, x, 304 + dy, 381, 12);
    }
    if (const char *bn = getenv("VTIRENDER_BENCH")) { // average render time over N repaints
        int n = atoi(bn);
        auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; i++)
            r.render(canvas);
        printf("render: %.2f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / n);
        struct Null : Canvas { // the same without drawing: the model/condition overhead alone
            Canvas &real;
            explicit Null(Canvas &c) : real(c) {}
            void *image(const std::string &nm) override { return real.image(nm); }
            int image_width(void *i) override { return real.image_width(i); }
            int image_height(void *i) override { return real.image_height(i); }
            void blit(void *, int, int, int, int, int, int, double) override {}
            void fill(int, int, int, int, Rgba) override {}
            void line(double, double, double, double, Rgba) override {}
        } nc(canvas);
        t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < n; i++)
            r.render(nc);
        printf("logic only: %.2f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / n);
    }
    // Help mode ("? > Explain the Controls") on this page: every control a click reaches must be the one the help
    // finds at its middle, and have a note (bug caught: a control hidden from the help by another element, or one
    // without a text). Prints the ones that fail; exit 1 with any.
    if (getenv("VTIRENDER_HELP_SWEEP")) {
        std::map<const Element *, Hit> seen;
        for (int y = 0; y < layout.height; y += 2)
            for (int x = 0; x < layout.width; x += 2) {
                Hit h = r.hit_test(x, y);
                if (h.element && !h.element->get("Parameter").empty() && !seen.count(h.element))
                    seen[h.element] = h;
            }
        int failed = 0;
        for (auto &kv : seen) {
            const Element &e = *kv.first;
            const Hit h = r.help_hit_test(kv.second.x + e.w / 2, kv.second.y + e.h / 2);
            HelpText t;
            const std::string &par = e.get("Parameter");
            const bool same = h.element && h.element->get("Parameter") == par;
            if (!same || !help_for(par, t))
                failed++, printf("help: %s %s at %d,%d: %s\n", e.type.c_str(), par.c_str(), kv.second.x, kv.second.y,
                                 !same ? (h.element ? ("its middle gives " + h.element->get("Parameter")).c_str() : "its middle gives nothing")
                                       : "no text");
        }
        printf("help sweep: %zu controls, %d without help\n", seen.size(), failed);
        return failed ? 1 : 0;
    }
    if (getenv("VTIRENDER_LIST")) { // all controls of the page: type, parameter, position (4-pixel grid)
        std::map<const Element *, Hit> seen;
        for (int y = 0; y < layout.height; y += 4)
            for (int x = 0; x < layout.width; x += 4) {
                Hit h = r.hit_test(x, y);
                if (h.element && !seen.count(h.element))
                    seen[h.element] = h;
            }
        for (auto &kv : seen)
            printf("ctl %-16s %-50s part %2d at %3d,%3d %dx%d %s (in its parent at %d,%d)\n", kv.first->type.c_str(),
                   kv.first->get("Parameter").c_str(), kv.second.part, kv.second.x, kv.second.y, kv.first->w, kv.first->h,
                   kv.first->get("NormalBack").c_str(), kv.first->x, kv.first->y);
    }
    if (const char *at = getenv("VTIRENDER_AT")) { // debug: the control under a point "x,y"
        Hit h = r.hit_test(atoi(at), atoi(strchr(at, ',') + 1));
        if (h.element)
            printf("hit: %s %s part %d at %d,%d\n", h.element->type.c_str(), h.element->get("Parameter").c_str(), h.part,
                   h.x, h.y);
    }
    if (outline)
        fprintf(stderr, "vtirender: --outline is not supported any more\n");
    cairo_surface_write_to_png(surf, argv[1]);
    printf("%dx%d -> %s\n", layout.width, layout.height, argv[1]);
    cairo_destroy(cr);
    cairo_surface_destroy(surf);
    return 0;
}
