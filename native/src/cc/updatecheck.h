// updatecheck.h - the opt-in update check (user 2026-11-15) and the bug report link.
// Off by default ("update-check" on the Control Center's Options page). When on, the Control Center asks GitHub at
// most once a day for the latest release - one HTTPS request through the system's own curl (wget on Linux when curl
// is missing), nothing about the user or the setup in it - and writes the answer to update.txt in plugin_dir(). The
// plug-in never goes online: it reads that file when it opens, shows a note once per new version and offers the
// download in its ? menu. The bug report link opens GitHub's form with the version filled in; nothing is sent by us.
#pragma once
#include <string>

namespace vti::cc {

constexpr const char *kReleasesUrl = "https://github.com/derpsn/ti-revive/releases/latest";

// GitHub's answer for /releases/latest: true and "0.8.43" for a plain final release tag "v0.8.43"; false for a
// pre-release, a draft, an rc tag or anything that is not such an answer (error, rate limit, garbage)
bool latest_from_release_json(const std::string &json, std::string &version);

// The same for one release or a list of them (/releases?per_page=10, option "update-check-rc", #71): the newest that
// is no draft; with `test_builds` a pre-release / rc counts too, without it only a final release. `newin` gets its
// "New in" text (new_in_text), "" when the release has none.
bool pick_release(const std::string &json, bool test_builds, std::string &version, std::string &newin);

// The paragraph of a release text that starts with "**New in X:" (build.yml's release text), as one line of plain
// text: the markdown bold gone, at most ~400 characters, cut after a sentence or else at a word ("..."). "" = none.
std::string new_in_text(const std::string &body);

// The page the plug-in's Download entry opens: an rc's own release page, the latest release page for a final one
std::string release_page_url(const std::string &version);

// a newer than b, by the numbers x.y.z; a final release is newer than an rc of the same number. An unreadable `a`
// is never newer, an unreadable `b` (our own version) is older than any readable `a`.
bool version_newer(const std::string &a, const std::string &b);

struct UpdateState {
    long long checked = 0; // when the Control Center last asked (Unix time), 0 = never
    std::string latest;    // the newest release it saw ("" = none known); an rc only with "update-check-rc"
    std::string seen;      // the release the plug-in's note was shown for
    std::string newin;     // the "New in" text of `latest` (new_in_text), one line, "" = none
};
std::string format_update_state(const UpdateState &s);
bool parse_update_state(const std::string &text, UpdateState &s); // unknown lines and bad versions are dropped

bool check_due(long long now, const UpdateState &s);                          // a day after the last check
// `current`: this build's release, with "-rcN" for a test build (TIREVIVE_RELEASE, not the packages' plain number)
std::string update_available(const std::string &current, const UpdateState &s); // the newer version, or ""
bool show_update_note(const std::string &current, const UpdateState &s);       // newer and not shown yet

// The bug report form on GitHub with the "Versions" field filled in ("TI Revive 0.8.42, Linux").
std::string bug_report_url(const std::string &version, const std::string &os);
const char *os_family(); // "Windows", "macOS" or "Linux"

// I/O, in plugin_dir()/update.txt
std::string update_state_path();
UpdateState read_update_state();
bool write_update_state(const UpdateState &s);
// a check's answer (`checked`, `latest`, `newin` of `answer`) written into update.txt as it is now: the file is read
// again first, so what the plug-in wrote while the check ran (`seen`) is kept (review B23)
bool store_update_result(const UpdateState &answer);

// The check itself (Control Center only; blocks up to ~20 s, so not on a UI thread). True when GitHub answered with a
// release; `s` gets the time and the version. `error` says why not (no curl, no network, an odd answer).
bool run_update_check(UpdateState &s, std::string &error);
bool run_update_check(UpdateState &s, std::string &error, bool test_builds); // the option as the caller read it
// "Include test builds" switched off: a stored test build is no longer offered (latest and newin cleared in
// update.txt; a final release stays). set_plugin_option calls it, so every page and tirevive-cc do.
bool clear_test_build_offer();

// The Control Center's call: at its start (when "update-check" is on and a day has passed) and, with `now`, when the
// option is switched on (then at once). Runs the check on a thread of its own and writes update.txt; returns at once.
// true = a check was started on its own thread (false: option off, not due, one running, or no thread)
bool start_update_check_if_due(bool now = false);
// true while that thread runs (tests wait for it instead of a fixed time)
bool update_check_running();

} // namespace vti::cc
