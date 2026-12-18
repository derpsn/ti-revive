// modernskin.inc - the Modern skin's drawing: what every bitmap name of the user's editor layout looks like, drawn
// from the control's type, size, parameter and position with cairo calls. Included twice, inside an anonymous
// namespace, after the headers it needs and after `using namespace vti;`:
//  - tools/vtirender.cpp with <cairo.h>: draws the pages offscreen;
//  - plugin/source/modernvector.cpp with a shim of the used cairo calls on VSTGUI (VTI_SKIN_VECTOR defined).
// Both draw every picture live from these drawings, sharp at every size; the skin has no PNG files
// (findings/skin-modern.md, vector pipeline). The layout only says where each control sits and what it controls.

struct Col {
    double r, g, b;
};
constexpr Col hex(uint32_t v) { return {((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0}; }
// The dark palette of concept 5; SUB and EDGE give the cards the original's grouping contrast. Text colours by
// role (user 2026-12-11, contrast research): TITLE card titles, VALUE what a control is set to, LABEL the controls'
// names and all other 11 px text, SECONDARY sub titles (only 12 px and larger, or bold: too weak for small regular
// text), DISABLED what cannot be used now. ACCENT fills and indicators; text in the accent takes ACCENT_TEXT (the
// pure accent is too dark for small letters).
const Col BG = hex(0x0e1013), CARD = hex(0x1c1f24), CARD_TOP = hex(0x23272d), SUB = hex(0x2b3036), EDGE = hex(0x2b3037),
          INSET = hex(0x14161a), LINE = hex(0x252930), SCOPE = hex(0x2d3239), TRACK = hex(0x30353c), FACE = hex(0x2c3036), RIM = hex(0x3a3f47),
          TITLE = hex(0xf5f6f8), VALUE = hex(0xf2f4f6), LABEL = hex(0xd0d4da), SECONDARY = hex(0xb4bac3),
          DISABLED = hex(0x7d848f), ACCENT = hex(0xff5a36), ACCENT_TEXT = hex(0xff8a66), WHITE = hex(0xffffff),
          KEY_EDGE = hex(0x3d434b); // the 1 px edge of an on/off key at rest (its face is SUB)
// SANS: IBM Plex Sans, carried by the plug-in's bundle (Contents/Resources/Fonts, native/resources/fonts; OFL) so
// every system draws and measures the same letters (digits of one width, I l 1 told apart). Regular and bold only.
const char *SANS = "IBM Plex Sans", *MONO = "DejaVu Sans Mono";

// The skin's switches, sinks and caches are per thread: every editor draws on its host's UI thread, and a host
// that runs two plug-in windows on two threads must not share them (review 2026-12-13).
thread_local bool g_off = false; // drawing a control that cannot be used now: no accent, or it would show as a dimmed orange
// Drawing a knob or key that stands on a sub panel (modernlayout panel_menus names it "..._Sub"): its body, edge
// and track colours as much lighter as the panel is lighter than a card, so it stands out from the panel by the
// step it has on a card (user 2026-12-13, round 6c: hard to see there; vtirender's check "sub-card step").
thread_local bool g_sub = false;
inline Col lift(Col c) { return {c.r + SUB.r - CARD.r, c.g + SUB.g - CARD.g, c.b + SUB.b - CARD.b}; }
bool on_sub_name(const std::string &n)
{
    return (n.rfind("KNB_", 0) == 0 || n.rfind("BTN_", 0) == 0) && n.find("_Sub") != std::string::npos;
}
void set(cairo_t *cr, Col c, double a = 1)
{
    if (g_off && c.r == ACCENT.r && c.g == ACCENT.g && c.b == ACCENT.b)
        c = DISABLED;
    if (g_sub)
        for (const Col &ground : {FACE, RIM, TRACK, SUB, KEY_EDGE})
            if (c.r == ground.r && c.g == ground.g && c.b == ground.b) {
                c = lift(c);
                break;
            }
    cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}

void rrect(cairo_t *cr, double x, double y, double w, double h, double r)
{
    r = std::min({r, w / 2, h / 2});
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 1.5 * M_PI);
    cairo_close_path(cr);
}

void fill_rrect(cairo_t *cr, double x, double y, double w, double h, double r, Col c, double a = 1)
{
    rrect(cr, x, y, w, h, r);
    set(cr, c, a);
    cairo_fill(cr);
}

// where text starts: on a whole pixel in the tool's PNGs (crisp at 1x); the plug-in draws at any zoom, where
// rounding in 1x units would make the letter spacing uneven
double text_x(double x)
{
#ifdef VTI_SKIN_VECTOR
    return x;
#else
    return std::round(x);
#endif
}

// One type scale on every page (user 2026-12-11: mixed sizes read badly): three sizes, two weights, in logical
// pixels at 100 %. Nothing shrinks to fit. A control's name that has no room takes two lines (place_label), then
// SIZE_LAST; a value too wide for its field takes SIZE_TEXT. The tool's live check fails on any other size.
const double SIZE_TEXT = 11;  // names, keys, captions, titles (bold), words in a display
const double SIZE_VALUE = 13; // what a control is set to: values, menus, patch names; the Easy page's names
const double SIZE_RING = 16;  // the value inside a big ring
const double SIZE_LAST = 10;  // the last resort where 11 has no room: each case is listed in the live check
const double SIZE_NUMBER = 9; // the browser's program numbers only (user 2026-12-11): at 10 px a three-digit one
                              // stood in the name before it
const double LABEL_TRACK = 0.7, TITLE_TRACK = 1.0; // room between upper-case letters: easier to read small
const double LINE_HEIGHT = 1.3;                    // times the size

// every text drawn, for the tool's live check: words, size, colour, bold
thread_local std::function<void(const std::string &, double, Col, bool)> g_text_sink;
thread_local bool g_text_picture = false; // inside a drawn picture of the device (REMOTE panel): its print is not interface text

// the typeface at a size. The tool measures unhinted, with grey edges, in every context it draws into (its PNG,
// the label check's own surfaces): closer to the widths the plug-in's toolkit measures, which decide where a
// label finds room there
void use_font(cairo_t *cr, const char *face, double size, bool bold)
{
    cairo_select_font_face(cr, face, CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
#ifndef VTI_SKIN_VECTOR
    static cairo_font_options_t *fo = [] {
        cairo_font_options_t *o = cairo_font_options_create();
        cairo_font_options_set_antialias(o, CAIRO_ANTIALIAS_GRAY);
        cairo_font_options_set_hint_metrics(o, CAIRO_HINT_METRICS_OFF);
        return o;
    }();
    cairo_set_font_options(cr, fo);
#endif
}

// text with its baseline at y; align -1 left, 0 centre, 1 right of x
void text(cairo_t *cr, const std::string &s, double x, double y, double size, Col c, int align = 0, bool bold = false,
          const char *face = SANS)
{
    use_font(cr, face, size, bold);
    cairo_text_extents_t ex;
    cairo_text_extents(cr, s.c_str(), &ex);
    double tx = align < 0 ? x : align > 0 ? x - ex.x_advance : x - ex.x_advance / 2;
    set(cr, c);
    cairo_move_to(cr, text_x(tx), std::round(y)); // the baseline on a whole pixel at 100 %
    cairo_show_text(cr, s.c_str());
    if (g_text_sink && !g_text_picture)
        g_text_sink(s, size, c, bold);
}

// The typeface for one character of a name: SANS, or DejaVu Sans where SANS has no picture for it. These text
// calls draw with one font, without the system's fallback: with Noto Sans as "Sans" the arrow of VEL▸OSC1 came
// out as an empty box (the tool's renders, user 2026-12-11 round 4; the plug-in's "Sans" on our Linux has it).
const char *face_with(cairo_t *cr, const std::string &ch)
{
#ifdef VTI_SKIN_VECTOR
    (void)cr, (void)ch;
    return SANS; // (the plug-in's toolkit draws the text and falls back by itself)
#else
    if (ch.empty() || (unsigned char)ch[0] < 0x80)
        return SANS;
    static thread_local std::map<std::string, bool> has; // per typeface and character
    auto it = has.find(SANS + ("|" + ch));
    if (it == has.end()) {
        use_font(cr, SANS, 12, false);
        cairo_glyph_t *g = nullptr;
        int n = 0;
        const bool ok = cairo_scaled_font_text_to_glyphs(cairo_get_scaled_font(cr), 0, 0, ch.c_str(), -1, &g, &n,
                                                         nullptr, nullptr, nullptr) == CAIRO_STATUS_SUCCESS &&
                        n > 0 && g[0].index != 0;
        cairo_glyph_free(g);
        it = has.emplace(SANS + ("|" + ch), ok).first;
    }
    return it->second ? SANS : "DejaVu Sans";
#endif
}

// upper case with a little letter spacing, centred on x (the reworked pages' titles)
std::string upper(std::string s)
{
    for (auto &ch : s)
        ch = (char)toupper((unsigned char)ch);
    return s;
}
double spaced_width(cairo_t *cr, const std::string &s, double size, double gap);
void spaced(cairo_t *cr, const std::string &s, double cx, double y, double size, Col c, double gap)
{
    double x = cx - spaced_width(cr, s, size, gap) / 2;
    use_font(cr, SANS, size, true);
    set(cr, c);
    if (g_text_sink && !g_text_picture)
        g_text_sink(s, size, c, true);
    for (char ch : s) {
        const char one[2] = {ch, 0};
        cairo_text_extents_t ex;
        cairo_text_extents(cr, one, &ex);
        cairo_move_to(cr, text_x(x), std::round(y));
        cairo_show_text(cr, one);
        x += ex.x_advance + gap;
    }
}

double text_width(cairo_t *cr, const std::string &s, double size, bool bold = false, const char *face = SANS)
{
    use_font(cr, face, size, bold);
    cairo_text_extents_t ex;
    cairo_text_extents(cr, s.c_str(), &ex);
    return ex.x_advance;
}

// a field's text as one string in the skin's typeface, in the w x h field at the origin: a value (SIZE_VALUE), the
// value in a big ring (SIZE_RING), or SIZE_TEXT where the field is a line of a list or display or too narrow for
// the string. Never smaller. The canvases let FIELD_OVERHANG px beyond the field through before they
// clip (a long name in the browser's 60 px columns).
const double FIELD_OVERHANG = 4;
void field_text(cairo_t *cr, const std::string &s, double w, double h, const std::string &align, Col c)
{
    // By the field's height: 18 px is a ring's value (modernlayout.cpp makes those fields so), up to 12 px a line
    // of a list or display (the browser's rows, the status display: their lines stand 9 to 11 px apart).
    double size = h == 18 ? SIZE_RING : h <= 12 ? SIZE_TEXT : SIZE_VALUE;
    // a ring's value without the marks the original's value list puts around it ("<0>": the oscillator volume
    // at its middle, user 2026-12-11)
    if (h == 18 && s.size() > 2 && s.front() == '<' && s.back() == '>')
        return field_text(cr, s.substr(1, s.size() - 2), w, h, align, c);
    for (const double next : {SIZE_VALUE, SIZE_TEXT}) // the next size of the scale, never between two
        if (size > next && text_width(cr, s, size) > w)
            size = next;
    const bool left = align.find("Left") != std::string::npos, right = align.find("Right") != std::string::npos;
    // the middle: the capitals centred; one pixel higher where the descenders would leave the field (user
    // 2026-12-11: a part's name sat on its field's lower edge, a 13 px menu's "y" hung out). Not a ring's value:
    // figures, nothing below the baseline.
    const double mid = h / 2 + size * 0.36, descent = size * 0.24;
    const double y = align.find("Top") != std::string::npos      ? size * 0.8
                     : align.find("Bottom") != std::string::npos ? h - descent
                     : h != 18 && std::round(mid) + descent > h + 0.5 ? mid - 1
                                                                 : mid;
    // A list line a little too wide (a browser name in Plex: real ones up to 7 % over its 60 + 4 px) gets letters up
    // to 10 % narrower at the same height instead of being cut; wider ones are still cut (user's list, 2026-12-14)
    const double tw = h <= 12 ? text_width(cr, s, size) : 0, room = w + FIELD_OVERHANG;
    const double squeeze = tw > room ? std::max(0.9, room / tw) : 1;
    cairo_save(cr);
    cairo_scale(cr, squeeze, 1);
    text(cr, s, (left ? 0 : right ? w : w / 2) / squeeze, y, size, c, left ? -1 : right ? 1 : 0);
    cairo_restore(cr);
}

// an image of w x (h * frames); draw(cr, frame) paints one frame at the origin
// A drawing: `frames` pictures of w x h, each drawn by draw(cr, frame) with (0, 0) at its top left; alpha < 1 for
// the disabled look. Where it goes is the sink's business: the tool writes a PNG strip, the plug-in keeps it.
struct Drawing {
    std::string name;
    int w = 0, h = 0, frames = 0;
    std::function<void(cairo_t *, int)> draw;
    double alpha = 1;
    std::function<void(cairo_t *, double, double)> sized; // set: one picture for any w x h (tiled menus)
    // set (fonts): a string drawn whole in a w x h field at the origin, with the layout's Align words
    std::function<void(cairo_t *, const std::string &, double, double, const std::string &)> text;
};
thread_local std::function<void(Drawing)> g_drawing_sink; // receives every drawing Skin::write_all makes
// receives every control label a background draws (vtirender's check): page, parameter, words, the lines and the
// size it got; 0 lines = no free place for it, not drawn
thread_local std::function<void(const std::string &, const std::string &, const std::string &, int, double)> g_label_sink;
// receives every fault a background finds in the places of its own names and titles (vtirender's check): a name
// too near a control, a card's or panel's edge, a title wider than its card, a row's names on different lines
thread_local std::function<void(const std::string &)> g_layout_sink;
// The room around a control's name (user 2026-12-11: names sat too close, the pages looked compressed): between
// the name and its control or any other, and to the edge of the card or panel it stands in.
// Rule 0 (user 2026-12-13, round 6j): "the controls should be reusable controls, so changing one should affect all
// of its kind" - the room from a control to its name is one value per kind, used by placement and checks alike:
// NAME_GAP for a knob, a value wheel and an on/off key, from the control's visible edge (a knob's body ends above
// its element's edge: knob_inset); LABEL_GAP for a menu, a field, a slider and a word key, from its element's edge.
// LABEL_GAP is also the room a name keeps from other controls beside and beyond it.
// FIELD_GAP: an Easy soft knob's parameter field, as far under the knob's visible edge as above the knob's name
// (user 2026-12-13, round 6k: the three evenly spread)
const double NAME_GAP = 8, LABEL_GAP = 4, FIELD_GAP = 7, LABEL_EDGE = 6;
// The Common page's names stand 3 px further from their menus, fields and slider (user 2026-12-13: too close at
// LABEL_GAP; for this page only for now - whether it becomes LABEL_GAP is the user's to decide)
const double COMMON_LABEL_GAP = 7;
// the delay LFO's SHAPE card: its title's baseline under the card's top (capitals 7 px high)
const double SHAPE_TITLE_Y = 14;
// at least, between a card's title and what stands under it, where the card's content is centred (check_layout)
const double TITLE_GAP = 5;
const double NAME_ROOM = 6; // more between two names above each other than between a name's own lines
const double KEY_PAD = 3; // at least, beside the word of a header key (the page tabs, Utility)
const double FIELD_PAD = 3; // an Easy soft knob's parameter field: its box (page_cards "#") beyond its text's element
const int TAB_BAR_Y = 10, TAB_BAR_H = 30; // the tab bar's card in the frame (its columns: PAGE_X0..PAGE_X1)
// a filter wheel's type word: its size, and its baseline in its element of height h (value_display)
const double WORD_SIZE = SIZE_TEXT;
inline double WORD_BASE(double h) { return h / 2.0 + WORD_SIZE * 0.36; }
const int OSC_VIEW_TITLE = 18; // an oscillator display's title (CLASSIC, HYPERSAW, WAVETABLE): its baseline

template <class F> void strip(const std::string &path, int w, int h, int frames, F draw, double alpha = 1)
{
    const bool sub = on_sub_name(path.substr(path.rfind('/') + 1));
    if (w > 0 && h > 0 && frames > 0 && g_drawing_sink)
        g_drawing_sink({path.substr(path.rfind('/') + 1), w, h, frames,
                        [=](cairo_t *cr, int f) {
                            g_off = alpha < 1; // the disabled picture of a control
                            g_sub = sub;
                            draw(cr, f);
                            g_off = g_sub = false;
                        },
                        alpha, {}, {}});
}

// a picture of w x h that can be drawn at any size, draw(cr, w, h): drawn at the control's size instead of tiled
template <class F> void sized(const std::string &path, int w, int h, F draw)
{
    if (g_drawing_sink && w > 0 && h > 0)
        g_drawing_sink({path.substr(path.rfind('/') + 1), w, h, 1, [=](cairo_t *cr, int) { draw(cr, w, h); }, 1,
                        draw, {}});
}

#ifndef VTI_SKIN_VECTOR
// vtirender: draws the editor's own picture (diagnostics pages) into a w x h box at the origin; the plug-in's shim
// has its own cairo_live_editor (skincairo.h)
thread_local std::function<void(cairo_t *, double, double)> g_live_editor;
void cairo_live_editor(cairo_t *cr, double x, double y, double w, double h)
{
    if (!g_live_editor)
        return;
    cairo_save(cr);
    cairo_translate(cr, x, y);
    g_live_editor(cr, w, h);
    cairo_restore(cr);
}
#endif

// The start, sync and diagnostics pages' background: the editor itself (its Easy page with the parameters' defaults,
// live: always this skin's current look), dimmed
template <class U> void dim_editor(cairo_t *cr, const U &u)
{
    cairo_save(cr);
    cairo_rectangle(cr, u.x, u.y, u.w, u.h);
    cairo_clip(cr);
    cairo_live_editor(cr, 0, 0, FRAME_W, FRAME_W * 513.0 / 907.0);
    set(cr, BG, 0.86);
    cairo_paint(cr);
    cairo_restore(cr);
}

// a padlock of size s (its height) centred on cx, cy: the section lock's mark
void padlock(cairo_t *cr, double cx, double cy, double s, Col c)
{
    fill_rrect(cr, cx - s * 0.42, cy - s * 0.05, s * 0.84, s * 0.55, s * 0.1, c); // the body
    set(cr, c);
    cairo_set_line_width(cr, s * 0.13);
    cairo_new_sub_path(cr); // the shackle
    cairo_move_to(cr, cx - s * 0.26, cy - s * 0.05);
    cairo_arc(cr, cx, cy - s * 0.2, s * 0.26, M_PI, 2 * M_PI);
    cairo_line_to(cr, cx + s * 0.26, cy - s * 0.05);
    cairo_stroke(cr);
}

// a small picture of an LFO shape named by its value text (Sine, Triangle, Saw, Square/Pulse, S&H, S&G)
bool wave_glyph(cairo_t *cr, std::string kind, double x, double y, double w, double h, Col c)
{
    for (auto &ch : kind)
        ch = (char)tolower((unsigned char)ch);
    std::vector<std::pair<double, double>> pts; // in 0..1
    if (kind.find("sin") != std::string::npos)
        for (int i = 0; i <= 12; i++)
            pts.push_back({i / 12.0, 0.5 - 0.45 * std::sin(i / 12.0 * 2 * M_PI)});
    else if (kind.find("tri") != std::string::npos)
        pts = {{0, 0.5}, {0.25, 0.05}, {0.75, 0.95}, {1, 0.5}};
    else if (kind.find("saw") != std::string::npos) // one falling ramp, as the original's display draws it
        pts = {{0, 0.95}, {0, 0.05}, {1, 0.95}};
    else if (kind.find("squ") != std::string::npos || kind.find("pul") != std::string::npos)
        pts = {{0, 0.95}, {0, 0.05}, {0.5, 0.05}, {0.5, 0.95}, {1, 0.95}};
    else if (kind.find("s&h") != std::string::npos || kind.find("s&g") != std::string::npos) {
        // random levels: held as steps (sample & hold) or joined by lines (sample & glide)
        static const double lv[] = {0.35, 0.8, 0.15, 0.6, 0.9, 0.3, 0.7, 0.1, 0.5};
        const bool hold = kind.find("s&h") != std::string::npos;
        for (int i = 0; i < 8; i++) {
            pts.push_back({i / 8.0, lv[i]});
            if (hold)
                pts.push_back({(i + 1) / 8.0, lv[i]});
        }
        if (!hold)
            pts.push_back({1, lv[8]});
    }
    if (pts.empty())
        return false;
    set(cr, c);
    cairo_set_line_width(cr, 1.2);
    cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
    for (size_t i = 0; i < pts.size(); i++)
        (i ? cairo_line_to : cairo_move_to)(cr, x + pts[i].first * w, y + pts[i].second * h);
    cairo_stroke(cr);
    return true;
}

// A rotary control at value v (0..1), in one of three looks (user 2026-12-13, round 6):
// wheel: a knob with its value in the middle - a ridged rim that turns with the value, one pointer mark in the
//   accent on it, no value arc; its middle stays open for the dark window the page draws under it (decorate),
//   where the value and a display (filter curve, waveform) stand.
// plain: a knob the original draws without a value ring (its standard, small and semitone knobs): a face with a
//   pointer and two end marks, no track and no value arc.
// otherwise: track and value arc (a bipolar one from the middle), flat face, pointer. Taking the arc from these was
//   tried in round 6 and taken back the same day: only a knob that shows its value inside is a wheel.
// how far a knob's lowest drawn edge (wheel: the ridged rim, else the body) stands above its element's lower edge:
// its name's gap counts from there (vtirender measures the pictures against this). One value for a knob with and
// without a value arc: a plain face ends up to 1.4 px lower, and two kinds in one row share one name line (two
// pictures that name one place, the delay's TIME, stood 1 px apart with a value each).
double knob_inset(double s, bool wheel)
{
    return wheel ? 1 : std::max(2.0, s * 0.07) + std::max(1.5, s * 0.06); // (see knob())
}
// the original's knobs without a value ring, and ours that replace such ones (modernlayout)
bool plain_knob(std::string name)
{
    if (const size_t sub = name.find("_Sub"); sub != std::string::npos)
        name.erase(sub, 4);
    return name == "KNB_Standard.png" || name == "KNB_Klein.png" || name == "KNB_Semi.png" || name == "KNB_Easy_Env.png" ||
           name == "KNB_Osc_Small.png";
}
double wheel_rim(double s) { return s >= 80 ? 9 : 5; } // the rim's width; the window's radius is s / 2 - 1 - this
void knob(cairo_t *cr, double s, double v, bool bipolar, bool wheel, bool plain)
{
    const double c = s / 2, a0 = 0.75 * M_PI, sweep = 1.5 * M_PI, ang = a0 + v * sweep; // 7:30 clockwise to 4:30
    if (wheel) {
        const double ro = c - 1, ri = ro - wheel_rim(s), rm = (ro + ri) / 2;
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
        cairo_set_line_width(cr, ro - ri);
        set(cr, RIM);
        cairo_arc(cr, c, c, rm, 0, 2 * M_PI);
        cairo_stroke(cr);
        // the ridges: fine radial grooves about 3 px apart, turning with the value
        const int n = std::max(12, (int)std::lround(2 * M_PI * rm / 3.2));
        set(cr, CARD);
        cairo_set_line_width(cr, 1);
        for (int k = 0; k < n; k++) {
            const double a = ang + (k + 0.5) * 2 * M_PI / n;
            cairo_move_to(cr, c + (ri + 1.5) * std::cos(a), c + (ri + 1.5) * std::sin(a));
            cairo_line_to(cr, c + (ro - 1.5) * std::cos(a), c + (ro - 1.5) * std::sin(a));
        }
        cairo_stroke(cr);
        set(cr, ACCENT); // the pointer mark
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_set_line_width(cr, std::max(2.5, s * 0.03));
        cairo_move_to(cr, c + (ri + 2) * std::cos(ang), c + (ri + 2) * std::sin(ang));
        cairo_line_to(cr, c + (ro - 2) * std::cos(ang), c + (ro - 2) * std::sin(ang));
        cairo_stroke(cr);
        return;
    }
    if (!plain) {
        const double lw = std::max(2.0, s * 0.07), r = c - lw / 2 - 1;
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_set_line_width(cr, lw);
        set(cr, TRACK);
        cairo_arc(cr, c, c, r, a0, a0 + sweep);
        cairo_stroke(cr);
        const double from = bipolar ? std::min(0.5, v) : 0, to = bipolar ? std::max(0.5, v) : v;
        if (to - from > 0.004) {
            set(cr, ACCENT);
            cairo_arc(cr, c, c, r, a0 + from * sweep, a0 + to * sweep);
            cairo_stroke(cr);
        }
        const double rf = r - lw / 2 - std::max(1.5, s * 0.06);
        set(cr, RIM);
        cairo_arc(cr, c, c, rf + 1, 0, 2 * M_PI);
        cairo_fill(cr);
        set(cr, FACE);
        cairo_arc(cr, c, c, rf, 0, 2 * M_PI);
        cairo_fill(cr);
        set(cr, VALUE);
        cairo_set_line_width(cr, std::max(1.6, s * 0.055));
        cairo_move_to(cr, c + rf * 0.2 * std::cos(ang), c + rf * 0.2 * std::sin(ang));
        cairo_line_to(cr, c + rf * 0.85 * std::cos(ang), c + rf * 0.85 * std::sin(ang));
        cairo_stroke(cr);
        return;
    }
    const double rf = c - std::max(3.0, s * 0.13);
    set(cr, RIM);
    cairo_arc(cr, c, c, rf + 1, 0, 2 * M_PI);
    cairo_fill(cr);
    set(cr, FACE);
    cairo_arc(cr, c, c, rf, 0, 2 * M_PI);
    cairo_fill(cr);
    set(cr, DISABLED); // where the travel ends (lighter and larger: hard to see in the track's colour)
    for (double e : {a0, a0 + sweep}) {
        const double d = c - 2;
        cairo_arc(cr, c + d * std::cos(e), c + d * std::sin(e), std::max(1.2, s * 0.034), 0, 2 * M_PI);
        cairo_fill(cr);
    }
    set(cr, VALUE);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, std::max(1.6, s * 0.055));
    cairo_move_to(cr, c + rf * 0.25 * std::cos(ang), c + rf * 0.25 * std::sin(ang));
    cairo_line_to(cr, c + rf * 0.85 * std::cos(ang), c + rf * 0.85 * std::sin(ang));
    cairo_stroke(cr);
}

// a wheel: a knob with its value inside - the layout's ring knobs (MaskedKnob) and the delay's and reverb's send
// wheels (the LFO rate ring's picture)
bool is_wheel(const std::string &type, const std::string &name)
{
    return type == "MaskedKnob" || name.rfind("KNB_LFO_Rate", 0) == 0;
}

struct Use {
    std::string attr, type, param, align, holder;
    int x = 0, y = 0, w = 0, h = 0, on = 0;
    const Element *e = nullptr;
    std::string chain;  // the show conditions from the page down to the element ("|"-joined)
    std::string hchain; // the same for the container whose background holds it
    std::string page;   // the page it stands on (its nearest BG_Page_... background; "" = the frame)
};

// two elements can be on screen together when one's conditions contain the other's (or they are the same)
bool together(const std::string &a, const std::string &b)
{
    return a.compare(0, b.size(), b) == 0 || b.compare(0, a.size(), a) == 0;
}

void walk(const Element &e, int ox, int oy, const std::string &holder, const std::string &hchain,
          const std::string &chain, std::vector<Use> &out, const std::string &page = "")
{
    const int x = ox + e.x, y = oy + e.y;
    // (a whole page, as wide as the frame beside the part panel: FX 1's effect groups are named BG_Page_FX_... too)
    const std::string &pg = e.get("NormalBack").rfind("BG_Page_", 0) == 0 && e.w >= 690 ? e.get("NormalBack") : page;
    const std::string own = e.get("Condition").empty() ? chain : chain + "|" + e.get("Condition");
    for (const char *a : {"NormalBack", "DisabledBack", "PressedBack", "NormalHandle", "ControlFont", "DisabledFont",
                          "SelectedFont"})
        if (!e.get(a).empty())
            out.push_back({a, e.type, e.get("Parameter"), e.get("Align"), holder, x, y, e.w, e.h,
                           atoi(e.get("OnValue").c_str()), &e, own, hchain, pg});
    const bool holds = e.type.find("Container") != std::string::npos && !e.get("NormalBack").empty();
    for (auto &c : e.children)
        walk(c, x, y, holds ? e.get("NormalBack") : holder, holds ? own : hchain, own, out, pg);
}

std::string suffix(const std::string &image) // "BTN_Filter_Mode_LP.png" -> "LP"
{
    std::string s = image.substr(0, image.rfind('.'));
    return s.substr(s.rfind('_') + 1);
}

// a short label for a control, from its parameter path ("" = no label: the control explains itself)
std::string short_label(const std::string &param)
{
    const std::string group = param.substr(0, param.find('/'));
    const std::string n = param.substr(param.rfind('/') + 1);
    if (group == "Velocity Response") { // where it goes, like the original's VEL>OSC1, unless an arrow shows it
        static const std::map<std::string, std::string> to = {{"FM Amount", "Vel > FM"},
                                                              {"Osc1 Shape", "Vel > Osc 1"},
                                                              {"Osc2 Shape", "Vel > Osc 2"},
                                                              {"Pulse Width", "Vel > PW"}};
        auto t = to.find(n);
        return t != to.end() ? t->second : "Vel";
    }
    // the matrix: its cards' header lines and arrows say what is what
    if (group == "Arpeggiator User Pattern" || group == "Remote Templates" || group.rfind("Assign Slot", 0) == 0)
        return "";
    static const std::map<std::string, std::string> paths = {
        {"Oscillators/Volume+Saturation", "Osc volume"}, {"Filters/Balance", "Filter balance"},
        {"Oscillator 1/Balance", "Osc 1/2 balance"},     {"Filters/Keyfollow Base", "Keybase"},
        {"Oscillator 3/Volume", "Osc 3"},                {"Suboscillator/Volume", "Sub osc"},
        {"Noise Oscillator/Volume", "Noise"},            {"Ring Modulator/Volume", "Ring mod"},
        {"Patch Distortion/Intensity", "Intensity"},     {"Patch Distortion/Treble Booster", "Treble boost"},
        {"Patch Distortion/High Cut", "Hi cut"},         {"Patch Distortion/Tone64", "Tone"},
        {"Patch Distortion/Tone127", "Tone"},            {"Analog Boost/Intensity", "Boost"},
        {"Reverb/Time", "Decay"},                        {"Vocoder/Balance", "Source bal"},
        {"Surround/Balance", "Surround balance"},                {"Chorus/Mix2", "Mix"},
        {"Internal MIDI Standard Parameters/07 Volume", "Volume"},
        {"Internal MIDI Standard Parameters/10 Panorama", "Pan"},
        {"Delay/Send", "Delay"},                         {"Reverb/Send", "Reverb"},
        {"Arpeggiator/Clock", "Resolution"},             {"Patch Common/Transpose", "Transpose"},
        {"Patch Common/Bender Up", "Bender up"},         {"Patch Common/Bender Down", "Bender down"},
        {"Voice Saturation/Type", "Saturation"},
        {"Delay/Type", ""}, // the menu beside the card's title
        {"Multi Part Parameter/Detune", "Part detune"},  {"Patch Common/Bender Scale", "Bender scale"},
        {"Patch Common/Smooth Mode", "Smooth mode"},
        // a card per soft knob names which one it is
        {"Soft Knobs/Destination 1", "Destination"},     {"Soft Knobs/Name 1", "Name"},
        {"Soft Knobs/Destination 2", "Destination"},     {"Soft Knobs/Name 2", "Name"},
        {"Soft Knobs/Destination 3", "Destination"},     {"Soft Knobs/Name 3", "Name"},
        // the original's wording, which is the other way round than the parameters' names: its first menu
        // (Reverb, Feedback ...) is the TYPE, its second (Ambience ... Hall) the MODE
        {"Reverb/Mode", "Type"},                         {"Reverb/Type", "Mode"},
        {"Delay/Tape Delay Ratio", "Ratio"},
        {"Oscillator 1/Mode", ""},                       {"Oscillator 2/Mode", ""}, // the card's title names them
        {"Oscillator 1 Wavetable/Sync", "F-spread"},     {"Oscillator 2 Wavetable/Sync", "F-spread"},
        {"Global USB/Virus Control USB IO Configuration", "USB audio mode"},
        {"Global Surround/Output Control2", "Surround output"}, {"Global Surround/Output Control3", "Surround output"},
        {"Global Surround/pr Output Control2", "Surround output"}, // the Snow's
        {"Global Surround/pr Output Control3", "Surround output"}};
    auto p = paths.find(param);
    if (p != paths.end())
        return p->second;
    static const std::map<std::string, std::string> names = {
        {"Envelope Amount", "Env amt"},  {"Keyfollow", "Key flw"},          {"Resonance", "Reso"},
        {"Panorama", "Pan"},             {"Sustain Time", "Time"},          {"Semitone", "Semi"},
        {"FM Amount", "FM amt"},         {"FilterEnv > FM", "Env > FM"},    {"FilterEnv > Pitch", "Env > Osc 2"},
        {"FilterEnv > SyncFrequency", "Env > Sync"}, {"CrossOscillatorSyncFrequency", "Sync"},
        {"Pulsewidth", "Pulse width"},   {"Phase Init", "Phase init"},      {"Portamento", "Porta"},
        {"Punch Intensity", "Intensity"}, {"Pan Spread", "Pan spread"},     {"LFO Phase", "LFO phase"},
        {"Internal Detune", "Detune"},   {"DetuneSpread", "Detune"},
          {"WaveTableIndex", "Wave"},        {"FormantShift", "F-shift"},
        {"Interpolation", "Interp"},     {"Trigger Phase", "Trg phase"},    {"Dest Osc1", "Osc 1"},
        {"Dest Osc2", "Osc 2"},          {"Dest Pulsewidth", "PW 1+2"},     {"Dest Reso1+2", "Reso 1+2"},
        {"Dest Filtergain", "Filter gain"}, {"Dest Assign Amount", "Amount"}, {"Dest Cutoff1", "Filter 1"},
        {"Dest Cutoff2", "Filter 2"},    {"Dest Shape1+2", "Shape 1+2"},    {"Dest Panorama", "Pan"},
        {"Dest FM Amount", "FM amt"},    {"Fade In", "Fade in"},            {"Divider", "Clock"},
        {"NoteLength", "Note length"},   {"UserPatternLength", "Length"},   {"Feedback", "FB"},
        {"LFO Rate", "Rate"},            {"LFO Depth", "Depth"},            {"Mic Angle", "Angle"},
        {"LowHigh Bal", "Lo/Hi"},        {"X Over", "X-over"},              {"Tape Delay Time", "Time"},
        {"Tape Delay Feedback", "FB"},   {"Tape Delay Center Frequency", "Center freq"},
        {"Tape Delay Bandwidth", "Bandwidth"}, {"Tape Delay Modulation", "Modulation"},
        {"Frequency", "Freq"},           {"Stereo Phase", "Stereo phase"},  {"Comb Frequency", "Freq"},
        {"Filter Frequency", "Freq"},    {"Vowel Frequency", "Vowel"},       {"Filter Type", "Type"},
        {"Low Gain", "Gain"},            {"Low Frequency", "Freq"},         {"Mid Gain", "Gain"},
        {"Mid Frequency", "Freq"},       {"Mid Q", "Q"},                    {"High Gain", "Gain"},
        {"High Frequency", "Freq"},      {"Carrier Center Frequency", "Center"},
        {"Carrier Frequency Spread", "Spread"}, {"Carrier Q Factor", "Q"}, {"Modulator Q Factor", "Q"},
        {"Modulator Frequency Spread", "Spread"}, {"Modulator Frequency Offset", "Offset"},
        {"Spectral Balance", "Spectral bal"}, {"Softknob 1", "Soft knob 1"}, {"Softknob 2", "Soft knob 2"},
        {"Softknob 3", "Soft knob 3"}, {"Dest Assign Target", "Target"}, {"Tape Delay Right Clock", "Clock right"},
        {"Tape Delay Left Clock", "Clock left"}, {"Output Select Control2", "Main out"},
        {"Output Select Control3", "Main out"},
        // the Snow's
        {"pr Output Select Control2", "Main out"}, {"pr Output Select Control3", "Main out"}, {"KeyMode", "Key mode"},
        {"Smooth Mode", "Smooth"},       {"Bender Scale", "Scale"},         {"OctaveRange", "Oct range"},
        {"Select", "Input"},             {"WaveTableSelect", "Wavetable"},  {"Part Detune", "Part detune"},
        {"Envelope Mode", "Env mode"},   {"Mono", "Mono"},
        {"Poly Mode", "Mono"}, // lit = Mono (value list "Val Name LFO PolyMode": 0 Poly, 1 Mono), the original's label
        {"LFO1 Mod Link", "Link"},       {"LFO2 Mod Link", "Link"},
        {"FM Mode", ""}, // its panel is titled FM
        {"FM Mode WaveTable", ""} /* the classic menu's "FM mode" label serves both */};
    auto it = names.find(n);
    return it != names.end() ? it->second : n;
}

// the original's own words for a control, as its background pictures print them (user 2026-12-11: upper case and
// the same texts as the original; read off the pictures by eye, so the words only). "page|parameter" where one
// parameter is named differently on different pages; "" = the original leaves the control unnamed (the big rings).
// nullptr: not in the original's pictures (the Snow's pages, TI Revive's settings)
const std::string *original_label(const std::string &holder, const std::string &param)
{
    static const std::map<std::string, std::string> m = {
        {"BG_Page_Easy.png|Amp Envelope/Attack", "ATTACK"}, {"BG_Page_Filter.png|Amp Envelope/Attack", "A"},
        {"BG_Page_Easy.png|Amp Envelope/Decay", "DECAY"}, {"BG_Page_Filter.png|Amp Envelope/Decay", "D"},
        {"Amp Envelope/Release", "R"}, {"Amp Envelope/Sustain", "S"}, {"Amp Envelope/Sustain Time", "SLOPE"},
        {"Analog Boost/Intensity", ""}, {"Analog Boost/Tune", "TUNE"}, {"Analog Boost/Type", "TYPE"},
        {"Arpeggiator/Clock", "RESOLUTION"}, {"Arpeggiator/Mode", "MODE"}, {"Arpeggiator/NoteLength", "NOTE LENGTH"},
        {"Arpeggiator/OctaveRange", "OCT RANGE"}, {"Arpeggiator/Pattern", "PATTERN"}, {"Arpeggiator/Swing", "SWING"},
        {"Categories/Category 1", "CATEGORY 1"}, {"Categories/Category 2", "CATEGORY 2"},
        {"Chorus/Amount", "AMOUNT"}, {"Chorus/Delay", "DELAY"}, {"Chorus/Distance", "DISTANCE"},
        {"Chorus/Feedback", "FB"}, {"Chorus/LFO Depth", "DEPTH"}, {"Chorus/LFO Rate", "RATE"},
        {"Chorus/LowHigh Bal", "LOW/HIGH"}, {"Chorus/Mic Angle", "ANGLE"},
        {"BG_Page_Easy.png|Chorus/Mix", "CHORUS MIX"}, {"BG_Page_Easy.png|Chorus/Mix2", "CHORUS MIX"}, {"BG_Page_FX_Chorus_Classic.png|Chorus/Mix", ""},
        {"Chorus/Mix2", ""}, {"Chorus/Type", "TYPE"}, {"Chorus/X Over", "X-OVER"}, {"Delay/Clock", "CLOCK"},
        {"Delay/Color", "COLOR"}, {"Delay/Feedback", "FEEDBACK"}, {"Delay/LFO Depth", "DEPTH"},
        {"Delay/LFO Rate", "RATE"}, {"Delay/Mode", "MODE"}, {"BG_Page_Easy.png|Delay/Send", "DELAY SEND"},
        {"BG_Page_FX_2.png|Delay/Send", ""}, {"BG_Page_Filter.png|Delay/Send", "DELAY"},
        {"Delay/Tape Delay Bandwidth", "BANDWIDTH"}, {"Delay/Tape Delay Center Frequency", "CENTER FREQ"},
        {"Delay/Tape Delay Feedback", "FEEDBACK"}, {"Delay/Tape Delay Left Clock", "CLOCK LEFT"},
        {"Delay/Tape Delay Modulation", "MODULATION"}, {"Delay/Tape Delay Ratio", "RATIO"},
        {"Delay/Tape Delay Right Clock", "CLOCK RIGHT"}, {"Delay/Tape Delay Time", "TIME"}, {"Delay/Time", "TIME"},
        {"EQ/High Frequency", "FREQ"}, {"EQ/High Gain", "GAIN"}, {"EQ/Low Frequency", "FREQ"},
        {"EQ/Low Gain", "GAIN"}, {"EQ/Mid Frequency", "FREQ"}, {"EQ/Mid Gain", "GAIN"}, {"EQ/Mid Q", "Q"},
        {"Filter 1/Envelope Amount", "ENV\nAMT"}, {"Filter 1/Keyfollow", "KEY\nFLW"}, {"Filter 1/Mode", "ANALOG MODE"},
        {"Filter 1/Resonance", "RESO"}, {"Filter 2/Envelope Amount", "ENV\nAMT"}, {"Filter 2/Keyfollow", "KEY\nFLW"},
        {"Filter 2/Resonance", "RESO"}, {"Filter Bank/Comb Frequency", "FREQ"},
        {"Filter Bank/Filter Frequency", "FREQ"}, {"Filter Bank/Filter Type", "FILTER TYPE"},
        {"Filter Bank/Frequency", "FREQ"}, {"Filter Bank/Mix", ""}, {"Filter Bank/Poles", "POLES"},
        {"Filter Bank/Resonance", "RESONANCE"}, {"Filter Bank/Shape L", "L"}, {"Filter Bank/Shape R", "R"},
        {"Filter Bank/Slope", "SLOPE"}, {"Filter Bank/Stereo Phase", "STEREO PHASE"}, {"Filter Bank/Type", "TYPE"},
        {"Filter Bank/Vowel Frequency", "VOWEL"}, {"Filter Envelope/Attack", "A"},
        // envelopes 3 and 4 take the filter envelope's place and its printed letters
        {"Envelope 3/Attack", "A"}, {"Envelope 3/Decay", "D"}, {"Envelope 3/Sustain", "S"},
        {"Envelope 3/Sustain Time", "SLOPE"}, {"Envelope 3/Release", "R"}, {"Envelope 4/Attack", "A"},
        {"Envelope 4/Decay", "D"}, {"Envelope 4/Sustain", "S"}, {"Envelope 4/Sustain Time", "SLOPE"},
        {"Envelope 4/Release", "R"}, {"Filter Envelope/Decay", "D"},
        {"Filter Envelope/Release", "R"}, {"Filter Envelope/Sustain", "S"},
        {"Filter Envelope/Sustain Time", "SLOPE"}, {"Filters/Balance", "FILTER BALANCE"},
        {"Input Follower/Attack", "ATTACK"}, {"Input Follower/Level", "LEVEL"},
        {"Input Follower/Release", "RELEASE"}, {"Input Follower/Select", "INPUT"}, {"Input/Atomizer", "ATOMIZER"},
        {"Input/Mode", "MODE"}, {"Input/Select", "INPUT"}, {"LFO 1/Contour", "CONTOUR"},
        {"LFO 1/Dest Assign Amount", ""}, {"LFO 1/Dest Assign Target", "ASSIGN"},
        {"LFO 1/Dest Filtergain", "FILTER GAIN"}, {"LFO 1/Dest Osc1", "OSC 1"}, {"LFO 1/Dest Osc2", "OSC 2"},
        {"LFO 1/Dest Pulsewidth", "PW 1+2"}, {"LFO 1/Dest Reso1+2", "RESO 1+2"}, {"LFO 1/Envelope Mode", "ENV\nMODE"},
        {"LFO 1/Keyfollow", "KEY FLW"}, {"LFO 1/Poly Mode", "MONO"}, {"LFO 1/Trigger Phase", "TRG PHASE"},
        {"LFO 2/Contour", "CONTOUR"}, {"LFO 2/Dest Assign Amount", ""}, {"LFO 2/Dest Assign Target", "ASSIGN"},
        {"LFO 2/Dest Cutoff1", "FILTER 1"}, {"LFO 2/Dest Cutoff2", "FILTER 2"}, {"LFO 2/Dest FM Amount", "FM-AMT"},
        {"LFO 2/Dest Panorama", "PAN"}, {"LFO 2/Dest Shape1+2", "SHAPE 1+2"}, {"LFO 2/Envelope Mode", "ENV\nMODE"},
        {"LFO 2/Keyfollow", "KEY FLW"}, {"LFO 2/Poly Mode", "MONO"}, {"LFO 2/Trigger Phase", "TRG PHASE"},
        {"LFO 3/Dest Assign Amount", ""}, {"LFO 3/Dest Assign Target", "ASSIGN"}, {"LFO 3/Fade In", "FADE IN"},
        {"LFO 3/Keyfollow", "KEY FLW"}, {"LFO 3/Poly Mode", "MONO"}, {"Multi Part Parameter/Detune", "PART DETUNE"},
        {"Multi Part Parameter/Output Select Control2", "MAIN OUT"}, {"Noise Oscillator/Color", "COLOR"},
        {"Noise Oscillator/Volume", "NOISE"}, {"Oscillator 1 Wavetable/WaveTableSelect", "WAVE TABLE"},
        {"Oscillator 1/Balance", "OSC1/2 BALANCE"}, {"Oscillator 1/Keyfollow", "KEY\nFLW"},
        {"Oscillator 1/Semitone", "SEMI\nTONE"}, {"Oscillator 1/Sync", "SYNC 1▸2"},
        {"BG_Osc_HSaw_Sync.png|Oscillator 2 HyperSaw/CrossOscillatorSyncFrequency", "SYNC\nAMT"},
        {"Oscillator 2 HyperSaw/FilterEnv > SyncFrequency", "ENV▸\nSYNC"},
        {"DSP_BG_Mode_Par_HSaw.png|Oscillator 2 HyperSaw/CrossOscillatorSyncFrequency", "SYNC"},
        {"Oscillator 2 HyperSaw/DetuneSpread", "DETUNE"}, {"Oscillator 2 Wavetable/FM Amount", "FM AMT"},
        {"Oscillator 2 Wavetable/FilterEnv > FM", "ENV▸FM"},
        {"BG_Osc_Complex.png|Oscillator 2 Wavetable/FormantShift", "F-SHIFT"},
        {"BG_Osc_Simple.png|Oscillator 2 Wavetable/FormantShift", "FORMANT-SHIFT"},
        {"Oscillator 2 Wavetable/Internal Detune", "DETUNE"},
        {"BG_Osc_Complex.png|Oscillator 2 Wavetable/Interpolation", "INTERPOL"},
        {"BG_Osc_Simple.png|Oscillator 2 Wavetable/Interpolation", "INTERPOLATION"},
        {"BG_Osc_Wave_PWM.png|Oscillator 2 Wavetable/Interpolation", "INTERPOL"},
        {"BG_Osc_Wavetable.png|Oscillator 2 Wavetable/Interpolation", "INTERPOLATION"},
        {"Oscillator 2 Wavetable/Sync", "F-SPREAD"}, {"Oscillator 2/Detune", "DETUNE"},
        {"Oscillator 2/FilterEnv > Pitch", "ENV▸OSC 2"},
        // (the same knob by oscillator type, one printed name)
        {"Oscillator 2 HyperSaw/FilterEnv > Pitch", "ENV▸OSC 2"}, {"Oscillator 2 Wavetable/FilterEnv > Pitch", "ENV▸OSC 2"},
        {"Oscillator 2/FilterEnv > FM", "ENV▸FM"}, {"Oscillator 2/FM Amount", "FM AMT"}, {"Oscillator 2/Keyfollow", "KEY\nFLW"},
        {"BG_Osc_Wave_PWM.png|Oscillator 2/Pulsewidth", "PWM"},
        {"DSP_BG_Mode_Par_PW.png|Oscillator 2/Pulsewidth", "PULSE WIDTH"}, {"Oscillator 2/Semitone", "SEMI\nTONE"},
        {"Oscillator 3/Detune", "DETUNE"}, {"Oscillator 3/Mode", "OSC MODE"}, {"Oscillator 3/Semitone", "SEMITONE"},
        {"Oscillator 3/Volume", "OSC 3"}, {"Oscillators/KeyMode", "KEY MODE"},
        {"Oscillators/Phase Init", "PHASE INIT"}, {"BG_Page_Easy.png|Oscillators/Volume+Saturation", "OSCILLATOR"},
        {"BG_Page_Filter.png|Oscillators/Volume+Saturation", ""}, // two captions under its halves (container)
        {"BG_Page_Osc.png|Oscillators/Volume+Saturation", ""}, // (the same two captions in the mixer)
        {"Arpeggiator/HoldEnable", "HOLD"}, {"Patch Common/Bender Down", "BENDER DOWN"},
        {"Patch Common/Bender Scale", "BENDER SCALE"}, {"Patch Common/Bender Up", "BENDER UP"},
        {"Patch Common/Panorama", "PAN"}, {"Patch Common/Portamento", "PORTA"},
        {"Patch Common/Punch Intensity", "INTENSITY"}, {"Patch Common/Smooth Mode", "SMOOTH MODE"},
        {"Patch Common/Transpose", "TRANSPOSE"}, {"Patch Common/Volume", "VOLUME"},
        {"Patch Distortion/High Cut", "HI CUT"},
        {"BG_Page_FX_DistortionCutoff.png|Patch Distortion/Intensity", "CUTOFF"},
        {"BG_Page_FX_DistortionDrive.png|Patch Distortion/Intensity", "DRIVE"},
        {"BG_Page_FX_DistortionIntensity.png|Patch Distortion/Intensity", "INTENSITY"}, {"Patch Distortion/Mix", ""},
        {"Patch Distortion/Quality", "QUALITY"}, {"Patch Distortion/Tone127", "TONE"},
        {"Patch Distortion/Treble Booster", "TREBLE\nBOOST"}, {"Patch Distortion/Type", ""},
        {"Phaser/Depth", "DEPTH"}, {"Phaser/Feedback", "FB"}, {"Phaser/Frequency", "FREQ"}, {"Phaser/Mix", ""},
        {"Phaser/Rate", "RATE"}, {"Phaser/Spread", "SPREAD"}, {"Reverb/Clock", "CLOCK"}, {"Reverb/Color", "COLOR"},
        {"Reverb/Damping", "DAMPING"}, {"Reverb/Feedback", "FB"}, {"Reverb/Mode", "TYPE"},
        {"Reverb/Predelay", "TIME"}, {"BG_Page_Easy.png|Reverb/Send", "REVERB SEND"},
        {"BG_Page_FX_2.png|Reverb/Send", ""}, {"BG_Page_Filter.png|Reverb/Send", "REVERB"}, {"Reverb/Time", "DECAY"},
        {"Reverb/Type", "MODE"}, {"BG_Page_Easy.png|Ring Modulator/Volume", "RING MOD"},
        {"BG_Page_Osc.png|Ring Modulator/Volume", "RING MODULATOR"}, {"Soft Knobs/Destination 1", "DESTINATION 1"},
        {"Soft Knobs/Destination 2", "DESTINATION 2"}, {"Soft Knobs/Destination 3", "DESTINATION 3"},
        {"Soft Knobs/Name 1", "NAME 1"}, {"Soft Knobs/Name 2", "NAME 2"}, {"Soft Knobs/Name 3", "NAME 3"},
        {"Softknobs/Softknob 1", "SOFT KNOB 1"}, {"Softknobs/Softknob 2", "SOFT KNOB 2"},
        {"Softknobs/Softknob 3", "SOFT KNOB 3"}, {"Suboscillator/Volume", "SUB OSC"},
        {"Surround/Balance", "SURROUND BALANCE"}, {"Unison/Detune", "DETUNE"}, {"Unison/LFO Phase", "LFO PHS"},
        {"Unison/Mode", "UNISONO MODE"}, {"Unison/Pan Spread", "PAN SPRD"},
        {"BG_Osc_FM.png|Velocity Response/FM Amount", "VEL▸FM"},
        {"BG_Osc_HSaw_Sync.png|Velocity Response/FM Amount", "VEL▸\nSYNC"},
        {"Velocity Response/Filter 1 Envelope Amount", "VEL"}, {"Velocity Response/Filter 1 Resonance", "VEL"},
        {"Velocity Response/Filter 2 Envelope Amount", "VEL"}, {"Velocity Response/Filter 2 Resonance", "VEL"},
        {"Velocity Response/Osc1 Shape", "VEL▸\nOSC1"}, {"Velocity Response/Osc2 Shape", "VEL▸\nOSC 2"},
        {"Velocity Response/Panorama", "VEL"}, {"Velocity Response/Pulse Width", "VEL▸PW"},
        {"Velocity Response/Volume", "VEL"}, {"Vocoder/Attack", "A/R"}, {"Vocoder/Balance", "SOURCE BALANCE"},
        {"Vocoder/Bands", ""}, // (MODE and BANDS are the titles of the panel the two stand in) {"Vocoder/Carrier Center Frequency", "CENTER"},
        {"Vocoder/Carrier Frequency Spread", "SPREAD"}, {"Vocoder/Carrier Q Factor", "Q"}, {"Vocoder/Mode", ""},
        {"Vocoder/Modulator Frequency Offset", "OFFSET"}, {"Vocoder/Modulator Frequency Spread", "SPREAD"},
        {"Vocoder/Modulator Q Factor", "Q"}, {"Vocoder/Release", ""},
        {"Vocoder/Spectral Balance", "SPECTRAL BALANCE"},
        // (SATURATION like the original; 2026-12-12 it was SAT TYPE, the user switched back 2026-12-13)
        {"Voice Saturation/Type", "SATURATION"},
        {"BG_Page_Filter.png|Voice Saturation/Type", ""}}; // (a title above the menu there: the container draws it)
    auto find = [&](const std::string &p) {
        auto it = m.find(holder + "|" + p);
        return it != m.end() ? &it->second : m.count(p) ? &m.at(p) : nullptr;
    };
    if (const std::string *w = find(param))
        return w;
    // oscillator 1's controls in the pictures it shares with oscillator 2 carry the same words
    if (param.rfind("Oscillator 1", 0) != 0)
        return nullptr;
    std::string twin = param;
    twin[11] = '2';
    return find(twin);
}

double spaced_width(cairo_t *cr, const std::string &s, double size, double gap)
{
    return text_width(cr, s, size, true) + gap * (s.empty() ? 0 : s.size() - 1);
}

// pages already reworked one by one with the user (skin-modern.md): their cards carry the new title tabs
const std::set<std::string> &reworked_pages()
{
    static const std::set<std::string> s = {"BG_Page_Easy.png", "BG_Page_Browser.png", "BG_Page_Osc.png",
                                              "BG_Page_Filter.png", "BG_Page_LFO.png",
                                              "BG_Page_Matrix.png", "BG_Page_Arp.png",
                                              "BG_Page_FX.png", "BG_Page_FX_2.png",
                                              "BG_Page_Common.png", "BG_Page_Preferences.png"};
    return s;
}


// The REMOTE page's picture of the Virus' front panel, drawn: the same sections, knobs, keys, LEDs, captions and
// display as the original's picture of the device, each where it stands there (measured on the user's own picture,
// 2026-11-29), in the Modern skin's colours. No Access logo; the device's name in our own type.
// Panel coordinates: (0, 0) is frame (225, 169), 667 x 292.
// a grey of the panel: how light it is on the original's scale (0-255), between the card and the text colour
Col panel_grey(double level)
{
    const double t = std::clamp((level - 30) / 208.0, 0.0, 1.0);
    return {CARD.r + t * (VALUE.r - CARD.r), CARD.g + t * (VALUE.g - CARD.g), CARD.b + t * (VALUE.b - CARD.b)};
}

void remote_panel(cairo_t *cr)
{
    auto grey = [&](double level) { set(cr, panel_grey(level)); };
    auto vgrad = [&](std::initializer_list<std::pair<double, double>> stops) { // y -> level, top to bottom
        cairo_pattern_t *g = cairo_pattern_create_linear(0, stops.begin()->first, 0, (stops.end() - 1)->first);
        const double y0 = stops.begin()->first, y1 = (stops.end() - 1)->first;
        for (auto &st : stops) {
            const Col c = panel_grey(st.second);
            cairo_pattern_add_color_stop_rgb(g, (st.first - y0) / (y1 - y0), c.r, c.g, c.b);
        }
        cairo_set_source(cr, g);
        cairo_pattern_destroy(g);
    };
    // the panel: a light rim, the dark ground, a highlight along the top edge
    fill_rrect(cr, 0, 0, 667, 292, 5, panel_grey(50));
    rrect(cr, 3, 3, 661, 286, 4);
    vgrad({{3, 86}, {5, 70}, {8, 40}, {12, 31}, {230, 31}, {289, 38}});
    cairo_fill(cr);

    // sections: an outline 2 px wide, a lighter tab on top
    // a folder tab: rounded on top, its right side slanting out by `slant` down to the section's edge
    auto tab = [&](double x0, double x1, double y0, double y1, double level, double slant) {
        cairo_new_sub_path(cr);
        cairo_move_to(cr, x0, y1 + 2);
        cairo_arc(cr, x0 + 2, y0 + 2, 2, M_PI, 1.5 * M_PI);
        cairo_arc(cr, x1 - 2, y0 + 2, 2, 1.5 * M_PI, 1.75 * M_PI);
        cairo_line_to(cr, x1 + slant, y1);
        cairo_line_to(cr, x1 + slant, y1 + 2);
        cairo_close_path(cr);
        grey(level);
        cairo_fill(cr);
    };
    auto section = [&](const std::vector<std::pair<double, double>> &pts, bool filled) {
        // corners rounded by 3 where two straight edges meet at a right angle
        cairo_new_sub_path(cr);
        for (auto &pt : pts)
            cairo_line_to(cr, pt.first, pt.second);
        cairo_close_path(cr);
        if (filled) {
            vgrad({{16, 64}, {70, 58}, {150, 59}, {290, 68}});
            cairo_fill(cr);
            cairo_new_sub_path(cr);
            for (auto &pt : pts)
                cairo_line_to(cr, pt.first, pt.second);
            cairo_close_path(cr);
        }
        grey(100);
        cairo_set_line_width(cr, 2);
        cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
        cairo_stroke(cr);
    };
    auto box = [&](double x0, double y0, double x1, double y1) { // a rectangle's outline with rounded corners
        std::vector<std::pair<double, double>> v;
        const double r = 3;
        for (int k = 0; k <= 6; k++) // corner arcs as short polylines (a path of points)
            v.push_back({x1 - r + r * std::sin(k * M_PI / 12), y0 + r - r * std::cos(k * M_PI / 12)});
        for (int k = 0; k <= 6; k++)
            v.push_back({x1 - r + r * std::cos(k * M_PI / 12), y1 - r + r * std::sin(k * M_PI / 12)});
        for (int k = 0; k <= 6; k++)
            v.push_back({x0 + r - r * std::sin(k * M_PI / 12), y1 - r + r * std::cos(k * M_PI / 12)});
        for (int k = 0; k <= 6; k++)
            v.push_back({x0 + r - r * std::cos(k * M_PI / 12), y0 + r - r * std::sin(k * M_PI / 12)});
        return v;
    };
    // the oscillators, LFOs and their keys (top left): its left edge steps down past the volume knob
    tab(63, 92, 8, 16, 102, 2.5), tab(120, 159, 8, 16, 102, 2.5), tab(259, 298, 8, 16, 102, 2.5);
    tab(5, 25, 76, 84, 104, 1);
    {
        auto v = box(6, 16, 431, 140);
        std::vector<std::pair<double, double>> a; // the top right, right and bottom of the box, then the step
        for (size_t i = 0; i < 21; i++)
            a.push_back(v[i]);
        a.insert(a.end(), {{6, 84}, {47.5, 84}, {50.3, 82.8}, {51.4, 80}, {62.7, 16}});
        section(a, true);
    }
    tab(437, 466, 8, 16, 100, 2.5), section(box(437, 16, 481, 289), false); // the mixer column: dark inside
    tab(487, 516, 8, 16, 102, 2.5), section(box(487, 16, 661, 140), true);  // filters
    tab(487, 536, 147, 155, 96, 6), section(box(487, 155, 661, 215), true); // filter envelope
    tab(487, 542, 222, 230, 96, 6), section(box(487, 230, 661, 289), true); // amp envelope
    tab(5, 33, 147, 155, 102, 2); // effects: the bottom right steps up beside the five LEDs and their keys
    {
        auto v = box(6, 155, 194, 289);
        std::vector<std::pair<double, double>> a;
        for (size_t i = 0; i < 7; i++) // top right corner
            a.push_back(v[i]);
        a.insert(a.end(), {{194, 235}, {191, 238}, {148, 238}, {144.8, 240.5}, {136.6, 286}, {134, 289}});
        for (size_t i = 15; i < 28; i++) // bottom left and top left corners
            a.push_back(v[i]);
        section(a, true);
    }
    // dividers inside the top left section and the line under its top LEDs
    grey(98);
    for (double x : {111.0, 248.0})
        cairo_rectangle(cr, x, 16, 3, 123);
    cairo_rectangle(cr, 59, 88, 3, 51);
    cairo_rectangle(cr, 112, 28, 74, 1);
    cairo_fill(cr);
    // light bars: behind captions and LED rows, and the small slots above keys
    grey(96);
    for (auto r : std::vector<std::array<double, 4>>{{255, 63, 171, 9}, {532, 63, 79, 9}, {255, 77, 68, 9},
                                                     {611, 87, 45, 9}, {17, 158, 166, 9}, {17, 225, 166, 9},
                                                     {66, 88, 18, 9}, {118, 88, 18, 9}, {168, 88, 18, 9},
                                                     {220, 88, 18, 9}})
        cairo_rectangle(cr, r[0], r[1], r[2], r[3]);
    cairo_fill(cr);

    // the display: its frame, the screen, the device's name under it
    rrect(cr, 246.5, 154.5, 140, 84, 4);
    grey(112);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    fill_rrect(cr, 256, 174, 121, 38, 2, panel_grey(49));
    cairo_save(cr); // the name as wide as on the device: our bold type stretched to x 281..333
    cairo_translate(cr, 281, 229);
    cairo_scale(cr, 52 / text_width(cr, "VIRUS", 10.5, true), 1);
    text(cr, "VIRUS", 0, 0, 10.5, panel_grey(80), -1, true);
    cairo_restore(cr);
    cairo_rectangle(cr, 336, 219, 1, 11);
    grey(76);
    cairo_fill(cr);
    text(cr, "TI", 340, 229, 11, panel_grey(70), -1, false);

    // keys: 18 px squares, light on the dark ground outside the sections
    static const int keys[][2] = {
        {66, 41},   {85, 41},   {118, 41},  {137, 41},  {168, 41},  {18, 102},  {37, 102},  {66, 102},  {118, 102},
        {168, 102}, {220, 102}, {255, 102}, {274, 102}, {293, 102}, {345, 102}, {364, 102}, {531, 102}, {550, 102},
        {595, 102}, {614, 102}, {633, 102}, {201, 151}, {220, 151}, {394, 151}, {413, 151}, {18, 187},  {37, 187},
        {201, 192}, {220, 192}, {394, 192}, {413, 192}, {201, 228}, {220, 228}, {394, 228}, {413, 228}, {18, 253},
        {37, 253},  {151, 263}, {170, 263}, {201, 263}, {220, 263}, {394, 263}, {413, 263}};
    cairo_set_line_width(cr, 1);
    for (auto &k : keys) {
        const bool ground = (k[1] > 140 && k[0] >= 195 && k[0] < 440) || k[0] == 151 || k[0] == 170;
        fill_rrect(cr, k[0] + 0.5, k[1] + 0.5, 17, 17, 1.5, panel_grey(ground ? 49 : 82));
        rrect(cr, k[0] + 0.5, k[1] + 0.5, 17, 17, 1.5);
        grey(ground ? 112 : 140);
        cairo_stroke(cr);
    }
    // LEDs: small rings
    static const int leds[][2] = {
        {127, 23},  {146, 23},  {165, 23},  {192, 28},  {127, 34},  {146, 34},  {192, 38},  {192, 48},  {192, 58},
        {192, 68},  {90, 81},   {120, 81},  {142, 81},  {170, 81},  {192, 81},  {223, 81},  {264, 81},  {283, 81},
        {302, 81},  {574, 81},  {26, 91},   {45, 91},   {90, 91},   {142, 91},  {192, 91},  {540, 91},  {574, 91},
        {588, 91},  {617, 91},  {636, 91},  {283, 92},  {302, 92},  {353, 92},  {372, 92},  {90, 101},  {142, 101},
        {192, 101}, {574, 101}, {588, 101}, {328, 110}, {90, 111},  {142, 111}, {192, 111}, {574, 111}, {588, 111},
        {90, 121},  {142, 121}, {192, 121}, {574, 121}, {588, 121}, {90, 131},  {142, 131}, {192, 131}, {22, 162},
        {54, 162},  {90, 162},  {118, 162}, {148, 162}, {45, 176},  {209, 183}, {228, 183}, {403, 183}, {422, 183},
        {22, 229},  {54, 229},  {90, 229},  {118, 229}, {148, 229}, {45, 242},  {153, 254}, {161, 254}, {169, 254},
        {177, 254}, {185, 254}};
    for (auto &l : leds) {
        const bool ground = (l[1] > 140 && l[0] > 195 && l[0] < 440) || l[1] == 254;
        cairo_arc(cr, l[0] + 0.5, l[1] + 0.5, 2.5, 0, 2 * M_PI); // a dark hole with a light ring
        grey(ground ? 31 : 58);
        cairo_fill(cr);
        cairo_arc(cr, l[0] + 0.5, l[1] + 0.5, 2, 0, 2 * M_PI);
        grey(ground ? 100 : 125);
        cairo_stroke(cr);
    }

    // knobs: a light knurled rim, the body, a slot from the top to the middle (where they point at their centre)
    struct Knob {
        double x, y;
        const char *caption;
        double cap_y; // the caption's baseline
        bool ground;  // on the dark ground (mixer column, values): a darker body
    };
    static const Knob knobs[] = {
        {225, 42, "RATE", 70, false},       {271, 42, "SHAPE", 70, false},      {317, 42, "WAVE SEL", 70, false},
        {363, 42, "SEMITONE", 70, false},   {409, 42, "DETUNE", 70, false},     {458, 42, "OSC BAL", 70, true},
        {507, 42, "CUTOFF", 70, false},     {549, 42, "RESO", 70, false},       {591, 42, "ENV AMT", 70, false},
        {633, 42, "FILTER BAL", 70, false}, {409, 105, "FM AMT", 133, false},   {458, 105, "SUB OSC", 133, true},
        {507, 105, "CUTOFF 2", 133, false}, {507, 181, "ATTACK", 209, false},   {549, 181, "DECAY", 209, false},
        {591, 181, "SUSTAIN", 209, false},  {633, 181, "RELEASE", 209, false},  {75, 189, "SEND", 217, false},
        {121, 189, "TIME / CLR", 217, false}, {167, 189, "FB / DAMP", 217, false}, {458, 194, "OSC VOL", 222, true},
        {75, 255, "TYPE / MIX", 283, false}, {121, 255, "INT", 283, false},     {458, 255, "NOISE VOL", 283, true},
        {507, 255, "ATTACK", 283, false},   {549, 255, "DECAY", 283, false},    {591, 255, "SUSTAIN", 283, false},
        {633, 255, "RELEASE", 283, false},  {271, 261, "VALUE 1", 289, true},   {316, 261, "VALUE 2", 289, true},
        {361, 261, "VALUE 3", 289, true},   {26, 42, "", 0, true}};
    for (const Knob &k : knobs) {
        const bool dim = !*k.caption; // the master volume: not a REMOTE knob, drawn faint
        const double cx = k.x + 0.5, cy = k.y, ground = k.ground ? 31 : 61;
        cairo_arc(cr, cx, cy, 11, 0, 2 * M_PI);
        grey(dim ? 52 : k.ground ? 63 : 96);
        cairo_fill(cr);
        cairo_arc(cr, cx, cy, 11.6, 0, 2 * M_PI);
        grey(dim ? 137 : 238);
        cairo_set_line_width(cr, 1.9);
        cairo_stroke(cr);
        // the knurl: short cuts in the rim
        grey(dim ? 40 : k.ground ? 31 : 61);
        cairo_set_line_width(cr, 1.3);
        for (int n = 1; n < 16; n++) {
            const double a = n * M_PI / 8;
            cairo_move_to(cr, cx + 13.0 * std::sin(a), cy - 13.0 * std::cos(a));
            cairo_line_to(cr, cx + 11.3 * std::sin(a), cy - 11.3 * std::cos(a));
        }
        cairo_stroke(cr);
        // the slot: the ground showing through, its edges light
        rrect(cr, cx - 2.5, cy - 13, 5, 16, 2.5);
        grey(dim ? 92 : k.ground ? 156 : 177);
        cairo_fill(cr);
        rrect(cr, cx - 1.5, cy - 13, 3, 15, 1.5);
        grey(ground);
        cairo_fill(cr);
        if (!dim)
            spaced(cr, k.caption, cx, k.cap_y, 7.2, panel_grey(205), 0.2);
    }
}

// connections the original draws between controls (frame coordinates): a polyline, an arrowhead at its end
struct Line {
    std::vector<std::pair<int, int>> pts;
    bool arrow = true;
};
const std::map<std::string, std::vector<Line>> &page_lines()
{
    static const std::map<std::string, std::vector<Line>> m = [] {
        std::map<std::string, std::vector<Line>> l;
        // mixer: balance, osc 3 and sub osc feed the oscillator volume (with saturation)
        l["BG_Page_Osc.png"] = {{{{729, 339}, {741, 339}}, false},
                                {{{729, 384}, {741, 384}}, false},
                                {{{729, 429}, {741, 429}, {741, 339}, {758, 339}}}};
        // velocity amounts point at what they modulate (envelope amount, resonance)
        // from the vel knob up to the label; on the envelope amount's side beside the +/- key, as the original
        for (int x : {428, 688})
            l["BG_Page_Filter.png"].push_back({{{x, 189}, {x, 157}}});
        for (int x : {261, 856})
            l["BG_Page_Filter.png"].push_back({{{x, 189}, {x, 169}}});
        // Easy: the signal flows from card to card
        for (int x : {498, 810})
            l["BG_Page_Easy.png"].push_back({{{x - 2, 161}, {x + 3, 166}, {x - 2, 171}}, false});
        // LFO: from each LFO's card to its modulation card, like the Easy page's
        for (auto [x, y] : {std::pair{588, 120}, {588, 272}, {668, 409}})
            l["BG_Page_LFO.png"].push_back({{{x - 2, y - 5}, {x + 3, y}, {x - 2, y + 5}}, false});
        // LFO 1 and 2: a bracket from the two linked knobs' labels down to the link key between them
        for (int y : {0, 152}) {
            l["BG_Page_LFO.png"].push_back({{{627, 132 + y}, {627, 141 + y}, {643, 141 + y}}, false});
            l["BG_Page_LFO.png"].push_back({{{684, 132 + y}, {684, 141 + y}, {669, 141 + y}}, false});
        }
        // vocoder: the same bracket and key between the carrier's and the modulator's Q
        l["BG_Page_FX_2.png"].push_back({{{695, 437}, {695, 446}, {712, 446}}, false});
        l["BG_Page_FX_2.png"].push_back({{{755, 437}, {755, 446}, {738, 446}}, false});
        // matrix: a trunk from each slot's source row down its card, an arrow into each destination row
        for (int dx : {0, 346})
            for (int dy : {0, 142, 284}) {
                auto &v = l["BG_Page_Matrix.png"];
                v.push_back({{{249 + dx, 84 + dy}, {236 + dx, 84 + dy}, {236 + dx, 161 + dy}, {249 + dx, 161 + dy}}});
                v.push_back({{{236 + dx, 109 + dy}, {249 + dx, 109 + dy}}});
                v.push_back({{{236 + dx, 135 + dy}, {249 + dx, 135 + dy}}});
            }
        return l;
    }();
    return m;
}


class Skin {
public:
    Skin(const std::string &dir, const EditorLayout &layout, const Conditions &cond, const EditorRenderer &r)
        : dir_(dir), layout_(layout), cond_(cond), r_(r)
    {
        for (auto &e : layout.elements)
            walk(e, 0, 0, "", "", "", uses_);
        for (auto &u : uses_)
            if ((u.attr == "NormalBack" || u.attr == "ControlFont") && (on_off(u) || labelled(u))) {
                const std::string s = label_of(u);
                auto it = same_label_.emplace(std::make_tuple(u.holder, u.x, u.y), Shared{s, {}}).first;
                if (it->second.label != s)
                    it->second.label.clear();
                it->second.chains.insert(u.chain);
            }
        // menus followed by up/down keys (same parameter, right next to them): drawn as one control with them
        for (auto &m : uses_) {
            if (m.attr != "NormalBack" || m.type.find("Menu") == std::string::npos)
                continue;
            bool keys = false;
            for (auto &k : uses_)
                keys = keys || ((k.type == "IncButton" || k.type == "DecButton") && k.param == m.param &&
                                k.x >= m.x + m.w - 3 && k.x <= m.x + m.w + 6 && k.y < m.y + m.h && k.y + k.h > m.y);
            auto it = menu_keys_.emplace(m.e->get("NormalBack"), keys).first;
            it->second = it->second && keys; // a bitmap shared with a menu without keys keeps its own end
        }
        for (auto &u : uses_) {
            holders_[u.holder].push_back(&u);
            if (u.attr == "NormalBack" && u.type.find("Container") != std::string::npos) {
                const std::string &img = u.e->get("NormalBack");
                auto h = holder_rect_.find(img);
                if (h == holder_rect_.end())
                    holder_rect_[img] = {(double)u.x, (double)u.y, (double)u.w, (double)u.h},
                    holder_chain_[img] = u.chain;
                else if (h->second[0] == u.x && h->second[1] == u.y && holder_chain_[img] != u.chain)
                    holder_chain_[img] = "?"; // two containers in one place, shown at different times: no labels
                if (img.compare(0, 4, "DSP_") == 0) // a display's dark box covers a name of the page under it
                    controls_.push_back({{(double)u.x, (double)u.y, (double)u.w, (double)u.h}, u.chain, false, true,
                                         u.page});
            }
            // a section lock header moved onto its card's title (modernlayout place_headers) keeps labels off the
            // place where it stood in the original, as before the move
            double wx, wy, ww, wh;
            if (sscanf(u.e->get("WasRect").c_str(), "%lf,%lf,%lf,%lf", &wx, &wy, &ww, &wh) == 4 &&
                u.attr == "NormalBack")
                controls_.push_back({{wx, wy, ww, wh}, u.chain, false, true, u.page});
            else if (u.type.find("Container") == std::string::npos && u.w > 0 && u.h > 0 &&
                     u.attr != "DisabledBack" && u.attr != "PressedBack" && u.attr != "NormalHandle" &&
                     u.e->get("WasRect").empty())
                controls_.push_back({{(double)u.x, (double)u.y, (double)u.w, (double)u.h}, u.chain,
                                     u.type == "MaskedKnob" && u.w >= 80 && u.w == u.h, false, u.page});
        }
    }

    // every bitmap this layout names that `done` does not have yet
    void write_all(std::set<std::string> &done)
    {
        for (auto &u : uses_) {
            const std::string name = u.e->get(u.attr.c_str());
            if (done.insert(name).second)
                make(name, u);
        }
    }

private:
    std::string dir_;
    const EditorLayout &layout_;
    const Conditions &cond_;
    const EditorRenderer &r_;
    std::vector<Use> uses_;
    std::map<std::string, std::vector<const Use *>> holders_;
    std::map<std::string, std::string> holder_chain_; // background image -> its container's show conditions
    std::map<std::string, std::array<double, 4>> holder_rect_; // background image -> its container's rectangle
    // background + position -> the label all labelled controls there share ("" when they differ) and their show
    // conditions: one alone, inherited from a container without a background, means a whole area can be hidden
    // (the arp pattern editor's length slider); a control's own condition swaps it in place (saturation menu)
    struct Shared {
        std::string label;
        std::set<std::string> chains;
    };
    std::map<std::tuple<std::string, int, int>, Shared> same_label_;

    // (a knob or key on a sub panel is drawn by its usual name's recipe and kept under its own name: make)
    std::string path(const std::string &name) const { return dir_ + "/" + (name == alias_.first ? alias_.second : name); }
    std::pair<std::string, std::string> alias_;
    const Parameter *param(const std::string &p) const { return p.empty() ? nullptr : cond_.find(p); }

    void make(const std::string &marked, const Use &u)
    {
        std::string name = marked;
        if (on_sub_name(name)) { // on a sub panel: the same control, lighter (strip)
            name.erase(name.find("_Sub"), 4);
            alias_ = {name, marked};
        }
        make_named(name, u);
        alias_ = {};
    }

    void make_named(const std::string &name, const Use &u)
    {
        const std::string &t = u.type;
        const double alpha = u.attr == "DisabledBack" ? 0.37 : 1;
        if (u.attr == "ControlFont" || u.attr == "DisabledFont")
            return font(name, u.attr == "DisabledFont" ? DISABLED : VALUE);
        // a selected entry: the browser's sits on the accent fill or frame (white), the REMOTE template list's
        // stands alone (the original's red: the accent)
        if (u.attr == "SelectedFont")
            return font(name, name.find("Rot") != std::string::npos ? ACCENT_TEXT : WHITE);
        if (u.attr == "NormalHandle")
            return handle(name, u);
        if (t == "Knob" || t == "MaskedKnob")
            return knob_strip(name, u, alpha);
        if (name.find("Progress") != std::string::npos)
            return progress(name, u);
        if (t == "HorizontalSlider" || t == "VerticalSlider" || t == "HorizontalKnob" || t == "VerticalKnob" ||
            t == "InverseHorizontalKnob")
            return name.compare(0, 4, "FDR_") == 0 && name.find("Mode") == std::string::npos &&
                           name.find("KeyBase") == std::string::npos && name != "FDR_Osc_PW.png"
                       ? slider(name, u, alpha)
                       : value_display(name, u, alpha);
        if (t == "VUSlider")
            return meter(name, u);
        if (t == "RadioButton" || t == "Button" || t == "KickButton" || t == "DblClkButton")
            return button(name, u, alpha, u.attr == "PressedBack");
        if (t == "Menu" || t == "HierarchicMenu" || t == "PatchSaveMenu")
            return menu(name, u);
        if (t == "IncButton" || t == "DecButton")
            return arrow(name, u, t == "IncButton");
        if (t.find("Container") != std::string::npos)
            return container(name, u);
        // displays and fields (envelope, browser, text fields): a dark inset; the filter display sits in the cutoff
        // ring's inset circle, which the page draws
        strip(path(name), u.w, u.h, 1, [=](cairo_t *cr, int) {
            if (name == "DSP_Filter.png")
                return;
            fill_rrect(cr, 0, 0, u.w, u.h, 6, INSET);
            if (name == "DSP_BG_Edit.png") { // the search box's field: square where the magnifier key joins it
                cairo_rectangle(cr, 0, 0, 6, u.h);
                set(cr, INSET);
                cairo_fill(cr);
            }
            if (t == "PatchBrowser") // the program numbers: the renderer draws only the names, at x 21 + col * 84
                for (int p = 0; p < 128; p++) {
                    const int col = p / 16;
                    const double right = 19 + col * 84;
                    text(cr, std::to_string(p), right, 1 + (p % 16) * 11 + 9, SIZE_NUMBER, DISABLED, 1);
                    // a number stays clear of the name before it: 60 px wide, and the canvases let FIELD_OVERHANG
                    // more through (user 2026-12-11: "106" stood in the name left of it)
                    if (g_layout_sink && col > 0 &&
                        right - text_width(cr, std::to_string(p), SIZE_NUMBER) < 21 + (col - 1) * 84 + 60 + FIELD_OVERHANG)
                        g_layout_sink("browser: the number " + std::to_string(p) + " reaches into the name before it");
                }
        });
    }

    // start-up and sync progress: a ring for the square one, a bar otherwise; 128 frames
    void progress(const std::string &name, const Use &u)
    {
        const int n = 128;
        strip(path(name), u.w, u.h, n, [=](cairo_t *cr, int f) {
            const double v = (double)f / (n - 1);
            if (u.w == u.h) {
                const double c = u.w / 2.0, r = c - 6;
                cairo_set_line_width(cr, 6);
                cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
                set(cr, TRACK);
                cairo_arc(cr, c, c, r, 0, 2 * M_PI);
                cairo_stroke(cr);
                if (f > 0) {
                    set(cr, ACCENT);
                    cairo_arc(cr, c, c, r, -M_PI / 2, -M_PI / 2 + v * 2 * M_PI);
                    cairo_stroke(cr);
                }
                return;
            }
            fill_rrect(cr, 0, 0, u.w, u.h, u.h / 2.0, TRACK);
            if (f > 0)
                fill_rrect(cr, 0, 0, std::max((double)u.h, u.w * v), u.h, u.h / 2.0, ACCENT);
        });
    }

    // the bitmap font: 96 glyphs (ASCII 32..127) of 6 x 10 pixels in a vertical strip
    void font(const std::string &name, Col c)
    {
        if (!g_drawing_sink)
            return;
        Drawing d{name, 6, 10, 96, [=](cairo_t *cr, int f) {
                      char s[2] = {(char)(32 + f), 0};
                      g_text_picture = true; // stands for the original's glyph strip; no canvas of ours draws it
                      text(cr, s, 3, 8, 9, c, 0, false, MONO);
                      g_text_picture = false;
                  },
                  1, {}, {}};
        // what the canvases draw: the string whole, sized to its field (the glyphs above only stand for the
        // original's strip, for a canvas that cannot)
        d.text = [=](cairo_t *cr, const std::string &s, double w, double h, const std::string &align) {
            field_text(cr, s, w, h, align, c);
        };
        g_drawing_sink(std::move(d));
    }

    void handle(const std::string &name, const Use &u)
    {
        if (u.type == "VUSlider")
            return strip(path(name), 4, u.h, 1, [=](cairo_t *cr, int) { fill_rrect(cr, 0, 0, 4, u.h, 2, VALUE); });
        strip(path(name), 7, 7, 1, [=](cairo_t *cr, int) {
            fill_rrect(cr, 0.5, 0.5, 6, 6, 1.5, INSET);
            rrect(cr, 0.5, 0.5, 6, 6, 1.5);
            set(cr, ACCENT);
            cairo_set_line_width(cr, 1);
            cairo_stroke(cr);
        });
    }

    void knob_strip(const std::string &name, const Use &u, double alpha)
    {
        const Parameter *p = param(u.param);
        const bool bip = name.find("Bip") != std::string::npos || name.find("Semi") != std::string::npos ||
                         (p && p->min < 0 && p->max > 0);
        const bool plain = plain_knob(name);
        const bool wheel = is_wheel(u.type, name);
        const int n = 128;
        strip(path(name), u.w, u.h, n, [=](cairo_t *cr, int f) {
            knob(cr, u.w, (double)f / (n - 1), bip, wheel, plain);
        }, alpha);
    }

    void slider(const std::string &name, const Use &u, double alpha)
    {
        const bool vert = u.type == "VerticalSlider";
        // A balance fader (user 2026-12-13, round 6c): its parameter is bipolar - it shows a negative or left value
        // at its lowest (every range is 0..127) -, so the fill runs from the middle to the thumb, nothing when
        // centred, and a small mark stands at the middle. A level fader is filled from its start. One picture per
        // bitmap name: modernlayout gives a bipolar parameter on a level's picture the balance's (vtirender checks).
        const Parameter *p = param(u.param);
        const std::string lowest = r_.value_text(u.param, p ? p->min : 0);
        const bool bip = lowest.rfind("-", 0) == 0 || lowest.rfind("L<", 0) == 0;
        const int n = 128;
        strip(path(name), u.w, u.h, n, [=](cairo_t *cr, int f) {
            const double v = (double)f / (n - 1), len = (vert ? u.h : u.w) - 14, mid = (vert ? u.w : u.h) / 2.0;
            auto at = [&](double t) { return 7 + (vert ? (1 - t) : t) * len; };
            auto bar = [&](double a, double b, Col c) {
                double lo = std::min(at(a), at(b)), hi = std::max(at(a), at(b));
                if (vert)
                    fill_rrect(cr, mid - 2, lo, 4, hi - lo, 2, c);
                else
                    fill_rrect(cr, lo, mid - 2, hi - lo, 4, 2, c);
            };
            auto track = [&] {
                bar(0, 1, TRACK);
                if (!bip || std::abs(v - 0.5) > 0.005) // (frame 64 of 128 is the middle: 0.504)
                    bar(bip ? 0.5 : 0, v, ACCENT);
                if (bip && !vert) // (as high as the thumb)
                    fill_rrect(cr, at(0.5) - 1, std::max(0.0, mid - 6), 2, std::min<double>(12, u.h), 1, DISABLED);
            };
            // Nothing under the thumb. The plug-in draws a dimmed picture shape by shape at 37 %, so the track's
            // line showed through the thumb (user 2026-12-13: a Matrix slot without a source - its disabled
            // picture -, then the vocoder's balance sliders while it is off - the normal picture, dimmed): the
            // track on both sides of the thumb only, up to where the thumb's circle crosses the track's edges
            const double cut = std::sqrt(6 * 6 - 2 * 2);
            for (const double from : {-1e4, at(v) + cut}) {
                const double part = from < 0 ? at(v) - cut - from : 2e4;
                cairo_save(cr);
                cairo_rectangle(cr, vert ? -1e4 : from, vert ? from : -1e4, vert ? 2e4 : part, vert ? part : 2e4);
                cairo_clip(cr);
                track();
                cairo_restore(cr);
            }
            set(cr, VALUE);
            cairo_arc(cr, vert ? mid : at(v), vert ? at(v) : mid, 6, 0, 2 * M_PI);
            cairo_fill(cr);
        }, alpha);
    }

    // a filmstrip that shows a value (wave, mode, routing, key base): its text on a dark inset, one frame per value
    void value_display(const std::string &name, const Use &u, double alpha)
    {
        const Parameter *p = param(u.param);
        const int lo = p ? p->min : 0, hi = p ? p->max : 127, n = std::max(1, std::min(256, hi - lo + 1));
        auto fit = std::make_shared<double>(0); // the text size all its values fit at
        strip(path(name), u.w, u.h, n, [=](cairo_t *cr, int f) {
            // (a filter wheel's type word has no ground of its own: the display's grid shows behind it, user 2026-12-13)
            if (u.param != "Filter 1/Mode" && u.param != "Filter 2/Mode")
                fill_rrect(cr, 0, 0, u.w, u.h, 4, INSET);
            std::string s = r_.value_text(u.param, lo + f);
            if (name == "DSP_Filter_Routing.png") // the signal's way through the filters, as a diagram
                return routing(cr, u.w, u.h, f);
            if (name == "FDR_KeyBase.png") // a keyboard under a fixed marker: the base note stands below it
                return keybase(cr, u, lo, hi, lo + f);
            if (name == "FDR_Osc_PW.png") // the pulse itself, its high part as wide as the value says
                return pulse(cr, u.w, u.h, 0.5 + 0.49 * f / std::max(1, hi - lo)); // 50 .. 99 %, as the original
            // an LFO's basic shapes as pictures, its wavetables by name
            if (name.find("Waves") != std::string::npos &&
                wave_glyph(cr, s, u.w * 0.15, u.h * 0.2, u.w * 0.7, u.h * 0.6, ACCENT))
                return;
            // a filter wheel's type: a word like the oscillator wheel's CLASSIC (user 2026-12-13)
            if (u.param == "Filter 1/Mode" || u.param == "Filter 2/Mode") {
                label_line(cr, upper(s), u.w / 2.0 - label_width(cr, upper(s), WORD_SIZE) / 2, WORD_BASE(u.h), WORD_SIZE);
                return;
            }
            // one size for all its values: the widest decides, or the text would change size with the value
            // (measured once: this runs at every repaint)
            if (*fit == 0) {
                *fit = SIZE_VALUE;
                for (int v = lo; v < lo + n; v++)
                    if (text_width(cr, r_.value_text(u.param, v), SIZE_VALUE) > u.w - 6)
                        *fit = SIZE_TEXT;
            }
            const double size = *fit;
            text(cr, s, u.w / 2.0, u.h / 2.0 + size * 0.36, size, VALUE);
        }, alpha);
    }

    // "not connected": a plug and its socket apart, drawn in thin accent lines on a quiet dark badge with a fine
    // ring (round 3: the solid accent disc with white shapes was too loud)
    static void unplugged(cairo_t *cr, double cx, double cy, double r)
    {
        set(cr, BG);
        cairo_arc(cr, cx, cy, r + 3, 0, 2 * M_PI);
        cairo_fill(cr);
        set(cr, SUB);
        cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
        cairo_fill(cr);
        set(cr, ACCENT, 0.55);
        cairo_set_line_width(cr, 1);
        cairo_arc(cr, cx, cy, r - 0.5, 0, 2 * M_PI);
        cairo_stroke(cr);
        cairo_save(cr);
        cairo_translate(cr, cx, cy);
        cairo_rotate(cr, -M_PI / 4);
        const double u = r / 17.0;
        set(cr, ACCENT);
        cairo_set_line_width(cr, 1.5);
        cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
        cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
        // the plug, left: cable, rounded body, two pins towards the socket
        cairo_move_to(cr, -11.5 * u, 0);
        cairo_line_to(cr, -8 * u, 0);
        rrect(cr, -8 * u, -3.6 * u, 4 * u, 7.2 * u, 1.6 * u);
        cairo_move_to(cr, -4 * u, -1.8 * u);
        cairo_line_to(cr, -1.8 * u, -1.8 * u);
        cairo_move_to(cr, -4 * u, 1.8 * u);
        cairo_line_to(cr, -1.8 * u, 1.8 * u);
        // the socket, right: a half-round body open towards the plug, its cable
        cairo_new_sub_path(cr);
        cairo_arc(cr, 5.2 * u, 0, 3.6 * u, -M_PI / 2, M_PI / 2);
        cairo_line_to(cr, 3.2 * u, 3.6 * u);
        cairo_line_to(cr, 3.2 * u, -3.6 * u);
        cairo_close_path(cr);
        cairo_move_to(cr, 8.8 * u, 0);
        cairo_line_to(cr, 11.5 * u, 0);
        cairo_stroke(cr);
        cairo_restore(cr);
    }

    static void line(cairo_t *cr, const Line &l)
    {
        set(cr, DISABLED);
        cairo_set_line_width(cr, 1.2);
        cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
        for (size_t i = 0; i < l.pts.size(); i++)
            (i ? cairo_line_to : cairo_move_to)(cr, l.pts[i].first + 0.5, l.pts[i].second + 0.5);
        cairo_stroke(cr);
        if (!l.arrow || l.pts.size() < 2)
            return;
        auto [x1, y1] = l.pts.back();
        auto [x0, y0] = l.pts[l.pts.size() - 2];
        const double a = std::atan2(y1 - y0, x1 - x0), s = 4.5;
        cairo_move_to(cr, x1 + 0.5, y1 + 0.5);
        cairo_line_to(cr, x1 + 0.5 - s * std::cos(a - 0.5), y1 + 0.5 - s * std::sin(a - 0.5));
        cairo_line_to(cr, x1 + 0.5 - s * std::cos(a + 0.5), y1 + 0.5 - s * std::sin(a + 0.5));
        cairo_close_path(cr);
        cairo_fill(cr);
    }

    // a block of the routing diagram; `src` = a signal source (filled in the accent's tint)
    static void block(cairo_t *cr, double x, double y, double w, double h, const char *t, bool src = false,
                      double squeeze = 1)
    {
        fill_rrect(cr, x, y, w, h, 3, src ? ACCENT : SUB, src ? 0.28 : 1);
        rrect(cr, x + 0.5, y + 0.5, w - 1, h - 1, 3);
        set(cr, src ? ACCENT : RIM, src ? 0.7 : 1);
        cairo_set_line_width(cr, 1);
        cairo_stroke(cr);
        // (the last-resort size, listed in the live check: 11 px words do not fit SPLIT's three boxes in a row)
        cairo_save(cr); // (squeeze: a fallback typeface's wider words made as narrow as the display needs)
        cairo_translate(cr, x + w / 2, y + h / 2 + 3.5);
        cairo_scale(cr, squeeze, 1);
        text(cr, upper(t), 0, 0, SIZE_LAST, VALUE);
        cairo_restore(cr);
    }
    static void flow(cairo_t *cr, double x0, double x1, double y)
    {
        set(cr, SECONDARY);
        cairo_set_line_width(cr, 1);
        cairo_move_to(cr, x0, y + 0.5);
        cairo_line_to(cr, x1 - 3, y + 0.5);
        cairo_stroke(cr);
        cairo_move_to(cr, x1, y + 0.5);
        cairo_line_to(cr, x1 - 4, y - 2.5);
        cairo_line_to(cr, x1 - 4, y + 3.5);
        cairo_close_path(cr);
        cairo_fill(cr);
    }
    // the four filter routings as the original's display shows them (its renders, skin-modern.md): serial
    // 4 and 6 pole with the saturation between the filters, parallel into the saturation, split by source
    static void routing(cairo_t *cr, double w, double h, int mode)
    {
        const double bh = 15, my = (h - bh) / 2, cy = h / 2;
        // its own check (user 2026-12-13, round 6d: with SPLIT the source boxes' words ran over their boxes into
        // the arrows and the next boxes): every word inside its box, no box on another or outside the display,
        // every arrow at least 5 px long
        // (SPLIT, the fullest: with a fallback typeface whose words are wider than the bundled one's, the words
        // are squeezed until three boxes and two 7 px gaps fit)
        auto raw = [&](const char *t) { return text_width(cr, upper(t), SIZE_LAST); };
        const double words = std::max(raw("Osc 1 + Sub"), raw("Osc 2 + Nse")) + raw("2 pole") + raw("Sat");
        const double squeeze = mode == 3 ? std::min(1.0, (w - 6 - 3 * 8 - 2 * 7 - 3) / words) : 1;
        auto word = [&](const char *t) { return std::ceil(raw(t) * squeeze); };
        std::vector<Rect> boxes;
        auto fault = [&](const std::string &what) {
            if (g_layout_sink)
                g_layout_sink("filter routing " + std::to_string(mode) + ": " + what);
        };
        auto block = [&](cairo_t *c, double x, double y, double bw, double bh2, const std::string &t, bool src = false) {
            // (round 6e: the words touched their boxes' edges) 4 px on both sides
            if (text_width(c, upper(t), SIZE_LAST) * squeeze + 2 * 4 > bw + 0.01)
                fault("the word " + upper(t) + " has less than 4 px to its box's sides");
            if (squeeze < 1 && std::string(SANS) == "IBM Plex Sans")
                fault("the words are squeezed with the bundled typeface");
            if (x < 0 || y < 0 || x + bw > w || y + bh2 > h)
                fault("the box " + upper(t) + " leaves the display");
            for (const Rect &o : boxes)
                if (x < o.x + o.w && o.x < x + bw && y < o.y + o.h && o.y < y + bh2)
                    fault("the box " + upper(t) + " stands on another");
            boxes.push_back({x, y, bw, bh2});
            Skin::block(c, x, y, bw, bh2, t.c_str(), src, squeeze);
        };
        auto flow = [&](cairo_t *c, double x0, double x1, double y) {
            if (x1 - x0 < 5)
                fault("an arrow is shorter than 5 px");
            Skin::flow(c, x0, x1, y);
        };
        // every box as wide as its word and 4 px on both sides, the space left shared by the gaps
        auto wide = [&](const char *t) { return word(t) + 8; };
        const double pole = std::max(wide("2 pole"), wide("4 pole")), sat = wide("Sat");
        if (mode <= 1) {
            const double g = (w - 2 * pole - sat) / 4;
            block(cr, g, my, pole, bh, mode ? "4 pole" : "2 pole");
            flow(cr, g + pole + 1, 2 * g + pole - 1, cy);
            block(cr, 2 * g + pole, my, sat, bh, "Sat");
            flow(cr, 2 * g + pole + sat + 1, 3 * g + pole + sat - 1, cy);
            block(cr, 3 * g + pole + sat, my, pole, bh, "2 pole");
        } else if (mode == 2) {
            const double r = 12, x0 = (w - pole - 16 - sat) / 2, x1 = x0 + pole + 16; // (two rows in 28 px)
            block(cr, x0, cy - r - 1, pole, r, "2 pole");
            block(cr, x0, cy + 1, pole, r, "2 pole");
            flow(cr, x0 + pole + 1, x1 - 1, cy - r / 2 - 1);
            flow(cr, x0 + pole + 1, x1 - 1, cy + r / 2 + 1);
            block(cr, x1, cy - r - 1, sat, 2 * r + 2, "Sat");
        } else {
            const double r = 12, sw = std::max(wide("Osc 1 + Sub"), wide("Osc 2 + Nse")), x0 = 3;
            const double g = (w - 2 * x0 - sw - pole - sat) / 2, x1 = x0 + sw + g, x2 = x1 + pole + g;
            block(cr, x0, cy - r - 1, sw, r, "Osc 1 + Sub", true);
            block(cr, x0, cy + 1, sw, r, "Osc 2 + Nse", true);
            flow(cr, x0 + sw + 1, x1 - 1, cy - r / 2 - 1);
            flow(cr, x0 + sw + 1, x1 - 1, cy + r / 2 + 1);
            block(cr, x1, cy - r - 1, pole, r, "2 pole");
            block(cr, x1, cy + 1, pole, r, "2 pole");
            flow(cr, x1 + pole + 1, x2 - 1, cy - r / 2 - 1);
            block(cr, x2, cy - r - 1, sat, r, "Sat");
        }
    }

    // the key follow's base note: the keyboard moves under a marker in the middle, the Cs are named
    void keybase(cairo_t *cr, const Use &u, int lo, int hi, int note) const
    {
        static const double at[12] = {0, 0.5, 1, 1.5, 2, 3, 3.5, 4, 4.5, 5, 5.5, 6}; // in white keys, from C
        static const bool black[12] = {false, true, false, true, false, false, true, false, true, false, true, false};
        const double kw = 4, kh = u.h - 8, mid = u.w / 2.0;
        auto x_of = [&](int n) { return mid + ((n / 12) * 7 + at[n % 12] - ((note / 12) * 7 + at[note % 12])) * kw; };
        cairo_save(cr);
        rrect(cr, 0, 0, u.w, u.h, 4);
        cairo_clip(cr);
        for (int n = std::max(lo, note - 30); n <= std::min(hi, note + 30); n++)
            if (!black[n % 12]) {
                cairo_rectangle(cr, x_of(n) - kw / 2 + 0.5, 1, kw - 1, kh - 1);
                set(cr, n == note ? ACCENT : SECONDARY, n == note ? 1 : 0.85);
                cairo_fill(cr);
                if (n % 12 == 0)
                    text(cr, r_.value_text(u.param, n), x_of(n) - kw / 2 + 1, u.h - 1, 6, DISABLED, -1);
            }
        for (int n = std::max(lo, note - 30); n <= std::min(hi, note + 30); n++)
            if (black[n % 12]) {
                cairo_rectangle(cr, x_of(n) - 1.25, 1, 2.5, kh * 0.6);
                set(cr, n == note ? ACCENT : INSET);
                cairo_fill(cr);
            }
        cairo_restore(cr);
    }

    // the pulse width display as the original draws it: the high part above the middle line as wide as the duty,
    // the low part below it for the rest, both filled; the percentage in the free corner under the high part
    static void pulse(cairo_t *cr, double w, double h, double duty)
    {
        const std::string value = std::to_string((int)std::lround(duty * 100)) + "%";
        const double x0 = 6.5, x1 = w - 6.5, top = 3.5, bottom = h - 3.5, mid = std::round(h / 2) + 0.5;
        const double xs = std::round(x0 + (x1 - x0) * duty) + 0.5;
        set(cr, ACCENT, 0.22);
        cairo_rectangle(cr, x0, top, xs - x0, mid - top);
        cairo_rectangle(cr, xs, mid, x1 - xs, bottom - mid);
        cairo_fill(cr);
        set(cr, ACCENT);
        cairo_set_line_width(cr, 1.2);
        cairo_set_line_join(cr, CAIRO_LINE_JOIN_MITER);
        cairo_move_to(cr, x0, mid);
        cairo_line_to(cr, x0, top);
        cairo_line_to(cr, xs, top);
        cairo_line_to(cr, xs, bottom);
        cairo_line_to(cr, x1, bottom);
        cairo_line_to(cr, x1, mid);
        cairo_stroke(cr);
        set(cr, ACCENT, 0.45); // the middle line both parts stand on
        cairo_set_line_width(cr, 1);
        cairo_move_to(cr, x0, mid);
        cairo_line_to(cr, x1, mid);
        cairo_stroke(cr);
        // on the last baseline of the two-line name left of the display (place_label, left of a control): below
        // the high part, clear of its line
        const double size = SIZE_TEXT, lh = std::round(size * LINE_HEIGHT), cap = std::ceil(size * 0.73);
        text(cr, value, x0 + 3, h / 2 + (lh + cap) / 2, size, VALUE, -1);
    }

    void meter(const std::string &name, const Use &u)
    {
        const int n = 16;
        strip(path(name), u.w, u.h, n, [=](cairo_t *cr, int f) {
            fill_rrect(cr, 0, u.h / 2.0 - 2, u.w, 4, 2, TRACK);
            if (f > 0)
                fill_rrect(cr, 0, u.h / 2.0 - 2, u.w * f / (n - 1.0), 4, 2, ACCENT, 0.85);
        });
    }

    std::string button_label(const std::string &name, const Use &u, double w) const
    {
        if (name.rfind("BTN_Ok", 0) == 0) // the info page's buttons (also drawn by the plug-in's own info pages)
            return "OK";
        if (name.rfind("BTN_Dont_Show", 0) == 0)
            return "Don't show again";
        if (name.rfind("BTN_Filter_Analog", 0) == 0)
            return "Analog mode";
        if (u.param == "VirusControl/SelectedPage") {
            static const std::map<int, const char *> pages = {{0, "Easy"},  {1, "Browser"}, {2, "Osc"},
                                                              {3, "Filter"}, {4, "LFO"},     {5, "Matrix"},
                                                              {6, "Arp"},    {7, "FX 1"},    {11, "FX 2"},
                                                              {9, "Common"}};
            auto it = pages.find(u.on);
            return it != pages.end() ? it->second : "";
        }
        if (u.param == "VirusControl/SelectedUtilityPage")
            return u.on == 0 ? "Remote" : "Config";
        if (u.param == "Multi Parameters/Panel Part")
            return std::to_string(u.on + 1);
        if (u.param == "VirusControl/Live Mode")
            return "Live";
        if (u.param == "VirusControl/Selected Section")
            return "Utility";
        if (u.param == "Multi Part Bits/Part Enable")
            return "M";
        if (u.param == "VirusControl/Direct Monitoring") // the Snow's wide key spells it out
            return w >= 30 ? "Direct" : "D";
        if (u.param.find("Polarity") != std::string::npos)
            return "+/-";
        if (u.param == "Envelope/Select") // which envelope the display shows: filter, 3 or 4
            return u.on == 0 ? "F" : u.on == 1 ? "3" : "4";
        if (u.param == "Filters/Cutoff Link")
            return "Cutoff link";
        if (u.param == "VirusControl Links/Filter Link") // the original's words for the pair
            return "Filter link";
        if (u.param.rfind("Remote", 0) == 0 || u.param.rfind("Knob", 0) == 0)
            return ""; // the REMOTE page's panel map: plain keys
        if (u.type == "RadioButton") {
            std::string v = r_.value_text(u.param, u.on);
            if (!v.empty() && (double)v.size() * 4.8 <= w - 2)
                return v;
        }
        std::string s = suffix(name), base = name;
        // a bitmap name's state endings: not part of what the key is called (DIS / PRS: the chorus shape keys)
        static const std::set<std::string> states = {"NRM", "SEL", "Lock", "Trs", "On",  "Off",
                                                     "ON",  "OFF", "Dis",  "DIS", "PRS"};
        while (states.count(s) && base.rfind('_') != std::string::npos) {
            base = base.substr(0, base.rfind('_')) + ".png";
            s = suffix(base);
        }
        if ((double)s.size() * 4.8 <= w - 2)
            return s;
        return u.h > w ? s.substr(0, 1) : ""; // a tall narrow key (envelope F / 3 / 4): its first letter
    }

    // where a key is drawn inside its element: all of it, or a header key's face in its column of the tab bar
    // (modernlayout place_tabs: the column takes the clicks, "Face" = x, y, w, h)
    struct Face {
        int x = 0, y = 0, w = 0, h = 0;
    };
    static Face face_of(const Use &u)
    {
        Face f{0, 0, u.w, u.h};
        if (const std::string &a = u.e->get("Face"); !a.empty())
            sscanf(a.c_str(), "%d,%d,%d,%d", &f.x, &f.y, &f.w, &f.h);
        return f;
    }

    // K4, the face of an on/off key (user 2026-12-13: the round lights are gone): at rest the sub panels' colour
    // with a 1 px edge, switched on the solid accent without an edge. Flat: no glow, no gradient.
    static void key_face(cairo_t *cr, double w, double h, bool on, double r)
    {
        if (on)
            return fill_rrect(cr, 0, 0, w, h, r, ACCENT);
        fill_rrect(cr, 0, 0, w, h, r, SUB);
        rrect(cr, 0.5, 0.5, w - 1, h - 1, r - 0.5);
        set(cr, KEY_EDGE);
        cairo_set_line_width(cr, 1);
        cairo_stroke(cr);
    }

    void button(const std::string &name, const Use &u, double alpha, bool pressed)
    {
        const Face face = face_of(u);
        const int w = face.w, h = face.h;
        const bool tab = u.param == "VirusControl/SelectedPage" || u.param == "VirusControl/SelectedUtilityPage";
        const bool lock = name.find("_Lock") != std::string::npos && tab;
        const bool indicator = name.compare(0, 4, "SEC_") == 0 || u.param.find("Lock Indicator") != std::string::npos;
        // K4 (user 2026-12-13): every on/off light of the original is a small key (SYNC, MONO, ENV MODE, the
        // effects' switches, the arpeggiator's HOLD)
        const bool led = name.find("LED") != std::string::npos || name.rfind("BTN_Arp_Hold", 0) == 0;
        // analog mode: a key like the cutoff link's (user 2026-12-11; modernlayout names the bitmap). The layout
        // shows the mode ON with a reversed bitmap whose resting frame is the lit one.
        const bool analog = name.rfind("BTN_Filter_Analog", 0) == 0, rev = name.find("_REV") != std::string::npos;
        const bool part = u.param == "Multi Parameters/Panel Part";
        const bool ok = name.rfind("BTN_Ok", 0) == 0; // the info pages' OK: the accent in both states
        const bool strong = ok || analog || u.param == "VirusControl/Live Mode" || u.param == "Filters/Cutoff Link" ||
                            u.param.find("Polarity") != std::string::npos;
        // waveform keys (LFO, sub oscillator) show their shape, the arp's shift keys an arrow, like the original
        const std::string shape = u.type == "RadioButton" && u.param.find("Shape") != std::string::npos
                                      ? r_.value_text(u.param, u.on)
                                      : "";
        const bool shift = name.find("Arp_Shift") != std::string::npos;
        const bool search = name.find("Mag_Glass") != std::string::npos; // the browser's search key
        const bool clock = name.rfind("BTN_Clock", 0) == 0;              // an LFO's sync-to-tempo key: a clock
        const bool chain = name == "BTN_LFO_Link.png"; // links the two knobs it sits between (page_lines)
        const bool speed = name == "BTN_FX_Chorus_Rotary_Speed.png"; // the rotary speaker: Slow (resting) / Fast
        const bool speaker = name.rfind("BTN_PR_Channel_On", 0) == 0; // the Snow's part on / off: a speaker
        const std::string label =
            indicator || led || shift || search || clock || chain || speed || speaker ? "" : upper(button_label(name, u, w));
        // the keys of one row or one choice (filter modes, routings, the tabs) share a size: where one word needs
        // a smaller one to fit, they all get it, and a key keeps its size when it lights up (bold)
        std::vector<std::pair<std::string, int>> row;
        // A thin divider between two neighbouring tabs (user 2026-12-11 round 4, tab bar idea A3), none beside the
        // lit one: it stands in the right tab's first pixel column, which both tabs' elements hold. Of the two,
        // the one drawn first draws it while not lit, the one drawn later covers it while lit.
        bool div_left = false, div_right = false, seen_self = false;
        auto group = [](const Use &o) { // the conditions of the tabs' group: the key's without its own (lock state)
            return o.e->get("Condition").empty() ? o.chain : o.chain.substr(0, std::min(o.chain.size(), o.chain.rfind('|')));
        };
        if (!label.empty())
            for (const Use *o : holders_.count(u.holder) ? holders_.at(u.holder) : std::vector<const Use *>{}) {
                seen_self = seen_self || o == &u;
                if (o->attr == "NormalBack" && o->type == u.type && o->h == u.h &&
                    ((o->y == u.y && !tab) || o->param == u.param)) { // (Utility's narrow key is no page tab)
                    const Face of = face_of(*o);
                    // (its usual name: on a sub panel the layout names it "..._Sub", and its word comes from the name)
                    std::string oname = o->e->get("NormalBack");
                    if (on_sub_name(oname))
                        oname.erase(oname.find("_Sub"), 4);
                    const std::string t = upper(button_label(oname, *o, of.w));
                    if (o->param.find("Shape") == std::string::npos || t.find('&') != std::string::npos)
                        row.push_back({t, of.w}); // (a shape key shows its picture, not its word)
                    if (tab && seen_self && group(*o) == group(u)) { // a neighbour in its group, drawn after it
                        div_left = div_left || o->x + of.x + of.w == u.x + face.x;
                        div_right = div_right || o->x + of.x == u.x + face.x + face.w;
                    }
                }
            }
        strip(path(name), u.w, u.h, 2, [=](cairo_t *cr, int f) {
            const bool on = analog && rev ? !(pressed || f == 1) : pressed || f == 1 || ok;
            cairo_translate(cr, face.x, face.y);
            if (tab) // (4 px inside the face's height; a lit tab clears both of its sides first)
                for (const int dx : {0, w}) {
                    if (dx + face.x >= u.w || !(on || (dx ? div_right : div_left)))
                        continue;
                    cairo_rectangle(cr, dx, 4, 1, h - 8);
                    set(cr, on ? CARD : hex(0x2b3037));
                    cairo_fill(cr);
                }
            // the size first, then the last resort, then that without the bold of the lit key (its fill says it)
            const double squeeze = label_squeeze(cr); // as the controls' names: one width with every typeface
            // a header key's word keeps KEY_PAD to its sides (user 2026-12-11: UTILITY filled its key); with a
            // wide typeface the lit one stays without its bold for that
            const bool header = tab || u.param == "VirusControl/Selected Section";
            auto fits = [&](double size, bool bold) {
                for (auto &[t, tw] : row)
                    if (text_width(cr, t, size, bold) * squeeze >
                        (header ? tw - 2 * KEY_PAD : u.param == "Filters/Routing" ? tw - 2 * 4 : tw + 1))
                        return false;
                return true;
            };
            // (a part's number: larger, its key has the room)
            const double size = part ? SIZE_VALUE : fits(SIZE_TEXT, !header) ? SIZE_TEXT : SIZE_LAST;
            const bool heavy = on && fits(size, true);
            if (g_layout_sink && header && (w - text_width(cr, label, size, heavy) * squeeze) / 2 < KEY_PAD)
                g_layout_sink("header: the key " + label + " has less than " + std::to_string((int)KEY_PAD) +
                              " px beside its word");
            // (user 2026-12-13, round 6e: SER4 .. SPLIT filled their keys) 4 px beside a routing key's word
            if (g_layout_sink && u.param == "Filters/Routing" &&
                (w - text_width(cr, label, size, heavy) * squeeze) / 2 < 4)
                g_layout_sink("the routing key " + label + " has less than 4 px beside its word");
            if (indicator) { // section locks (E378): nothing while unlocked
                if (!on)
                    return;
                if (u.param.find("Part Lock Indicator") != std::string::npos) // a part row's strip
                    return fill_rrect(cr, 0, 0, w, h, std::min(w, h) / 2.0, ACCENT);
                if (u.param.find("Global Section Lock") != std::string::npos) // beside "?": any lock in any part
                    return padlock(cr, w / 2.0, h / 2.0, std::min(w, h) * 0.55, ACCENT);
                // a locked section: its card's title framed in the accent, a padlock after it (the original: a red
                // header with a padlock). The header stands on the title (modernlayout place_headers).
                // (a narrow card, Noise and Punch: no room for the padlock, the frame alone)
                const std::string t = upper(u.e->get("Title"));
                const double title = 14 + spaced_width(cr, t, SIZE_TEXT, TITLE_TRACK);
                const bool lock = title + 22 <= w - 1;
                const double tw = lock ? title + 22 : std::min(w - 1.0, title + 5);
                rrect(cr, 0.5, 0.5, tw, h - 1, 4);
                set(cr, ACCENT, 0.85);
                cairo_set_line_width(cr, 1);
                cairo_stroke(cr);
                if (lock)
                    padlock(cr, tw - 8.5, h / 2.0, 9, ACCENT);
                return;
            }
            if (u.param == "Remote Templates/Selected Knob") {
                // over the panel drawing, which has the knob: only the mark of the picked one, corner brackets
                if (!on)
                    return;
                set(cr, ACCENT);
                cairo_set_line_width(cr, 2);
                const double m = 1.5, a = std::min(w, h) * 0.28;
                for (int k = 0; k < 4; k++) {
                    const double x = k % 2 ? w - m : m, y = k / 2 ? h - m : m;
                    cairo_move_to(cr, x + (k % 2 ? -a : a), y);
                    cairo_line_to(cr, x, y);
                    cairo_line_to(cr, x, y + (k / 2 ? -a : a));
                }
                cairo_stroke(cr);
                return;
            }
            if (led) // (a reversed bitmap's resting frame is the lit one)
                return key_face(cr, w, h, rev && !analog ? !on : on, 3.5); // (analog mode: `on` has it already)
            if (u.param.find("Polarity") != std::string::npos) { // the envelope's +/- : a round key, as the original
                // the "on" frame is the default, positive amount: "+"; inverted: "-" in the accent
                const double r = std::min(w, h) / 2.0 - 1;
                set(cr, on ? RIM : ACCENT);
                cairo_arc(cr, w / 2.0, h / 2.0, r, 0, 2 * M_PI);
                cairo_fill(cr);
                set(cr, on ? VALUE : WHITE);
                cairo_set_line_width(cr, 1.6);
                cairo_move_to(cr, w / 2.0 - r * 0.45, h / 2.0);
                cairo_line_to(cr, w / 2.0 + r * 0.45, h / 2.0);
                if (on) {
                    cairo_move_to(cr, w / 2.0, h / 2.0 - r * 0.45);
                    cairo_line_to(cr, w / 2.0, h / 2.0 + r * 0.45);
                }
                cairo_stroke(cr);
                return;
            }
            // unselected keys stay visible on the card; the selected one is lighter and bold
            Col bg = on ? RIM : SUB, fg = on ? VALUE : LABEL;
            if (u.type == "KickButton") // an action key (shift, randomize): a key face, not a choice among others
                bg = on ? RIM : FACE, fg = VALUE;
            if (tab || part || strong)
                bg = on ? ACCENT : (tab ? CARD : part ? INSET : FACE), fg = on ? WHITE : (strong ? VALUE : LABEL);
            if (search) { // the left end of the search box: the field's ground, square where the field joins
                fill_rrect(cr, 0, 0, w, h, 6, INSET);
                cairo_rectangle(cr, w - 6, 0, 6, h);
                set(cr, INSET);
                cairo_fill(cr);
                fg = on ? VALUE : LABEL;
            } else if (!tab || on) // (a tab at rest has no face: the bar's card shows, with the dividers on it)
                fill_rrect(cr, 0, 0, w, h, std::min(6.0, h / 2.5), bg);
            if (!shape.empty() && !on) { // a shape key at rest: the on/off keys' edge (on a sub panel its face is
                // the panel's colour: the sub oscillator's and the delay LFO's keys showed only their pictures)
                rrect(cr, 0.5, 0.5, w - 1, h - 1, std::min(6.0, h / 2.5) - 0.5);
                set(cr, KEY_EDGE);
                cairo_set_line_width(cr, 1);
                cairo_stroke(cr);
            }
            const double gw = std::min(w - 6.0, (h - 6.0) * 2), gh = h - 6.0;
            if (speaker) { // sounding: lit in the accent, as the original's lights up; muted: dim, struck through
                fill_rrect(cr, 0, 0, w, h, std::min(6.0, h / 2.5), on ? ACCENT : SUB);
                const double cx = w / 2.0 - 2, cy = h / 2.0;
                set(cr, on ? WHITE : SECONDARY);
                cairo_move_to(cr, cx - 3.5, cy - 1.8);
                cairo_line_to(cr, cx - 1, cy - 1.8);
                cairo_line_to(cr, cx + 2, cy - 4.5);
                cairo_line_to(cr, cx + 2, cy + 4.5);
                cairo_line_to(cr, cx - 1, cy + 1.8);
                cairo_line_to(cr, cx - 3.5, cy + 1.8);
                cairo_close_path(cr);
                cairo_fill(cr);
                cairo_set_line_width(cr, 1.2);
                cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
                if (on) {
                    cairo_arc(cr, cx + 2.5, cy, 3.2, -0.9, 0.9);
                    cairo_stroke(cr);
                } else {
                    cairo_move_to(cr, cx + 4, cy - 2.5);
                    cairo_line_to(cr, cx + 8, cy + 2.5);
                    cairo_move_to(cr, cx + 8, cy - 2.5);
                    cairo_line_to(cr, cx + 4, cy + 2.5);
                    cairo_stroke(cr);
                }
                return;
            }
            if (speed) { // a switch of two halves, the current one lit ("Val Slow/Fast": low values are Slow)
                fill_rrect(cr, 0, 0, w, h, 6, INSET);
                fill_rrect(cr, on ? w / 2.0 : 2, 2, w / 2.0 - 2, h - 4, 4, ACCENT);
                text(cr, "Slow", w * 0.25 + 1, h / 2.0 + 4, SIZE_TEXT, on ? LABEL : WHITE, 0, !on);
                text(cr, "Fast", w * 0.75 - 1, h / 2.0 + 4, SIZE_TEXT, on ? WHITE : LABEL, 0, on);
                return;
            }
            if (chain) { // a pill with two chain links, in the accent while the knobs are linked
                fill_rrect(cr, 0, 0, w, h, h / 2.0, on ? ACCENT : FACE);
                set(cr, on ? WHITE : SECONDARY);
                cairo_set_line_width(cr, 1.3);
                const double lw = 8, lh = 5, cy = h / 2.0;
                rrect(cr, w / 2.0 - lw + 1.5, cy - lh / 2, lw, lh, lh / 2);
                cairo_stroke(cr);
                rrect(cr, w / 2.0 - 1.5, cy - lh / 2, lw, lh, lh / 2);
                cairo_stroke(cr);
                return;
            }
            if (clock) { // an on/off key too: its faces, the clock on them
                key_face(cr, w, h, on, 5);
                const double r = std::min(w, h) * 0.3, cx = w / 2.0, cy = h / 2.0;
                set(cr, on ? WHITE : fg);
                cairo_set_line_width(cr, 1.4);
                cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
                cairo_move_to(cr, cx, cy - r * 0.62);
                cairo_line_to(cr, cx, cy);
                cairo_line_to(cr, cx + r * 0.5, cy + r * 0.25);
                cairo_stroke(cr);
            } else if (search) {
                const double r = std::min(w, h) * 0.22, cx = w / 2.0 - r * 0.3, cy = h / 2.0 - r * 0.3;
                set(cr, fg);
                cairo_set_line_width(cr, 1.5);
                cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
                cairo_move_to(cr, cx + r * 0.7, cy + r * 0.7);
                cairo_line_to(cr, cx + r * 1.7, cy + r * 1.7);
                cairo_stroke(cr);
            } else if (shift) {
                const double cx = w / 2.0, cy = h / 2.0, d = std::min(w, h) * 0.22;
                const bool left = name.find("Left") != std::string::npos;
                set(cr, fg);
                cairo_move_to(cr, cx + (left ? d : -d), cy - d);
                cairo_line_to(cr, cx + (left ? -d : d), cy);
                cairo_line_to(cr, cx + (left ? d : -d), cy + d);
                cairo_close_path(cr);
                cairo_fill(cr);
            } else if (shape.rfind("Tri", 0) == 0) { // on a key a single peak: a full period reads like the sine
                set(cr, fg);
                cairo_set_line_width(cr, 1.2);
                cairo_set_line_join(cr, CAIRO_LINE_JOIN_MITER);
                cairo_move_to(cr, w / 2.0 - gh, h - 3.5);
                cairo_line_to(cr, w / 2.0, 3.5);
                cairo_line_to(cr, w / 2.0 + gh, h - 3.5);
                cairo_stroke(cr);
            } else if (!shape.empty() && shape.find('&') == std::string::npos && // S&H, S&G: by name, as the original
                       wave_glyph(cr, shape, (w - gw) / 2, 3, gw, gh, fg)) {
            } else if (!label.empty())
            {
                // A header key's word (user 2026-12-11 round 4: the tabs' words stood 1 px high in the bar): the
                // capitals' middle on the face's, which is the bar's (a 22 px face in the 30 px bar, place_tabs),
                // the baseline on a whole pixel.
                const double base = std::round(h / 2.0 + size * 0.36);
                if (g_layout_sink && header && u.y + face.y + h / 2.0 != TAB_BAR_Y + TAB_BAR_H / 2.0)
                    g_layout_sink("header: the key " + label + " is not in the middle of the tab bar's height");
                // (at 100 %: within half a pixel of the bar's middle)
                if (g_layout_sink && header &&
                    std::abs(u.y + face.y + base - size * 0.36 - (TAB_BAR_Y + TAB_BAR_H / 2.0)) > 0.5)
                    g_layout_sink("header: the word " + label + " is not vertically centred in the tab bar");
                cairo_save(cr);
                cairo_translate(cr, w / 2.0, base);
                cairo_scale(cr, squeeze, 1);
                text(cr, label, 0, 0, size, fg, 0, heavy);
                cairo_restore(cr);
            }
            else if (u.type == "RadioButton") // too small for a word: an LFO shape gets its picture
                wave_glyph(cr, r_.value_text(u.param, u.on), 2, 2, w - 4, h - 4, fg);
            if (lock) {
                set(cr, ACCENT);
                cairo_arc(cr, w - 6, 6, 2, 0, 2 * M_PI);
                cairo_fill(cr);
            }
        }, alpha);
    }

    void menu(const std::string &name, const Use &u)
    {
        // the plug-in keeps these drawings: everything they use is captured by value
        if (u.param == "VirusControl/Help Menu")
            return strip(path(name), u.w, u.h, 1, [=](cairo_t *cr, int) {
                set(cr, RIM);
                cairo_arc(cr, u.w / 2.0, u.h / 2.0, u.w / 2.0 - 1, 0, 2 * M_PI);
                cairo_set_line_width(cr, 1);
                cairo_stroke(cr);
                text(cr, "?", u.w / 2.0, u.h / 2.0 + 4.5, 13, VALUE, 0, true);
            });
        // the part row's load / save menus and the REMOTE page's template file menus
        if (u.param.find("Current Patch") != std::string::npos || u.param.find("Template File") != std::string::npos)
            return strip(path(name), u.w, u.h, 1, [=](cairo_t *cr, int) {
                // keys, set off from the dark name field they stand in: lighter, and brighter on the selected part
                const bool sel = name.find("_SEL") != std::string::npos || name.find("Remote") != std::string::npos ||
                                 name.rfind("BTN_PR_", 0) == 0; // the Snow's: full-size keys in every part
                const bool save = u.param.find("Save") != std::string::npos;
                fill_rrect(cr, 0.5, 0, u.w - 1, u.h, 2.5, sel ? RIM : FACE);
                cairo_save(cr); // as wide as a control's name with every typeface
                // (round 4: at 11 px the words filled their 32 x 13 keys; the Snow's and the REMOTE page's larger
                // keys keep the size)
                const double size = u.h < 16 ? SIZE_LAST : SIZE_TEXT;
                cairo_translate(cr, u.w / 2.0, std::round(u.h / 2.0 + size * 0.36));
                cairo_scale(cr, label_squeeze(cr), 1);
                text(cr, save ? "SAVE" : "LOAD", 0, 0, size, sel ? VALUE : LABEL);
                cairo_restore(cr);
            });
        auto t = layout_.tiles.find(name); // a tiled menu: the chevron goes into the fixed right border
        const int right = t != layout_.tiles.end() ? t->second.right : 0;
        const bool tiled = t != layout_.tiles.end();
        const bool keys = (menu_keys_.count(name) && menu_keys_.at(name)) || name.rfind("DSP_Menu_Keys_", 0) == 0;
        const bool category = name.rfind("BTN_Category", 0) == 0; // the browser's category filter: named
        const Col face = name.find("_Sub") != std::string::npos ? lift(FACE) : FACE; // on a sub panel (panel_menus)
        auto draw = [=](cairo_t *cr, double w, double h) {
            fill_rrect(cr, 0, 0, w, h, 4, face);
            if (keys) // the up/down keys continue it on the right: square corners there
                cairo_rectangle(cr, w - 4, 0, 4, h), set(cr, face), cairo_fill(cr);
            if (category) // a word instead of the chevron, as the original's key
                return text(cr, "Category", w / 2.0, h / 2.0 + 4, SIZE_TEXT,
                            name.find("_OFF") != std::string::npos ? LABEL : VALUE, 0);
            if (right >= 8 || !tiled) {
                // a small menu key is all chevron: in its middle; otherwise near the right end
                const double cx = w <= 20 ? w / 2.0 : w - std::max(6.0, right / 2.0), cy = h / 2.0;
                set(cr, SECONDARY);
                cairo_set_line_width(cr, 1.2);
                cairo_move_to(cr, cx - 3, cy - 1.5);
                cairo_line_to(cr, cx, cy + 1.5);
                cairo_line_to(cr, cx + 3, cy - 1.5);
                cairo_stroke(cr);
            }
        };
        if (tiled)
            return sized(path(name), u.w, u.h, draw);
        strip(path(name), u.w, u.h, 1, [=](cairo_t *cr, int) { draw(cr, u.w, u.h); });
    }

    void arrow(const std::string &name, const Use &u, bool up)
    {
        if (name.rfind("DSP_Key_", 0) == 0) // the right end of a joined menu (modernlayout join_menu_keys)
            return strip(path(name), u.w, u.h, 2, [=](cairo_t *cr, int f) {
                const double w = u.w, h = u.h, r = 4;
                cairo_new_sub_path(cr);
                if (up) { // round only at the control's outer corner
                    cairo_move_to(cr, 0, 0);
                    cairo_arc(cr, w - r, r, r, -M_PI / 2, 0);
                    cairo_line_to(cr, w, h);
                    cairo_line_to(cr, 0, h);
                } else {
                    cairo_move_to(cr, 0, 0);
                    cairo_line_to(cr, w, 0);
                    cairo_arc(cr, w - r, h - r, r, 0, M_PI / 2);
                    cairo_line_to(cr, 0, h);
                }
                cairo_close_path(cr);
                const bool sub = name.find("_Sub") != std::string::npos; // on a sub panel: its menu's lighter face
                set(cr, sub ? lift(f ? RIM : FACE) : f ? RIM : FACE);
                cairo_fill(cr);
                // one face with its menu (user 2026-12-11: the dark dividers made two controls of it): only a
                // hairline in the rim's colour before the keys
                set(cr, sub ? lift(RIM) : RIM);
                cairo_rectangle(cr, 0, up ? 4 : 0, 1, h - 4);
                cairo_fill(cr);
                const double cx = w / 2.0 + 0.5, cy = h / 2.0 + (up ? 1 : -1);
                set(cr, f ? VALUE : SECONDARY);
                cairo_set_line_width(cr, 1.2);
                cairo_move_to(cr, cx - 2.5, up ? cy + 1.2 : cy - 1.2);
                cairo_line_to(cr, cx, up ? cy - 1.3 : cy + 1.3);
                cairo_line_to(cr, cx + 2.5, up ? cy + 1.2 : cy - 1.2);
                cairo_stroke(cr);
            });
        if (name.rfind("BTN_Browser_", 0) == 0) // a key of its own: previous (up the list) / next
            return strip(path(name), u.w, u.h, 2, [=](cairo_t *cr, int f) {
                const bool prev = name.find("Prev") != std::string::npos;
                fill_rrect(cr, 0, 0, u.w, u.h, 4, f ? RIM : FACE);
                const double cx = u.w / 2.0, cy = u.h / 2.0, d = 3.5;
                set(cr, f ? VALUE : SECONDARY);
                cairo_set_line_width(cr, 1.4);
                cairo_move_to(cr, cx - d, prev ? cy + d / 2 : cy - d / 2);
                cairo_line_to(cr, cx, prev ? cy - d / 2 : cy + d / 2);
                cairo_line_to(cr, cx + d, prev ? cy + d / 2 : cy - d / 2);
                cairo_stroke(cr);
            });
        // the right end of a menu: its face colour, round only on the outer corner, the menu's chevron style
        strip(path(name), u.w, u.h, 2, [=](cairo_t *cr, int f) {
            const double w = u.w, h = u.h, r = std::min(4.0, h / 2);
            cairo_new_sub_path(cr);
            if (up) {
                cairo_move_to(cr, 0, 0);
                cairo_arc(cr, w - r, r, r, -M_PI / 2, 0);
                cairo_line_to(cr, w, h);
                cairo_line_to(cr, 0, h);
            } else {
                cairo_move_to(cr, 0, 0);
                cairo_line_to(cr, w, 0);
                cairo_arc(cr, w - r, h - r, r, 0, M_PI / 2);
                cairo_line_to(cr, 0, h);
            }
            cairo_close_path(cr);
            set(cr, f ? RIM : FACE);
            cairo_fill(cr);
            const double cx = w / 2.0, cy = h / 2.0 + (up ? 0.5 : -0.5);
            set(cr, f ? VALUE : SECONDARY);
            cairo_set_line_width(cr, 1.2);
            cairo_move_to(cr, cx - 2.5, up ? cy + 1.2 : cy - 1.2);
            cairo_line_to(cr, cx, up ? cy - 1.3 : cy + 1.3);
            cairo_line_to(cr, cx + 2.5, up ? cy + 1.2 : cy - 1.2);
            cairo_stroke(cr);
        });
    }

    // backgrounds: frame parts (header, part panel, bottom) and pages with cards, display insets and the labels of
    // the controls they hold
    void container(const std::string &name, const Use &u)
    {
        // the bottom bar's boxes and keys that do not stand on its card's centre line (the layout check)
        std::vector<std::string> off_centre;
        if (name == "BG_Bottom.png" && holders_.count(name))
            for (const Use *o : holders_.at(name))
                if (o->attr == "NormalBack" && o->h >= 20 && std::abs(o->y + o->h / 2.0 - (473 + 17)) > 0.5)
                    off_centre.push_back(o->e->get("NormalBack"));
        strip(path(name), u.w, u.h, 1, [=](cairo_t *cr, int) { // by value: the plug-in keeps the drawing
            cairo_translate(cr, -u.x, -u.y); // draw in frame coordinates
            auto paint_bg = [&] {
                set(cr, BG);
                cairo_paint(cr);
            };
            if (name == "BG_Header.png") {
                paint_bg(); // (no logo: the part panel takes the frame's whole height, user 2026-12-11)
                fill_rrect(cr, PAGE_X0, TAB_BAR_Y, PAGE_X1 - PAGE_X0, TAB_BAR_H, 8, CARD); // the pages' columns
            } else if (name.find("Channels") != std::string::npos && u.w == PARTS_W) { // TI: 16 parts, Snow: 4
                paint_bg();
                fill_rrect(cr, 6, 10, PARTS_W - 6, 497, 10, CARD); // the frame's height (modernlayout place_parts)
            } else if (name == "BG_Bottom.png") {
                paint_bg();
                fill_rrect(cr, PAGE_X0, 473, PAGE_X1 - PAGE_X0, 34, 10, CARD); // right of the part panel
                for (auto &f : off_centre) // (user 2026-12-11: the display stood 2 px above the keys' line)
                    if (g_layout_sink)
                        g_layout_sink("bottom bar: " + f + " is not on the bar's centre line");
            } else if (name == "BG_Page_Right.png") {
                paint_bg();
            } else if (u.w >= 690) { // a whole page, 699 px beside the part panel (also start-up, sync, diagnostics, info)
                paint_bg();
                auto pc = page_cards().find(name);
                if (pc != page_cards().end()) {
                    for (auto &c : pc->second) {
                        if (c.w == 0) { // a caption inside a card
                            const std::string t = upper(c.title);
                            // (with sub: right-aligned, the Matrix slots' SOURCE ends where their sliders end)
                            const double cx = c.sub ? c.x - label_line(cr, t, 0, 0, SIZE_TEXT, false) : c.x;
                            const double tw = label_line(cr, t, cx, c.y + 9, SIZE_TEXT); // like a control's name
                            titles_.push_back({cx - 2.0, c.y - 1.0, tw + 4, 12});
                            // (user 2026-12-13: RANDOMIZE ran under its first key and was cut off there)
                            const Rect room{cx - LABEL_GAP + 0.01, c.y + 0.01, tw + 2 * LABEL_GAP - 0.02, 9 - 0.02};
                            for (const Placed &k : controls_)
                                if (g_layout_sink && !k.box && k.page == name && k.hits(room)) {
                                    g_layout_sink(name + ": the caption " + t + " reaches into the control at " +
                                                  std::to_string((int)k.r.x) + "," + std::to_string((int)k.r.y));
                                    break;
                                }
                            continue;
                        }
                        if (std::string(c.title) == "#") { // a field strip (texts the renderer draws)
                            fill_rrect(cr, c.x, c.y, c.w, c.h, 4, INSET);
                            continue;
                        }
                        const bool re = reworked_pages().count(name) > 0;
                        if (c.sub) {
                            sub_panel(cr, c.x, c.y, c.w, c.h, upper(c.title));
                            continue;
                        }
                        // a soft light from above: lighter at the top, a fine highlight on the upper edge
                        cairo_pattern_t *g = cairo_pattern_create_linear(0, c.y, 0, c.y + c.h);
                        cairo_pattern_add_color_stop_rgb(g, 0, CARD_TOP.r, CARD_TOP.g, CARD_TOP.b);
                        cairo_pattern_add_color_stop_rgb(g, 1, CARD.r, CARD.g, CARD.b);
                        rrect(cr, c.x, c.y, c.w, c.h, 10);
                        cairo_set_source(cr, g);
                        cairo_fill(cr);
                        cairo_pattern_destroy(g);
                        rrect(cr, c.x + 0.5, c.y + 0.5, c.w - 1, c.h - 1, 10);
                        set(cr, EDGE);
                        cairo_set_line_width(cr, 1);
                        cairo_stroke(cr);
                        cairo_move_to(cr, c.x + 10, c.y + 1.5);
                        cairo_line_to(cr, c.x + c.w - 10, c.y + 1.5);
                        set(cr, WHITE, 0.06);
                        cairo_stroke(cr);
                        // quiet small caps behind a short accent mark: the accent stays with the values
                        if (re && *c.title) {
                            const int in = c.w < 80 ? 7 : 12; // a narrow card (Noise, Punch): less inset
                            fill_rrect(cr, c.x + in, c.y + HEADER_TOP, 3, 10, 1.5, ACCENT);
                            const std::string t = upper(c.title);
                            const double tw = spaced_width(cr, t, SIZE_TEXT, TITLE_TRACK);
                            if (g_layout_sink && in + 9 + tw > c.w - LABEL_EDGE)
                                g_layout_sink(name + ": the title " + t + " is wider than its card");
                            spaced(cr, t, c.x + in + 9 + tw / 2, c.y + HEADER_TOP + 9, SIZE_TEXT, TITLE, TITLE_TRACK);
                            titles_.push_back({c.x + in - 2.0, c.y + 8.0, tw + 15, 14}); // names keep off it
                        } else if (!re)
                            text(cr, upper(c.title), c.x + 11, c.y + 14, SIZE_TEXT, TITLE, -1, true);
                    }
                } else
                    if (u.x > 0) // a page beside the part panel: in the pages' columns
                        fill_rrect(cr, PAGE_X0, u.y + 3, PAGE_X1 - PAGE_X0, u.h - 6, 10, CARD);
                    else
                        fill_rrect(cr, u.x + 8, u.y + 3, u.w - 16, u.h - 6, 10, CARD);
                if (name == "BG_Page_Filter.png" || name == "BG_Page_Osc.png") {
                    // the oscillator volume's slider: its left half is the volume, its right half the saturation,
                    // named under each as the original does (user 2026-12-11; in the mixer too, 2026-12-13, where
                    // SATURATION ends 6 px inside the card: both words are as wide as the slider)
                    const bool mixer = name == "BG_Page_Osc.png";
                    const double y = mixer ? 365 : 101, x0 = mixer ? 764 : 492, x1 = mixer ? 895 : 625;
                    label_line(cr, "OSC VOL", x0, y, SIZE_TEXT);
                    const double sw = label_width(cr, "SATURATION", SIZE_TEXT);
                    label_line(cr, "SATURATION", x1 - sw, y, SIZE_TEXT);
                    titles_.push_back({x0, y - 9, x1 - x0, 10});
                }
                // FILTER COMMON's routing panel (user 2026-12-13, like the original's): ROUTING above the routing
                // diagram (under the keys), SATURATION above its menu, KEYBASE above the keyboard - their
                // baseline LABEL_GAP above the control, clear of what stands above them
                if (name == "BG_Page_Filter.png") {
                    const std::tuple<const char *, const char *, const char *> titled[] = {
                        {"ROUTING", "Filters/Routing", "VerticalSlider"}, // (the diagram, under the keys)
                        {"SATURATION", "Voice Saturation/Type", "Menu"},
                        {"KEYBASE", "Filters/Keyfollow Base", "InverseHorizontalKnob"}};
                    for (auto &[word, param, type] : titled) {
                        const Use *of = nullptr;
                        for (const Use &o : uses_)
                            if (o.attr == "NormalBack" && o.page == name && o.param == param && o.type == type && !of)
                                of = &o;
                        if (!of)
                            continue;
                        // (same day: not bold, in the middle of the panel's width - a control's name style)
                        // (and 2 px smaller than a name, user: off the type scale, the live check lists the three)
                        const double size = SIZE_TEXT - 2, tw = label_width(cr, word, size), x = 474 + 169 / 2.0 - tw / 2,
                                     y = of->y - LABEL_GAP;
                        label_line(cr, word, x, y, size);
                        titles_.push_back({x - 2, y - 10, tw + 4, 12});
                        for (const Use &o : uses_)
                            if (g_layout_sink && o.attr == "NormalBack" && o.page == name && !o.param.empty() && &o != of &&
                                o.x < x + tw && o.x + o.w > x && o.y < y && o.y + o.h > y - 7 - LABEL_GAP + 1) // (its capitals are 7 px high)
                                g_layout_sink(name + ": the title " + word + " stands in or right under " + o.param);
                        for (const Card &c : pc->second)
                            if (g_layout_sink && c.sub && c.w > 0 && of->x >= c.x && of->x < c.x + c.w && y - 7 < c.y + 3)
                                g_layout_sink(name + ": the title " + word + " begins above its panel");
                    }
                }
                if (name == "BG_Page_FX_2.png") { // the vocoder's panel: BANDS, its second title (the first: MODE)
                    const double y = 419; // 5 px above its field, as MODE stands above its menu
                    panel_title(cr, "BANDS", 236, y);
                    // it belongs to the field under it, not to the menu above (user 2026-12-13: too near the menu)
                    for (const Use &m : uses_)
                        for (const Use &b : uses_)
                            if (g_layout_sink && m.attr == "NormalBack" && b.attr == "ControlFont" &&
                                m.param == "Vocoder/Mode" && b.param == "Vocoder/Bands" && m.type == "Menu" &&
                                b.type == "TextSlider" && (y - 8) - (m.y + m.h) < 2 * (b.y - y))
                                g_layout_sink(name + ": the title BANDS stands as near the menu above it as its field");
                }
                if (name == "BG_Page_Remote.png") { // frame x 225..891, y 169..460
                    cairo_save(cr);
                    cairo_translate(cr, 225, 169);
                    g_text_picture = true;
                    remote_panel(cr);
                    g_text_picture = false;
                    cairo_restore(cr);
                }
                auto pl = page_lines().find(name);
                // a right-aligned caption (the Matrix slots' SOURCE): a line comes from it - it begins LABEL_GAP
                // before the word, at the middle of its height (user 2026-12-13: the tree began 77 px left of it).
                // The word's width follows the typeface: a line that begins at its height left of it begins there.
                std::vector<Line> lines = pl != page_lines().end() ? pl->second : std::vector<Line>{};
                if (pc != page_cards().end())
                    for (auto &c : pc->second)
                        if (c.w == 0 && c.sub) {
                            const double cx = c.x - label_line(cr, upper(c.title), 0, 0, SIZE_TEXT, false);
                            bool from = false;
                            for (auto &l : lines)
                                if (l.pts[0].second >= c.y && l.pts[0].second <= c.y + 9 && l.pts[0].first < cx &&
                                    l.pts[0].first > cx - 150) // (in its own card)
                                    l.pts[0].first = (int)std::lround(cx - LABEL_GAP), from = true;
                            if (!from && g_layout_sink)
                                g_layout_sink(name + ": no line begins at the caption " + upper(c.title) + " at " +
                                              std::to_string((int)cx) + "," + std::to_string(c.y));
                        }
                for (auto &l : lines)
                    line(cr, l);
                // the start, sync and diagnostics pages lie over the whole window, the editor dimmed behind them
                // (user 2026-12-13: the sync page left the tab bar, the bottom bar and the part list as they were)
                if (g_layout_sink && (name == "BG_Diagnostics.png" || name.find("Startup") != std::string::npos) &&
                    (u.x != 0 || u.y != 0 || u.w != FRAME_W || u.h != 513))
                    g_layout_sink(name + ": covers " + std::to_string(u.w) + "x" + std::to_string(u.h) + " at " +
                                  std::to_string(u.x) + "," + std::to_string(u.y) + ", not the whole window");
                if (name == "BG_Diagnostics.png") { // the original's title; its picture's place: our editor behind
                    dim_editor(cr, u);
                    // a card under the page's texts (modernlayout cover_window: DIAG_X, 386 px wide), which would
                    // be hard to read on the editor's own; no DIAGNOSTICS title: it stood on the part list
                    fill_rrect(cr, DIAG_X - 24, u.y + 36, 386 + 24, 400, 10, CARD, 0.94);
                    unplugged(cr, u.x + u.w / 2.0, u.y + 78, 24); // above the texts
                }
                if (name.find("Startup") != std::string::npos) {
                    // the title: in the middle of the start page's ring, above the sync page's bar - both in the
                    // middle of the window's width (user 2026-12-13: it stood above the ring, 13 px off its middle)
                    // Behind it the editor itself, dimmed, as the diagnostics page shows it small (same day: the
                    // page looked empty). Live (cairo_live_editor): always this skin's current look, no picture file.
                    const bool sync = name.find("syncing") != std::string::npos;
                    dim_editor(cr, u);
                    const double tw = text_width(cr, "TI Revive", 24, true), tx = u.x + u.w / 2.0 - tw / 2;
                    const double ty = u.y + (sync ? SYNC_TITLE_Y : START_TITLE_Y);
                    if (sync) // (the original's picture says so beside its bar)
                        text(cr, "Syncing memory with Virus", u.x + u.w / 2.0, ty + 40, 13, VALUE);
                    text(cr, "TI", tx, ty, 24, ACCENT, -1, true);
                    text(cr, "Revive", tx + text_width(cr, "TI ", 24, true), ty, 24, VALUE, -1, true);
                    for (const Use &o : uses_)
                        if (g_layout_sink && o.attr == "NormalBack" && o.page == name && !o.param.empty()) {
                            const double mx = tx + tw / 2 - (o.x + o.w / 2.0), my = ty - 8.5 - (o.y + o.h / 2.0); // (capitals 17 px)
                            char f[200];
                            snprintf(f, sizeof f, "%s: the title's middle stands %.1f, %.1f px from the middle of %s at %d,%d",
                                     name.c_str(), mx, my, o.param.c_str(), o.x, o.y);
                            if (std::abs(mx) > 1 || std::abs(o.x + o.w / 2.0 - (u.x + u.w / 2.0)) > 1 ||
                                (o.w == o.h ? std::abs(my) > 1 : my > -20))
                                g_layout_sink(f);
                        }
                }
            } else if (name == "BG_Delay_Classic.png" || name == "BG_Delay_Tape.png") {
                // the delay's second group: the classic delay's LFO, a tape delay's filter - a titled panel
                sub_panel(cr, u.x + 120, u.y + 10, u.w - 122, 100, name == "BG_Delay_Classic.png" ? "LFO" : "FILTER");
                // R2 (user 2026-12-13): the LFO's shape keys in a card of their own inside it, in the card's
                // colour (a panel inside a panel; modernlayout puts the keys there)
                if (name == "BG_Delay_Classic.png") {
                    // its title in the middle over the keys, not bold (user 2026-12-13: it began at the card's left)
                    sub_panel(cr, u.x + 275, u.y + 34, 105, 54, "SHAPE", CARD, true);
                    const double mid = u.x + 275 + 105 / 2.0;
                    double k0 = 1e9, k1 = 0, top = 1e9, foot = 0;
                    for (const Use &k : uses_)
                        if (k.attr == "NormalBack" && k.param == "Delay/LFO Shape" && k.page == "BG_Page_FX_2.png")
                            k0 = std::min<double>(k0, k.x), k1 = std::max<double>(k1, k.x + k.w),
                            top = std::min<double>(top, k.y), foot = std::max<double>(foot, k.y + k.h);
                    // the title and the block of keys share the card's height evenly (same day: all stood near its top)
                    const double cy = u.y + 34, a = SHAPE_TITLE_Y - 7 - 0, b = top - (cy + SHAPE_TITLE_Y), c = cy + 54 - foot;
                    if (g_layout_sink && k1 > 0 && std::max({a, b, c}) - std::min({a, b, c}) > 1)
                        g_layout_sink(name + ": SHAPE has " + std::to_string((int)a) + " px above its title, " +
                                      std::to_string((int)b) + " between title and keys, " + std::to_string((int)c) + " below");
                    if (g_layout_sink && k1 > 0 && std::abs(mid - (k0 + k1) / 2) > 1)
                        g_layout_sink(name + ": the title SHAPE has its middle at " + std::to_string(mid) +
                                      ", its keys theirs at " + std::to_string((k0 + k1) / 2));
                }
            } else if (name == "BG_Page_FX_DistortionFilter.png" || name == "BG_Page_FX_DistortionStomps.png") {
                // a distortion with a filter after it (treble boost or tone, and high cut): a titled panel; the
                // other types' second parameter stands alone, as in the original
                sub_panel(cr, u.x + 4, u.y, u.w - 4, u.h, "FILTER");
                // (user 2026-12-13: the type menu in the header is as wide as this panel, edge on edge with it)
                for (const Use &m : uses_)
                    if (g_layout_sink && m.attr == "NormalBack" && m.type == "Menu" && m.param == "Patch Distortion/Type" &&
                        (m.x != u.x + 4 || m.w != u.w - 4))
                        g_layout_sink(name + ": the type menu stands at x " + std::to_string(m.x) + ", " + std::to_string(m.w) +
                                      " px wide, the FILTER panel under it at " + std::to_string(u.x + 4) + ", " +
                                      std::to_string(u.w - 4));
            } else if (name == "BG_Osc_FM.png" || name == "BG_Osc_HSaw_Sync.png") {
                // oscillator 2's modulation group: FM, or sync with a HyperSaw - a titled panel either way
                sub_panel(cr, u.x, u.y, u.w, u.h, name == "BG_Osc_FM.png" ? "FM" : "SYNC");
            } else if (name == "BG_Arp_User_Pattern.png") {
                // the pattern editor in use: nothing of its own (the knob rows' VEL and LEN went, user 2026-12-13)
            } else if (name == "BG_Arp_User_Pattern_Dis.png") { // the pattern editor while it cannot be used
                for (int i = 0; i < 32; i++) { // its 32 steps, faint, so the card shows what it is for
                    const double bw = (u.w - 40) / 32.0, bh = u.h * (0.25 + 0.2 * ((i * 7) % 5) / 4.0);
                    fill_rrect(cr, u.x + 20 + i * bw + 1, u.y + u.h - 30 - bh, bw - 3, bh, 2, SUB);
                }
                text(cr, "TO CREATE YOUR OWN ARPEGGIATOR PATTERN SWITCH \"PATTERN MODE\" TO \"USER\" FIRST", u.x + u.w / 2.0,
                     u.y + u.h / 2.0 + 3.6, SIZE_TEXT, LABEL, 0, false);
            } else if (name.compare(0, 4, "TXT_") == 0) {
                // the original's welcome and change texts: TI Revive has its own (no text here)
            } else if (name.rfind("DSP_Channel_PR_BG", 0) == 0) {
                // the Snow's part header: the patch name's dark field (accent edge on the selected part) and the
                // output menu as a menu face with its chevron (the layout: name at 2,3 71x16, menu at 79,3 67x16)
                // both fields 17 px high from y + 1: their middle is where the renderer's text stands (measured)
                fill_rrect(cr, u.x + 2, u.y + 1, 73, 17, 4, INSET);
                if (name.find("_SEL") != std::string::npos) {
                    rrect(cr, u.x + 2.5, u.y + 1.5, 72, 16, 4);
                    set(cr, ACCENT, 0.6);
                    cairo_set_line_width(cr, 1);
                    cairo_stroke(cr);
                }
                fill_rrect(cr, u.x + 78, u.y + 1, 68, 17, 4, FACE);
                set(cr, SECONDARY);
                cairo_set_line_width(cr, 1.2);
                cairo_move_to(cr, u.x + 136, u.y + 8);
                cairo_line_to(cr, u.x + 139, u.y + 11);
                cairo_line_to(cr, u.x + 142, u.y + 8);
                cairo_stroke(cr);
            } else if (name.rfind("DSP_Channel_BG", 0) == 0) {
                // a part row's name field: a dark field in every row, with a fine accent edge on the selected part
                // (14 px high, up to the Load and Save keys, which stand right of it, one above the other:
                // place_parts)
                const double fw = std::min(73.0 + PARTS_W - 194, (double)u.w), fh = std::min(14.0, (double)u.h);
                fill_rrect(cr, u.x, u.y, fw, fh, 3, INSET);
                if (name.find("_SEL") != std::string::npos) {
                    rrect(cr, u.x + 0.5, u.y + 0.5, fw - 1, fh - 1, 3);
                    set(cr, ACCENT, 0.6);
                    cairo_set_line_width(cr, 1);
                    cairo_stroke(cr);
                }
            } else if (name.find("_NRM") != std::string::npos) {
                // (other not-selected backgrounds: none)
            } else if (name.rfind("DSP_BG_Osc_View", 0) == 0) {
                // the oscillator's display in its ring: the page's round inset is its ground (a box here would
                // show its corners outside the circle); the kind of oscillator on top, as the original names it there
                const char *kind = name.find("HSaw") != std::string::npos    ? "HYPERSAW"
                                   : name.find("Table") != std::string::npos ? "WAVETABLE"
                                                                             : "CLASSIC";
                label_line(cr, kind, u.x + u.w / 2.0 - label_width(cr, kind, SIZE_TEXT) / 2, u.y + OSC_VIEW_TITLE, SIZE_TEXT);
                set(cr, LINE);
                cairo_set_line_width(cr, 1);
                if (name.find("HSaw") == std::string::npos) { // the wave's zero line, the wavetable's divider
                    cairo_move_to(cr, u.x + 1, u.y + u.h / 2 - 0.5);
                    cairo_line_to(cr, u.x + u.w - 1, u.y + u.h / 2 - 0.5);
                } else {
                    // The HyperSaw's scale, as the original's display has one (user 2026-12-11 round 3): the
                    // line the saws stand on, a little wider than their field (the layout's 64 x 39 at 13, 20),
                    // and a ruler of ticks below it, 4 px apart from the middle saw, every fourth longer
                    const double mid = u.x + 13 + 32.5, base = u.y + 20 + 39 + 0.5; // (the middle saw's pixel)
                    set(cr, RIM); // (a ruler to read, not a quiet axis)
                    cairo_move_to(cr, u.x + 7, base);
                    cairo_line_to(cr, u.x + 84, base);
                    for (int k = -8; k <= 8; k++) {
                        cairo_move_to(cr, mid + 4 * k, base + 2);
                        cairo_line_to(cr, mid + 4 * k, base + (k % 4 ? 5 : 8));
                    }
                }
                cairo_stroke(cr);
            } else if (name.compare(0, 4, "DSP_") == 0 || name.find("_DSP_") != std::string::npos) {
                fill_rrect(cr, u.x, u.y, u.w, u.h, 6, name.find("_SEL") != std::string::npos ? FACE : INSET);
                if (name.find("Alert") != std::string::npos) {
                    rrect(cr, u.x + 0.5, u.y + 0.5, u.w - 1, u.h - 1, 6);
                    set(cr, ACCENT);
                    cairo_set_line_width(cr, 1);
                    cairo_stroke(cr);
                }
            }
            decorate(cr, name);
        });
    }

    // what a background draws under the controls it holds: inset circles for the big rings, labels for knobs and
    // sliders (once per position)
    void decorate(cairo_t *cr, const std::string &holder)
    {
        std::vector<Rect> placed; // this background's sub-panel titles, also when it holds no controls: the next
        title_rects_ = titles_; // (for the centring check)
        placed.swap(titles_);     // background drawn (in any order in the plug-in) starts without them
        now_panels_.clear();
        now_panels_.swap(panels_);
        auto it = holders_.find(holder);
        if (it == holders_.end())
            return;
        std::set<std::pair<int, int>> seen;
        std::vector<std::pair<const Use *, std::string>> names;
        for (const Use *u : it->second) {
            if ((u->attr != "NormalBack" && u->attr != "ControlFont") || !seen.insert({u->x, u->y}).second)
                continue;
            const bool lfo = holder == "BG_Page_LFO.png"; // the rate rings: a plain dark centre for the value
            // a wheel's dark window, inside its rim (user 2026-12-13: every big knob is a wheel with its value in
            // a window; the Easy page's 80 px ones and the effects' had none)
            if (u->attr == "NormalBack" && is_wheel(u->type, u->e->get("NormalBack"))) {
                set(cr, INSET);
                cairo_arc(cr, u->x + u->w / 2.0, u->y + u->h / 2.0, u->w / 2.0 - 1 - wheel_rim(u->w), 0, 2 * M_PI);
                cairo_fill(cr);
            }
            if (u->type == "MaskedKnob" && (u->w >= 100 || lfo)) {
                const double cx = u->x + u->w / 2.0, cy = u->y + u->h / 2.0, r = u->w / 2.0 - 10;
                if (lfo)
                    continue;
                if (holder == "BG_Page_Osc.png") // an oscillator's display draws its own axis (DSP_BG_Osc_View)
                    continue;
                // A filter's display has a scope's grid (user 2026-12-13, their drawing: three vertical and three
                // horizontal lines across the dark disc). The outer vertical ones 0.6 of the window's radius from
                // the middle, the outer horizontal ones 0.4: between the type's word above and the value below,
                // which a line at 0.6 would run through. In this background picture: drawn once, nothing per
                // frame. Each line a chord of the disc, 1 px inside its edge - no clip: the plug-in clips to a
                // path's bounds only (skincairo.h), a round clip is a square there. SCOPE: about 27 levels
                // over the disc - LINE's 19 did not show on the user's screen, 33 still stood out. The
                // horizontal lines carry the curve (scope_row, modernlayout scope_curves).
                const double in = r - 1;
                set(cr, SCOPE);
                cairo_set_line_width(cr, 1);
                for (const double at : {0.0, -0.6, 0.6}) {
                    const double x = std::round(cx + at * r - 0.5) + 0.5, half = std::sqrt(in * in - (x - cx) * (x - cx));
                    cairo_move_to(cr, x, cy - half);
                    cairo_line_to(cr, x, cy + half);
                }
                for (const int which : {0, -1, 1}) {
                    const double y = scope_row(cy, r, which) + 0.5, half = std::sqrt(in * in - (y - cy) * (y - cy));
                    cairo_move_to(cr, cx - half, y);
                    cairo_line_to(cr, cx + half, y);
                }
                cairo_stroke(cr);
                continue;
            }
            // a control shown under extra conditions, or on a background two containers share (chorus Off/Classic,
            // classic/wavetable FM), would leave its label behind when hidden: those get none, unless every control
            // that can sit in its place carries the same label (envelope 1/3/4 knobs)
            if (holder_chain_[holder] == "?" || u->chain != u->hchain) {
                auto sl = same_label_.find({holder, u->x, u->y});
                if (sl == same_label_.end() || sl->second.label.empty() ||
                    (sl->second.chains.size() < 2 && u->e->get("Condition").empty()))
                    continue;
            }
            if (field(*u)) { // a value field: its box lives in the background, like the original's
                // around the element's middle, where the renderer's value text stands (user 2026-12-11: the
                // value sat low in a box drawn 1 px higher)
                fill_rrect(cr, u->x, u->y + 2, u->w, u->h - 4, 5, INSET);
                // up / down marks at its right end: the value is stepped by dragging (the original's triangles)
                const double mx = u->x + u->w - 7.5, my = u->y + u->h / 2.0;
                set(cr, DISABLED);
                cairo_set_line_width(cr, 1.2);
                cairo_move_to(cr, mx - 2.5, my - 2.5);
                cairo_line_to(cr, mx, my - 5);
                cairo_line_to(cr, mx + 2.5, my - 2.5);
                cairo_move_to(cr, mx - 2.5, my + 2.5);
                cairo_line_to(cr, mx, my + 5);
                cairo_line_to(cr, mx + 2.5, my + 2.5);
                cairo_stroke(cr);
            }
            const std::string s = label_of(*u);
            if (!s.empty())
                names.push_back({u, s});
        }
        // The names of one card share a size: where one of them needs a smaller step to find room, the whole
        // card takes it (a card with one small name among larger ones is the mixed look again). Tried without
        // drawing until no card has to step down any more, then drawn.
        // the names of one row stand on one line: each is placed from its row's top and bottom
        std::map<const Use *, std::pair<double, double>> rows;
        for (auto &[u, s] : names) {
            // (R1: also the knobs, menus and keys of its mixed row, and a soft knob's field: row_line)
            double top = u->y, line = row_line(*u);
            for (auto &[o, t] : names)
                if (o != u && card_of(*o) == card_of(*u) && same_row(*u, *o) && together(u->chain, o->chain))
                    top = std::min<double>(top, o->y), line = std::max(line, name_line(*o));
            rows[u] = {top, line};
        }
        std::map<int, int> step; // card -> step of label_steps
        for (bool again = true; again;) {
            again = false;
            std::vector<Rect> tried = placed;
            for (auto &[u, s] : names) {
                int &at = step[card_of(*u)];
                const int got = place_label(cr, s, *u, tried, at, false, rows[u]),
                          last = (int)label_steps(holder).size() - 1;
                if (got > last) { // a name without a place at any size (a switch's) makes no other smaller
                    std::vector<Rect> alone = placed;
                    if (place_label(cr, s, *u, alone, last, false, rows[u]) > last)
                        continue;
                }
                if (got > at && at < last) // (no room at any size: its neighbours one step smaller may leave some)
                    at = std::min(got, at + 1), again = true;
            }
        }
        drawn_.clear();
        for (auto &[u, s] : names)
            place_label(cr, s, *u, placed, step[card_of(*u)], true, rows[u]);
#ifndef VTI_SKIN_VECTOR // the checks are the tool's, not in the plug-in
        if (g_layout_sink)
            check_layout(holder, now_panels_);
#endif
    }

    // the card of its page a control stands in (-1: none, a background of its own)
    static int card_of(const Use &u)
    {
        auto pc = page_cards().find(u.holder);
        if (pc != page_cards().end())
            for (size_t i = 0; i < pc->second.size(); i++) {
                const Card &c = pc->second[i];
                if (c.w > 0 && !c.sub && *c.title != '#' && u.x + u.w / 2.0 >= c.x && u.x + u.w / 2.0 < c.x + c.w &&
                    u.y >= c.y && u.y < c.y + c.h)
                    return (int)i;
            }
        return -1;
    }

    // a name's sizes in the order they are tried: the page's size, then the last resort, then that without the
    // room between its letters (a single long word between two knobs: INTERPOL), then on one line before the
    // original's break (two names between two knobs above each other: SEMI TONE over VEL▸OSC1)
    struct LabelStep {
        double size, track;
        bool one_line = false;
    };
    static std::vector<LabelStep> label_steps(const std::string &holder)
    {
        std::vector<LabelStep> v = {{SIZE_TEXT, LABEL_TRACK}, {SIZE_LAST, LABEL_TRACK}, {SIZE_LAST, 0},
                                    {SIZE_LAST, 0, true}};
        (void)holder; // (the Easy page had a larger first size; user 2026-12-13: its names as the other pages')
        return v;
    }

    struct Rect {
        double x, y, w, h;
        bool hits(const Rect &o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
    };
    struct Placed {
        Rect r;
        std::string chain;
        bool round = false; // a big ring: a name may stand in its square's corners, as the original's do
        bool box = false;   // no control: a display's box, or where a section header stood
        std::string page;   // the page it stands on
        bool hits(const Rect &o) const
        {
            if (!round)
                return r.hits(o);
            const double cx = r.x + r.w / 2, cy = r.y + r.h / 2;
            const double dx = cx - std::clamp(cx, o.x, o.x + o.w), dy = cy - std::clamp(cy, o.y, o.y + o.h);
            return dx * dx + dy * dy < (r.w / 2 + 2) * (r.w / 2 + 2);
        }
    };
    std::vector<Placed> controls_; // every control's rectangle in the frame: labels keep off them
    std::vector<Rect> titles_;     // the sub-panel titles of the background being drawn
    std::vector<Rect> title_rects_; // the same, kept for check_layout
    struct Panel : Rect {
        std::string title;
    };
    std::vector<Panel> panels_;     // its sub panels
    std::vector<Panel> now_panels_; // the same while its names are placed
    // the names the background being drawn has placed, for the layout check
    struct Drawn {
        std::string s;
        const Use *u;
        Rect r;
        int where;          // 0 below its control, 1 above, 2 left of it
        double first, last; // the baselines of its first and last line
    };
    std::vector<Drawn> drawn_;

    // the middle of what a name belongs to: the control, a menu with its keys (user 2026-12-11 round 3: the
    // saturation menu's name stood over the menu without its keys, 6 px left of the pair's middle)
    static double centre_x(const Use &u)
    {
        const bool keys = u.e->get("NormalBack").rfind("DSP_Menu_Keys_", 0) == 0;
        return u.x + (u.w + (keys ? MENU_KEYS_W : 0)) / 2.0;
    }

    // named above itself, like a header: the delay's display box names its menus so (the original's place for
    // them), the Common page's controls stand each under its name, and an LFO's ENV MODE stands above its key
    // while MONO stands below its own (the original; user 2026-12-11 round 4)
    // (the vocoder's two balance names: 2 px more from their sliders, towards each other - user 2026-12-13)
    static double label_gap(const Use &u)
    {
        return u.holder == "BG_Page_Common.png" ? COMMON_LABEL_GAP
               : u.param == "Vocoder/Balance" || u.param == "Vocoder/Spectral Balance" ? LABEL_GAP + 2 : LABEL_GAP;
    }
    static bool named_above(const Use &u)
    {
        // (user 2026-12-13: the reverb's MODE above its menu, clear of TYPE, which stands under the menu above)
        return u.holder.rfind("DSP_BG_Delay", 0) == 0 || u.param.find("/Envelope Mode") != std::string::npos ||
               (u.holder == "BG_Page_FX_2.png" && u.param == "Reverb/Type") ||
               u.param == "Vocoder/Spectral Balance" || // (user 2026-12-13: it mirrors SOURCE BALANCE above it)
               // (user 2026-12-13: a soft knob's NAME n under its menu, DESTINATION n above the one over it)
               (u.holder == "BG_Page_Common.png" && u.param.rfind("Soft Knobs/Name ", 0) != 0) ||
               u.holder == "BG_Page_Preferences.png";
    }

    // two named controls stand in one row: their heights overlap by half and they end within 16 px (one named
    // above itself and one named below are no row of names)
    static bool same_row(const Use &a, const Use &b)
    {
        if (named_above(a) != named_above(b) || own_line(a) != own_line(b))
            return false;
        const int over = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y);
        return 2 * over >= std::min(a.h, b.h) && std::abs(a.y + a.h - b.y - b.h) <= 16;
    }

    // R1 (user 2026-12-13, round 6): in a row that mixes knobs with menus (with their step keys) or on/off keys,
    // every control stands on the knobs' middle line (menus are no longer pinned to the row's lower edge), and
    // the names stand on one line under the row's lowest control. An LFO's ENV MODE, named above its key, is no
    // part of such a row (the user's earlier decision), nor is a menu inside a display box.
    static bool row_knob(const Use &u)
    {
        return u.attr == "NormalBack" && u.type == "Knob" && u.w <= 52 && !u.page.empty();
    }
    static bool is_knob(const Use &u) { return u.type == "Knob" || u.type == "MaskedKnob"; }
    // a control that keeps its name right under itself, whatever row it stands in: an on/off key (user 2026-12-13,
    // round 6k: on its knob row's middle line with its name NAME_GAP under it - "the text must not be on the same
    // line" as the knobs' names), and an LFO's ASSIGN menu beside the unnamed amount knob (round 6g)
    static bool own_line(const Use &u)
    {
        // (the vocoder's SOURCE BALANCE: right under its slider, mirrored by SPECTRAL BALANCE - not on the name
        // line of the A/R knob beside it)
        return (on_off(u) && !named_above(u)) || u.param.find("/Dest Assign Target") != std::string::npos ||
               u.param == "Vocoder/Balance";
    }
    // K4: an on/off key (SYNC, MONO, ENV MODE, the effects' switches, HOLD): the original's round lights
    static bool on_off(const Use &u) { return led(u) || u.param == "Arpeggiator/HoldEnable"; }
    bool row_key(const Use &u) const
    {
        if (u.attr != "NormalBack" || u.page.empty() || named_above(u) || u.holder.rfind("DSP_", 0) == 0)
            return false;
        const std::string &bg = u.e->get("NormalBack");
        if (u.type == "Menu" || u.type == "HierarchicMenu")
            return layout_.tiles.count(bg) > 0 && u.w > 20;
        // (the Filter page's ANALOG MODE is one of them since round 6k, right of KEY FLW)
        return on_off(u) || u.param == "Chorus/Speed";
    }
    // the card of its page a control stands in, whatever background holds it (-1: none)
    static int card_in(const Use &u)
    {
        auto pc = page_cards().find(u.page);
        if (pc != page_cards().end())
            for (size_t i = 0; i < pc->second.size(); i++) {
                const Card &c = pc->second[i];
                if (c.w > 0 && !c.sub && *c.title != '#' && u.x + u.w / 2.0 >= c.x && u.x + u.w / 2.0 < c.x + c.w &&
                    u.y >= c.y && u.y < c.y + c.h)
                    return (int)i;
            }
        return -1;
    }
    // the sub panel of its page's cards it stands in (-1: none): a panel's contents are no row with what is outside
    static int sub_in(const Use &u)
    {
        auto pc = page_cards().find(u.page);
        if (pc != page_cards().end())
            for (size_t i = 0; i < pc->second.size(); i++) {
                const Card &c = pc->second[i];
                if (c.sub && u.x >= c.x && u.y >= c.y && u.x + u.w <= c.x + c.w && u.y + u.h <= c.y + c.h)
                    return (int)i;
            }
        return -1;
    }
    // a knob and a menu or key of one card, on screen together, whose heights overlap by half of the lower one
    bool mixed_row(const Use &a, const Use &b) const
    {
        if (!((row_key(a) && row_knob(b)) || (row_knob(a) && row_key(b))) || a.page != b.page)
            return false;
        const int over = std::min(a.y + a.h, b.y + b.h) - std::max(a.y, b.y);
        return 2 * over >= std::min(a.h, b.h) && together(a.chain, b.chain) && card_in(a) == card_in(b) &&
               sub_in(a) == sub_in(b);
    }
    // Where a control's name starts below it, by its kind (rule 0), and how far above it a name ends
    double name_line(const Use &u) const
    {
        if (is_knob(u)) {
            const std::string &bg = u.e->get("NormalBack");
            // (the vocoder's A/R stands between its two knobs, in the middle of the rows nothing is drawn in:
            // 3 px further down than a name under a knob, user 2026-12-13)
            return std::max<double>(u.y + u.h, std::round(u.y + u.h - knob_inset(u.h, is_wheel(u.type, bg)) + NAME_GAP)) +
                   (u.param == "Vocoder/Attack" ? 3 : 0);
        }
        return u.y + u.h + (on_off(u) ? NAME_GAP : label_gap(u));
    }
    // (a knob's value arc and a wheel's rim begin 1 px inside the element's top)
    static double gap_above(const Use &u) { return on_off(u) ? NAME_GAP : is_knob(u) ? NAME_GAP - 1 : label_gap(u); }
    // The name line of the row a control stands in: its own, that of the knobs, menus and keys it shares a mixed
    // row with, and on the Easy page FIELD_GAP under a soft knob's parameter field.
    double row_line(const Use &u) const
    {
        double line = name_line(u);
        if (own_line(u))
            return line;
        for (const Use &o : uses_)
            if (o.attr == "NormalBack" && mixed_row(u, o) && !own_line(o))
                line = std::max(line, name_line(o));
        if (u.param.rfind("Softknobs/Softknob ", 0) == 0)
            for (const Use &o : uses_)
                if (o.type == "TextSlider" && o.page == u.page && o.y >= u.y + u.h / 2 && // (under the knob's body)
                    o.param == "Soft Knobs/Name " + u.param.substr(19))
                    line = std::max<double>(line, o.y + o.h + FIELD_PAD + FIELD_GAP);
        return line;
    }

#ifndef VTI_SKIN_VECTOR // check_page, check_groups, check_layout: vtirender only
    // The faults of a page's rows and key groups (vtirender's live check, round 6).
    void check_page(const std::string &page) const
    {
        // R1: a menu or key off its row's middle line (until round 6 they ended where the knobs ended)
        for (const Use &k : uses_)
            if (k.page == page && row_key(k))
                for (const Use &o : uses_) {
                    // (round 6k: an on/off key too - 6j had it 9 px lower, for its name on the row's line; its
                    // name stands NAME_GAP under the key instead, off the row's name line: own_line)
                    if (mixed_row(k, o) && std::abs(k.y + k.h / 2.0 - (o.y + o.h / 2.0)) > 0.5) {
                        char f[300];
                        snprintf(f, sizeof f, "%s: the %s %s at %d,%d stands %.1f px off the middle line of the knob %s",
                                 page.c_str(), k.type.c_str(), k.param.c_str(), k.x, k.y,
                                 k.y + k.h / 2.0 - (o.y + o.h / 2.0), o.param.c_str());
                        g_layout_sink(f);
                        break;
                    }
                }
        // FX 2 (user 2026-12-13): in DELAY and REVERB the knobs of the card and those in its inner card (LFO, FILTER,
        // PREDELAY) stand on one middle line, their names on one line, the predelay's clock menu on the knobs' line
        if (page == "BG_Page_FX_2.png")
            for (const Card &c : page_cards().at(page)) {
                if (c.sub || (std::string(c.title) != "Delay" && std::string(c.title) != "Reverb"))
                    continue;
                auto in = [&](const Use &u) {
                    return u.page == page && u.attr == "NormalBack" && u.y + u.h / 2 >= c.y && u.y + u.h / 2 < c.y + c.h;
                };
                std::string knobs, names;
                double k0 = -1, k1 = -1, n0 = -1, n1 = -1;
                for (const Use &u : uses_)
                    if (in(u) && ((is_knob(u) && u.h < 60) || u.param == "Reverb/Clock")) {
                        const double m = u.y + u.h / 2.0;
                        k0 = k0 < 0 ? m : std::min(k0, m), k1 = std::max(k1, m);
                        knobs += " " + u.param + " " + std::to_string(m).substr(0, 5);
                    }
                for (const Drawn &d : drawn_)
                    if (in(*d.u) && is_knob(*d.u) && d.u->h < 60) {
                        n0 = n0 < 0 ? d.last : std::min(n0, d.last), n1 = std::max(n1, d.last);
                        names += " " + d.s + " " + std::to_string(d.last).substr(0, 5);
                    }
                // (user 2026-12-13: REVERB looked low - its inner card stood in the middle and the centring check
                // counted it, the wheel, menus and knobs beside it stood 7 px lower: what stands beside the inner
                // card is in the middle of the card's height on its own)
                double top = 1e9, bottom = 0;
                auto beside = [&](double x, double y, double w, double h) {
                    for (const Card &p : page_cards().at(page))
                        if (p.sub && p.w > 0 && x + w / 2 >= p.x && x + w / 2 < p.x + p.w && y + h / 2 >= p.y && y + h / 2 < p.y + p.h)
                            return;
                    if (y >= c.y + HEADER_TOP + 9)
                        top = std::min(top, y), bottom = std::max(bottom, y + h);
                };
                for (const Use &u : uses_)
                    if (in(u) && !u.param.empty() && u.w > 0 && u.w < c.w / 2)
                        beside(u.x, u.y, u.w, u.h);
                for (const Drawn &d : drawn_)
                    if (in(*d.u))
                        beside(d.r.x, d.r.y, d.r.w, d.r.h);
                if (std::abs((top - c.y) - (c.y + c.h - bottom)) > 2)
                    g_layout_sink(page + ": beside its inner card " + c.title + " has " + std::to_string((int)(top - c.y)) +
                                  " px above its content and " + std::to_string((int)(c.y + c.h - bottom)) + " below");
                if (k1 - k0 > 0.5)
                    g_layout_sink(page + ": the knobs of " + c.title + " are not on one middle line:" + knobs);
                if (n1 - n0 > 0.5)
                    g_layout_sink(page + ": the knob names of " + c.title + " are not on one line:" + names);
            }
        // FX 2 VOCODER (user 2026-12-13): the two balance sliders mirror each other - source slider, SOURCE BALANCE,
        // SPECTRAL BALANCE, spectral slider: the lower name above its slider, both names as far from their sliders
        // and from the pair's middle
        if (page == "BG_Page_FX_2.png") {
            const Drawn *src = nullptr, *spec = nullptr;
            for (const Drawn &d : drawn_)
                if (d.u->page == page && d.u->param == "Vocoder/Balance")
                    src = &d;
                else if (d.u->page == page && d.u->param == "Vocoder/Spectral Balance")
                    spec = &d;
            if (src && spec) {
                const double mid = (src->u->y + spec->u->y + spec->u->h) / 2.0;
                char f[300];
                snprintf(f, sizeof f, "%s: the vocoder's balance sliders at %d and %d, their names %.1f..%.1f and %.1f..%.1f (middle %.1f)",
                         page.c_str(), src->u->y, spec->u->y, src->r.y, src->r.y + src->r.h, spec->r.y, spec->r.y + spec->r.h, mid);
                if (spec->where != 1 || src->where != 0)
                    g_layout_sink(std::string(f) + ": SPECTRAL BALANCE stands above its slider, SOURCE BALANCE under its own");
                else if (std::abs((src->r.y - (src->u->y + src->u->h)) - (spec->u->y - (spec->r.y + spec->r.h))) > 1 ||
                         std::abs((mid - (src->r.y + src->r.h)) - (spec->r.y - mid)) > 1)
                    g_layout_sink(std::string(f) + ": the two do not mirror each other");
                // the group stands on the middle of the A/R knob pair beside it (user, same day: it looked off the
                // card's middle)
                const Use *at = nullptr, *re = nullptr;
                for (const Use &u : uses_)
                    if (u.page == page && u.attr == "NormalBack" && (u.param == "Vocoder/Attack" || u.param == "Vocoder/Release"))
                        (u.param == "Vocoder/Attack" ? at : re) = &u;
                if (at && re)
                    if (const double knobs = (at->y + re->y + re->h) / 2.0; std::abs(mid - knobs) > 1)
                        g_layout_sink(std::string(f) + ": the A/R knobs' middle is at " + std::to_string(knobs));
            }
        }
        // FX 2 VOCODER (user 2026-12-13, like the original): A/R stands between its two knobs - attack above,
        // release below - as far from the one's visible edge as from the other's
        if (page == "BG_Page_FX_2.png")
            for (const Drawn &d : drawn_)
                for (const Use &r : uses_)
                    if (d.u->page == page && d.u->param == "Vocoder/Attack" && r.page == page && r.attr == "NormalBack" &&
                        r.param == "Vocoder/Release") {
                        // (the rows nothing is drawn in: from under the upper knob's body to the capitals' top, from
                        // their foot to the lower knob's body, which begins knob_inset inside its element like the
                        // upper one ends - user, same day: the name stood 7 rows under the one and 12 above the other)
                        const double inset = std::floor(knob_inset(r.h, false));
                        // (a name's box begins one row above its capitals)
                        const double up = d.r.y + 1 - (d.u->y + d.u->h - inset + 1), down = r.y + inset - (d.r.y + d.r.h);
                        char f[300];
                        snprintf(f, sizeof f, "%s: A/R %.1f..%.1f, its knobs at %d and %d (%d high): %.1f px under the upper one, %.1f above the lower",
                                 page.c_str(), d.r.y, d.r.y + d.r.h, d.u->y, r.y, r.h, up, down);
                        if (d.where != 0 || up < LABEL_GAP || std::abs(up - down) > 0.5)
                            g_layout_sink(f);
                    }
        // Common (user 2026-12-13): OUTPUT's and CATEGORY's menus and slider use the card's width, as far from its
        // right edge as from its left; a SOFT KNOB card reads DESTINATION n, its menu, the name's menu, NAME n (the
        // lower name under its menu, as the original has it); the content of these five cards in the middle of the
        // card's height
        // (the slider's two ends, MAIN OUT and SECOND OUT: as far under its thumb as the page's names from their
        // controls - user, same day: they stood 3 px under it)
        if (page == "BG_Page_Common.png")
            for (const Card &c : page_cards().at(page))
                for (const Use &u : uses_)
                    if (c.w == 0 && u.page == page && u.attr == "NormalBack" && u.param == "Surround/Balance")
                        if (const double gap = c.y - (u.y + u.h / 2.0 + 6); std::abs(gap - COMMON_LABEL_GAP) > 1)
                            g_layout_sink(page + ": " + upper(c.title) + " stands " + std::to_string((int)std::round(gap)) +
                                          " px under the slider's thumb, not " + std::to_string((int)COMMON_LABEL_GAP));
        if (page == "BG_Page_Common.png")
            for (const Drawn &d : drawn_)
                // (a menu beside a higher field has its name on the row's line: the field's 2 px more)
                if (const double gap = d.where == 1 ? d.u->y - (d.r.y + d.r.h) : d.r.y - (d.u->y + d.u->h);
                    d.u->page == page && d.where != 2 && (gap < COMMON_LABEL_GAP - 1 || gap > COMMON_LABEL_GAP + 2))
                    g_layout_sink(page + ": " + d.s + " stands " + std::to_string((int)std::round(gap)) +
                                  " px from its control, the page's names stand " + std::to_string((int)COMMON_LABEL_GAP));
        if (page == "BG_Page_Common.png")
            for (const Card &c : page_cards().at(page)) {
                const std::string t = c.title;
                if (c.w <= 0 || (t != "Output" && t != "Category" && t.rfind("Soft knob", 0) != 0))
                    continue;
                double x0 = 1e9, x1 = 0, y0 = 1e9, y1 = 0;
                auto in = [&](const Use &u) {
                    return u.page == page && u.x + u.w / 2 >= c.x && u.x + u.w / 2 < c.x + c.w && u.y + u.h / 2 >= c.y &&
                           u.y + u.h / 2 < c.y + c.h;
                };
                for (const Use &u : uses_)
                    if (in(u) && u.attr == "NormalBack" && u.w > 0 && u.w < c.w && u.h < c.h / 2)
                        x0 = std::min<double>(x0, u.x), x1 = std::max<double>(x1, u.x + u.w), y0 = std::min<double>(y0, u.y),
                        y1 = std::max<double>(y1, u.y + u.h);
                for (const Drawn &d : drawn_)
                    if (in(*d.u)) {
                        y0 = std::min(y0, d.r.y), y1 = std::max(y1, d.r.y + d.r.h);
                        const bool lower = d.u->param.rfind("Soft Knobs/Name ", 0) == 0;
                        if (t.rfind("Soft knob", 0) == 0 && (d.where != (lower ? 0 : 1) ||
                                                              (lower && std::abs(d.r.y - (d.u->y + d.u->h) - COMMON_LABEL_GAP) > 1)))
                            g_layout_sink(page + ": " + d.s + (lower ? " stands COMMON_LABEL_GAP under its menu" : " stands above its menu"));
                    }
                char f[300];
                snprintf(f, sizeof f, "%s: the card %s has its controls from %.0f to %.0f px of its %d px width, its content from %.0f to %.0f of its %d px height",
                         page.c_str(), c.title, x0 - c.x, x1 - c.x, c.w, y0 - c.y, y1 - c.y, c.h);
                if (t.rfind("Soft knob", 0) != 0 && std::abs((x0 - c.x) - (c.x + c.w - x1)) > 1)
                    g_layout_sink(std::string(f) + ": not as far from the right edge as from the left");
                // (a SOFT KNOB card's four stand 7 px under the middle: DESTINATION n looked pressed against the
                // title, user 2026-12-13)
                else if (const double low = ((y0 - c.y) - (c.y + c.h - y1)) / 2; t.rfind("Soft knob", 0) == 0) {
                    if (low < 6 || low > 8)
                        g_layout_sink(std::string(f) + ": not 6 to 8 px under the middle of the card's height");
                } else if (std::abs(low) > 0.75)
                    g_layout_sink(std::string(f) + ": not in the middle of the card's height");
            }
        // A filter wheel's curve stands on its display's grid (user 2026-12-13): the flat level on the middle
        // horizontal line, the peak at full resonance on the upper one, the curve's end on the lower one
        // (modernlayout scope_curves gives the renderer the rows; the lines are drawn here, scope_row); so the
        // type's word above the upper line and the value below the lower one stay clear of it
        if (page == "BG_Page_Easy.png" || page == "BG_Page_Filter.png")
            for (const Use &w : uses_)
                for (const Use &e : uses_) {
                    if (w.page != page || e.page != page || w.type != "MaskedKnob" || w.attr != "NormalBack" ||
                        e.type.find("4Response") == std::string::npos || e.param != w.param || w.w < 100)
                        continue;
                    const double cy = w.y + w.h / 2.0, r = w.w / 2.0 - 10;
                    const int up = scope_row(cy, r, -1), mid = scope_row(cy, r, 0), low = scope_row(cy, r, 1);
                    const std::string &top = e.e->get("CurveTop"), &base = e.e->get("CurveBase");
                    const int off = e.type == "BP4Response" ? 0 : 1; // (the renderer draws that one half a pixel lower)
                    char m[300];
                    snprintf(m, sizeof m, "%s: %s of %s: the grid's lines in rows %d, %d and %d, the curve's peak, level and end in %d, %d and %d",
                             page.c_str(), e.type.c_str(), e.param.c_str(), up, mid, low, top.empty() ? -1 : e.y + atoi(top.c_str()) - off,
                             base.empty() ? -1 : e.y + atoi(base.c_str()) - off, e.y + e.h - 1 - off);
                    bool bad = top.empty() || base.empty() || e.y + atoi(top.c_str()) - off != up || e.y + atoi(base.c_str()) - off != mid ||
                               e.y + e.h - 1 - off != low;
                    for (const Use &t : uses_)
                        if (t.page == page && t.x >= w.x && t.x + t.w <= w.x + w.w && t.y >= w.y && t.y + t.h <= w.y + w.h &&
                            ((t.type == "TextSlider" && t.param == w.param && t.y <= low) ||
                             (t.type == "VerticalKnob" && t.attr == "NormalBack" && t.y + t.h > up)))
                            bad = true, snprintf(m + strlen(m), sizeof m - strlen(m), "; %s at %d..%d in its way", t.type.c_str(), t.y, t.y + t.h);
                    if (bad)
                        g_layout_sink(m);
                }
        // The Easy page's names in the size of every other page's (user 2026-12-13: they were larger than the Osc
        // page's): a line's capitals are as high as SIZE_TEXT's
        if (page == "BG_Page_Easy.png")
            for (const Drawn &d : drawn_)
                if (d.u->page == page && d.first == d.last && d.r.h != std::ceil(SIZE_TEXT * 0.73))
                    g_layout_sink(page + ": the name " + d.s + " has capitals " + std::to_string((int)d.r.h) +
                                  " px high, the other pages' names " + std::to_string((int)std::ceil(SIZE_TEXT * 0.73)));
        // A filter wheel names its type as an oscillator's wheel names its kind (same day: "Low Pass" in the value
        // text's style, CLASSIC as a name): the same word style (value_display), as far under the wheel's top
        if (page == "BG_Page_Filter.png") {
            const Use *ow = nullptr, *ov = nullptr;
            for (const Use &u : uses_)
                if (u.page == "BG_Page_Osc.png" && u.attr == "NormalBack") {
                    if (u.type == "MaskedKnob" && u.param == "Oscillator 1/Shape")
                        ow = &u;
                    else if (u.e->get("NormalBack") == "DSP_BG_Osc_View_Classic.png" && !ov)
                        ov = &u;
                }
            for (const Use &m : uses_)
                for (const Use &w : uses_)
                    if (ow && ov && m.page == page && w.page == page && m.type == "VerticalKnob" && w.type == "MaskedKnob" &&
                        m.attr == "NormalBack" && w.attr == "NormalBack" && m.param.rfind("Filter ", 0) == 0 &&
                        m.param.size() == 13 && w.param == m.param.substr(0, 9) + "Cutoff") {
                        const double mine = m.y + WORD_BASE(m.h) - w.y, theirs = ov->y + OSC_VIEW_TITLE - ow->y;
                        if (std::abs(mine - theirs) > 1 || WORD_SIZE != SIZE_TEXT)
                            g_layout_sink(page + ": " + m.param + "'s word stands " + std::to_string(mine) +
                                          " px under its wheel's top, an oscillator's " + std::to_string(theirs) +
                                          "; its size " + std::to_string(WORD_SIZE));
                    }
        }
        // The Easy page's filter wheel shows the Filter page's display at its own size (user 2026-12-13: the two
        // looked different): what stands in the wheel - response, type, value - has the same place and size there,
        // times the wheels' ratio. (Face, crosshair and curve are one drawing for both.)
        if (page == "BG_Page_Easy.png") {
            auto find = [&](const std::string &pg, const std::string &type, const std::string &param) -> const Use * {
                for (const Use &u : uses_)
                    if (u.page == pg && u.type == type && u.param == param && (u.attr == "NormalBack" || u.attr == "ControlFont" || u.attr.empty()))
                        return &u;
                return nullptr;
            };
            const std::string F = "BG_Page_Filter.png", cut = "Filter 1/Cutoff";
            const Use *we = find(page, "MaskedKnob", cut), *wf = find(F, "MaskedKnob", cut);
            for (const auto &[type, param] : std::vector<std::pair<std::string, std::string>>{
                     {"LP4Response", cut}, {"HP4Response", cut}, {"BP4Response", cut}, {"BS4Response", cut},
                     {"VerticalKnob", "Filter 1/Mode"}, {"TextSlider", cut}}) {
                const Use *e = find(page, type, param), *f = find(F, type, param);
                if (!we || !wf || !e || !f) {
                    g_layout_sink(page + ": no " + type + " to compare with the Filter page's");
                    continue;
                }
                const double k = (double)we->w / wf->w;
                const double dy = (e->y + e->h / 2.0 - we->y) - (f->y + f->h / 2.0 - wf->y) * k;
                const double dx = (e->x + e->w / 2.0 - we->x) - (f->x + f->w / 2.0 - wf->x) * k;
                const bool graph = type.find("Response") != std::string::npos;
                char m[300];
                snprintf(m, sizeof m, "%s: the filter wheel's %s is %dx%d, %.1f, %.1f px off the Filter page's place (%dx%d there, times %.2f)",
                         page.c_str(), type.c_str(), e->w, e->h, dx, dy, f->w, f->h, k);
                // (a response's height and with it its middle follow the display's grid: the check above this one)
                if (std::abs(dx) > 1 || (!graph && (std::abs(dy) > 1 || std::abs(e->h - f->h * k) > 1)) ||
                    (graph && std::abs(e->w - f->w * k) > 1))
                    g_layout_sink(m);
            }
        }
        // OSCILLATOR 3's mode menu begins where UNISON's below it begins (user 2026-12-13, an exception to "each
        // card on its own" for this pair: it began 6 px further right)
        if (page == "BG_Page_Osc.png")
            for (const Use &a : uses_)
                for (const Use &b : uses_)
                    if (a.page == page && b.page == page && a.attr == "NormalBack" && b.attr == a.attr && a.type == "Menu" &&
                        b.type == "Menu" && a.param == "Oscillator 3/Mode" && b.param == "Unison/Mode" && a.x != b.x)
                        g_layout_sink(page + ": OSCILLATOR 3's mode menu begins at " + std::to_string(a.x) + ", UNISON's at " +
                                      std::to_string(b.x));
        // OSCILLATOR COMMON's first row (user 2026-12-13: the sync key and the envelope knob stood at the card's
        // far left and far right): their middles at one and two thirds of the card's width
        if (page == "BG_Page_Osc.png")
            for (const Use &u : uses_)
                if (u.page == page && u.attr == "NormalBack" && card_of(u) >= 0 &&
                    (u.param == "Oscillator 1/Sync" || u.param.find("/FilterEnv > Pitch") != std::string::npos)) {
                    const Card &c = page_cards().at(page)[(size_t)card_of(u)];
                    const double want = c.x + c.w * (u.type == "Button" ? 1 : 2) / 3.0;
                    if (std::abs(u.x + u.w / 2.0 - want) > 1)
                        g_layout_sink(page + ": " + u.param + " has its middle at " + std::to_string(u.x + u.w / 2.0) +
                                      ", a third of its card is at " + std::to_string(want));
                }
        // the big ring of OSC 1 / FILTER 1 and of OSC 2 / FILTER 2 in one place and size (user 2026-12-13: going
        // from one page to the other the ring must not jump; it stood 27 px lower on the Osc page, 2 px further left
        // on its right side)
        if (page == "BG_Page_Osc.png")
            for (const Use &a : uses_)
                for (const Use &b : uses_)
                    if (a.page == page && b.page == "BG_Page_Filter.png" && a.attr == "NormalBack" && b.attr == a.attr &&
                        a.type == "MaskedKnob" && b.type == a.type && a.w >= 100 && b.w >= 100 && card_of(a) == card_of(b) &&
                        (a.x != b.x || a.y != b.y || a.w != b.w || a.h != b.h)) {
                        char f[300];
                        snprintf(f, sizeof f, "%s: the ring %s at %d,%d %dx%d, the Filter page's %s at %d,%d %dx%d", page.c_str(),
                                 a.param.c_str(), a.x, a.y, a.w, a.h, b.param.c_str(), b.x, b.y, b.w, b.h);
                        g_layout_sink(f);
                    }
        // LFO page (user 2026-12-13): LFO 1's and LFO 2's rate wheels are one size (LFO 3's is the one that fits its
        // lower card: check_layout); a chevron like the Easy page's stands between each LFO's card and its
        // modulation card, at the middle of their height, in a gap as wide as the Easy page's; FADE IN stands in an
        // inner card of its own, as the original has it
        if (page == "BG_Page_LFO.png") {
            const Use *w1 = nullptr, *w2 = nullptr, *fade = nullptr;
            for (const Use &u : uses_)
                if (u.page == page && u.attr == "NormalBack") {
                    if (u.type == "MaskedKnob" && u.param == "LFO 1/Rate")
                        w1 = &u;
                    if (u.type == "MaskedKnob" && u.param == "LFO 2/Rate")
                        w2 = &u;
                    if (u.param == "LFO 3/Fade In")
                        fade = &u;
                }
            if (w1 && w2 && (w1->w != w2->w || w1->h != w2->h))
                g_layout_sink(page + ": the wheel of LFO 1 is " + std::to_string(w1->w) + " px, LFO 2's " + std::to_string(w2->w));
            const auto &cards = page_cards().at(page);
            for (size_t i = 0; i + 1 < cards.size(); i++) {
                const Card &a = cards[i], &b = cards[i + 1];
                if (a.sub || b.sub || a.w == 0 || b.w == 0 || a.y != b.y || std::string(b.title).find("modulation") == std::string::npos)
                    continue;
                bool chevron = false;
                for (const Line &l : page_lines().at(page))
                    chevron = chevron || (l.pts.size() == 3 && !l.arrow && l.pts[0].first > a.x + a.w && l.pts[1].first < b.x &&
                                          std::abs(l.pts[1].second - (a.y + a.h / 2.0)) <= 1);
                if (!chevron)
                    g_layout_sink(page + ": no chevron between " + a.title + " and " + b.title);
                if (b.x - a.x - a.w != 16) // (user: the chevron needs the room it has on the Easy page)
                    g_layout_sink(page + ": " + std::to_string(b.x - a.x - a.w) + " px between " + a.title + " and " + b.title +
                                  ", the Easy page's chevrons have 16");
            }
            bool inner = false;
            for (const Card &c : cards)
                inner = inner || (fade && c.sub && c.w > 0 && fade->x >= c.x && fade->y >= c.y && fade->x + fade->w <= c.x + c.w &&
                                  fade->y + fade->h <= c.y + c.h);
            if (fade && !inner)
                g_layout_sink(page + ": FADE IN stands in no inner card");
        }
        // a Matrix slot: the source menu on top of the three destination menus, as wide as they, one pitch from row to
        // row, and the tree line begins at the source's row (user 2026-12-13: the source stood in the header line,
        // wider than the destinations, the line began under the title)
        if (page == "BG_Page_Matrix.png")
            for (int slot = 1; slot <= 6; slot++) {
                const Use *m[4] = {};
                for (const Use &u : uses_)
                    if (u.page == page && u.attr == "NormalBack" && u.type == "Menu")
                        for (int i = 0; i < 4; i++)
                            if (u.param == "Assign Slot " + std::to_string(slot) + (i ? "/Destination " + std::to_string(i) : "/Source"))
                                m[i] = &u;
                if (!m[0] || !m[1] || !m[2] || !m[3])
                    continue;
                bool line = false; // one that begins beside the source menu, inside its card
                const Card &c = page_cards().at(page)[(size_t)card_of(*m[0])];
                for (const Line &l : page_lines().at(page))
                    line = line || (l.pts[0].second >= m[0]->y && l.pts[0].second < m[0]->y + m[0]->h &&
                                    l.pts[0].first >= c.x && l.pts[0].first < m[0]->x);
                const int pitch = m[1]->y - m[0]->y;
                if (m[0]->x != m[1]->x || m[0]->w != m[1]->w || pitch <= 0 || m[2]->y - m[1]->y != pitch ||
                    m[3]->y - m[2]->y != pitch || !line)
                    g_layout_sink(page + ": slot " + std::to_string(slot) + ": the source menu at " + std::to_string(m[0]->x) +
                                  "," + std::to_string(m[0]->y) + " " + std::to_string(m[0]->w) + " px wide, the first " +
                                  "destination at " + std::to_string(m[1]->x) + "," + std::to_string(m[1]->y) + " " +
                                  std::to_string(m[1]->w) + " px wide, " + (line ? "a" : "no") +
                                  " tree line from the source's row");
            }
        // KEY FLW off the middle like the original's: FILTER 1's left of its card's middle, FILTER 2's as far right
        // of its card's; ANALOG MODE an on/off key (K4) right of FILTER 1's, on its middle line (user 2026-12-13:
        // both stood in the middle under the ring, ANALOG MODE a word key beside it)
        if (page == "BG_Page_Filter.png") {
            const Use *k1 = nullptr, *k2 = nullptr;
            for (const Use &u : uses_)
                if (u.page == page && u.attr == "NormalBack" && u.type == "Knob" && card_of(u) >= 0) {
                    if (u.param == "Filter 1/Keyfollow")
                        k1 = &u;
                    if (u.param == "Filter 2/Keyfollow")
                        k2 = &u;
                }
            if (k1 && k2) {
                const Card &c1 = page_cards().at(page)[(size_t)card_of(*k1)], &c2 = page_cards().at(page)[(size_t)card_of(*k2)];
                const int left = k1->x - c1.x, right = c2.x + c2.w - (k2->x + k2->w);
                if (left != right || k1->y - c1.y != k2->y - c2.y || k1->x + k1->w / 2.0 >= c1.x + c1.w / 2.0 - 20)
                    g_layout_sink(page + ": KEY FLW stands " + std::to_string(left) + " px from FILTER 1's left edge and " +
                                  std::to_string(right) + " px from FILTER 2's right edge: not mirrored, left and right " +
                                  "of the cards' middles");
                for (const Use &u : uses_)
                    if (u.page == page && u.attr == "NormalBack" && u.type == "RadioButton" && u.param == "Filter 1/Mode" &&
                        u.y > k1->y - 40 && // (not the mode keys in the header)
                        (!on_off(u) || u.w != 17 || u.h != 13 || u.x < k1->x + k1->w ||
                         u.y + u.h / 2.0 != k1->y + k1->h / 2.0))
                        g_layout_sink(page + ": ANALOG MODE at " + std::to_string(u.x) + "," + std::to_string(u.y) + " " +
                                      std::to_string(u.w) + "x" + std::to_string(u.h) +
                                      " is no on/off key right of KEY FLW on its middle line");
            }
        }
        // both envelope displays of the Filter page end as far from their card's right edge (user 2026-12-13: the
        // amplifier envelope's ended 44 px before it, the filter envelopes' 7)
        if (page == "BG_Page_Filter.png") {
            int pad = -1;
            for (const Use &u : uses_)
                if (u.page == page && u.attr == "NormalBack" && u.type == "ADSTREnvelope" && card_of(u) >= 0) {
                    const Card &c = page_cards().at(u.holder)[(size_t)card_of(u)];
                    const int p = c.x + c.w - (u.x + u.w);
                    if (pad >= 0 && p != pad)
                        g_layout_sink(page + ": the display " + u.param + " ends " + std::to_string(p) +
                                      " px before its card's right edge, another " + std::to_string(pad));
                    pad = pad < 0 ? p : pad;
                }
        }
        // every card's header line alike (round 6k): the title HEADER_Y under its card's top and HEADER_H high,
        // a menu beside it with its top edge on the top of the title's capitals, a key in the header's middle (bug: OSC 1/2 and FILTER 1/2 had the title 17 px
        // lower than the card beside them, for a 23 px menu or the keys on its line)
        for (const Use &u : uses_) {
            const int ci = u.page == page && u.attr == "NormalBack" && u.w > 0 && u.h > 0 ? card_of(u) : -1;
            if (ci < 0)
                continue;
            const Card &c = page_cards().at(u.holder)[(size_t)ci];
            const bool title = !u.e->get("Title").empty();
            char f[300] = "";
            if (title && (u.y - c.y != HEADER_Y || u.h != HEADER_H))
                snprintf(f, sizeof f, "%s: the title %s stands %d px under its card's top and is %d px high", page.c_str(),
                         c.title, u.y - c.y, u.h);
            else if (title || !*c.title || u.param.empty() || is_knob(u) || u.y >= c.y + HEADER_TOP + 9)
                continue; // (no menu or key beginning above the title's baseline: none on the title's line)
            else if (u.type.find("Menu") != std::string::npos && u.param.rfind("Oscillator ", 0) != 0)
                continue; // (the user's rule is for OSC 1/2's model menus; the Matrix and FX 1 menus stay as they were)
            else if (u.type.find("Menu") != std::string::npos ? u.y != c.y + HEADER_TOP
                                                              : u.y < c.y + HEADER_Y || u.y + u.h > c.y + HEADER_Y + HEADER_H ||
                                                                    std::abs(u.y + u.h / 2.0 - (c.y + HEADER_Y + HEADER_H / 2.0)) > 0.5)
                snprintf(f, sizeof f, "%s: the %s %s at %d,%d (%d px high) begins %d px under the top of the card %s: a menu "
                                      "begins at %d, a key stands in the middle of the header line",
                         page.c_str(), u.type.c_str(), u.param.c_str(), u.x, u.y, u.h, u.y - c.y, c.title, HEADER_TOP);
            if (*f)
                g_layout_sink(f);
        }
    }

    // R2 (user 2026-12-13, round 6): a group of related keys stands in a small titled panel of its own - the sub
    // oscillator's shape keys (their title SUB OSC was missing), the delay LFO's shape keys, the vocoder's mode
    // and bands together. Fails when one of them stands in no titled panel, or in one that also holds a knob.
    void check_groups(const std::string &holder, const std::vector<Panel> &panels) const
    {
        auto it = holders_.find(holder);
        if (it == holders_.end())
            return;
        auto inside = [](const Rect &p, const Use &u) {
            return p.x <= u.x && p.y <= u.y && u.x + u.w <= p.x + p.w && u.y + u.h <= p.y + p.h;
        };
        std::map<std::string, const Panel *> of; // parameter -> its panel
        for (const Use *u : it->second) {
            const bool keys = u->type == "RadioButton" && (u->param == "Suboscillator/Shape" || u->param == "Delay/LFO Shape");
            if (!keys && u->param != "Vocoder/Mode" && u->param != "Vocoder/Bands")
                continue;
            if (u->attr != "NormalBack" && u->attr != "ControlFont")
                continue;
            const Panel *best = nullptr; // the smallest panel around it
            for (const Panel &p : panels)
                if (inside(p, *u) && (!best || p.w * p.h < best->w * best->h))
                    best = &p;
            bool knob = false;
            for (const Use *o : it->second)
                knob = knob || (best && o->attr == "NormalBack" && o->type == "Knob" && inside(*best, *o) &&
                                together(o->chain, u->chain));
            if (!best || best->title.empty() || knob)
                g_layout_sink(holder + ": " + u->param + (!best ? " stands in no panel of its own"
                                                          : knob ? " shares its panel with a knob"
                                                                 : " stands in a panel without a title"));
            of[u->param] = best;
        }
        if (of.count("Vocoder/Mode") && of.count("Vocoder/Bands") && of["Vocoder/Mode"] != of["Vocoder/Bands"])
            g_layout_sink(holder + ": the vocoder's mode and bands stand in two panels");
    }

    // The faults of the names just placed (vtirender's live check, the user's review 2026-12-11): each keeps
    // LABEL_GAP from its own and every other control and LABEL_EDGE from its card's edge, stands wholly inside
    // or outside a sub panel, and the names of one row stand on one side of their controls, on one baseline.
    void check_layout(const std::string &holder, const std::vector<Panel> &panels) const
    {
        auto say = [&](const Drawn &d, const std::string &what) {
            std::string one = d.s;
            std::replace(one.begin(), one.end(), '\n', ' ');
            g_layout_sink(holder + ": " + one + " " + what);
        };
        auto grown = [](const Rect &r, double by) { return Rect{r.x - by, r.y - by, r.w + 2 * by, r.h + 2 * by}; };
        const double eps = 0.01;
        for (const Drawn &d : drawn_) {
            const Rect self{(double)d.u->x, (double)d.u->y, (double)d.u->w, (double)d.u->h};
            // its own control: the kind's gap on the side the name stands (rule 0)
            if (d.where == 0 ? d.r.y < name_line(*d.u) - eps
                             : d.where == 1 ? d.r.y + d.r.h > self.y - gap_above(*d.u) + eps : self.hits(grown(d.r, LABEL_GAP - eps)))
                say(d, "nearer than its kind's gap to its control");
            // other controls: LABEL_GAP beside and beyond it (towards its own row the row's name line rules)
            const Rect room{d.r.x - LABEL_GAP + eps, d.r.y - (d.where == 0 ? 0 : LABEL_GAP) + eps, d.r.w + 2 * LABEL_GAP - 2 * eps,
                            d.r.h + (d.where == 2 ? 2 : 1) * LABEL_GAP - 2 * eps};
            for (const Placed &c : controls_) {
                const bool holds = c.r.x <= self.x && c.r.y <= self.y && self.x + self.w <= c.r.x + c.r.w &&
                                   self.y + self.h <= c.r.y + c.r.h;
                if (!c.box && !holds && together(c.chain, d.u->chain) && c.hits(room))
                    say(d, "nearer than 4 px to the control at " + std::to_string((int)c.r.x) + "," +
                               std::to_string((int)c.r.y));
            }
            // A name stands LABEL_GAP under its control, or under the lowest control of its row: since round 6
            // (R1) a menu or key stands on its row's middle line, its name on the knobs' name line below it.
            // (Round 4 had them end where the knobs ended, the name right under each: the user's new decision.)
            double line = row_line(*d.u);
            for (const Drawn &o : drawn_)
                if (card_of(*d.u) == card_of(*o.u) && same_row(*d.u, *o.u) && together(d.u->chain, o.u->chain))
                    line = std::max(line, name_line(*o.u));
            if (const double far = d.r.y - line; d.where == 0 && std::abs(far) > eps)
                say(d, "is " + std::to_string((int)std::round(far)) + " px off its row's name line");
            // An LFO's MONO: its name right under its own key (user 2026-12-13, round 6d: on the knobs' name
            // line it stood far below the key, with ENV MODE's key between them)
            // (round 6g: an LFO's ASSIGN too, 4 px under its menu: under the amount knob it stood 14 px below it)
            if (own_line(*d.u) && (d.where != 0 || std::abs(d.r.y - name_line(*d.u)) > eps))
                say(d, "does not stand right under its own control");
            // (round 4: the original has ENV MODE above its key, MONO below its own)
            if (d.u->param.find("/Envelope Mode") != std::string::npos && d.where != 1)
                say(d, "stands below its key, the original's stands above");
            if (const int ci = card_of(*d.u); ci >= 0) {
                const Card &c = page_cards().at(d.u->holder)[(size_t)ci];
                if (d.r.x < c.x + LABEL_EDGE - eps || d.r.y < c.y + LABEL_EDGE - eps ||
                    d.r.x + d.r.w > c.x + c.w - LABEL_EDGE + eps || d.r.y + d.r.h > c.y + c.h - LABEL_EDGE + eps)
                    say(d, "nearer than 6 px to its card's edge");
            }
            for (const Rect &p : panels) {
                const Rect in = grown(p, -LABEL_GAP + eps);
                const bool inside = d.r.x >= in.x && d.r.y >= in.y && d.r.x + d.r.w <= in.x + in.w &&
                                    d.r.y + d.r.h <= in.y + in.h;
                if (!inside && d.r.hits(grown(p, LABEL_GAP - eps)))
                    say(d, "on the edge of a sub panel");
            }
            // (user 2026-12-11 round 3: VEL▸PW stood 8 px right of its knob, pushed there by its neighbour's name)
            // (4 px, one step aside, is tolerated: a name at its card's edge)
            if (const double off = d.r.x + d.r.w / 2 - centre_x(*d.u); d.where != 2 && std::abs(off) > 4 + eps)
                say(d, "is " + std::to_string((int)std::round(std::abs(off))) + " px off its control's centre");
            // two names above each other (SEMI TONE over VEL▸OSC1, user 2026-12-11 round 3: they read as one
            // text): NAME_ROOM further apart than a name's own lines
            for (const Drawn &o : drawn_) {
                if (&o == &d || d.where == 2 || o.where == 2 || o.r.y < d.r.y || !together(d.u->chain, o.u->chain) || d.r.x >= o.r.x + o.r.w ||
                    o.r.x >= d.r.x + d.r.w || card_of(*d.u) != card_of(*o.u))
                    continue;
                std::string other = o.s;
                std::replace(other.begin(), other.end(), '\n', ' ');
                if (o.first - d.last < std::round(SIZE_TEXT * LINE_HEIGHT) + NAME_ROOM - eps)
                    say(d, "and " + other + " below it: the two names stand like one text");
            }
            for (const Drawn &o : drawn_) {
                if (&o <= &d || d.where == 2 || o.where == 2 || card_of(*d.u) != card_of(*o.u) ||
                    !(same_row(*d.u, *o.u) || (mixed_row(*d.u, *o.u) && !own_line(*d.u) && !own_line(*o.u))) ||
                    !together(d.u->chain, o.u->chain))
                    continue;
                std::string other = o.s;
                std::replace(other.begin(), other.end(), '\n', ' ');
                if (d.where != o.where)
                    say(d, "and " + other + ": one row, one above and one below its control");
                else if (std::abs(d.where == 0 ? d.first - o.first : d.last - o.last) > 0.5)
                    say(d, "and " + other + ": one row, not on one baseline");
            }
        }
        // Easy (user 2026-12-13, round 6): a soft knob, its parameter's field right under it, then its name
        // FIELD_GAP under the field's box. Round 6j: "each card lives on its own" - the names of SOFT KNOBS and
        // EFFECTS share no line. Round 6k: the content of every card of the page (controls to names) stands in the
        // middle of the card's whole height, the header counted in (it stood in the middle of the room under the
        // title, which read as too low). The Osc and Filter pages too (a try): what stands on the page itself counts, not a
        // menu on the title's line and not the panels at a card's bottom (the classic box, FM); a card whose
        // content begins right under the header line has no room to go higher (Oscillator common, Noise, Punch).
        // (user, same day, the rule for all of them: in the middle of the card's whole height, but what stands
        // under the title keeps TITLE_GAP to it - a small card's content is pushed down to that, off the middle)
        if (holder == "BG_Page_Easy.png" || holder == "BG_Page_Osc.png" || holder == "BG_Page_Filter.png" ||
            holder == "BG_Page_LFO.png" || holder == "BG_Page_Matrix.png" || holder == "BG_Page_FX.png" ||
            holder == "BG_Page_FX_2.png") {
            std::map<int, std::pair<double, double>> span; // card -> content top, bottom
            std::map<int, double> under;                   // card -> the top of what stands under its title
            auto add = [&](int ci, double x, double y, double w, double h) {
                if (ci < 0)
                    return;
                const Card &c = page_cards().at(holder)[(size_t)ci];
                auto &sp = span.emplace(ci, std::make_pair(1e9, 0.0)).first->second;
                sp = {std::min(sp.first, y), std::max(sp.second, y + h)};
                for (const Rect &t : title_rects_) // (its title: drawn 8 px under the card's top, see the container)
                    // (a Matrix slot: nothing in the header line at all, as if all of it stood under the title)
                    if (t.y == c.y + 8 && t.x >= c.x && t.x < c.x + c.w &&
                        ((x < t.x + t.w && x + w > t.x) || holder == "BG_Page_Matrix.png"))
                        under[ci] = std::min(under.count(ci) ? under[ci] : 1e9, y);
            };
            std::set<int> ring; // OSC 1/2, FILTER 1/2: their big ring's place is fixed (check_page), no centring
            for (const Use *u : holders_.at(holder))
                if (holder != "BG_Page_Easy.png" && holder != "BG_Page_LFO.png" && u->type == "MaskedKnob" && u->w >= 100)
                    ring.insert(card_of(*u));
            for (const Use *u : holders_.at(holder)) // (the Filter card's ring has no name)
                if (!u->param.empty() && u->e->get("Title").empty() && u->w > 0 && u->h > 0 && card_of(*u) >= 0 &&
                    (is_knob(*u) || u->y >= page_cards().at(holder)[(size_t)card_of(*u)].y + HEADER_TOP + 9)) {
                    add(card_of(*u), u->x, u->y, u->w, u->h);
                }
            for (const Card &p : page_cards().at(holder)) // a panel in a card (FM, routing) is content of it
                if (p.sub && p.w > 0)
                    for (size_t i = 0; i < page_cards().at(holder).size(); i++) {
                        const Card &c = page_cards().at(holder)[i];
                        if (!c.sub && c.w > 0 && p.x >= c.x && p.x < c.x + c.w && p.y >= c.y && p.y < c.y + c.h)
                            add((int)i, p.x, p.y, p.w, p.h);
                    }
            for (const Drawn &d : drawn_) {
                const bool soft = d.u->param.rfind("Softknobs/Softknob ", 0) == 0;
                add(card_of(*d.u), d.r.x, d.r.y, d.r.w, d.r.h);
                // (user 2026-12-13: the reverb's MODE stands above its menu, TYPE under its own)
                if (d.u->param == "Reverb/Type" && holder == "BG_Page_FX_2.png" &&
                    (d.where != 1 || std::abs(d.u->y - (d.r.y + d.r.h) - LABEL_GAP) > 2))
                    say(d, "does not stand LABEL_GAP above its menu");
                if (!soft)
                    continue;
                const Use *fieldu = nullptr;
                for (const Use *o : holders_.at(holder))
                    if (o->type == "TextSlider" && o->param == "Soft Knobs/Name " + d.u->param.substr(19))
                        fieldu = o;
                // (round 6k: the field's box as far under the knob's visible edge as the name is under the box)
                const double up = fieldu ? fieldu->y - FIELD_PAD - (name_line(*d.u) - NAME_GAP) : 0,
                             down = fieldu ? d.r.y - (fieldu->y + fieldu->h + FIELD_PAD) : 0;
                if (!fieldu)
                    say(d, "has no parameter field");
                // the order knob, field, name (round 6k: with the field 1 px inside the knob's element the name
                // found no line under it and went above the knob)
                else if (d.where != 0 || fieldu->y - FIELD_PAD < name_line(*d.u) - NAME_GAP || down < 0)
                    say(d, "is not in the order knob, field, name");
                else if (std::abs(down - FIELD_GAP) > 0.5)
                    say(d, "does not stand FIELD_GAP under its parameter's field");
                else if (std::abs(up - down) > 1)
                    say(d, "has its field " + std::to_string((int)std::round(up)) + " px under the knob and " +
                               std::to_string((int)std::round(down)) + " px above the name");
            }
            // the distortion's FILTER panel (its container draws it) is content of its card; the type menu in the
            // header stands over it: the panel is under the menu what other content is under a title
            // EQ LOW (user 2026-12-13: GAIN looked larger and lower than FREQ): its two knobs one size on one middle
            // line, their names on one line, the pair in the middle of the card's width. (They were: the look
            // comes from the bipolar knob's picture, an arc around a smaller body. This guards the places.)
            if (holder == "BG_Page_FX.png") {
                const Use *menu = nullptr, *k[2] = {};
                int n = 0;
                for (const Use &u : uses_)
                    if (u.attr == "NormalBack" && u.type == "Menu" && u.param == "Patch Distortion/Type")
                        menu = &u;
                for (const Use &u : uses_)
                    if (menu && u.attr == "NormalBack" && u.e && u.page == holder &&
                        (u.e->get("NormalBack") == "BG_Page_FX_DistortionFilter.png" ||
                         u.e->get("NormalBack") == "BG_Page_FX_DistortionStomps.png")) {
                        const int ci = card_of(*menu);
                        add(ci, u.x + 4, u.y, u.w - 4, u.h);
                        if (ci >= 0)
                            under[ci] = page_cards().at(holder)[(size_t)ci].y + HEADER_TOP + 9 + u.y - (menu->y + menu->h);
                    }
                const auto &cards = page_cards().at(holder);
                // CHARACTERS and CHORUS (user 2026-12-13, an exception to "each card on its own"): one row, one
                // height - their knobs stand on one middle line
                // (FILTER BANK, the third card of this height, has its knobs as far under its top as the two)
                std::map<std::string, std::pair<double, double>> line; // card -> its knobs' highest and lowest middle
                for (const Use &u : uses_) // (the chorus' knobs stand in its type's container)
                    if (u.attr == "NormalBack" && u.page == holder && is_knob(u) && u.w > 0)
                        for (const Card &c : cards)
                            if (!c.sub && c.w > 0 && u.x + u.w / 2 >= c.x && u.x + u.w / 2 < c.x + c.w &&
                                u.y + u.h / 2 >= c.y && u.y + u.h / 2 < c.y + c.h) {
                                auto &l = line.emplace(c.title, std::make_pair(1e9, -1e9)).first->second;
                                l = {std::min(l.first, u.y + u.h / 2.0 - c.y), std::max(l.second, u.y + u.h / 2.0 - c.y)};
                            }
                for (const char *t : {"Characters", "Chorus", "Filter bank"})
                    if (!line.count(t) || line[t].second - line[t].first > 0.5 ||
                        std::abs(line[t].first - line["Chorus"].first) > 0.5)
                        g_layout_sink(holder + ": the knobs of " + t + " stand " +
                                      (line.count(t) ? std::to_string(line[t].first) + " to " + std::to_string(line[t].second) : "nowhere") +
                                      " px under the card's top, those of CHORUS " + std::to_string(line["Chorus"].first));
                for (const Use &u : uses_)
                    if (u.attr == "NormalBack" && n < 2 && u.x > PAGE_X0 && // (on this page: the Easy page has none)
                        (u.param == "EQ/Low Gain" || u.param == "EQ/Low Frequency"))
                        k[n++] = &u;
                if (n == 2) {
                    const Card &c = *std::find_if(cards.begin(), cards.end(), [](const Card &o) { return std::string(o.title) == "EQ low"; });
                    const double left = std::min(k[0]->x, k[1]->x) - c.x, right = c.x + c.w - std::max(k[0]->x + k[0]->w, k[1]->x + k[1]->w);
                    std::string at;
                    for (const Use *u : k)
                        at += " " + u->param + " " + std::to_string(u->x) + "," + std::to_string(u->y) + " " + std::to_string(u->w) + "x" + std::to_string(u->h);
                    if (k[0]->y + k[0]->h / 2.0 != k[1]->y + k[1]->h / 2.0 || k[0]->w != k[1]->w)
                        g_layout_sink(holder + ": EQ LOW's knobs are not one size on one middle line:" + at);
                    if (std::abs(left - right) > 1)
                        g_layout_sink(holder + ": EQ LOW's knobs stand " + std::to_string((int)left) + " px from the card's left edge and " +
                                      std::to_string((int)right) + " from its right:" + at);
                    for (const Drawn &a : drawn_)
                        for (const Drawn &b : drawn_)
                            if (a.u == k[0] && b.u == k[1] && std::abs(a.last - b.last) > 0.5)
                                g_layout_sink(holder + ": EQ LOW's names are not on one line");
                }
            }
            for (auto &[ci, sp] : span)
                if (ci >= 0 && !ring.count(ci)) {
                    const Card &c = page_cards().at(holder)[(size_t)ci];
                    const double above = sp.first - c.y, below = c.y + c.h - sp.second;
                    // how far what stands under the title is from it (the title's capitals end 9 px under their top)
                    const double gap = under.count(ci) ? under[ci] - (c.y + HEADER_TOP + 9) : 1e9;
                    const std::string is = holder + ": the card " + c.title + " has " + std::to_string((int)above) +
                                           " px above its content and " + std::to_string((int)below) + " below, " +
                                           (gap > 1e8 ? std::string("nothing") : std::to_string((int)gap) + " px") +
                                           " under its title";
                    if (gap < TITLE_GAP - 0.5)
                        g_layout_sink(is + ": less than TITLE_GAP");
                    else if (above < below - 1)
                        g_layout_sink(is + ": above the middle");
                    // (user 2026-12-13: FX 1's CHARACTERS and FILTER BANK looked odd right under their titles - they
                    // stand under the middle on purpose, CHARACTERS on CHORUS' knob line)
                    else if (holder == "BG_Page_FX.png" &&
                             (std::string(c.title) == "Characters" || std::string(c.title) == "Filter bank")) {
                        if (gap < 2 * TITLE_GAP)
                            g_layout_sink(is + ": this card's content stands further down");
                    } else if (above > below + 1 && gap > TITLE_GAP + 1) // (pushed down by its title: at TITLE_GAP)
                        g_layout_sink(is + ": under the middle with room above");
                    // (user 2026-12-13: LFO 3's wheel is as large as lets the wheel and the controls beside it
                    // stand in the card's middle - it was pushed down by its title, the controls beside it not)
                    else if (above > below + 1 && holder == "BG_Page_LFO.png" && std::string(c.title) == "LFO 3")
                        g_layout_sink(is + ": LFO 3 stands in the middle");
                }
        }
        check_groups(holder, panels);
        if (page_cards().count(holder))
            check_page(holder);
    }
#endif
    std::map<std::string, bool> menu_keys_; // menu bitmap -> every menu using it has up/down keys right of it

    // a sub panel: its ground and its title at the top left with the same room above and beside it (user
    // 2026-12-11: the titles sat too near the border); names keep clear of the title and of the panel's edge
    // (a title of two lines, "SUB\nOSC": the original prints it so above the sub oscillator's keys)
    // (plain: the title like a control's name - regular weight, in the middle of the panel's width)
    void sub_panel(cairo_t *cr, double x, double y, double w, double h, const std::string &title, Col ground = SUB,
                   bool plain = false)
    {
        fill_rrect(cr, x, y, w, h, 7, ground);
        panels_.push_back({{x, y, w, h}, title});
        if (plain) {
            label_line(cr, title, x + (w - label_line(cr, title, 0, 0, SIZE_TEXT, false)) / 2, y + SHAPE_TITLE_Y, SIZE_TEXT);
            return;
        }
        for (size_t at = 0, line = 0; at < title.size(); line++) {
            const size_t nl = std::min(title.find('\n', at), title.size());
            const double tw = panel_title(cr, title.substr(at, nl - at), x + 10, y + 17 + line * std::round(SIZE_TEXT * LINE_HEIGHT));
            if (g_layout_sink && 10 + tw + LABEL_EDGE > w)
                g_layout_sink("the panel title " + title.substr(at, nl - at) + " is wider than its panel");
            at = nl + 1;
        }
    }
    // a panel's title, its baseline's start at x, y; returns its width
    double panel_title(cairo_t *cr, const std::string &title, double x, double y)
    {
        const double tw = spaced_width(cr, title, SIZE_TEXT, TITLE_TRACK);
        spaced(cr, title, x + tw / 2, y, SIZE_TEXT, SECONDARY, TITLE_TRACK);
        titles_.push_back({x - 2, y - 10, tw + 4, 12});
        return tw;
    }

    static bool led(const Use &u)
    {
        return (u.type == "RadioButton" || u.type == "Button") &&
               u.e->get("NormalBack").find("LED") != std::string::npos;
    }

    // the label a control gets in its background ("" = none)
    std::string label_of(const Use &u) const
    {
        if (u.param == "Remote Templates/Selected Knob")
            return ""; // the panel drawing names its knobs
        if (const std::string *o = original_label(u.holder, u.param); o && (on_off(u) || labelled(u)))
            return *o;
        if (led(u) && u.param.find("Filter") == 0 && u.param.find("/Mode") != std::string::npos)
            return "ANALOG MODE";
        // the distortion's first parameter is one knob whose meaning follows the type: its container names it
        if (u.holder == "BG_Page_FX_DistortionDrive.png")
            return "DRIVE";
        if (u.holder == "BG_Page_FX_DistortionCutoff.png")
            return "CUTOFF";
        if (u.holder == "BG_Page_FX_FreqShifters_XFade.png" && u.param == "Filter Bank/Filter Type")
            return "FILTER TYPE"; // a crossfade through the three, as the original marks around the knob
        if (u.holder == "BG_Osc_HSaw_Sync.png") { // the same knobs modulate the sync instead of FM there
            if (u.param == "Velocity Response/FM Amount") // (three names in the panel's width: two lines each)
                return "VEL▸\nSYNC";
            if (u.param.find("CrossOscillatorSyncFrequency") != std::string::npos)
                return "SYNC\nAMT";
        }
        return on_off(u) || labelled(u) ? upper(short_label(u.param)) : "";
    }

    // knobs, sliders, menus and value fields (a text with up/down buttons) get a label
    bool labelled(const Use &u) const
    {
        // the part rows explain themselves, except the Snow's volume and pan sliders
        if (u.param.empty() || u.w < 20 || (u.x < PARTS_W && u.type != "HorizontalSlider"))
            return false;
        if (u.param.rfind("Browser", 0) == 0)
            return false;
        if (u.param == "Vocoder/Bands" && u.attr == "ControlFont") // a small value text, no field of its own
            return true;
        if (u.param == "Delay/Tape Delay Ratio") // a menu without a bitmap, alone in its display box
            return true;
        const std::string &bg = u.e->get("NormalBack");
        if (u.type == "Knob" || (u.type == "MaskedKnob" && u.w < 100))
            return true;
        if ((u.type == "HorizontalSlider" || u.type == "HorizontalKnob") && bg.compare(0, 4, "FDR_") == 0)
            return true;
        if ((u.type == "Menu" || u.type == "HierarchicMenu") && layout_.tiles.count(bg))
            return u.param.rfind("Repository", 0) != 0 && u.param.rfind("VirusControl", 0) != 0;
        return field(u);
    }

    // a value you drag or click (transpose, bender range): a text without a bitmap of its own, field sized
    bool field(const Use &u) const
    {
        return u.type == "TextSlider" && u.attr == "ControlFont" && u.e->get("NormalBack").empty() && u.w >= 40 &&
               u.h >= 20 && u.param.rfind("VirusControl", 0) != 0 && u.param.rfind("Internal", 0) != 0 &&
               u.param.rfind("Debug", 0) != 0;
    }

    // a label below the control, else above, else left of it: wherever it covers no other control or label
    // a label's lines (the original's own break first, else one line, else broken at its last space)
    static std::vector<std::vector<std::string>> label_layouts(const std::string &s)
    {
        auto split = [](const std::string &t, size_t at) {
            return std::vector<std::string>{t.substr(0, at), t.substr(at + 1)};
        };
        std::string one = s;
        std::replace(one.begin(), one.end(), '\n', ' ');
        if (size_t nl = s.find('\n'); nl != std::string::npos)
            return {split(s, nl), {one}};
        if (size_t sp = s.rfind(' '); sp != std::string::npos)
            return {{one}, split(s, sp)};
        return {{one}};
    }

    // upper-case names with a little room between the letters (LABEL_TRACK), as the original prints them
    // How much narrower the names are drawn than the typeface is: the system's typeface differs (the plug-in gets
    // an Arial-like one on Linux, about 8 % wider than the Noto Sans the layout was fitted with), and a name that
    // fits under its knob with one must fit with the other. Same height, slightly condensed letters; never widened.
    static double label_squeeze(cairo_t *cr)
    {
        static thread_local std::map<std::string, double> known; // per typeface name (the tool's check tries several)
        auto it = known.find(SANS);
        if (it == known.end()) {
            const double em = text_width(cr, "ABCDEFGHIJKLMNOPQRSTUVWXYZ", 100) / 100; // Noto Sans: 16.5
            it = known.emplace(SANS, std::clamp(16.5 / em, 0.85, 1.0)).first;
            if (getenv("VTISKIN_DEBUG"))
                fprintf(stderr, "label typeface %s: capitals %.2f em, drawn at %.0f %% width\n", SANS, em,
                        it->second * 100);
        }
        return it->second;
    }

    // one UTF-8 character at a time (the arrow in VEL▸FM is three bytes); draw = false only measures
    static double label_line(cairo_t *cr, const std::string &line, double x, double y, double size, bool draw = true,
                             double track = LABEL_TRACK)
    {
        const double x0 = x, k = label_squeeze(cr);
        auto sink = std::move(g_text_sink); // the check hears the line once, not letter by letter
        g_text_sink = nullptr;
        for (size_t i = 0; i < line.size();) {
            size_t n = 1;
            while (i + n < line.size() && (line[i + n] & 0xC0) == 0x80)
                n++;
            const std::string ch = line.substr(i, n);
            const char *face = face_with(cr, ch);
            if (draw) {
                cairo_save(cr);
                cairo_translate(cr, text_x(x), y);
                cairo_scale(cr, k, 1);
                text(cr, ch, 0, 0, size, LABEL, -1, false, face);
                cairo_restore(cr);
            }
            // its width measured large: at this size the plug-in's toolkit rounds each letter to whole pixels,
            // which adds up to uneven gaps and to names wider than the tool's check sees them
            x += text_width(cr, ch, size * 8, false, face) / 8 * k + track;
            i += n;
        }
        g_text_sink = std::move(sink);
        if (draw && g_text_sink && !g_text_picture)
            g_text_sink(line, size, LABEL, false);
        return std::max(0.0, x - x0 - track);
    }
    static double label_width(cairo_t *cr, const std::string &line, double size, double track = LABEL_TRACK)
    {
        return label_line(cr, line, 0, 0, size, false, track);
    }

    // A name below its control, else above, else left of it: wherever it covers no other control or name. It starts
    // at step `from` of the holder's sizes and returns the step it found room at (their count: none). Nothing
    // shrinks to fit: a long name takes two lines first, where the original breaks it or at its last space.
    // row: the top of the row of named controls it stands in (same_row) and the row's name line (row_line).
    int place_label(cairo_t *cr, const std::string &s, const Use &u, std::vector<Rect> &placed, int from, bool draw,
                    std::pair<double, double> row)
    {
        const double cx = centre_x(u);
        const Rect self{(double)u.x, (double)u.y, (double)u.w, (double)u.h};
        const auto hr = holder_rect_.count(u.holder) ? holder_rect_[u.holder] : std::array<double, 4>{0, 0, 9999, 9999};
        const bool side = u.x < PARTS_W && u.type == "HorizontalSlider"; // the Snow's part sliders: named at their left
        const bool head = named_above(u);
        // the card the control stands in bounds its name too (a wide name beside a card's edge)
        double x0 = hr[0] + (hr[0] == PARTS_W ? CARD_GAP + 2 : 0), x1 = hr[0] + hr[2] - 4, y0 = hr[1], y1 = hr[1] + hr[3];
        if (const int ci = card_of(u); ci >= 0) {
            const Card &c = page_cards().at(u.holder)[(size_t)ci];
            x0 = std::max(x0, c.x + LABEL_EDGE), x1 = std::min(x1, c.x + c.w - LABEL_EDGE),
            y0 = std::max(y0, c.y + LABEL_EDGE), y1 = std::min(y1, c.y + c.h - LABEL_EDGE);
        }
        const auto steps = label_steps(u.holder);
        if (cx < hr[0] || cx >= hr[0] + hr[2])
            return from; // the background's second place (oscillator 1 and 2 share one): its picture is drawn once
        // itself, or a ring whose display the control stands in, is no obstacle
        auto inside = [&](const Rect &o) {
            return o.x <= self.x && o.y <= self.y && self.x + self.w <= o.x + o.w && self.y + self.h <= o.y + o.h;
        };
        const auto layouts = label_layouts(s);
        auto by_width = layouts; // left of a control the narrower block first: two lines where the name has two words
        std::stable_sort(by_width.begin(), by_width.end(), [](auto &a, auto &b) { return a.size() > b.size(); });
        auto flat = layouts;
        std::stable_sort(flat.begin(), flat.end(), [](auto &a, auto &b) { return a.size() < b.size(); });
        // With each size: one side before the other (a name stays below where it can), there centred first, then
        // off centre (two long names under neighbouring knobs), and in each place the layouts in their order.
        for (int st = from; st < (int)steps.size(); st++)
            for (int i = side ? 2 : 0; i < 3; i++)
                for (const double dx : {0.0, -4.0, 4.0, -8.0, 8.0, -12.0, 12.0, -16.0, 16.0})
                    for (const auto &lines : i == 2 ? by_width : steps[(size_t)st].one_line ? flat : layouts) {
                        if (dx != 0 && i == 2)
                            continue; // left of the control there is one place only
                        const double size = steps[(size_t)st].size, track = steps[(size_t)st].track;
                        const double lh = std::round(size * LINE_HEIGHT), cap = std::ceil(size * 0.73);
                        double tw = 0;
                        for (auto &l : lines)
                            tw = std::max(tw, label_width(cr, l, size, track));
                        const double th = lh * (lines.size() - 1) + cap; // what the capitals cover
                        // centred on the control, slid sideways to stay inside its card (a wide name, the last knob)
                        const double lx = (x0 <= x1 - tw ? std::clamp(cx - tw / 2, x0, x1 - tw) : cx - tw / 2) + dx;
                        const Rect below{lx, row.second, tw, th}, above{lx, row.first - th - gap_above(u), tw, th};
                        const Rect r = i == 0   ? (head ? above : below)
                                       : i == 1 ? (head ? below : above)
                                                : Rect{u.x - tw - 5.0, u.y + (u.h - th) / 2, tw, th};
                        bool free = r.x >= x0 && r.y >= y0 && r.x + r.w <= x1 && r.y + r.h <= y1;
                        // LABEL_GAP to other controls beside and beyond it; towards its own row the name line rules
                        // (a wide name reaches under its neighbours' knobs)
                        const double g = LABEL_GAP;
                        const bool under = i != 2 && (i == 0) != head;
                        const Rect room{r.x - g, r.y - (under ? 0 : g), r.w + 2 * g, r.h + (i == 2 ? 2 : 1) * g};
                        for (const Rect &p : now_panels_) // wholly inside a sub panel, or clear of it
                            free = free && (!room.hits(p) || (room.x >= p.x && room.y >= p.y &&
                                                              room.x + room.w <= p.x + p.w && room.y + room.h <= p.y + p.h));
                        for (const Placed &c : controls_) // only controls that can be visible together with this one
                            if (c.hits(c.box ? r : room) && !inside(c.r) && together(c.chain, u.chain)) {
                                free = false;
                                if (draw && getenv("VTISKIN_DEBUG"))
                                    fprintf(stderr, "%s: blocked by %.0f,%.0f %.0fx%.0f [%s]\n", s.c_str(), c.r.x, c.r.y,
                                            c.r.w, c.r.h, c.chain.c_str());
                            }
                        for (const Rect &p : placed) // a gap wider than a word space, or two names read as one
                            free = free && !r.hits(Rect{p.x - 5, p.y - 2, p.w + 10, p.h + 4});
                        if (!free)
                            continue;
                        placed.push_back(r);
                        if (!draw)
                            return st;
                        drawn_.push_back({s, &u, r, i == 2 ? 2 : (i == 0) == head ? 1 : 0, r.y + cap,
                                          r.y + cap + lh * (lines.size() - 1)});
                        for (size_t k = 0; k < lines.size(); k++) // each line centred in the block
                            label_line(cr, lines[k], r.x + (tw - label_width(cr, lines[k], size, track)) / 2,
                                       r.y + cap + lh * k, size, true, track);
                        if (g_label_sink)
                            g_label_sink(u.holder, u.param, s, (int)lines.size(), size);
                        return st;
                    }
        if (draw && g_label_sink)
            g_label_sink(u.holder, u.param, s, 0, 0);
        return (int)steps.size();
    }
};

