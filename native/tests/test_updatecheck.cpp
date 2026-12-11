// The opt-in update check and the bug report link (cc/updatecheck.h): what GitHub's "latest release" answer says, which
// version is newer, the small state file the Control Center writes and the plug-in reads, when the next check is due
// and when the plug-in shows its note. Hardware-free, no network.
#include "check.h"
#include "cc/updatecheck.h"
#include <string>

using namespace vti::cc;

TEST(updatecheck_reads_the_tag_of_the_latest_release)
{
    std::string v;
    CHECK(latest_from_release_json(R"({"url":"x","tag_name":"v0.8.43","name":"TI Revive 0.8.43","prerelease":false})", v));
    CHECK(v == "0.8.43");
    CHECK(latest_from_release_json("{\n  \"tag_name\" : \"v1.0.0\",\n  \"draft\": false\n}", v));
    CHECK(v == "1.0.0");
    // a pre-release or draft never counts (GitHub's /releases/latest leaves them out; checked anyway)
    CHECK(!latest_from_release_json(R"({"tag_name":"v0.8.43-rc1","prerelease":true})", v));
    CHECK(!latest_from_release_json(R"({"tag_name":"v0.8.44","prerelease":false,"draft":true})", v));
    CHECK(!latest_from_release_json(R"({"tag_name":"v0.8.43-rc1","prerelease":false})", v)); // the name says rc
    // anything else: an error page, a rate limit, garbage
    CHECK(!latest_from_release_json(R"({"message":"API rate limit exceeded"})", v));
    CHECK(!latest_from_release_json("", v));
    CHECK(!latest_from_release_json(R"({"tag_name":"latest"})", v));
    CHECK(!latest_from_release_json(R"({"tag_name":"v0.8"})", v));
    CHECK(!latest_from_release_json(R"({"tag_name":"v0.8.43; rm -rf"})", v));
}

TEST(updatecheck_compares_versions_by_their_numbers)
{
    CHECK(version_newer("0.8.43", "0.8.42"));
    CHECK(version_newer("0.8.100", "0.8.99")); // numbers, not text
    CHECK(version_newer("0.9.0", "0.8.42"));
    CHECK(version_newer("1.0.0", "0.8.42"));
    CHECK(!version_newer("0.8.42", "0.8.42"));
    CHECK(!version_newer("0.8.41", "0.8.42"));
    CHECK(version_newer("0.8.42", "0.8.42-rc1")); // our own rc build: the final of the same number is newer
    CHECK(!version_newer("0.8.42-rc1", "0.8.42"));
    CHECK(!version_newer("garbage", "0.8.42"));
    CHECK(version_newer("0.8.43", "garbage")); // an unreadable own version: any real release is newer
}

TEST(updatecheck_state_file_round_trip)
{
    UpdateState s;
    s.checked = 1794700000;
    s.latest = "0.8.43";
    s.seen = "0.8.42";
    UpdateState r;
    CHECK(parse_update_state(format_update_state(s), r));
    CHECK(r.checked == 1794700000 && r.latest == "0.8.43" && r.seen == "0.8.42");
    CHECK(parse_update_state("", r) && r.checked == 0 && r.latest.empty()); // no file yet: nothing known
    CHECK(parse_update_state("checked 12\nlatest x;y\n", r) && r.checked == 12 && r.latest.empty()); // bad version dropped
}

TEST(updatecheck_once_a_day)
{
    UpdateState s;
    CHECK(check_due(1000, s)); // never checked
    s.checked = 1000;
    CHECK(!check_due(1000 + 3600, s));
    CHECK(!check_due(1000 + 86399, s));
    CHECK(check_due(1000 + 86400, s));
    CHECK(check_due(500, s)); // the clock went back: check again rather than never
}

TEST(updatecheck_plugin_note_once_per_version)
{
    UpdateState s;
    CHECK(update_available("0.8.42", s).empty());
    s.latest = "0.8.43";
    CHECK(update_available("0.8.42", s) == "0.8.43");
    CHECK(update_available("0.8.43", s).empty());
    CHECK(update_available("0.8.44", s).empty()); // a dev build newer than the release
    CHECK(show_update_note("0.8.42", s));
    s.seen = "0.8.43";
    CHECK(!show_update_note("0.8.42", s)); // shown once; the ? menu entry stays
    CHECK(update_available("0.8.42", s) == "0.8.43");
}

TEST(updatecheck_bug_report_link_prefills_the_versions_field)
{
    const std::string u = bug_report_url("0.8.42", "Linux");
    CHECK(u.rfind("https://github.com/derpsn/ti-revive/issues/new?", 0) == 0);
    CHECK(u.find("template=bug_report.yml") != std::string::npos);
    CHECK(u.find("versions=TI%20Revive%200.8.42%2C%20Linux") != std::string::npos);
    CHECK(bug_report_url("0.8.42 & x", "Linux").find("%26") != std::string::npos); // encoded, never raw
}

// #71 (0.8.46): "Include test builds" reads GitHub's releases list; the newest release that is no draft wins, a
// pre-release included. Without the option only a final release counts, as before.
namespace {
const char *kList = R"([
  {"html_url":"https://github.com/derpsn/ti-revive/releases/tag/v0.8.47-rc1","author":{"login":"x","id":1},
   "tag_name":"v0.8.47-rc1","draft":false,"prerelease":true,"assets":[{"name":"a.zip","uploader":{"login":"x"}}],
   "body":"**TI Revive 0.8.47-rc1** - intro\r\n\r\n**New in 0.8.47: the \"quoted\" part\nand more.**\r\n\r\n- detail"},
  {"tag_name":"v0.8.48-rc1","draft":true,"prerelease":true,"body":"**New in 0.8.48: a draft.**"},
  {"tag_name":"v0.8.46","draft":false,"prerelease":false,"body":"no such paragraph [x]"},
  {"tag_name":"v0.8.46-rc12","draft":false,"prerelease":true}
])";
} // namespace

TEST(updatecheck_releases_list_with_test_builds)
{
    std::string v, n;
    CHECK(pick_release(kList, true, v, n));
    CHECK(v == "0.8.47-rc1"); // the draft 0.8.48-rc1 is left out
    CHECK(n == "New in 0.8.47: the \"quoted\" part and more.");
    // the option off: only final releases count, from a list too
    CHECK(pick_release(kList, false, v, n) && v == "0.8.46" && n.empty()); // no "New in" paragraph: no text
    // a list of drafts or garbage: nothing
    CHECK(!pick_release(R"([{"tag_name":"v0.9.0","draft":true}])", true, v, n));
    CHECK(!pick_release("[]", true, v, n));
    CHECK(!pick_release(R"([{"tag_name":"v0.9.0; x","draft":false}])", true, v, n));
    // the single answer of /releases/latest still works both ways; an rc there counts only with the option
    CHECK(pick_release(R"({"tag_name":"v0.8.46-rc3","prerelease":true})", true, v, n) && v == "0.8.46-rc3");
    CHECK(!pick_release(R"({"tag_name":"v0.8.46-rc3","prerelease":true})", false, v, n));
}

TEST(updatecheck_orders_test_builds)
{
    CHECK(version_newer("0.8.46-rc12", "0.8.46-rc11"));
    CHECK(version_newer("0.8.46-rc12", "0.8.46-rc2")); // numbers, not text
    CHECK(version_newer("0.8.46", "0.8.46-rc12"));
    CHECK(version_newer("0.8.47-rc1", "0.8.46"));
    CHECK(!version_newer("0.8.46-rc12", "0.8.46"));
    CHECK(!version_newer("0.8.46-rc11", "0.8.46-rc12"));
    // a user running an rc with the option off is offered the final of the same number
    UpdateState s;
    s.latest = "0.8.46";
    CHECK(update_available("0.8.46-rc12", s) == "0.8.46");
}

TEST(updatecheck_new_in_text)
{
    CHECK(new_in_text("intro\n\n**New in 0.8.46: a, b and c (#65).**\n\n- more") == "New in 0.8.46: a, b and c (#65).");
    CHECK(new_in_text("intro only").empty());
    CHECK(new_in_text("").empty());
    CHECK(new_in_text("**New in 1.0.0: one\r\nline two.**") == "New in 1.0.0: one line two."); // one line
    // long: cut after a sentence within ~400 characters, else at a word with "..."
    std::string body = "**New in 0.9.0: ";
    for (int i = 0; i < 30; i++)
        body += "Sentence number " + std::to_string(i) + " is here. ";
    body += "**";
    const std::string t = new_in_text(body);
    CHECK(t.size() <= 400 && t.size() > 300 && t.back() == '.');
    std::string words = "**New in 0.9.0:";
    for (int i = 0; i < 100; i++)
        words += " word";
    const std::string w = new_in_text(words + "**");
    CHECK(w.size() <= 403 && w.size() > 350 && w.compare(w.size() - 7, 7, "word...") == 0);
}

TEST(updatecheck_state_keeps_test_builds_and_the_text)
{
    UpdateState s;
    s.checked = 5;
    s.latest = "0.8.47-rc1";
    s.seen = "0.8.46-rc12";
    s.newin = "New in 0.8.47: things.";
    UpdateState r;
    CHECK(parse_update_state(format_update_state(s), r));
    CHECK(r.latest == "0.8.47-rc1" && r.seen == "0.8.46-rc12" && r.newin == "New in 0.8.47: things.");
    CHECK(update_available("0.8.46", r) == "0.8.47-rc1");
}

TEST(updatecheck_release_page)
{
    CHECK(std::string(release_page_url("0.8.46")) == kReleasesUrl); // a final: the latest page, as before
    CHECK(release_page_url("0.8.47-rc1") == "https://github.com/derpsn/ti-revive/releases/tag/v0.8.47-rc1");
    CHECK(std::string(release_page_url("")) == kReleasesUrl);
}
