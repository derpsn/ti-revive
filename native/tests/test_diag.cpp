// Nerd mode's diagnostics (src/cc/diag) below a temporary HOME - never the user's real plug-in folder: the diag.on
// switch, the end of long logs, anonymizing (home folder, user name) and the bug-report file. POSIX (sets HOME).
#ifndef _WIN32
#include "check.h"
#include "cc/diag.h"
#include "cc/settings.h"
#include "cc/updatecheck.h"
#include "cc/nerdview.h" // wrap_text: the Access-look Options page
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <thread>
#include <sys/wait.h>
#include <unistd.h>
using namespace vti::cc;
namespace fs = std::filesystem;

namespace {
struct Home {
    std::string old_home, old_user;
    bool had_home = false, had_user = false;
    fs::path dir;
    explicit Home(const char *user)
    {
        if (const char *h = getenv("HOME"))
            old_home = h, had_home = true;
        if (const char *u = getenv("USER"))
            old_user = u, had_user = true;
        dir = fs::temp_directory_path() / ("vtitests-diag-" + std::to_string(getpid()));
        fs::remove_all(dir);
        fs::create_directories(dir);
        setenv("HOME", dir.string().c_str(), 1);
        setenv("USER", user, 1);
        settings_look_for_old_files_again(); // a new folder: an earlier test's read must not skip its old files
    }
    ~Home()
    {
        had_home ? setenv("HOME", old_home.c_str(), 1) : unsetenv("HOME");
        had_user ? setenv("USER", old_user.c_str(), 1) : unsetenv("USER");
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};
} // namespace

// the Access-look Options page shows a hint in two LCD lines of 98 characters (ccapp/skinpage.cpp): a longer one is
// cut with "..." (the first midi-preview text had 323 characters, #65)
TEST(diag_option_hints_fit_two_lcd_lines)
{
    for (const auto &o : plugin_options()) {
        const auto lines = vti::cc::wrap_text(o.hint, 98, 2);
        const bool cut = lines.empty() || lines.back().compare(lines.back().size() - 3, 3, "...") == 0;
        if (cut)
            fprintf(stderr, "option %s: hint does not fit two lines of 98\n", o.name);
        CHECK(!cut);
    }
}

TEST(diag_switch_and_paths)
{
    Home h("vtester");
    CHECK(plugin_dir() == (h.dir / ".local/share/virus-ti-native").string());
    CHECK(plugin_log_path() == (h.dir / ".local/share/virus-ti-native/diag.log").string());
    // on by default since 0.8.41 (user 2026-11-10: reports without the log kept coming); diag.off switches it off
    CHECK(plugin_log_enabled());
    std::string err;
    CHECK(set_plugin_log(false, err) && !plugin_log_enabled()); // creates the folder too
    CHECK(setting("plugin-log") == "off");
    CHECK(set_plugin_log(false, err)); // again: harmless
    CHECK(set_plugin_log(true, err) && plugin_log_enabled());
    CHECK(setting("plugin-log").empty()); // the default is not written
    CHECK(set_plugin_log(true, err)); // already on
    // an old diag.on (the switch before 0.8.41) changes nothing, and switching off removes it
    std::ofstream(h.dir / ".local/share/virus-ti-native/diag.on").put('\n');
    CHECK(plugin_log_enabled());
    CHECK(set_plugin_log(false, err) && !plugin_log_enabled());
    CHECK(!fs::exists(h.dir / ".local/share/virus-ti-native/diag.on"));
    CHECK(set_plugin_log(true, err));
    CHECK(broker_log_location().find("journalctl") != std::string::npos);
    (void)broker_log_tail(5); // the user journal: read-only, may be empty (CI)
}

// the Modern skin: skin-modern=on in the settings, or $VTI_SKIN_MODERN; "0" switches it off even when chosen
// (vtirender's renders of the original look on a machine where the skin is on)
TEST(diag_skin_modern_switch)
{
    Home h("vtester");
    const char *old = getenv("VTI_SKIN_MODERN");
    const std::string keep = old ? old : "";
    unsetenv("VTI_SKIN_MODERN");
    CHECK(!skin_modern());
    fs::create_directories(h.dir / ".local/share/virus-ti-native");
    std::ofstream(h.dir / ".local/share/virus-ti-native/skin-modern.on").put('\n'); // 0.8.45's switch file
    settings_look_for_old_files_again(); // an earlier test's read found none (review finding 18)
    CHECK(skin_modern() && setting("skin-modern") == "on");
    std::string err;
    CHECK(set_skin_modern(false, err) && !skin_modern() && set_skin_modern(true, err) && skin_modern());
    setenv("VTI_SKIN_MODERN", "0", 1);
    CHECK(!skin_modern());
    setenv("VTI_SKIN_MODERN", "1", 1);
    CHECK(skin_modern());
    old ? setenv("VTI_SKIN_MODERN", keep.c_str(), 1) : unsetenv("VTI_SKIN_MODERN");
}

// the Control Center's options (nerd mode): flag files in the plug-in's folder, read when a plug-in instance starts
TEST(diag_plugin_options)
{
    Home h("vtester");
    const auto &opts = plugin_options();
    CHECK(opts.size() == 16);
    // wayland (0.8.47): the editor offers Wayland to a Wayland host (Bitwig 6.2), OFF by default (X11/XWayland, #73
    // E652); read when an editor opens, so not at once; $VTI_NATIVE_WAYLAND overrides it either way
    CHECK(std::string(opts[15].name) == "wayland" && !opts[15].default_on && !plugin_option("wayland"));
    CHECK(!option_applies_at_once("wayland"));
    {
        const char *old = getenv("VTI_NATIVE_WAYLAND");
        const std::string keep = old ? old : "";
        unsetenv("VTI_NATIVE_WAYLAND");
        std::string err;
        CHECK(!wayland_editor() && set_plugin_option("wayland", true, err) && wayland_editor());
        setenv("VTI_NATIVE_WAYLAND", "0", 1);
        CHECK(!wayland_editor());
        CHECK(set_plugin_option("wayland", false, err));
        setenv("VTI_NATIVE_WAYLAND", "1", 1);
        CHECK(wayland_editor());
        old ? setenv("VTI_NATIVE_WAYLAND", keep.c_str(), 1) : unsetenv("VTI_NATIVE_WAYLAND");
    }
    // review item 38: what the service or sign-in reads was said to wait for the next start of the plug-in
    for (auto &o : opts) {
        const std::string n = o.name, when = option_when(n);
        const bool plugin = when.find("start of the plug-in") != std::string::npos;
        CHECK(plugin == (n != "free-midi-in" && n != "midi-signin" && n != "ctrl-cc" && n != "snow-idle-slow" &&
                         n != "update-check" && n != "update-check-rc"));
        const std::string line = std::string(o.title) + ": off - " + when + ".";
        CHECK(fit_text(line, 107) == line); // the skin's status line
    }
    // update-check-rc (0.8.46, #71): the update check also offers test builds (pre-releases), OFF by default; the
    // Control Center's own job like update-check, and the hint says it needs the update check
    CHECK(std::string(opts[14].name) == "update-check-rc" && !opts[14].default_on && !plugin_option("update-check-rc"));
    CHECK(std::string(opts[14].hint).find("Check for updates") != std::string::npos);
    CHECK(!option_applies_at_once("update-check-rc"));
    // ctrl-cc (0.8.46, #70, E629): the Virus' panel as CCs on the Synth port, OFF by default, read by the broker at its
    // start (not the plug-in, not at once); the hint names the channels
    CHECK(std::string(opts[13].name) == "ctrl-cc" && std::string(opts[13].file) == "ctrl-cc.on");
    CHECK(!opts[13].default_on && !plugin_option("ctrl-cc") && !option_applies_at_once("ctrl-cc"));
    CHECK(std::string(opts[13].hint).find("14") != std::string::npos);
    // midi-signin (0.8.46, #65, user 2026-12-07): the ports from sign-in for MIDI-only use, OFF by default (no
    // process stays at sign-in), read by the Windows port helper at sign-in, so not at once
    CHECK(std::string(opts[12].name) == "midi-signin" && !opts[12].default_on && !plugin_option("midi-signin"));
    CHECK(std::string(opts[12].hint).find("sign-in") != std::string::npos);
    CHECK(!option_applies_at_once("midi-signin"));
    // free-midi-in (0.8.46, #64, E614, user 2026-12-06; all OS since 2026-12-11, #65): OFF by default (the Virus is then no ALSA card),
    // read by the broker when a session ends, so no plug-in restart; the hint says the price
    CHECK(std::string(opts[11].name) == "free-midi-in" && !opts[11].default_on && !plugin_option("free-midi-in"));
    CHECK(std::string(opts[11].hint).find("sound card") != std::string::npos);
    CHECK(option_applies_at_once("free-midi-in"));
    // midi-preview (0.8.46, #65, user 2026-12-05): Windows MIDI ports with Microsoft's preview copy of the Windows MIDI
    // Services API until Windows ships its own; OFF by default, read by the port helper at its start (not the
    // plug-in, not at once), and the hint names the preview and where it comes from
    CHECK(std::string(opts[10].name) == "midi-preview" && std::string(opts[10].file) == "midi-preview.on");
    CHECK(!opts[10].default_on && !plugin_option("midi-preview"));
    CHECK(std::string(opts[10].hint).find("preview") != std::string::npos &&
          std::string(opts[10].hint).find("Microsoft") != std::string::npos);
    CHECK(!option_applies_at_once("midi-preview"));
    // keep-rest (E589, 0.8.44, #37, user 2026-11-24): after a Play the timeline may stay behind inside the stamp lead
    // instead of correcting on the first notes; ON by default, keep-rest.off switches it off (live notes then never
    // pay the kept rest); the hint says the price
    CHECK(std::string(opts[9].name) == "keep-rest" && std::string(opts[9].file) == "keep-rest.off");
    CHECK(opts[9].default_on && plugin_option("keep-rest"));
    CHECK(std::string(opts[9].hint).find("ms") != std::string::npos);
    CHECK(!option_applies_at_once("keep-rest"));
    // snow-idle-slow (0.8.42, #42, user 2026-11-17): a Snow that only idles is asked every 4 ms instead of every 1 ms
    // after a quiet second; OFF by default, read by the broker (not the plug-in), and the hint says the price
    CHECK(std::string(opts[8].name) == "snow-idle-slow" && std::string(opts[8].file) == "snow-idle-slow.on");
    CHECK(!opts[8].default_on && !plugin_option("snow-idle-slow"));
    CHECK(std::string(opts[8].hint).find("Snow") != std::string::npos &&
          std::string(opts[8].hint).find("ms") != std::string::npos);
    CHECK(option_applies_at_once("snow-idle-slow") && !option_applies_at_once("live-notes"));
    // update-check (0.8.42, user 2026-11-15): the Control Center asks GitHub once a day for the latest release, OFF
    // by default (opt-in, no telemetry); the hint says what is sent
    CHECK(std::string(opts[7].name) == "update-check" && std::string(opts[7].file) == "update-check.on");
    CHECK(!opts[7].default_on && !plugin_option("update-check"));
    CHECK(std::string(opts[7].hint).find("GitHub") != std::string::npos);
    // live-later (E519, 0.8.41): played notes stamped a little later so the Virus always meets them, OFF by default
    // (off = the timing as the original, E524 (4)); live-later.on switches it on
    CHECK(std::string(opts[6].name) == "live-later" && std::string(opts[6].file) == "live-later.on");
    CHECK(!opts[6].default_on && !plugin_option("live-later"));
    // plugin-log (0.8.41): the plug-in's log for bug reports, ON by default; diag.off switches it off, so the plug-in's
    // own Options page can do it (the user is told on What's New and the welcome page)
    CHECK(std::string(opts[5].name) == "plugin-log" && std::string(opts[5].file) == "diag.off");
    CHECK(opts[5].default_on && plugin_option("plugin-log") == plugin_log_enabled());
    // low-latency (E496, 0.8.41): the experimental lower lead, OFF by default; low-latency.on switches it on
    CHECK(std::string(opts[4].name) == "low-latency" && std::string(opts[4].file) == "low-latency.on");
    CHECK(!opts[4].default_on);
    CHECK(!plugin_option("low-latency"));
    // the Control Center's Options page (0.8.41) shows a title and a one-line explanation per option
    for (auto &o : opts)
        CHECK(o.title && *o.title && o.hint && *o.hint);
    // slip-restart (E488, 0.8.41): on by default, the Control Center switch writes slip-restart.off
    CHECK(std::string(opts[3].name) == "slip-restart" && std::string(opts[3].file) == "slip-restart.off");
    CHECK(opts[3].default_on);
    CHECK(plugin_option("slip-restart"));
    // the macOS libusb audio (E511, #37) is no Options page switch: only the separate libusb package writes its file
    for (auto &o : opts)
        CHECK(std::string(o.name) != "mac-usb-audio");
    CHECK(!plugin_option("mac-usb-audio"));
    CHECK(!mac_usb_audio());
    fs::create_directories(h.dir / ".local/share/virus-ti-native");
    std::ofstream(h.dir / ".local/share/virus-ti-native/mac-usb-audio.on").put('\n');
    CHECK(mac_usb_audio());
    fs::remove(h.dir / ".local/share/virus-ti-native/mac-usb-audio.on");
    CHECK(!mac_usb_audio());
    // since rc6 the plug-in restarts it on macOS too (#37: 9 of 22 starts slipped on a Catalina Mac), so no option text
    // may say it is Linux and Windows only or only logged on a Mac
    for (const char *t : {opts[3].label, opts[3].hint})
        CHECK(std::string(t).find("Linux") == std::string::npos && std::string(t).find("only logged") == std::string::npos);
    CHECK(std::string(opts[0].name) == "outdelay-changes" && std::string(opts[0].file) == "outdelay-changes.on");
    CHECK(std::string(opts[1].name) == "timing-classic" && std::string(opts[1].file) == "timing-classic.on");
    // live-notes is on by default since 0.8.39 (the original's VST3 does it always, E400/E402; user 2026-11-08): its
    // file switches it OFF
    CHECK(std::string(opts[2].name) == "live-notes" && std::string(opts[2].file) == "live-notes.off");
    CHECK(opts[2].default_on && !opts[0].default_on && !opts[1].default_on);
    CHECK(plugin_option("live-notes")); // on without any file
    std::string e0;
    CHECK(set_plugin_option("live-notes", false, e0) && !plugin_option("live-notes"));
    CHECK(setting("live-notes") == "off");
    CHECK(set_plugin_option("live-notes", true, e0) && plugin_option("live-notes"));
    CHECK(setting("live-notes").empty());
    CHECK(!plugin_option("outdelay-changes"));
    std::string err;
    CHECK(set_plugin_option("outdelay-changes", true, err) && plugin_option("outdelay-changes"));
    CHECK(setting("outdelay-changes") == "on");
    CHECK(!fs::exists(h.dir / ".local/share/virus-ti-native/outdelay-changes.on")); // no flag files any more
    CHECK(!plugin_option("timing-classic")); // independent
    CHECK(set_plugin_option("outdelay-changes", false, err) && !plugin_option("outdelay-changes"));
    CHECK(!set_plugin_option("no-such-option", true, err) && !err.empty());
    CHECK(!plugin_option("no-such-option"));
}

// #70/#64 (E643): free-midi-in unlinks the Virus, ctrl-cc needs it linked the whole time; switching one on switches
// the other off, in the same settings write
TEST(diag_free_midi_in_and_ctrl_cc_exclude_each_other)
{
    Home h("vtester");
    std::string err;
    CHECK(set_plugin_option("free-midi-in", true, err) && plugin_option("free-midi-in"));
    CHECK(set_plugin_option("ctrl-cc", true, err) && plugin_option("ctrl-cc") && !plugin_option("free-midi-in"));
    CHECK(set_plugin_option("free-midi-in", true, err) && plugin_option("free-midi-in") && !plugin_option("ctrl-cc"));
    CHECK(set_plugin_option("free-midi-in", false, err) && !plugin_option("free-midi-in") && !plugin_option("ctrl-cc"));
    CHECK(std::string(option_excludes("ctrl-cc")) == "free-midi-in" && std::string(option_excludes("free-midi-in")) == "ctrl-cc");
    CHECK(option_excludes("live-notes") == nullptr);
    // the status message names the option that really went off with it, whole in the Access look's 107 characters
    std::string state;
    CHECK(set_plugin_option("ctrl-cc", true, err, &state) && state == "Panel as MIDI controller: on");
    CHECK(set_plugin_option("free-midi-in", true, err, &state));
    CHECK(state == "Keys and MIDI In play the Virus: on, Panel as MIDI controller: off");
    std::string line = state + " - " + option_when("free-midi-in") + ".";
    CHECK(fit_text(line, 107) == line);
    CHECK(set_plugin_option("ctrl-cc", true, err, &state));
    CHECK(state == "Panel as MIDI controller: on, Keys and MIDI In play the Virus: off");
    line = state + " - " + option_when("ctrl-cc") + ".";
    CHECK(fit_text(line, 107) == line);
    CHECK(set_plugin_option("ctrl-cc", false, err, &state) && state == "Panel as MIDI controller: off");
}

TEST(diag_tail_file)
{
    Home h("vtester");
    CHECK(tail_file((h.dir / "missing.log").string(), 10).empty());
    fs::path small = h.dir / "small.log";
    std::ofstream(small) << "one\r\ntwo\nthree\n";
    auto t = tail_file(small.string(), 2);
    CHECK(t.size() == 2 && t[0] == "two" && t[1] == "three"); // the last n, CR removed
    CHECK(tail_file(small.string(), 10).size() == 3 && tail_file(small.string(), 10)[0] == "one");
    // a long log: only its end is read, the partial first line of that window is dropped
    fs::path big = h.dir / "big.log";
    {
        std::ofstream o(big);
        for (int i = 0; i < 20000; i++)
            o << "line " << i << " " << std::string(50, 'x') << "\n";
    }
    auto b = tail_file(big.string(), 3);
    CHECK(b.size() == 3 && b[2].rfind("line 19999 ", 0) == 0 && b[0].rfind("line 19997 ", 0) == 0);
}

TEST(diag_anonymize)
{
    Home h("vtester");
    const std::string home = h.dir.string();
    std::string alt = home; // the same path with backslashes (Windows-style paths in logs)
    for (auto &c : alt)
        c = c == '/' ? '\\' : c;
    std::string in = "cache " + home + "/cache, wine " + alt + "\\drive_c, owner vtester, other text";
    std::string out = anonymize(in);
    CHECK(out.find(home) == std::string::npos && out.find(alt) == std::string::npos);
    CHECK(out.find("~/cache") != std::string::npos && out.find("~\\drive_c") != std::string::npos);
    CHECK(out.find("owner <user>") != std::string::npos && out.find("other text") != std::string::npos);
    {
        Home shortname("ab"); // a very short user name is left alone (it would hit ordinary words)
        CHECK(anonymize("about ab").find("<user>") == std::string::npos);
    }
}

// the log is on for everyone since 0.8.41, so it must not grow without end: over the limit diag.log becomes diag.log.1
// (an older .1 is replaced), at most about two limits on disk
TEST(diag_rotate_log)
{
    Home h("vtester");
    fs::path log = h.dir / "diag.log", old = h.dir / "diag.log.1";
    CHECK(!rotate_log(log.string(), 100)); // missing: nothing to do
    std::ofstream(log) << std::string(100, 'a');
    CHECK(!rotate_log(log.string(), 100) && fs::exists(log)); // at the limit: kept
    std::ofstream(log, std::ios::app) << "b";
    CHECK(rotate_log(log.string(), 100) && !fs::exists(log) && fs::file_size(old) == 101);
    std::ofstream(log) << std::string(150, 'c');
    CHECK(rotate_log(log.string(), 100) && fs::file_size(old) == 150); // the older .1 is replaced
    CHECK(kPluginLogLimit >= 1000000 && kPluginLogLimit <= 8000000);
}

TEST(diag_collect_logs)
{
    Home h("vtester");
    std::string err;
    CHECK(set_plugin_log(true, err));
    fs::create_directories(plugin_dir()); // "on" writes no file since 0.8.41; the plug-in makes its folder itself
    {
        std::ofstream o(plugin_log_path());
        o << "Virus TI native: cache " << h.dir.string() << "/x\n" << "Virus ready after 3.8 s\n";
    }
    fs::path out = h.dir / "report.txt";
    CHECK(collect_logs(out.string(), "0.0.1", err));
    std::ifstream f(out);
    std::string all((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    CHECK(all.find("TI Revive logs") == 0 && all.find("Control Center 0.0.1 on Linux") != std::string::npos);
    CHECK(all.find("Plug-in log ON") != std::string::npos && all.find("Virus ready after 3.8 s") != std::string::npos);
    CHECK(all.find(h.dir.string()) == std::string::npos && all.find("cache ~/x") != std::string::npos);
    CHECK(all.find("--- broker log") != std::string::npos);
    // right after a rotation diag.log is short: the end of diag.log.1 comes first, so the report keeps its context
    {
        std::ofstream(plugin_log_path() + ".1") << "older line\n";
        std::ofstream(plugin_log_path()) << "newer line\n";
        CHECK(collect_logs(out.string(), "0.0.1", err));
        std::ifstream g(out);
        std::string r((std::istreambuf_iterator<char>(g)), std::istreambuf_iterator<char>());
        const size_t a = r.find("older line"), b = r.find("newer line");
        CHECK(a != std::string::npos && b != std::string::npos && a < b);
    }
    // #41: a report pasted into GitHub is cut off after 65 kB, so the transport lines stand before the long log too
    {
        std::ofstream(plugin_log_path()) << "transport: Play at beat 0.000\nother line\n";
        CHECK(collect_logs(out.string(), "0.0.1", err));
        std::ifstream g(out);
        std::string r((std::istreambuf_iterator<char>(g)), std::istreambuf_iterator<char>());
        const size_t head = r.find("--- transport"), line = r.find("transport: Play"), log = r.find("--- plug-in diag.log");
        CHECK(head != std::string::npos && head < line && line < log);
        CHECK(r.find("other line") > log && r.find("transport: Play", log) != std::string::npos);
    }
    // switched off: the header says how to switch it on again
    CHECK(set_plugin_log(false, err) && collect_logs(out.string(), "0.0.1", err));
    {
        std::ifstream g(out);
        std::string r((std::istreambuf_iterator<char>(g)), std::istreambuf_iterator<char>());
        CHECK(r.find("Plug-in log OFF (switch it on on the Options page") != std::string::npos);
    }
    // a folder as the target: cannot be written
    err.clear();
    CHECK(!collect_logs(h.dir.string(), "0.0.1", err) && !err.empty());
#ifdef __linux__ // a full disk shows when the last buffer is written (review item 41)
    err.clear();
    const std::string path = getenv("PATH") ? getenv("PATH") : "";
    setenv("PATH", "/nonexistent", 1); // no journalctl: the text then fits in the stream's buffer
    fs::remove(plugin_log_path());
    CHECK(!collect_logs("/dev/full", "0.0.1", err) && !err.empty());
    setenv("PATH", path.c_str(), 1);
#endif
}

// a settings file that cannot be read or replaced (here: a folder with something in it sits at its name) is reported,
// so the Control Center does not show a switch as changed when it is not
TEST(diag_flag_file_errors)
{
    Home h("vtester");
    const fs::path f = fs::path(plugin_dir()) / "settings";
    fs::create_directories(f);
    std::ofstream(f / "inside").put('\n');
    std::string err;
    CHECK(!set_plugin_option("outdelay-changes", true, err) && !err.empty());
    err.clear();
    CHECK(!set_plugin_option("outdelay-changes", false, err) && !err.empty());
    CHECK(fs::exists(f / "inside"));
    CHECK(!plugin_option("outdelay-changes") && plugin_option("live-notes")); // unreadable: the defaults
}

// the settings file (0.8.46, user 2026-12-01): one key=value line each instead of a file per choice
TEST(settings_text_format)
{
    const Settings s = parse_settings("# comment\nlive-notes=off\r\n\nno line\n=x\nui-zoom=1.5\nlast=a=b\n");
    CHECK(s.size() == 3 && s.at("live-notes") == "off" && s.at("ui-zoom") == "1.5" && s.at("last") == "a=b");
    CHECK(parse_settings(settings_text(s)) == s);
    CHECK(settings_text({{"a", ""}, {"b", "1"}}).find("a=") == std::string::npos); // empty = not set
}

// the files of 0.8.45 and older are taken in at the first read and removed; what they meant stays
TEST(settings_take_in_the_old_files)
{
    Home h("vtester");
    const fs::path d = plugin_dir();
    fs::create_directories(d);
    for (const char *f : {"live-notes.off", "low-latency.on", "diag.off", "skin-modern.on"})
        std::ofstream(d / f).put('\n');
    std::ofstream(d / "ui-zoom") << "1.59427\n";
    std::ofstream(d / "usb-io") << "2\n";
    std::ofstream(d / "info-page.state") << "welcome=off\nnews=on\nlast=0.8.45\nlog=seen\n";
    std::ofstream(d / "setup-tips.seen") << "reaper/a\nreaper/b\n";
    std::ofstream(d / "mac-usb-audio.on").put('\n'); // the libusb package's, no user choice: stays
    std::ofstream(d / "diag.on").put('\n');          // the ASIO driver's log switch: stays
    const Settings s = load_settings();
    CHECK(s.at("live-notes") == "off" && s.at("low-latency") == "on" && s.at("plugin-log") == "off");
    CHECK(s.at("skin-modern") == "on" && s.at("ui-zoom") == "1.59427" && s.at("usb-io") == "2");
    CHECK(s.at("welcome") == "off" && s.at("news-seen") == "0.8.45" && s.at("log-notice") == "seen");
    CHECK(!s.count("whats-new"));
    CHECK(s.at("tips-seen") == "reaper/a,reaper/b");
    for (const char *f : {"live-notes.off", "low-latency.on", "diag.off", "skin-modern.on", "ui-zoom", "usb-io",
                          "info-page.state", "setup-tips.seen"})
        CHECK(!fs::exists(d / f));
    CHECK(fs::exists(d / "mac-usb-audio.on") && fs::exists(d / "diag.on"));
    CHECK(load_settings() == s); // read from the file now
    CHECK(!plugin_option("live-notes") && plugin_option("low-latency") && !plugin_log_enabled());
    // an old file left by a downgrade wins over the file, and a change wins over both
    std::ofstream(d / "live-later.on").put('\n');
    std::ofstream(d / "low-latency.on").put('\n');
    std::string err;
    CHECK(set_settings({{"low-latency", ""}}, err));
    CHECK(setting("live-later") == "on" && setting("low-latency").empty());
    CHECK(!fs::exists(d / "live-later.on") && !fs::exists(d / "low-latency.on"));
}

// review finding 18: the ~25 old files are looked for once per process, not at every read; an old file that appears
// later (a downgrade) is taken in by the next set (it looks again under the lock) or the next start
TEST(settings_old_files_looked_for_once)
{
    Home h("vtester");
    const fs::path d = plugin_dir();
    CHECK(load_settings().empty());
    fs::create_directories(d);
    std::ofstream(d / "live-notes.off").put('\n');
    CHECK(load_settings().empty() && fs::exists(d / "live-notes.off"));
    std::string err;
    CHECK(set_settings({{"ui-zoom", "2"}}, err));
    CHECK(setting("live-notes") == "off" && !fs::exists(d / "live-notes.off"));
    std::ofstream(d / "usb-io") << "2\n";
    settings_look_for_old_files_again(); // as at the next start
    CHECK(setting("usb-io") == "2" && !fs::exists(d / "usb-io"));
}

// set_settings changes only the keys it gets; the rest of the file stays
TEST(settings_change_keeps_the_rest)
{
    Home h("vtester");
    std::string err;
    CHECK(set_settings({{"ui-zoom", "2"}, {"usb-io", "1"}}, err));
    CHECK(set_settings({{"usb-io", ""}, {"tips-seen", "x/y"}}, err));
    const Settings s = load_settings();
    CHECK(s.size() == 2 && s.at("ui-zoom") == "2" && s.at("tips-seen") == "x/y");
    CHECK(setting("nothing").empty());
    // no temp file is left next to it
    int files = 0;
    for (auto &e : fs::directory_iterator(plugin_dir()))
        files += e.is_regular_file();
    CHECK(files == 1);
}

// review finding 11: two writers at once (two plug-in processes, plug-in + Control Center) each read, change and
// write the whole file; without a lock one overwrites the other's change
TEST(settings_two_writers_lose_nothing)
{
    Home h("vtester");
    const auto writer = [](const char *prefix) {
        std::string err;
        for (int i = 0; i < 100; i++)
            set_settings({{prefix + std::to_string(i), "1"}}, err);
    };
    std::thread a(writer, "a"), b(writer, "b");
    a.join();
    b.join();
    CHECK(load_settings().size() == 200);
    CHECK(!fs::exists(fs::path(plugin_dir()) / "settings.lock"));
}

// ... and the first read's take-in of the old files races a set from another process: both read the file without
// the old values, the later write must still keep them (the old files are gone by then)
TEST(settings_take_in_races_a_set)
{
    Home h("vtester");
    const fs::path d = plugin_dir();
    int lost = 0;
    for (int round = 0; round < 30; round++) {
        fs::remove_all(d);
        fs::create_directories(d);
        std::ofstream(d / "ui-zoom") << "1.5\n";
        settings_look_for_old_files_again();
        std::thread a([] { load_settings(); });
        std::thread b([] {
            std::string err;
            set_settings({{"usb-io", "1"}}, err);
        });
        a.join();
        b.join();
        const Settings s = load_settings();
        lost += !s.count("ui-zoom") || !s.count("usb-io");
    }
    CHECK(lost == 0);
}

// the boundaries of anonymize(): a home folder of "/" (e.g. a service account) is not replaced, or every slash in the
// report would become "~"; a user name of 3 characters is replaced (only 1-2 are too short)
TEST(diag_anonymize_boundaries)
{
    Home h("bob");
    CHECK(anonymize("owner bob") == "owner <user>");
    setenv("HOME", "/", 1);
    CHECK(anonymize("/usr/lib/x") == "/usr/lib/x");
    setenv("HOME", h.dir.string().c_str(), 1);
}

#ifndef __APPLE__
// Linux reads the broker's log from the user journal: each line arrives with its line end (LF, or CR LF), which goes,
// and nothing else of the line; the last line may come without one. A stand-in journalctl in PATH prints known lines.
TEST(diag_broker_log_tail_line_ends)
{
    Home h("vtester");
    const fs::path bin = h.dir / "bin";
    fs::create_directories(bin);
    {
        std::ofstream o(bin / "journalctl");
        o << "#!/bin/sh\nprintf 'one\\r\\ntwo\\n\\nlast'\n";
    }
    fs::permissions(bin / "journalctl", fs::perms::owner_all);
    const char *p = getenv("PATH");
    const std::string old_path = p ? p : "";
    setenv("PATH", bin.string().c_str(), 1);
    const std::vector<std::string> lines = broker_log_tail(10);
    p ? setenv("PATH", old_path.c_str(), 1) : unsetenv("PATH");
    CHECK((lines == std::vector<std::string>{"one", "two", "", "last"}));
}
#endif

// audit 2026-11-17 #6: the libusb package's root service logs into a folder only root can write; a fixed file in
// /tmp, which the user's broker creates first, let a symlink point root's log at any file. The user's own broker
// (not root) keeps /tmp. Nerd mode and the bug report read the one that runs.
TEST(diag_mac_broker_log_of_the_root_service_is_not_in_tmp)
{
    CHECK(mac_broker_log(false, 501) == "/tmp/tirevive-broker-501.log"); // the user's own file (C3)
    CHECK(mac_broker_log(true, 501) == "/Library/Logs/TI Revive/tirevive-broker.log");
}

// review B24: without a plug-in folder (HOME not set) nothing is written to the current directory, the calls fail
TEST(diag_no_plugin_dir_writes_nothing)
{
    Home h("vtester");
    const fs::path cwd = fs::current_path();
    fs::current_path(h.dir);
    unsetenv("HOME");
    std::string err;
    CHECK(plugin_dir().empty() && plugin_log_path().empty());
    CHECK(!set_plugin_log(false, err) && !err.empty());
    err.clear();
    CHECK(!set_plugin_option("outdelay-changes", true, err) && !err.empty());
    CHECK(!write_update_state(UpdateState{}));
    fs::current_path(cwd);
    CHECK(fs::is_empty(h.dir));
}

// review B23: the check's answer goes into update.txt as it is when the answer comes (up to ~20 s later): what the
// plug-in wrote meanwhile (the version its note was shown for) is kept, not overwritten by the copy read at the start
TEST(updatecheck_result_keeps_what_the_plugin_wrote)
{
    Home h("vtester");
    UpdateState before;
    before.latest = "0.8.43";
    CHECK(write_update_state(before));
    UpdateState answer = read_update_state(); // the thread's copy at its start
    answer.checked = 1794700000, answer.latest = "0.8.44";
    UpdateState plugin = read_update_state(); // meanwhile the plug-in shows its note
    plugin.seen = "0.8.43";
    CHECK(write_update_state(plugin));
    CHECK(store_update_result(answer));
    const UpdateState now = read_update_state();
    CHECK(now.checked == 1794700000 && now.latest == "0.8.44" && now.seen == "0.8.43");
}

// review B25: local time through localtime_r / localtime_s (localtime's static buffer is shared between threads),
// and a time it cannot convert gives the fallback instead of strftime on a null pointer
TEST(diag_local_time)
{
    CHECK(local_time("%Y", 86400 * 365).size() == 4);
    CHECK(local_time("%Y-%m-%d", (time_t)LLONG_MAX) == "undated");
    CHECK(local_time("%Y", (time_t)LLONG_MAX, "x") == "x");
}

// review B26: switching a flag off reports a folder it cannot look into (exists() failing counted as "not there")
TEST(diag_flag_off_reports_an_unreadable_folder)
{
    Home h("vtester");
    std::string err;
    CHECK(set_plugin_option("outdelay-changes", true, err));
    const fs::path dir = plugin_dir();
    fs::permissions(dir, fs::perms::none);
    std::error_code ec;
    (void)fs::exists(dir / "x", ec);
    const bool locked = (bool)ec; // root looks into every folder
    err.clear();
    const bool ok = set_plugin_option("outdelay-changes", false, err);
    fs::permissions(dir, fs::perms::owner_all);
    if (!locked)
        SKIP("this user reads every folder");
    CHECK(!ok && !err.empty());
}

// the check itself (coverage 2026-11-28): stand-in curl/wget scripts alone on PATH, so no real tool and no network
namespace {
struct FakeTools {
    std::string old_path;
    fs::path dir;
    explicit FakeTools(const fs::path &home) : old_path(getenv("PATH") ? getenv("PATH") : ""), dir(home / "bin")
    {
        fs::create_directories(dir);
        setenv("PATH", dir.string().c_str(), 1);
    }
    ~FakeTools() { setenv("PATH", old_path.c_str(), 1); }
    void tool(const char *name, const std::string &body) // shell builtins only: PATH has nothing else
    {
        const fs::path p = dir / name;
        std::ofstream(p) << "#!/bin/sh\n" << body << "\n";
        fs::permissions(p, fs::perms::owner_all);
    }
};
const char *kRelease = R"(printf '%s' '{"tag_name":"v0.8.99","prerelease":false}')";
} // namespace

TEST(updatecheck_run_reads_the_answer_of_curl)
{
    Home h("vtester");
    FakeTools t(h.dir);
    t.tool("curl", kRelease);
    UpdateState s;
    std::string err;
    CHECK(run_update_check(s, err) && err.empty());
    CHECK(s.latest == "0.8.99" && s.checked > 0);
}

TEST(updatecheck_run_errors_say_why)
{
    Home h("vtester");
    FakeTools t(h.dir);
    UpdateState s;
    std::string err;
    t.tool("curl", "exit 22"); // curl -f on an HTTP error
    CHECK(!run_update_check(s, err) && err == "no answer" && s.latest.empty());
    t.tool("curl", R"(printf '%s' '{"message":"API rate limit exceeded"}')");
    err.clear();
    CHECK(!run_update_check(s, err) && err == "an answer without a release" && s.checked == 0);
}

// #71: with "update-check-rc" on, the releases list is asked for (newest non-draft, rc allowed) and its "New in"
// text kept; off, /releases/latest as before, so a user on a final release never gets an rc
TEST(updatecheck_run_test_builds_only_with_the_option)
{
    Home h("vtester");
    FakeTools t(h.dir);
    t.tool("curl", R"(case "$*" in
*per_page=10*) printf '%s' '[{"tag_name":"v0.8.99-rc2","prerelease":true,"draft":false,"body":"**New in 0.8.99: news.**"},{"tag_name":"v0.8.98","prerelease":false}]' ;;
*releases/latest*) printf '%s' '{"tag_name":"v0.8.98","prerelease":false,"body":"**New in 0.8.98: older news.**"}' ;;
esac)");
    UpdateState s;
    std::string err;
    CHECK(run_update_check(s, err) && s.latest == "0.8.98" && s.newin == "New in 0.8.98: older news.");
    CHECK(set_plugin_option("update-check-rc", true, err));
    CHECK(run_update_check(s, err) && s.latest == "0.8.99-rc2" && s.newin == "New in 0.8.99: news.");
    CHECK(store_update_result(s) && read_update_state().newin == "New in 0.8.99: news.");
}

#ifndef __APPLE__
TEST(updatecheck_run_falls_back_to_wget)
{
    Home h("vtester");
    FakeTools t(h.dir);
    UpdateState s;
    std::string err;
    CHECK(!run_update_check(s, err) && err == "neither curl nor wget found");
    // one try only (review item 47): wget tries 20 times by default, each up to the time limit
    t.tool("wget", "case \"$*\" in *\"-t 1 \"*) ;; *) exit 1 ;; esac\n" + std::string(kRelease));
    err.clear();
    CHECK(run_update_check(s, err) && s.latest == "0.8.99");
}
#endif

// review item 46: the Control Center closed while the check runs. Its thread went on into destroyed statics; now it does
// nothing more once exit() has begun. The child's first atexit handler runs last: time for the thread's answer.
// Before every other test that starts a check: the handler under test is registered by the first one
TEST(updatecheck_exit_during_the_check_stops_it)
{
    Home h("vtester");
    FakeTools t(h.dir);
    t.tool("curl", "/bin/sleep 0.3\n" + std::string(kRelease));
    std::string err;
    CHECK(set_plugin_option("update-check", true, err));
    fflush(nullptr);
    const pid_t pid = fork();
    if (pid == 0) {
        std::atexit([] {
            std::this_thread::sleep_for(std::chrono::milliseconds(1500));
            _exit(update_check_running() && read_update_state().latest.empty() ? 0 : 1);
        });
        start_update_check_if_due(true);
        exit(2);
    }
    int st = -1;
    CHECK(pid > 0 && waitpid(pid, &st, 0) == pid);
    CHECK(WIFEXITED(st) && WEXITSTATUS(st) == 0);
}

TEST(updatecheck_start_writes_the_answer_only_when_switched_on)
{
    Home h("vtester");
    FakeTools t(h.dir);
    t.tool("curl", kRelease);
    CHECK(!start_update_check_if_due(true)); // option off (the default): no thread started at all
    CHECK(!update_check_running());
    CHECK(read_update_state().latest.empty());
    std::string err;
    CHECK(set_plugin_option("update-check", true, err));
    CHECK(start_update_check_if_due(true));
    // the check runs on its own thread: wait until it has ended (not a fixed time), before HOME and PATH go back
    for (int i = 0; i < 5000 && update_check_running(); i++)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    CHECK(!update_check_running());
    CHECK(read_update_state().latest == "0.8.99");
}

// review 2026-12-10 #7: "Include test builds" switched while a check runs was lost until the next day (a second
// start is refused while one runs). The check thread asks again with the option as it is after its check.
TEST(updatecheck_option_switched_during_the_check_is_checked_again)
{
    Home h("vtester");
    FakeTools t(h.dir);
    std::string err;
    CHECK(set_plugin_option("update-check", true, err));
    std::string rc_off; // the settings file with "update-check-rc" off
    {
        std::ifstream f(plugin_file("settings"));
        rc_off.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    CHECK(!rc_off.empty() && rc_off.find('\'') == std::string::npos);
    CHECK(set_plugin_option("update-check-rc", true, err));
    // the user switches test builds off while GitHub's list is on its way
    t.tool("curl", "case \"$*\" in\n*per_page=10*) printf '%s' '" + rc_off + "' > '" + plugin_file("settings") +
                       "'; printf '%s' '[{\"tag_name\":\"v0.8.99-rc2\",\"prerelease\":true,\"draft\":false}]' ;;\n"
                       "*releases/latest*) printf '%s' '{\"tag_name\":\"v0.8.98\",\"prerelease\":false}' ;;\nesac");
    CHECK(start_update_check_if_due(true));
    for (int i = 0; i < 5000 && update_check_running(); i++)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    CHECK(!update_check_running());
    CHECK(!plugin_option("update-check-rc"));
    CHECK(read_update_state().latest == "0.8.98");
}

// review 2026-12-10 #8: switching "Include test builds" off left a stored test build offered for ever (with the
// check off nothing replaces it). Off clears it; a final release and what the plug-in wrote stay.
TEST(updatecheck_test_builds_off_clears_a_stored_test_build)
{
    Home h("vtester");
    std::string err;
    CHECK(set_plugin_option("update-check-rc", true, err));
    UpdateState rc;
    rc.checked = 1794700000, rc.latest = "0.8.47-rc1", rc.newin = "New in 0.8.47: news.", rc.seen = "0.8.46";
    CHECK(write_update_state(rc));
    CHECK(set_plugin_option("update-check-rc", false, err));
    const UpdateState now = read_update_state();
    CHECK(now.latest.empty() && now.newin.empty());
    CHECK(now.checked == 1794700000 && now.seen == "0.8.46");
    UpdateState fin = rc;
    fin.latest = "0.8.47";
    CHECK(write_update_state(fin));
    CHECK(set_plugin_option("update-check-rc", true, err) && set_plugin_option("update-check-rc", false, err));
    CHECK(read_update_state().latest == "0.8.47" && read_update_state().newin == "New in 0.8.47: news.");
}

TEST(updatecheck_os_family_names_this_system)
{
#ifdef __APPLE__
    CHECK(std::string(os_family()) == "macOS");
#else
    CHECK(std::string(os_family()) == "Linux");
#endif
}
#else
// Windows: a profile folder with a long name or a space also appears in its 8.3 form (%TEMP% is handed out that way),
// and anonymize() must take that out too (audit 2026-11-29 #15)
#include "check.h"
#include "cc/diag.h"
#include "model/utf8.h"
#include <cstdlib>
#include <filesystem>
#include <windows.h>
using namespace vti::cc;
namespace fs = std::filesystem;

TEST(diag_anonymize_windows_short_profile_path)
{
    const fs::path dir = fs::temp_directory_path() / L"tirevive long profile name";
    fs::create_directories(dir);
    wchar_t brief[MAX_PATH];
    const DWORD n = GetShortPathNameW(dir.c_str(), brief, MAX_PATH);
    const std::string full = vti::u8str(dir), shortp = n > 0 && n < MAX_PATH ? vti::u8str(fs::path(brief)) : full;
    const wchar_t *old = _wgetenv(L"USERPROFILE");
    const std::wstring saved = old ? old : L"";
    _wputenv_s(L"USERPROFILE", dir.c_str());
    const std::string out = anonymize("log " + shortp + "\\broker.log, " + full + "\\diag.log");
    _wputenv_s(L"USERPROFILE", saved.c_str());
    std::error_code ec;
    fs::remove_all(dir, ec);
    if (shortp == full)
        SKIP("no 8.3 names on this volume");
    CHECK(out == "log ~\\broker.log, ~\\diag.log");
}
#endif
