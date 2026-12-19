// Sound School (editor/soundschool.h): the lessons shipped with the plug-in read without an error and name only
// controls that exist; a lesson stays on the part it started on and pauses on another; the window and its buttons stay
// inside the editor wherever it is dragged.
#include "check.h"
#include "editor/helptext.h"
#include "editor/soundschool.h"
#include <set>

using namespace vti;

// a typo in a control's path would leave a step without its frame and nobody would notice: every path a shipped
// lesson names must have a help text, which only the editor's real parameters have
TEST(school_builtin_lessons_read_and_name_real_controls)
{
    std::string err;
    const std::vector<Lesson> ls = parse_lessons(builtin_lessons(), err);
    CHECK(err.empty());
    if (!err.empty())
        std::fprintf(stderr, "  %s\n", err.c_str());
    CHECK(ls.size() >= 2);
    std::set<std::string> ids;
    for (const Lesson &l : ls) {
        CHECK(!l.id.empty() && !l.section.empty() && !l.title.empty() && !l.steps.empty());
        CHECK(ids.insert(l.id).second); // ids unique
        for (const Step &s : l.steps) {
            CHECK(!s.title.empty() && !s.text.empty());
            for (const std::string &p : s.params) {
                HelpText t;
                CHECK(help_for(p, t));
                if (!help_for(p, t))
                    std::fprintf(stderr, "  no such control: %s (lesson %s)\n", p.c_str(), l.id.c_str());
            }
        }
    }
}

TEST(school_parser_reads_fields_and_several_controls)
{
    std::string err;
    auto ls = parse_lessons("# a comment\n\n"
                            "lesson a | Oscillators | First steps\n"
                            "read - | Hello | No control here.\n"
                            "read Oscillator 1/WaveSelect, Oscillator 1/Pulsewidth | Two jobs | One knob, two jobs.\n",
                            err);
    CHECK(err.empty() && ls.size() == 1);
    CHECK(ls[0].id == "a" && ls[0].section == "Oscillators" && ls[0].title == "First steps" && ls[0].steps.size() == 2);
    CHECK(ls[0].steps[0].params.empty() && ls[0].steps[0].title == "Hello" && ls[0].steps[0].text == "No control here.");
    CHECK(ls[0].steps[1].params.size() == 2 && ls[0].steps[1].params[1] == "Oscillator 1/Pulsewidth");
}

// content that does not fit the format is refused with its line, never shown half: a step kind this build cannot
// carry out (try, listen ... come later) must not appear as a plain text step
TEST(school_parser_refuses_bad_lines_with_their_number)
{
    std::string err;
    CHECK(parse_lessons("read - | T | x\n", err).empty() && err.find("line 1") != std::string::npos); // no lesson yet
    CHECK(parse_lessons("lesson a | S | T\nhum Oscillator 1/Shape | T | x\n", err).empty() &&
          err.find("line 2") != std::string::npos);
    CHECK(parse_lessons("lesson a | S | T\nread - | only a title\n", err).empty() && err.find("line 2") != std::string::npos);
    CHECK(parse_lessons("lesson a | S\n", err).empty() && err.find("line 1") != std::string::npos);
    // an empty field would show a step without a title or text (mutation run 2026-12-15: these were not pinned)
    for (const char *bad : {"read  | T | x\n", "read - |  | x\n", "read - | T |  \n"})
        CHECK(parse_lessons(std::string("lesson a | S | T\n") + bad, err).empty() && err.find("line 2") != std::string::npos);
    CHECK(parse_lessons("lesson a | S | T\n", err).empty() && err.find("no steps") != std::string::npos);
    CHECK(parse_lessons("lesson a | S | T\nread - | A | x\nlesson a | S | U\nread - | B | y\n", err).empty() &&
          err.find("twice") != std::string::npos);
}

TEST(school_session_stays_on_its_part)
{
    SchoolSession s;
    CHECK(!s.in_lesson() && !s.paused(3));
    s.start(1, 2); // lesson 1 on part 3
    CHECK(s.in_lesson() && s.lesson == 1 && s.step == 0 && s.part == 2);
    CHECK(!s.paused(2) && s.paused(0) && s.paused(-1));
    s.to_index();
    CHECK(!s.in_lesson() && !s.paused(0));
}

TEST(school_session_steps_stay_in_range)
{
    SchoolSession s;
    s.start(0, 0);
    CHECK(s.in_lesson() && !s.paused(0)); // the first lesson is a lesson, not the list
    CHECK(!s.back());
    CHECK(s.next(3) && s.step == 1 && s.next(3) && s.step == 2);
    CHECK(s.last(3) && !s.next(3) && s.step == 2); // the last step: Next is "Finish" (the editor goes to the index)
    CHECK(s.back() && s.step == 1 && !s.last(3));
}

static bool inside(const SetRect &in, const SetRect &r)
{
    return r.x >= in.x && r.y >= in.y && r.x + r.w <= in.x + in.w && r.y + r.h <= in.y + in.h;
}

TEST(school_window_and_buttons_inside_and_apart)
{
    const SetRect editor{0, 0, kEditorW, kEditorH};
    for (int lessons : {1, 2, kSchoolRows})
        for (bool index : {true, false})
            for (bool paused : {true, false}) {
                const SchoolLayout l = school_layout(school_default_x(), school_default_y(), index, paused, lessons);
                CHECK(inside(editor, l.window) && inside(l.window, l.title) && inside(l.window, l.close) &&
                      inside(l.window, l.body));
                std::vector<SetRect> b = {l.close};
                for (const SetRect *r : {&l.back, &l.next, &l.lessons, &l.resume})
                    if (r->w > 0)
                        b.push_back(*r);
                for (const SetRect &r : l.rows)
                    b.push_back(r);
                for (size_t i = 0; i < b.size(); i++) {
                    CHECK(inside(l.window, b[i]) && b[i].w > 0 && b[i].h >= 20);
                    for (size_t j = i + 1; j < b.size(); j++)
                        CHECK(!b[i].meets(b[j]));
                }
                // paused: only the way back to the lesson's part (and the list), no Back / Next
                CHECK(index ? (int)l.rows.size() == lessons && l.next.w == 0
                            : l.rows.empty() && (l.next.w > 0) != paused && (l.back.w > 0) != paused);
                CHECK(paused == (l.resume.w > 0) || index); // the index has no part to go back to
            }
}

// the window can be dragged anywhere, but never so far that its title bar (the only handle) leaves the editor
TEST(school_window_clamped_to_editor)
{
    for (auto [x, y] : {std::pair<int, int>{-500, -500}, {5000, 5000}, {-10, 300}, {880, 10}}) {
        int cx = x, cy = y;
        school_clamp(cx, cy);
        const SchoolLayout l = school_layout(cx, cy, false, false, 1);
        CHECK(l.window.x >= 0 && l.window.y >= 0 && l.window.x + l.window.w <= kEditorW &&
              l.window.y + l.window.h <= kEditorH);
    }
    int x = 100, y = 50; // a place inside stays
    school_clamp(x, y);
    CHECK(x == 100 && y == 50);
}

TEST(school_hit_finds_each_button)
{
    const SchoolLayout l = school_layout(100, 50, false, false, 2), p = school_layout(100, 50, false, true, 2);
    auto mid = [](const SetRect &r) { return std::pair<int, int>{r.x + r.w / 2, r.y + r.h / 2}; };
    auto at = [&](const SetRect &r) {
        auto [x, y] = mid(r);
        return school_hit(l, x, y);
    };
    CHECK(at(l.close).what == SchoolHit::Close && at(l.back).what == SchoolHit::Back &&
          at(l.next).what == SchoolHit::Next && at(l.lessons).what == SchoolHit::Lessons);
    // the topic in the title bar is the way back to the lessons; the rest of the bar drags the window
    CHECK(school_hit(l, l.title.x + 10, l.title.y + 10).what == SchoolHit::Title &&
          school_hit(l, l.lessons.x + l.lessons.w + 10, l.title.y + 10).what == SchoolHit::Title);
    auto [px, py] = mid(p.resume);
    auto [cx, cy] = mid(p.lessons);
    CHECK(school_hit(p, px, py).what == SchoolHit::Resume && school_hit(p, cx, cy).what == SchoolHit::Lessons);
    CHECK(school_hit(l, l.body.x + 2, l.body.y + 2).what == SchoolHit::Inside);
    CHECK(school_hit(l, l.window.x - 5, l.window.y).what == SchoolHit::Outside);
    const SchoolLayout ix = school_layout(100, 50, true, false, 2);
    auto [rx, ry] = mid(ix.rows[1]);
    const SchoolHit h = school_hit(ix, rx, ry);
    CHECK(h.what == SchoolHit::Row && h.row == 1);
}

// phase 2: a Set step carries the values it puts in, as the parameters' raw values
TEST(school_parser_reads_set_steps)
{
    std::string err;
    auto ls = parse_lessons("lesson a | S | T\n"
                            "set Oscillator 1/Mode = 0, Oscillator 3/Semitone = 52 | Plain | Two values.\n"
                            "read - | R | x\n",
                            err);
    CHECK(err.empty() && ls.size() == 1 && ls[0].steps.size() == 2);
    const Step &s = ls[0].steps[0];
    CHECK(s.sets.size() == 2 && s.sets[0].first == "Oscillator 1/Mode" && s.sets[0].second == 0 &&
          s.sets[1].first == "Oscillator 3/Semitone" && s.sets[1].second == 52);
    // the controls it sets are the ones it frames
    CHECK(s.params.size() == 2 && s.params[1] == "Oscillator 3/Semitone");
    CHECK(ls[0].steps[1].sets.empty());
}

// a Set step that cannot say exactly what it sets is refused: no value, a word for a value, nothing at all
TEST(school_parser_refuses_bad_set_steps)
{
    std::string err;
    for (const char *bad : {"set - | T | x\n", "set Oscillator 1/Mode | T | x\n", "set Oscillator 1/Mode = Classic | T | x\n",
                            "set Oscillator 1/Mode = | T | x\n", "set = 3 | T | x\n", "set Oscillator 1/Mode = 1x | T | x\n"})
        CHECK(parse_lessons(std::string("lesson a | S | T\n") + bad, err).empty() && err.find("line 2") != std::string::npos);
}

// leaving a lesson that changed the sound asks first (put it back or keep it); one that changed nothing just leaves
TEST(school_session_asks_before_leaving_a_changed_sound)
{
    SchoolSession s;
    // a new window opens on the list with nothing changed and no question (mutation run 2026-12-15)
    CHECK(!s.in_lesson() && !s.changed && !s.ending && s.leave());
    s.start(0, 4);
    CHECK(s.leave() && !s.in_lesson()); // nothing set: straight to the list
    s.start(0, 4);
    s.changed = true;
    CHECK(!s.leave() && s.in_lesson() && s.ending && !s.paused(9)); // the question does not pause: it is about part 5
    CHECK(!s.leave() && s.ending);                                   // asked again, still there
    s.done();
    CHECK(!s.in_lesson() && !s.ending && !s.changed);
    s.start(1, 0);
    CHECK(!s.changed && !s.ending); // a new lesson starts clean
}

TEST(school_layout_set_button_and_ending)
{
    const SchoolLayout set = school_layout(100, 50, false, false, 2, SchoolView::Set);
    CHECK(set.action.w > 0 && inside(set.window, set.action) && inside(set.body, set.action));
    for (const SetRect *r : {&set.lessons, &set.back, &set.next})
        CHECK(!set.action.meets(*r));
    CHECK(school_layout(100, 50, false, false, 2).action.w == 0);                 // a Read step has none
    CHECK(school_layout(100, 50, false, true, 2, SchoolView::Set).action.w == 0); // paused: nothing to set
    const SchoolLayout end = school_layout(100, 50, false, true, 2, SchoolView::Ending);
    CHECK(end.restore.w > 0 && end.keep.w > 0 && !end.restore.meets(end.keep) && inside(end.window, end.restore) &&
          inside(end.window, end.keep));
    CHECK(end.back.w == 0 && end.next.w == 0 && end.resume.w == 0 && end.lessons.w == 0 && end.action.w == 0);
    auto mid = [](const SetRect &r) { return std::pair<int, int>{r.x + r.w / 2, r.y + r.h / 2}; };
    auto [ax, ay] = mid(set.action);
    auto [rx, ry] = mid(end.restore);
    auto [kx, ky] = mid(end.keep);
    CHECK(school_hit(set, ax, ay).what == SchoolHit::Set && school_hit(end, rx, ry).what == SchoolHit::Restore &&
          school_hit(end, kx, ky).what == SchoolHit::Keep);
}

// the window floats beside the editor, never over it, while the monitor has room for it (user 2026-12-16: it must
// never block the view): right of the editor, else left of it, else at the monitor's edge; always on the monitor
TEST(school_floating_window_goes_beside_the_editor)
{
    const NativeRect work{0, 0, 2560, 1400};
    const int w = 360, h = 420;
    NativeRect r = school_place({100, 100, 907, 513}, work, w, h);
    CHECK(r.x == 100 + 907 + kSchoolGap && r.y == 100 && r.w == w && r.h == h); // room on the right
    r = school_place({2560 - 907 - 50, 100, 907, 513}, work, w, h);
    CHECK(r.x + r.w + kSchoolGap == 2560 - 907 - 50 && r.y == 100); // no room on the right: on the left
    r = school_place({0, 300, 2560, 513}, work, w, h);               // no room on either side: on the monitor
    CHECK(intersect(r, work).w == w && intersect(r, work).h == h);
    r = school_place({100, 1300, 907, 513}, work, w, h); // the editor's top near the bottom: pushed up
    CHECK(r.y + r.h <= 1400 && r.y >= 0 && r.x == 100 + 907 + kSchoolGap);
    const NativeRect second{2560, 200, 1920, 1080}; // a monitor right of the main one
    r = school_place({2600, 250, 907, 513}, second, w, h);
    CHECK(r.x == 2600 + 907 + kSchoolGap && r.y == 250);
}

// the index groups the lessons by section, sections in the order their first lesson comes
TEST(school_sections_keep_order_and_find_their_lessons)
{
    std::string err;
    const auto ls = parse_lessons("lesson a | Osc | A\nread - | t | x\nlesson b | Filters | B\nread - | t | x\n"
                                  "lesson c | Osc | C\nread - | t | x\n",
                                  err);
    CHECK(err.empty());
    CHECK((school_sections(ls) == std::vector<std::string>{"Osc", "Filters"}));
    CHECK((school_lessons_of(ls, "Osc") == std::vector<int>{0, 2}));
    CHECK((school_lessons_of(ls, "Filters") == std::vector<int>{1}));
    CHECK(school_lessons_of(ls, "None").empty());
    SchoolSession s;
    s.section = 1;
    s.start(1, 0);
    s.leave(); // nothing set: back to the list it came from
    CHECK(!s.in_lesson() && s.section == 1);
}

// the topics are tiles in three columns; a topic's lessons a list, in two columns when long, never below the window's
// foot, and the way back to the topics stays free
TEST(school_index_tiles_and_lists_stay_inside)
{
    for (int n : {1, kSchoolRows, kSchoolRows + 1, 2 * kSchoolRows, 2 * kSchoolRows + 5, kSchoolTiles, kSchoolTiles + 3})
        for (bool topics : {false, true}) {
            const SchoolLayout l = school_layout(20, 30, true, false, n, SchoolView::Read, topics);
            CHECK((int)l.rows.size() == std::min(n, topics ? 2 * kSchoolRows : kSchoolTiles));
            CHECK((l.lessons.w > 0) == topics);
            for (size_t i = 0; i < l.rows.size(); i++) {
                CHECK(inside(l.window, l.rows[i]) && l.rows[i].h >= 26 && l.rows[i].y >= l.body.y);
                CHECK(l.rows[i].y + l.rows[i].h <= l.window.y + l.window.h - kSchoolFootPad);
                if (!topics)
                    CHECK(l.rows[i].w < l.body.w / 3);
                else
                    CHECK(n > kSchoolRows ? l.rows[i].w < l.body.w / 2 : l.rows[i].w == l.body.w);
                if (topics)
                    CHECK(!l.rows[i].meets(l.lessons));
                for (size_t j = i + 1; j < l.rows.size(); j++)
                    CHECK(!l.rows[i].meets(l.rows[j]));
            }
            if (topics) {
                const SchoolHit h = school_hit(l, l.lessons.x + 4, l.lessons.y + 4);
                CHECK(h.what == SchoolHit::Lessons);
            }
        }
}

// the shipped lessons fit the index: every section and every section's lessons on one page
TEST(school_builtin_lessons_fit_the_index)
{
    std::string err;
    const auto ls = parse_lessons(builtin_lessons(), err);
    const auto secs = school_sections(ls);
    CHECK(!secs.empty() && (int)secs.size() <= kSchoolTiles);
    for (const auto &s : secs) {
        const int n = (int)school_lessons_of(ls, s).size();
        CHECK(n > 0 && n <= 2 * kSchoolRows);
        if (n > 2 * kSchoolRows)
            std::fprintf(stderr, "  section %s: %d lessons\n", s.c_str(), n);
    }
}

// a Set step brings the lesson's whole sound so far, not just its own values: every Set step up to it, the later value
// over the earlier one; Read steps and later steps add nothing
TEST(school_values_build_the_lesson_sound_up_to_the_step)
{
    std::string err;
    const auto ls = parse_lessons("lesson a | S | T\n"
                                  "set A/x = 1, A/y = 2 | one | t\n"
                                  "read A/z | two | t\n"
                                  "set A/y = 5, A/w = 7 | three | t\n"
                                  "set A/x = 9 | four | t\n",
                                  err);
    CHECK(err.empty() && ls.size() == 1);
    using V = std::vector<std::pair<std::string, int>>;
    CHECK((school_values(ls[0], 0) == V{{"A/x", 1}, {"A/y", 2}}));
    CHECK((school_values(ls[0], 1) == V{{"A/x", 1}, {"A/y", 2}}));
    CHECK((school_values(ls[0], 2) == V{{"A/x", 1}, {"A/y", 5}, {"A/w", 7}}));
    CHECK((school_values(ls[0], 3) == V{{"A/y", 5}, {"A/w", 7}, {"A/x", 9}})); // in the order they are put in
    CHECK((school_values(ls[0], 99) == school_values(ls[0], 3)));
}

// "Play a note" on every step that moves on (Read and Set), beside a Set step's button; not while paused or asking
TEST(school_note_button_on_steps_only)
{
    for (SchoolView v : {SchoolView::Read, SchoolView::Set}) {
        const SchoolLayout l = school_layout(100, 50, false, false, 2, v);
        CHECK(l.note.w > 0 && inside(l.body, l.note) && !l.note.meets(l.action) && !l.note.meets(l.next));
        const SchoolHit h = school_hit(l, l.note.x + 5, l.note.y + 5);
        CHECK(h.what == SchoolHit::Note);
    }
    CHECK(school_layout(100, 50, false, true, 2, SchoolView::Set).note.w == 0);
    CHECK(school_layout(100, 50, false, false, 2, SchoolView::Ending).note.w == 0);
    CHECK(school_layout(100, 50, true, false, 2).note.w == 0);
}

// phase 3: Try (the user turns the control), Show (the plug-in turns it slowly), Listen (what to listen for)
TEST(school_parser_reads_try_show_and_listen)
{
    std::string err;
    auto ls = parse_lessons("lesson a | S | T\n"
                            "try Filter 1/Cutoff | Turn it | x\n"
                            "listen darker when down\n"
                            "show Filter 1/Resonance = 10 > 110 | Watch it | y\n"
                            "set Filter 1/Cutoff = 40 | Set | z\n"
                            "listen a dull sound\n",
                            err);
    CHECK(err.empty());
    CHECK(ls.size() == 1 && ls[0].steps.size() == 3);
    if (ls.size() != 1 || ls[0].steps.size() != 3)
        return;
    const Step &t = ls[0].steps[0], &sh = ls[0].steps[1], &st = ls[0].steps[2];
    CHECK(t.kind == Step::Try && t.params == std::vector<std::string>{"Filter 1/Cutoff"} && t.sets.empty());
    CHECK(t.listen == "darker when down");
    CHECK(sh.kind == Step::Show && sh.params == std::vector<std::string>{"Filter 1/Resonance"} && sh.sets.empty());
    CHECK(sh.show_from == 10 && sh.show_to == 110 && sh.listen.empty());
    CHECK(st.kind == Step::Set && st.listen == "a dull sound");
}

TEST(school_parser_refuses_bad_try_show_and_listen)
{
    std::string err;
    for (const char *bad : {"try - | T | x\n", "try A/b, C/d | T | x\n", "show A/b = 10 | T | x\n",
                            "show A/b = 10 > | T | x\n", "show A/b = x > 5 | T | x\n", "show A/b = 5 > 5 | T | x\n",
                            "show - | T | x\n"})
        CHECK(parse_lessons(std::string("lesson a | S | T\n") + bad, err).empty() && err.find("line 2") != std::string::npos);
    // listen belongs to a step: not first in a lesson, not empty, not twice
    CHECK(parse_lessons("lesson a | S | T\nlisten x\nread - | T | x\n", err).empty() && err.find("line 2") != std::string::npos);
    CHECK(parse_lessons("lesson a | S | T\nread - | T | x\nlisten\n", err).empty() && err.find("line 3") != std::string::npos);
    CHECK(parse_lessons("lesson a | S | T\nread - | T | x\nlisten a\nlisten b\n", err).empty() &&
          err.find("line 4") != std::string::npos);
}

// Try counts how much of the control's range the user went through; half of it is done. A value only seen once
// (where it stood) is no progress
TEST(school_try_counts_the_range_turned)
{
    SchoolTry t;
    CHECK(t.part(0, 127) == 0.0 && !t.done(0, 127));
    t.see(64);
    CHECK(t.part(0, 127) == 0.0);
    t.see(90);
    CHECK(t.part(0, 127) > 0.2 && t.part(0, 127) < 0.21 && !t.done(0, 127));
    t.see(20);
    CHECK(t.done(0, 127) && t.part(0, 127) < 0.56);
    t.see(127), t.see(0);
    CHECK(t.part(0, 127) == 1.0);
    SchoolTry sw; // a switch of 0..1: one flip is all of it
    sw.see(0), sw.see(1);
    CHECK(sw.done(0, 1));
    CHECK(!SchoolTry().done(5, 5)); // no range: never done, never a division by zero
}

// Show turns from `from` to `to` in kSchoolShowMs and stays at `to` after it: the 50 ms ticks rarely land on
// kSchoolShowMs itself, and a tick after it must still send the end value (review 2026-12-16: it stopped at 126 of
// 127); values in between, never past the end
TEST(school_show_turns_slowly_and_ends_at_its_value)
{
    CHECK(school_show_value(10, 110, 0) == 10);
    CHECK(school_show_value(10, 110, kSchoolShowMs / 2) == 60);
    CHECK(school_show_value(10, 110, kSchoolShowMs) == 110);
    CHECK(school_show_value(10, 110, kSchoolShowMs + 40) == 110);
    CHECK(school_show_value(30, 127, kSchoolShowMs - 10) < 127); // just before: not there yet
    CHECK(school_show_value(110, 10, kSchoolShowMs / 4) == 85); // downwards too
    CHECK(school_show_value(10, 110, -5) == 10);
    // bounded rate (rule 2): at the editor's 50 ms timer one message per tick at most, about 20 a second
    CHECK(kSchoolShowMs >= 2000 && kSchoolShowMs <= 6000);
}

// Try and Set steps get a second row above the action row: Try's progress, Set's Before/After
TEST(school_extra_row_for_try_and_listen)
{
    for (SchoolView v : {SchoolView::Try, SchoolView::Set}) {
        const SchoolLayout l = school_layout(100, 50, false, false, 2, v);
        CHECK(l.extra.w > 0 && inside(l.body, l.extra));
        for (const SetRect *r : {&l.action, &l.note, &l.next, &l.back})
            CHECK(!l.extra.meets(*r));
        CHECK(school_hit(l, l.extra.x + 5, l.extra.y + 5).what == SchoolHit::Extra);
    }
    CHECK(school_layout(100, 50, false, false, 2, SchoolView::Show).action.w > 0); // "Show me"
    CHECK(school_layout(100, 50, false, false, 2, SchoolView::Show).extra.w == 0);
    CHECK(school_layout(100, 50, false, false, 2, SchoolView::Try).action.w == 0);
    CHECK(school_layout(100, 50, false, false, 2, SchoolView::Read).extra.w == 0);
    CHECK(school_layout(100, 50, false, true, 2, SchoolView::Try).extra.w == 0); // paused
}
