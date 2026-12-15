// soundschool.h - Sound School: lessons in a small window that floats over the editor and can be dragged anywhere in it
// (user 2026-12-15, concept "TI Pro guided lessons"). Each step explains one thing and frames the controls it is about.
// A lesson stays on the part it started on: while the editor shows another part it pauses and offers the way back.
// Read steps explain; Set steps put values into the part's edit buffer on a click, as one single dump and one undo
// step (VirusPlugin::lesson_set, the Randomize path: known writes, nothing stored, AGENTS.md rule 2). A copy of the
// part's sound taken when the lesson starts can be put back when it ends. Try, Listen and Show me follow. Lessons are text (soundschool.cpp, own words from work/kb/ti-pro-guide.md, rule 1).
// Header only but the parser and the texts; no drawing (the editor draws, viruseditor.cpp).
#pragma once
#include "editor/settingspage.h" // SetRect, kEditorW / kEditorH
#include <algorithm>
#include <string>
#include <vector>

namespace vti {

struct Step {
    std::vector<std::string> params; // the controls it is about ("Oscillator 1/Shape"), framed in the editor
    std::string title, text;
    std::vector<std::pair<std::string, int>> sets; // a Set step: the raw values its button puts in (also in params)
};

struct Lesson {
    std::string id, section, title;
    std::vector<Step> steps;
};

// The lesson text: one line each, fields split by '|', '#' starts a comment line.
//   lesson <id> | <section> | <title>
//   read <control>[, <control>...] or - | <title> | <text>
//   set <control> = <raw value>[, <control> = <raw value>...] | <title> | <text>
// Any line it cannot read gives no lessons at all and `err` names the line: half a lesson is never shown.
std::vector<Lesson> parse_lessons(const std::string &text, std::string &err);
const char *builtin_lessons(); // the lessons shipped with the plug-in

// where the user is: the lesson list (lesson -1), a step of a lesson on one part, or the question at its end
struct SchoolSession {
    int lesson = -1, step = 0, part = -1;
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

// The window (editor coordinates, 907 x 513 in both skins): a title bar to drag it by, a close button, the text and
// a row of buttons; the lesson list instead of the text and buttons on the index.
inline constexpr int kSchoolW = 330, kSchoolH = 260, kSchoolTitle = 28, kSchoolPad = 12, kSchoolButtonH = 26;
inline constexpr int kSchoolIntro = 20, kSchoolRowH = 26, kSchoolRowGap = 4;
inline constexpr int kSchoolBodyH = kSchoolH - kSchoolTitle - 8 - kSchoolPad - kSchoolButtonH - 8;
// shortcut: the index shows this many lessons, one page; a longer list needs sections or paging (with more content)
inline constexpr int kSchoolRows = (kSchoolBodyH + kSchoolButtonH + 8 - kSchoolIntro) / (kSchoolRowH + kSchoolRowGap);

inline int school_default_x() { return kEditorW - kSchoolW - 12; } // right side: the part strips stay free
inline int school_default_y() { return 60; }
inline void school_clamp(int &x, int &y)
{
    x = std::max(0, std::min(x, kEditorW - kSchoolW));
    y = std::max(0, std::min(y, kEditorH - kSchoolH));
}

// what the lesson part of the window shows: a Read step, a Set step (its button), the question at the end
enum class SchoolView { Read, Set, Ending };

struct SchoolLayout {
    SetRect window, title, close, body;
    SetRect back, next, lessons, resume; // w == 0: not there
    SetRect action;                      // a Set step's "Set it for me", at the body's foot (the text ends above it)
    SetRect restore, keep;               // the question at the end
    std::vector<SetRect> rows;           // the index: one per lesson
};

inline SchoolLayout school_layout(int x, int y, bool index, bool paused, int lessons, SchoolView view = SchoolView::Read)
{
    SchoolLayout l;
    l.window = {x, y, kSchoolW, kSchoolH};
    l.title = {x, y, kSchoolW - 30, kSchoolTitle};
    l.close = {x + kSchoolW - 26, y + 4, 20, 20};
    l.body = {x + kSchoolPad, y + kSchoolTitle + 8, kSchoolW - 2 * kSchoolPad, kSchoolBodyH};
    const int by = y + kSchoolH - kSchoolPad - kSchoolButtonH;
    if (index) {
        const int n = std::min(lessons, kSchoolRows);
        for (int i = 0; i < n; i++)
            l.rows.push_back({l.body.x, l.body.y + kSchoolIntro + i * (kSchoolRowH + kSchoolRowGap), l.body.w, kSchoolRowH});
        return l;
    }
    if (view == SchoolView::Ending) { // two answers, nothing else moves on
        l.restore = {x + kSchoolPad, by, 150, kSchoolButtonH};
        l.keep = {x + kSchoolW - kSchoolPad - 150, by, 150, kSchoolButtonH};
        return l;
    }
    l.lessons = {l.body.x, by, 80, kSchoolButtonH};
    if (paused) { // the way back to the lesson's part, nothing else moves on
        l.resume = {x + kSchoolW - kSchoolPad - 150, by, 150, kSchoolButtonH};
        return l;
    }
    l.next = {x + kSchoolW - kSchoolPad - 80, by, 80, kSchoolButtonH};
    l.back = {l.next.x - 8 - 70, by, 70, kSchoolButtonH};
    if (view == SchoolView::Set)
        l.action = {l.body.x, l.body.y + l.body.h - kSchoolButtonH, 140, kSchoolButtonH};
    return l;
}

struct SchoolHit {
    enum What { Outside, Inside, Title, Close, Back, Next, Lessons, Resume, Row, Set, Restore, Keep } what = Outside;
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
        {&l.keep, SchoolHit::Keep}};
    for (const auto &b : buttons)
        if (b.first->w > 0 && b.first->has(x, y))
            return {b.second};
    return {l.title.has(x, y) ? SchoolHit::Title : SchoolHit::Inside};
}

} // namespace vti
