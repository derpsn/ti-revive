#include "check.h"
#include "editor/knobwheel.h"

using namespace vti;

TEST(knobwheel_up_makes_steps_down_makes_negative)
{
    KnobWheel w;
    CHECK(w.steps("Filter 1/Cutoff", 0, 1.0) == 1); // 25 << 100, makes a step
    CHECK(w.steps("Filter 1/Cutoff", 0, 1.0) == 1);
    CHECK(w.steps("Filter 1/Cutoff", 0, -1.0) == -1);
    CHECK(w.steps("Filter 1/Cutoff", 0, -1.0) == -1);
}

TEST(knobwheel_one_notch_makes_one_step) // every range: no scaling (all control are in 7 bits range)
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
