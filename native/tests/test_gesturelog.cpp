// #37: Logic 10.6.3 showed Filter1 Cutoff frozen while every other lane followed (video 2026-12-08). A host gesture
// the plug-in left open (a Virus knob report, an editor drag) would do that; the diag line names what is held.
#include "check.h"
#include "model/gesturelog.h"
#include <string>
using namespace vti;

namespace {
std::string name(uint32_t id) { return id == 153 ? "[1] Filter1 Cutoff" : "id " + std::to_string(id); }
} // namespace

TEST(gesturelog_quiet_without_gestures)
{
    GestureLog g;
    CHECK(g.line(0, name).empty());
    CHECK(g.line(20000, name).empty());
}

TEST(gesturelog_counts_and_names_what_is_held)
{
    GestureLog g;
    g.line(0, name); // starts the window
    g.begin(153, GestureLog::Virus, 1000);
    g.begin(7, GestureLog::Editor, 2000);
    g.end(7, GestureLog::Editor);
    CHECK(g.line(5000, name).empty()); // one line per 10 s
    const std::string l = g.line(10000, name);
    CHECK(l == "gestures: Virus knobs begun 1 ended 0, editor begun 1 ended 1; held: [1] Filter1 Cutoff (Virus) 9.0 s");
    // still held, nothing new: the line repeats while something is held
    CHECK(g.line(20000, name) ==
          "gestures: Virus knobs begun 0 ended 0, editor begun 0 ended 0; held: [1] Filter1 Cutoff (Virus) 19.0 s");
    g.end(153, GestureLog::Virus);
    CHECK(g.line(30000, name) == "gestures: Virus knobs begun 0 ended 1, editor begun 0 ended 0");
    CHECK(g.line(40000, name).empty());
}

TEST(gesturelog_end_without_begin_is_counted_not_held)
{
    GestureLog g;
    g.line(0, name);
    g.end(5, GestureLog::Editor);
    CHECK(g.line(10000, name) == "gestures: Virus knobs begun 0 ended 0, editor begun 0 ended 1");
}
