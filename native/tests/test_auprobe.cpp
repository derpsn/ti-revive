// auprobe.h: one line a second while the host automates, with the property reads by ID (#37, Logic 10.6.3)
#include "check.h"
#include "device/auprobe.h"
using namespace vti;

TEST(auprobe_line_a_second_only_with_automation)
{
    AuProbe p;
    CHECK(p.line(0).empty()); // starts the second
    p.prop(2);
    p.get(153);
    CHECK(p.line(1000).empty()); // reads alone: a parameter view, not automation
    p.set(153);
    p.set(153);
    p.get(153);
    p.get(7);
    p.notice();
    p.prop(2);
    p.prop(2);
    p.prop(0); // ClassInfo: ID 0 is a real property
    CHECK(p.line(1500).empty()); // not a second yet
    const std::string l = p.line(2000);
    CHECK(l.find("set 2 (last id 153)") != std::string::npos);
    CHECK(l.find("value reads 2 (1 of that id)") != std::string::npos);
    CHECK(l.find("notices sent 1") != std::string::npos);
    CHECK(l.find(" 2x2") != std::string::npos && l.find(" 0x1") != std::string::npos);
    CHECK(p.line(3000).empty()); // counted afresh
}

// the hover over Logic's track header value makes it follow (#37 video, 2026-12-07): parameter info goes past
// GetProperty (AUBase calls GetParameterInfo), so it is counted on its own, like the value reads
TEST(auprobe_counts_parameter_info_reads)
{
    AuProbe p;
    p.line(0);
    p.set(153);
    CHECK(p.line(1000).find(", info reads") == std::string::npos); // none: the line stays as before
    p.set(153);
    p.info(153);
    p.info(153);
    p.info(9);
    const std::string l = p.line(2000);
    CHECK(l.find("notices sent 0, info reads 3 (2 of that id), properties none") != std::string::npos);
}

TEST(auprobe_more_properties_than_slots)
{
    AuProbe p;
    p.line(0);
    p.set(1);
    for (uint32_t id = 0; id < 30; id++)
        p.prop(id);
    const std::string l = p.line(1000);
    CHECK(l.find(" 23x1") != std::string::npos && l.find("otherx6") != std::string::npos);
    p.set(1);
    CHECK(p.line(2000).find("properties none") != std::string::npos);
}

// the AU writes its line into the plug-in's diag.log itself: the SDK's SingleComponentEffect hides IConnectionPoint,
// so rc6's message to the plug-in never arrived (#37); the Options switch plugin-log=off keeps it out as well
TEST(auprobe_log_follows_the_plugin_log_switch)
{
    CHECK(au_log_allowed(nullptr)); // no settings file: the log is on by default
    CHECK(au_log_allowed(""));
    CHECK(au_log_allowed("live-notes=off\nplugin-log=on\n"));
    CHECK(!au_log_allowed("plugin-log=off"));
    CHECK(!au_log_allowed("keep-rest=off\r\nplugin-log=off\r\ntips-seen=a\n"));
    CHECK(au_log_allowed("xplugin-log=off\n# plugin-log=off\n")); // only a whole key
}
