// diag.cpp - see diag.h.
#include "diag.h"
#include "controlcenter.h"
#include "settings.h"
#include "updatecheck.h"
#include "model/utf8.h"
#include "devslot.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX // std::max below, not the windows.h macro
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace vti::cc {

namespace fs = std::filesystem;

std::string plugin_dir()
{
    std::string c = cache_dir(); // <plug-in folder>/cache
    return c.empty() ? c : u8str(u8path(c).parent_path());
}

std::string plugin_file(const std::string &name)
{
    const std::string d = plugin_dir();
    return d.empty() ? d : u8str(u8path(d) / u8path(name));
}

std::string plugin_log_path() { return plugin_file("diag.log"); }

std::string local_time(const char *fmt, time_t t, const char *fallback)
{
    struct tm tm {};
#ifdef _WIN32
    const bool ok = localtime_s(&tm, &t) == 0;
#else
    const bool ok = localtime_r(&t, &tm) != nullptr;
#endif
    char buf[64];
    return ok && strftime(buf, sizeof buf, fmt, &tm) > 0 ? std::string(buf) : std::string(fallback);
}

// a marker file that is no user choice (mac-usb-audio.on, written by the libusb package)
static bool flag(const char *file)
{
    std::error_code ec;
    const std::string f = plugin_file(file);
    return !f.empty() && fs::exists(u8path(f), ec);
}

bool plugin_log_enabled() { return plugin_option("plugin-log"); }

bool set_plugin_log(bool on, std::string &error)
{
    if (!set_plugin_option("plugin-log", on, error))
        return false;
    // the switch of 0.8.40 and older goes when the log is switched off, so no file suggests it is still on
    std::error_code ec;
    const fs::path old = u8path(plugin_file("diag.on"));
    if (!on && !fs::remove(old, ec) && ec) { // false without an error: it was not there (review B26: ec decides)
        error = "cannot remove " + u8str(old) + ": " + ec.message();
        return false;
    }
    return true;
}

bool rotate_log(const std::string &path, unsigned long long limit)
{
    std::error_code ec;
    const fs::path f = u8path(path);
    const auto size = fs::file_size(f, ec);
    if (ec || size <= limit)
        return false;
    fs::path old = f;
    old += ".1";
    fs::rename(f, old, ec); // replaces an older .1 (POSIX and Windows' MoveFileEx semantics in std::filesystem)
    return !ec;
}

const std::vector<PluginOption> &plugin_options()
{
    static const std::vector<PluginOption> opts = {
        {"outdelay-changes", "outdelay-changes.on", "Output delays only on change (not at every Play/Stop)", false,
         "Output delays only on change",
         "Sends the parts' output delays only when they change, not at every Play and Stop (a test against the original)."},
        {"timing-classic", "timing-classic.on", "Timing as before 0.8.35 (lead 1024, no safety net)", false,
         "Timing as before 0.8.35", "Lead 1024 and no safety net, as before 0.8.35 (a test; notes can come late)."},
        // on by default since 0.8.39, as the original's VST3 always does it (E400, E402); the file switches it off
        {"live-notes", "live-notes.off", "Notes played live skip the lead, like the original (#30)", true, "Live notes",
         "Notes you play live skip the lead, like the original: about 22 ms instead of 76 ms at 48 kHz (#30)."},
        // on by default since 0.8.41: restart the Virus' audio once when it arrives byte-slipped (slipwatch.h, E488)
        // macOS too since 0.8.41-rc6 (#37: 9 of 22 starts slipped on a Catalina Mac, E510)
        {"slip-restart", "slip-restart.off", "Restart the Virus' audio when it arrives scrambled", true,
         "Restart scrambled audio",
         "When the Virus' audio arrives scrambled (crackle, notes off time), restart it. On a Mac this helps when the "
         "DAW does not use the Virus as its own audio device."},
        // off by default (0.8.41, #30): the lead per host block measured exact on the TI2 (stamprule.h, E496)
        {"low-latency", "low-latency.on", "Lower latency, experimental (#30)", false, "Lower latency (experimental)",
         "About 36-48 ms instead of 76-87 ms at buffers up to 256 (55-59 ms at 512, unchanged above). It leaves "
         "the DAW only about 20 ms: if notes come late, switch it off."},
        // on by default since 0.8.41 (user 2026-11-10): the plug-in's log for bug reports; diag.off switches it off
        {"plugin-log", "diag.off", "Plug-in log for bug reports (stays on this computer)", true, "Plug-in log",
         "Writes what the plug-in does to diag.log on this computer, for bug reports. Nothing is sent anywhere."},
        // off by default (0.8.41, E519): played notes a little later; 128 frames left them up to one 64-frame step
        // apart (E534); 160, tried in 0.8.42, did the same over 5 runs (E539), so 128 stays
        {"live-later", "live-later.on", "Played notes a little later, for an evener rhythm (E519, E539)", false,
         "Even rhythm for played notes",
         "Notes you play live go about 3 ms later, so they come at most about 1.3 ms late (measured on a Mac). Off: "
         "they are stamped like the original's, and one can come 1-3 ms late now and then."},
        // off by default (0.8.42, user 2026-11-15): the Control Center asks GitHub once a day (updatecheck.h); the
        // plug-in only reads the answer from update.txt and never goes online itself
        {"update-check", "update-check.on", "Check once a day for a new TI Revive release (asks GitHub)", false,
         "Check for updates",
         "Once a day the Control Center asks GitHub for the newest release; nothing about you or your setup is "
         "sent. The plug-in then shows a note and a Download entry in its ? menu."},
        // off by default (0.8.42, #42, user 2026-11-17): read by the broker every 2 s (src/broker/idlepace.h), not by
        // the plug-in; macOS and Linux (the Windows broker does not pace the Snow)
        {"snow-idle-slow", "snow-idle-slow.on", "Virus TI Snow: ask less often while it is idle (#42)", false,
         "Snow: less CPU while idle",
         "Virus TI Snow on macOS and Linux: after a quiet second the service asks the Snow for MIDI every 4 ms "
         "instead of every 1 ms. The first message after a pause can then come up to 3 ms later."},
        // on by default (0.8.44, #37, E589, user 2026-11-24): after a Play the timeline may stay behind inside the
        // stamp lead instead of correcting on the first notes; read when a plug-in instance starts
        {"keep-rest", "keep-rest.off", "Clean first notes after Play (#37, E589)", true, "Clean first notes after Play",
         "When the DAW reads ahead at Play, TI Revive keeps the difference instead of correcting it on the first "
         "notes. Notes you play live can then sound up to about 40 ms later until the next correction."},
        // off by default (0.8.46, #65, user 2026-12-05): read by the Windows MIDI port helper at its start
        // (src/midiports-win), not by the plug-in; does nothing once Windows has its own copy of the API
        {"midi-preview", "midi-preview.on", "Windows MIDI ports with Microsoft's preview (#65)", false,
         "Windows MIDI ports (preview)",
         "Windows 11 25H2+: MIDI ports through Microsoft's preview (install its MIDI Tools first, see #65). They "
         "stay until you sign out: closing them can hang Windows' MIDI service."},
        // off by default (0.8.46, #64, E614, user 2026-12-06; all OS since 2026-12-11, #65): read by every broker when
        // it opens the Virus (linkrule.h vti_link_off_at_open), by the Linux broker when a session ends and by
        // `tirevive-broker -free-midi-in-auto` (tirevive-free-midi-in.service at plug-in and login), not by the plug-in
        {"free-midi-in", "free-midi-in.on", "The Virus plays its own keys and MIDI In while no plug-in uses it (#64, #65)",
         false, "Keys and MIDI In play the Virus",
         "Its keys and a keyboard on its MIDI In play the Virus while no plug-in uses it, also while only the MIDI "
         "ports are used. Linux: the Virus is then no sound card or ALSA MIDI port."},
        // off by default (0.8.46, #65, user 2026-12-07): read at sign-in by the port helper (Windows: tirevive-midiports
        // -signin from the Run key of native.wxs; Linux/macOS: tirevive-broker -ports-signin, porthelper.h), not by the
        // plug-in
        {"midi-signin", "midi-signin.on", "MIDI ports from sign-in, for playing the Virus without the plug-in (#65)",
         false, "MIDI ports from sign-in",
         "The MIDI ports are there from sign-in; a program's first note starts TI Revive's service, which lets the "
         "Virus go 30 s after the last one."},
        // off by default (0.8.46, #70, E629): read by the broker at its start (src/broker/ctrlcc.h), not by the
        // plug-in; channels from the settings keys ctrl-cc-ch-a/b/c (no page for them yet)
        {"ctrl-cc", "ctrl-cc.on", "The Virus' panel as MIDI CCs on the Synth port, for other synths (#70)", false,
         "Panel as MIDI controller",
         "Virus knob moves come out of \"TI Revive Synth\" as CCs for MIDI learn: page A on channel 14, B on 15, "
         "C on 16. TI Revive's service then runs from sign-in on."},
        // off by default (0.8.46, #71): the update check (above) also offers test builds; the Control Center's own job
        {"update-check-rc", "update-check-rc.on", "Update check: include test builds (pre-releases, #71)", false,
         "Include test builds",
         "Only with \"Check for updates\" on: test builds (release candidates) count too. What's New in the plug-in's "
         "? menu then names the newest release first."},
        // off by default (0.8.47): Linux, read when an editor opens (viruseditor.h); X11/XWayland without it (E652)
        {"wayland", "wayland.on", "Linux: the editor as a native Wayland window where the DAW offers it (experimental)",
         false, "Native Wayland editor (Linux)",
         "Linux DAWs that embed plug-ins natively on Wayland (Bitwig 6.2) get the editor without XWayland. Off: the "
         "editor opens through X11 (XWayland) as before. Applies when the editor opens next."},
    };
    return opts;
}

bool option_applies_at_once(const std::string &name) { return name == "snow-idle-slow" || name == "free-midi-in"; }

const char *option_when(const std::string &name)
{
    if (name == "free-midi-in")
        return "after the next TI Revive session";
    if (name == "midi-signin" || name == "ctrl-cc")
        return "from the next sign-in or restart";
    if (name == "update-check" || name == "update-check-rc") // the Control Center's own job
        return "when the Control Center opens next";
    return option_applies_at_once(name) ? "TI Revive's service picks it up within a few seconds"
                                        : "from the next start of the plug-in (reload it or restart the DAW)";
}

// free-midi-in unlinks the Virus, ctrl-cc keeps it linked from sign-in on: both on made them take turns (#70, E643)
const char *option_excludes(const std::string &name)
{
    return name == "free-midi-in" ? "ctrl-cc" : name == "ctrl-cc" ? "free-midi-in" : nullptr;
}

static const PluginOption *find_option(const std::string &name)
{
    for (auto &o : plugin_options())
        if (name == o.name)
            return &o;
    return nullptr;
}

bool mac_usb_audio() { return flag("mac-usb-audio.on"); }
bool skin_modern()
{
    const char *e = getenv("VTI_SKIN_MODERN"); // "0": off even when chosen (renders of the original look)
    return e ? strcmp(e, "0") != 0 : setting("skin-modern") == "on";
}

bool wayland_editor()
{
    const char *e = getenv("VTI_NATIVE_WAYLAND"); // "1" on, "0" off, whatever the option says (tests, a quick try)
    return e ? strcmp(e, "0") != 0 : plugin_option("wayland");
}

bool set_skin_modern(bool on, std::string &error) { return set_settings({{"skin-modern", on ? "on" : ""}}, error); }

bool plugin_option(const std::string &name)
{
    const PluginOption *o = find_option(name);
    if (!o)
        return false;
    const std::string v = setting(name);
    return v.empty() ? o->default_on : v == "on";
}

bool set_plugin_option(const std::string &name, bool on, std::string &error, std::string *state)
{
    const PluginOption *o = find_option(name);
    if (!o) {
        error = "unknown option " + name;
        return false;
    }
    // the default is not written, so a later release can change a default the user never touched
    const char *other = on ? option_excludes(name) : nullptr;
    if (state)
        *state = std::string(o->title) + (on ? ": on" : ": off") +
                 (other && plugin_option(other) ? std::string(", ") + find_option(other)->title + ": off" : "");
    if (other) // both are off by default: "" is off
        return set_settings({{name, on == o->default_on ? "" : "on"}, {other, ""}}, error);
    if (!set_settings({{name, on == o->default_on ? "" : on ? "on" : "off"}}, error))
        return false;
    if (name == "update-check-rc" && !on) // #71: off, a stored test build would stay offered with the check off
        clear_test_build_offer();
    return true;
}

std::string mac_broker_log(bool usb_audio, unsigned uid)
{
    // the root service's log must not sit in /tmp: the user's broker creates that file first, and a symlink there
    // made root append to any file (audit 2026-11-17 #6); postinstall creates the folder root:wheel 755
    if (usb_audio)
        return "/Library/Logs/TI Revive/tirevive-broker.log";
    char log[64];
    vti_broker_log_path(log, sizeof log, uid, "");
    return log;
}

#if defined(_WIN32) || defined(__APPLE__) // Linux: the journal
static std::string broker_log_file()
{
#ifdef _WIN32
    const std::string t = u8env("TEMP");
    return t.empty() ? std::string() : t + "\\tirevive-broker.log";
#else
    return mac_broker_log(mac_usb_audio(), (unsigned)getuid());
#endif
}
#endif

std::string broker_log_location()
{
#if defined(_WIN32) || defined(__APPLE__)
    return broker_log_file();
#else
    return "journalctl --user -u tirevive-broker";
#endif
}

std::vector<std::string> tail_file(const std::string &path, size_t n)
{
    std::ifstream f(u8path(path), std::ios::binary);
    if (!f)
        return {};
    // only the end of a long log: diag.log can grow to many MB
    f.seekg(0, std::ios::end);
    std::streamoff size = f.tellg(), from = std::max<std::streamoff>(0, size - (std::streamoff)(n * 400 + 4096));
    f.seekg(from);
    std::deque<std::string> lines;
    std::string l;
    if (from > 0)
        std::getline(f, l); // a partial first line
    while (std::getline(f, l)) {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        lines.push_back(l);
        if (lines.size() > n)
            lines.pop_front();
    }
    return {lines.begin(), lines.end()};
}

std::vector<std::string> broker_log_tail(size_t n)
{
#if defined(_WIN32) || defined(__APPLE__)
    return tail_file(broker_log_file(), n);
#else
    std::string cmd = "journalctl --user -u tirevive-broker -o cat --no-pager -n " + std::to_string(n) + " 2>/dev/null";
    std::vector<std::string> lines;
    if (FILE *p = popen(cmd.c_str(), "r")) {
        char buf[1024];
        while (fgets(buf, sizeof buf, p)) {
            std::string l(buf);
            while (!l.empty() && (l.back() == '\n' || l.back() == '\r'))
                l.pop_back();
            lines.push_back(l);
        }
        pclose(p);
    }
    return lines;
#endif
}

static void replace_all(std::string &s, const std::string &from, const std::string &to)
{
    if (from.empty())
        return;
    for (size_t i = s.find(from); i != std::string::npos; i = s.find(from, i + to.size()))
        s.replace(i, from.size(), to);
}

std::string anonymize(const std::string &text)
{
    std::string s = text;
    std::vector<std::string> homes, users;
#ifdef _WIN32
    // both spellings: TI Revive's own lines are UTF-8, the broker (C) writes the ANSI code page
    homes = {u8env("USERPROFILE"), getenv("USERPROFILE") ? getenv("USERPROFILE") : ""};
    users = {u8env("USERNAME"), getenv("USERNAME") ? getenv("USERNAME") : ""};
    // Windows hands out %TEMP% in the 8.3 form for a long profile name or one with a space
    // (the profile folder as its first six letters and ~1): the broker log's path showed the start of the name
    // (audit 2026-11-29 #15)
    wchar_t brief[MAX_PATH];
    const DWORD n = GetShortPathNameW(u8path(homes[0]).c_str(), brief, MAX_PATH);
    if (n > 0 && n < MAX_PATH)
        homes.push_back(u8str(fs::path(brief)));
#else
    homes = {u8env("HOME")};
    users = {u8env("USER")};
#endif
    for (const std::string &home : homes) {
        if (home.size() <= 1)
            continue;
        replace_all(s, home, "~");
        std::string alt = home; // the same path with the other kind of slashes
        for (auto &c : alt)
            c = c == '\\' ? '/' : c == '/' ? '\\' : c;
        replace_all(s, alt, "~");
    }
    for (const std::string &user : users)
        if (user.size() >= 3) // a very short name would also hit ordinary words
            replace_all(s, user, "<user>");
    return s;
}

bool collect_logs(const std::string &out_path, const std::string &version, std::string &error)
{
    std::string t = "TI Revive logs\n==============\n";
    const std::string stamp = local_time("%Y-%m-%d %H:%M:%S", time(nullptr));
    t += std::string("Collected ") + stamp + " by TI Revive Control Center " + version + " on " + os_family() + "\n";
    t += std::string("Plug-in log ") +
         (plugin_log_enabled() ? "ON" : "OFF (switch it on on the Options page, then reproduce)") + "\n\n";
    std::vector<std::string> lines = tail_file(plugin_log_path(), 2000);
    if (lines.size() < 2000) { // just rotated: the end of the older file first
        std::vector<std::string> older = tail_file(plugin_log_path() + ".1", 2000 - lines.size());
        lines.insert(lines.begin(), older.begin(), older.end());
    }
    // Play, loops and the clock first (#41): a report pasted into GitHub is cut off after 65 kB
    std::string transport;
    for (auto &l : lines)
        if (l.find("transport:") != std::string::npos)
            transport += l + "\n";
    if (!transport.empty())
        t += "--- transport (from the log below) ---\n" + transport + "\n";
    t += "--- plug-in diag.log (last 2000 lines) ---\n";
    for (auto &l : lines)
        t += l + "\n";
    t += "\n--- broker log (" + broker_log_location() + ", last 1000 lines) ---\n";
    for (auto &l : broker_log_tail(1000))
        t += l + "\n";
    t = anonymize(t);
    std::ofstream o(u8path(out_path), std::ios::binary);
    o << t;
    o.close(); // a full disk may fail only here
    if (!o) {
        error = "cannot write " + out_path;
        return false;
    }
    return true;
}

} // namespace vti::cc
