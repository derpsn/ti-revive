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
    CHECK(parse_lessons("lesson a | S | T\ntry Oscillator 1/Shape | T | x\n", err).empty() &&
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
          at(l.next).what == SchoolHit::Next && at(l.lessons).what == SchoolHit::Lessons &&
          at(l.title).what == SchoolHit::Title);
    auto [px, py] = mid(p.resume);
    CHECK(school_hit(p, px, py).what == SchoolHit::Resume && school_hit(p, px - 160, py).what == SchoolHit::Lessons);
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
