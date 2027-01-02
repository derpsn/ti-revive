#include "check.h"
#include "editor/knobwheel.h"

using namespace vti;

TEST(knobwheel_up_makes_steps_down_makes_negative)
{
    KnobWheel w;
    CHECK(w.steps("Filter 1/Cutoff", 0, 1.0) == 1);
    CHECK(w.steps("Filter 1/Cutoff", 0, 1.0) == 1);
    CHECK(w.steps("Filter 1/Cutoff", 0, -1.0) == -1);
    CHECK(w.steps("Filter 1/Cutoff", 0, -1.0) == -1);
}

TEST(knobwheel_one_notch_makes_one_step) // 100 notches, 100 steps: none lost, none doubled
{
    KnobWheel w;
    int steps = 0;
    for (int n = 0; n < 100; n++)
        steps += w.steps("Filter 1/Cutoff", 0, 1.0);
    CHECK(steps == 100);
}

TEST(knobwheel_movement_part_not_yet_a_step_carries) // (trackpad) fine moves should carry and add up
{
    KnobWheel w;
    int steps = 0;
    for (int fine = 0; fine < 8; fine++) // 8 trackpad event of 1/4 should make 2 steps
        steps += w.steps("Filter 1/Cutoff", 0, 0.25);
    CHECK(steps == 2);
}

TEST(knobwheel_a_fine_movement_not_yet_a_step_makes_none)
{
    KnobWheel w;
    CHECK(w.steps("Filter 1/Cutoff", 0, 0.25) == 0);
    CHECK(w.steps("Filter 1/Cutoff", 0, 0.25) == 0);
    CHECK(w.steps("Filter 1/Cutoff", 0, 0.25) == 0);
}

TEST(knobwheel_a_new_parameter_starts_without_the_old_remainder) // no carried-over movement
{
    KnobWheel w;
    for (int fine = 0; fine < 3; fine++)
        CHECK(w.steps("Filter 1/Cutoff", 0, 0.25) == 0); // 0.75 of a step left
    CHECK(w.steps("Filter 2/Cutoff", 0, 0.25) == 0); // a new parameter: one quarter makes no step, the 0.75 is not carried
    CHECK(w.steps("Filter 1/Cutoff", 0, 0.25) == 0); // back: the old remainder did not survive the switch
}

TEST(knobwheel_a_new_part_starts_without_the_old_remainder) // no carried-over movement
{
    KnobWheel w;
    for (int fine = 0; fine < 3; fine++)
        CHECK(w.steps("Filter 1/Cutoff", 0, 0.25) == 0); // 0.75 of a step left
    CHECK(w.steps("Filter 1/Cutoff", 1, 0.25) == 0); // another part: one quarter makes no step, the 0.75 is not carried
}

TEST(knobwheel_the_remainder_keeps_its_direction) // down first, then up: the remainder is negative, not dropped
{
    KnobWheel w;
    CHECK(w.steps("Filter 1/Cutoff", 0, -0.6) == 0); // -0.6: not yet a step
    CHECK(w.steps("Filter 1/Cutoff", 0, -0.6) == -1); // -1.2: one step down, -0.2 left
    CHECK(w.steps("Filter 1/Cutoff", 0, 0.6) == 0); // -0.2 + 0.6: not yet a step
    CHECK(w.steps("Filter 1/Cutoff", 0, 0.6) == 1); // to zero, then one step up
}

// The host gesture: every notch was a beginEdit + performEdit + endEdit of its own, so a host in Touch mode read its
// lane back between two notches and the knob jumped (as drags once did, editgestures.h). A turn is one gesture.
TEST(knobwheel_a_turn_is_held_until_the_wheel_rests)
{
    KnobWheel w;
    CHECK(!w.rested(1000000)); // never turned: nothing to end
    w.turned(1000);
    CHECK(!w.rested(1000 + KnobWheel::REST_MS - 1));
    w.turned(1300); // the next notch: the wait starts again
    CHECK(!w.rested(1000 + KnobWheel::REST_MS));
    CHECK(w.rested(1300 + KnobWheel::REST_MS));
}

TEST(knobwheel_a_turn_ends_once) // a second endEdit without a beginEdit confuses hosts
{
    KnobWheel w;
    CHECK(!w.release());
    w.turned(1000);
    CHECK(w.release());
    CHECK(!w.release());
    CHECK(!w.rested(1000000));
}

TEST(knobwheel_knows_the_control_it_is_on) // another control or part: the first one's gesture must end before
{
    KnobWheel w;
    CHECK(!w.on("Filter 1/Cutoff", 0));
    w.steps("Filter 1/Cutoff", 0, 1.0);
    CHECK(w.on("Filter 1/Cutoff", 0));
    CHECK(!w.on("Filter 1/Cutoff", 1));
    CHECK(!w.on("Filter 2/Cutoff", 0));
}
