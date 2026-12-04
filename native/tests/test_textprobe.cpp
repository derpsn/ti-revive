// What a host asks for a parameter's value text while its automation plays (#37: Logic 10.6.3 on Catalina left the
// track header's value standing during playback, Logic on macOS 27 follows it): one diag line per second at most,
// only when something happened.
#include "check.h"
#include "device/textprobe.h"

using namespace vti;

TEST(textprobe_quiet_without_activity)
{
    TextProbe p;
    CHECK(p.line(1000).empty());
    CHECK(p.line(5000).empty());
}

TEST(textprobe_reports_automation_and_text_requests_once_a_second)
{
    TextProbe p;
    CHECK(p.line(1000).empty()); // starts the window
    p.host(1234, 0.25);
    p.host(1234, 0.5);
    p.text(1234, 0.25);
    CHECK(p.line(1500).empty()); // not before a second has passed
    const std::string l = p.line(2000);
    CHECK(l == std::string("value text probe: automation in 2 (last id 1234 = 0.500), text asked 1 (last id 1234 = "
                            "0.250)"));
    CHECK(p.line(3000).empty()); // counted afresh: nothing since
}

TEST(textprobe_quiet_for_text_requests_without_automation)
{
    TextProbe p; // REAPER and Live ask for value texts whenever their parameter view is open: no line a second for that
    p.line(0);
    p.text(7, 0.5);
    CHECK(p.line(1000).empty());
    p.host(7, 1.0);
    CHECK(p.line(2000) == std::string("value text probe: automation in 1 (last id 7 = 1.000), text asked 0"));
}

TEST(textprobe_reports_automation_without_any_text_request)
{
    TextProbe p;
    p.line(0);
    p.host(7, 1.0);
    CHECK(p.line(1000) == std::string("value text probe: automation in 1 (last id 7 = 1.000), text asked 0"));
}
