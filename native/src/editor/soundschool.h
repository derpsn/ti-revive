// soundschool.h - Sound School: lessons in a small window of its own beside the editor, dragged anywhere on the screen
// (user 2026-12-16: it must never block the view); where the platform cannot make one (Wayland) it floats over the
// editor and is dragged inside it (user 2026-12-15, concept "TI Pro guided lessons"). Each step explains one thing and frames the controls it is about.
// A lesson stays on the part it started on: while the editor shows another part it pauses and offers the way back.
// Read steps explain; Set steps put values into the part's edit buffer on a click, as one single dump and one undo
// step (VirusPlugin::lesson_set, the Randomize path: known writes, nothing stored, AGENTS.md rule 2). A copy of the
// part's sound taken when the lesson starts can be put back when it ends. Try steps wait for the user to turn the
// control through its range; Show steps turn it slowly themselves (the knob path, about 20 messages a second);
// a step can say what to listen for, and after a Set the sound before it can be heard again. Lessons are text
// (soundschool_lessons.cpp, own words from work/kb/ti-pro-guide.md, rule 1).
// Header only but the parser and the texts; no drawing (the editor draws, viruseditor.cpp).
#pragma once
#include "editor/settingspage.h" // SetRect, kEditorW / kEditorH
#include "editor/workarea.h"     // NativeRect
#include "model/remotedevice.h"  // upgrade_single
#include <algorithm>
#include <string>
#include <vector>

namespace vti {

struct Step {
    enum Kind { Read, Set, Try, Show } kind = Read;
    std::vector<std::string> params; // the controls it is about ("Oscillator 1/Shape"), framed in the editor
    std::string title, text;
    std::vector<std::pair<std::string, int>> sets; // a Set step: the raw values its button puts in (also in params)
    int show_from = 0, show_to = 0;                // a Show step: params[0] turned from .. to
    std::string listen;                            // what to listen for (empty: nothing said)
};

struct Lesson {
    std::string id, section, title;
    std::vector<Step> steps;
};

// The lesson text: one line each, fields split by '|', '#' starts a comment line.
//   lesson <id> | <section> | <title>
//   read <control>[, <control>...] or - | <title> | <text>
//   set <control> = <raw value>[, <control> = <raw value>...] | <title> | <text>
//   try <control> | <title> | <text>                      the user turns it through its range
//   show <control> = <from> > <to> | <title> | <text>     "Show me" turns it slowly from one raw value to the other
//   listen <text>                                         what to listen for, to the step before it
// Any line it cannot read gives no lessons at all and `err` names the line: half a lesson is never shown.
std::vector<Lesson> parse_lessons(const std::string &text, std::string &err);

// What a Set step puts in: the values of every Set step of the lesson up to and including `step`, in order, a later
// value over an earlier one, put onto the init patch one by one (VirusPlugin::lesson_set): the step sounds the same whatever the part held
// or the user turned before (user 2026-12-16). test_access checks each step's sound on the real parameter list.
inline std::vector<std::pair<std::string, int>> school_values(const Lesson &l, int step)
{
    std::vector<std::pair<std::string, int>> out;
    for (int i = 0; i <= step && i < (int)l.steps.size(); i++)
        for (const auto &v : l.steps[(size_t)i].sets) {
            // a value set again moves to the end: values are put in in this order, and a later step's value must
            // win over one on the same byte (Shape and HyperSaw Density are one byte)
            out.erase(std::remove_if(out.begin(), out.end(), [&](const auto &o) { return o.first == v.first; }),
                      out.end());
            out.push_back(v);
        }
    return out;
}

// The dump a Set step sends (VirusPlugin::lesson_set; test_access checks it for every step): `base` (the init patch)
// as the part's edit buffer, upgraded to the edit buffer's format first, then the values one by one in their order
// (Shape, HyperSaw Density and Wavetable Index are one byte). The init patch is a stored patch (format 9): upgraded
// after the values went in (as load_dump does), its newer fields (Arpeggiator Mode, Envelope 3, Ring Modulator...)
// went back to defaults (user 2026-12-16: the arp never came on, E670). Empty if `base` is no single dump.
inline std::vector<uint8_t> school_dump(const RemoteDevice &dev, const MidiMessage &single, std::vector<uint8_t> base,
                                        int part, const std::vector<std::pair<std::string, int>> &values)
{
    if (base.size() != 524)
        return {};
    base[7] = 0, base[8] = (uint8_t)part;
    RemoteDevice::upgrade_single(base);
    for (const auto &kv : values)
        dev.update_dump(single, base, {{kv.first, kv.second}});
    return base;
}
const char *builtin_lessons(); // the lessons shipped with the plug-in

// the index: the sections in the order their first lesson comes, and a section's lessons (their indexes)
inline std::vector<std::string> school_sections(const std::vector<Lesson> &ls)
{
    std::vector<std::string> out;
    for (const Lesson &l : ls)
        if (std::find(out.begin(), out.end(), l.section) == out.end())
            out.push_back(l.section);
    return out;
}
inline std::vector<int> school_lessons_of(const std::vector<Lesson> &ls, const std::string &section)
{
    std::vector<int> out;
    for (size_t i = 0; i < ls.size(); i++)
        if (ls[i].section == section)
            out.push_back((int)i);
    return out;
}

// where the user is: the topics (section -1) or one section's lessons (lesson -1), a step of a lesson on one part,
// or the question at its end. Leaving a lesson goes back to the section it was picked from.
struct SchoolSession {
    int lesson = -1, step = 0, part = -1, section = -1;
    bool changed = false; // a Set step changed the part's sound: leaving asks whether to put it back
    bool ending = false;  // that question is shown
    bool in_lesson() const { return lesson >= 0; }
    void start(int l, int on_part) { lesson = l, step = 0, part = on_part, changed = ending = false; }
    void to_index() { lesson = -1, step = 0, part = -1, changed = ending = false; }
    // false: the lesson changed the sound, the question comes first (done() after the answer)
    bool leave() { return changed ? (ending = true, false) : (to_index(), true); }
    void done() { to_index(); }
    // the editor shows another part than the lesson's: its steps would be about a sound it does not show (the
    // question at the end is about the lesson's part whichever is shown)
    bool paused(int shown_part) const { return in_lesson() && !ending && shown_part != part; }
    bool last(int steps) const { return step >= steps - 1; }
    bool next(int steps) { return last(steps) ? false : (step++, true); }
    bool back() { return step > 0 ? (step--, true) : false; }
};

// The window (its own coordinates; over the editor: editor coordinates, 907 x 513 in both skins), design B of the
// "Sound School window designs" canvas (user 2026-12-16): a title bar to drag it by with the lesson's topic as the
// way back to its lessons and a close button; the step's number in a circle beside its title, the text, a Set step's
// button at the body's foot; the step dots, Back and Next at the window's foot. The index: the topics as tiles in
// three columns, or one topic's lessons as a list with the way back to the topics at the foot.
inline constexpr int kSchoolW = 360, kSchoolH = 420, kSchoolTitle = 34, kSchoolPad = 18, kSchoolFootPad = 14;
inline constexpr int kSchoolButtonH = 30, kSchoolActionH = 34, kSchoolBadge = 42;
inline constexpr int kSchoolFootY = kSchoolH - kSchoolFootPad - kSchoolButtonH; // the foot row's top
inline constexpr int kSchoolBodyY = kSchoolTitle + 16, kSchoolBodyH = kSchoolFootY - 12 - kSchoolBodyY;
inline constexpr int kSchoolHead = 46; // the index's heading and its line above the rows
inline constexpr int kSchoolTileH = 38, kSchoolTileGap = 5, kSchoolTileCols = 3, kSchoolTileRows = 7;
inline constexpr int kSchoolRowH = 30, kSchoolRowGap = 4;
// a topic's lessons per list column, above the foot row; two columns hold twice as many
// shortcut: no paging, a longer list is cut (a test keeps the shipped lessons inside)
inline constexpr int kSchoolRows = (kSchoolFootY - 8 - kSchoolBodyY - kSchoolHead + kSchoolRowGap) / (kSchoolRowH + kSchoolRowGap);
inline constexpr int kSchoolTiles = kSchoolTileCols * kSchoolTileRows; // topics on the index
inline constexpr int kSchoolGap = 8; // between the editor and the window beside it (native units)

// A Try step: the lowest and highest value the control had while the step was shown; done at half its range
struct SchoolTry {
    int lo = 1 << 30, hi = -(1 << 30);
    void see(int v) { lo = std::min(lo, v), hi = std::max(hi, v); }
    double part(int min, int max) const
    {
        return max > min && hi > lo ? std::min(1.0, (double)(hi - lo) / (max - min)) : 0.0;
    }
    bool done(int min, int max) const { return part(min, max) >= 0.5; }
};

// A Show step's value `ms` after "Show me": from .. to in kSchoolShowMs, `to` after it (the editor stops once it
// sent `to`). At the editor's 50 ms timer one message a tick at most, so the Virus gets a knob turn, not a flood (rule 2)
inline constexpr int kSchoolShowMs = 3000;
inline int school_show_value(int from, int to, long long ms)
{
    ms = std::max(0LL, std::min(ms, (long long)kSchoolShowMs));
    return from + (int)((to - from) * ms / kSchoolShowMs);
}

// the window of w x h beside the editor `ed` on the monitor's work area: right of it, else left of it, else at the
// work area's right edge (over the editor, only on a monitor too narrow for both); top with the editor's, moved up
// or down onto the work area
inline NativeRect school_place(const NativeRect &ed, const NativeRect &work, int w, int h)
{
    int x = ed.x + ed.w + kSchoolGap;
    if (x + w > work.x + work.w)
        x = ed.x - kSchoolGap - w >= work.x ? ed.x - kSchoolGap - w : work.x + work.w - w;
    const int y = std::max(work.y, std::min(ed.y, work.y + work.h - h));
    return {std::max(work.x, x), y, w, h};
}

inline int school_default_x() { return kEditorW - kSchoolW - 12; } // right side: the part strips stay free
inline int school_default_y() { return 60; }
inline void school_clamp(int &x, int &y)
{
    x = std::max(0, std::min(x, kEditorW - kSchoolW));
    y = std::max(0, std::min(y, kEditorH - kSchoolH));
}

// what the lesson part of the window shows: a Read step, a Set step (its button), the question at the end
enum class SchoolView { Read, Set, Try, Show, Ending };

struct SchoolLayout {
    SetRect window, title, close, body;
    SetRect back, next, lessons, resume; // w == 0: not there. lessons: the topic in the title bar, on a topic's list
                                         // the way back to the topics at the foot
    SetRect action;                      // a Set step's "Set it for me", at the body's foot (the text ends above it)
    SetRect note;                        // "Play a note" beside it (the Virus may have no keys, user 2026-12-16)
    SetRect extra;                       // the row above: a Try step's progress, a Set step's Before / After
    SetRect restore, keep;               // the question at the end
    std::vector<SetRect> rows;           // the index: one per topic or lesson
};

// `rows`: the index's entries; `topics`: the index shows one topic's lessons (a list and the way back to the topics),
// else the topics (tiles)
inline SchoolLayout school_layout(int x, int y, bool index, bool paused, int rows, SchoolView view = SchoolView::Read,
                                  bool topics = false)
{
    SchoolLayout l;
    l.window = {x, y, kSchoolW, kSchoolH};
    l.title = {x, y, kSchoolW - 34, kSchoolTitle};
    l.close = {x + kSchoolW - 32, y + 4, 26, 26};
    l.body = {x + kSchoolPad, y + kSchoolBodyY, kSchoolW - 2 * kSchoolPad, kSchoolBodyH};
    const int fy = y + kSchoolFootY, top = l.body.y + kSchoolHead;
    if (index && !topics) {
        const int n = std::min(rows, kSchoolTiles);
        const int w = (l.body.w - (kSchoolTileCols - 1) * kSchoolTileGap) / kSchoolTileCols;
        for (int i = 0; i < n; i++)
            l.rows.push_back({l.body.x + (i % kSchoolTileCols) * (w + kSchoolTileGap),
                              top + (i / kSchoolTileCols) * (kSchoolTileH + kSchoolTileGap), w, kSchoolTileH});
        return l;
    }
    if (index) {
        const int n = std::min(rows, 2 * kSchoolRows);
        const int w = n > kSchoolRows ? (l.body.w - 8) / 2 : l.body.w;
        for (int i = 0; i < n; i++)
            l.rows.push_back({l.body.x + (i / kSchoolRows) * (w + 8), top + (i % kSchoolRows) * (kSchoolRowH + kSchoolRowGap),
                              w, kSchoolRowH});
        l.lessons = {x + kSchoolPad, fy, 110, kSchoolButtonH};
        return l;
    }
    if (view == SchoolView::Ending) { // two answers, nothing else moves on
        l.restore = {x + kSchoolPad, fy, 156, kSchoolButtonH};
        l.keep = {x + kSchoolW - kSchoolPad - 150, fy, 150, kSchoolButtonH};
        return l;
    }
    l.lessons = {x + 112, y + 4, 150, 26};
    if (paused) { // the way back to the lesson's part, nothing else moves on
        l.resume = {x + kSchoolW - kSchoolPad - 150, fy, 150, kSchoolButtonH};
        return l;
    }
    l.next = {x + kSchoolW - kSchoolPad - 80, fy, 80, kSchoolButtonH};
    l.back = {l.next.x - 6 - 64, fy, 64, kSchoolButtonH};
    const int ay = l.body.y + l.body.h - kSchoolActionH;
    const bool action = view == SchoolView::Set || view == SchoolView::Show; // "Set it for me" / "Show me"
    if (action)
        l.action = {l.body.x, ay, 150, kSchoolActionH};
    l.note = {action ? l.body.x + 158 : l.body.x, ay, 140, kSchoolActionH};
    if (view == SchoolView::Set || view == SchoolView::Try)
        l.extra = {l.body.x, ay - kSchoolActionH - 8, view == SchoolView::Try ? l.body.w : 150, kSchoolActionH};
    return l;
}

struct SchoolHit {
    enum What { Outside, Inside, Title, Close, Back, Next, Lessons, Resume, Row, Set, Restore, Keep, Note, Extra } what = Outside;
    int row = -1;
};

inline SchoolHit school_hit(const SchoolLayout &l, int x, int y)
{
    if (!l.window.has(x, y))
        return {};
    if (l.close.has(x, y))
        return {SchoolHit::Close};
    for (size_t i = 0; i < l.rows.size(); i++)
        if (l.rows[i].has(x, y))
            return {SchoolHit::Row, (int)i};
    const std::pair<const SetRect *, SchoolHit::What> buttons[] = {
        {&l.back, SchoolHit::Back}, {&l.next, SchoolHit::Next}, {&l.lessons, SchoolHit::Lessons},
        {&l.resume, SchoolHit::Resume}, {&l.action, SchoolHit::Set}, {&l.restore, SchoolHit::Restore},
        {&l.keep, SchoolHit::Keep}, {&l.note, SchoolHit::Note}, {&l.extra, SchoolHit::Extra}};
    for (const auto &b : buttons)
        if (b.first->w > 0 && b.first->has(x, y))
            return {b.second};
    return {l.title.has(x, y) ? SchoolHit::Title : SchoolHit::Inside};
}

} // namespace vti
