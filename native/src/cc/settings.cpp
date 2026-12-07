// settings.cpp - see settings.h.
#include "settings.h"
#include "diag.h"
#include "editor/infopage.h"
#include "editor/setuptips.h"
#include "model/utf8.h"
#include <atomic>
#include <chrono>
#include <filesystem>
#include <sstream>
#include <thread>
#include <vector>

namespace vti::cc {

namespace fs = std::filesystem;

Settings parse_settings(const std::string &text)
{
    Settings s;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        const size_t eq = line.find('=');
        if (line.empty() || line[0] == '#' || eq == std::string::npos || eq == 0)
            continue;
        s[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return s;
}

std::string settings_text(const Settings &s)
{
    std::string t = "# TI Revive settings, one key=value per line (the plug-in and the Control Center write this "
                    "file)\n";
    for (const auto &[k, v] : s)
        if (!v.empty())
            t += k + "=" + v + "\n";
    return t;
}

static void merge(Settings &s, const Settings &changes)
{
    for (const auto &[k, v] : changes)
        if (v.empty())
            s.erase(k);
        else
            s[k] = v;
}

// the file as it is (none = no settings); false when it is there but unreadable: writing then would lose the rest
static bool read_settings(const std::string &path, Settings &out, std::string &error)
{
    out.clear();
    std::error_code ec;
    if (!fs::exists(u8path(path), ec)) {
        if (!ec)
            return true;
        error = "cannot look for " + path + ": " + ec.message();
        return false;
    }
    std::vector<uint8_t> d;
    if (!u8read(path, d, 1 << 20)) {
        error = "cannot read " + path;
        return false;
    }
    out = parse_settings(std::string(d.begin(), d.end()));
    return true;
}

static std::string file_text(const fs::path &p)
{
    std::vector<uint8_t> d;
    u8read(u8str(p), d, 1 << 16);
    return std::string(d.begin(), d.end());
}

// what the files of 0.8.45 and older meant; `found` lists the ones that are there
static Settings legacy_settings(const fs::path &dir, std::vector<fs::path> &found)
{
    Settings s;
    const auto have = [&](const char *name) {
        std::error_code ec;
        const bool there = fs::exists(dir / name, ec);
        if (there)
            found.push_back(dir / name);
        return there;
    };
    for (const auto &o : plugin_options())
        if (have(o.file)) // an empty file switched an option away from its default
            s[o.name] = o.default_on ? "off" : "on";
    if (have("skin-modern.on")) // the Modern skin prototype (branch skin-modern)
        s["skin-modern"] = "on";
    for (const char *name : {"ui-zoom", "usb-io"}) // one number in the first line
        if (have(name)) {
            const std::string t = file_text(dir / name);
            s[name] = t.substr(0, t.find_first_of("\r\n"));
        }
    if (have("info-page.state"))
        merge(s, info_state_settings(info_state_parse(file_text(dir / "info-page.state"))));
    if (have("setup-tips.seen"))
        s["tips-seen"] = tips_seen_text(tips_seen_parse(file_text(dir / "setup-tips.seen")));
    return s;
}

namespace {
// review finding 11: "<settings>.lock", a folder (creating one is atomic on every platform), held around read, merge
// and write, so two processes (two sandboxed plug-in instances, plug-in + Control Center) do not overwrite each
// other's change. Waits up to ~1 s, then goes on without it (never blocks a start); one older than 3 s is left from a
// crash and removed. shortcut: two waiters that both find it stale can both remove it, a rare lost change at most.
struct SettingsLock {
    fs::path dir;
    bool held = false;
    explicit SettingsLock(const std::string &settings) : dir(u8path(settings + ".lock"))
    {
        for (int i = 0; i < 50; i++) {
            std::error_code ec;
            if (fs::create_directory(dir, ec))
                held = true;
            if (held || ec) // ec: not creatable at all (read-only folder): no lock to wait for
                return;
            const auto t = fs::last_write_time(dir, ec);
            if (!ec && fs::file_time_type::clock::now() - t > std::chrono::seconds(3))
                fs::remove(dir, ec);
            else
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }
    ~SettingsLock()
    {
        std::error_code ec;
        if (held)
            fs::remove(dir, ec);
    }
};
} // namespace

// review finding 18: true once the old files were looked for and none are left, so a plain read (every setting())
// skips ~25 stats; a write still looks under the lock. shortcut: an old file a downgrade writes while this process
// runs waits for its next write or start
static std::atomic<bool> g_no_old_files{false};

void settings_look_for_old_files_again()
{
    g_no_old_files = false;
}

// the file read again under the lock (another process may have written it since `s` was read), the old files taken in
// and `changes` on top, written into `s` and the file; the old files are removed only once the file is written, so
// nothing is lost. Without changes and old files nothing is written and no lock is taken (a plain read).
static bool write_settings(const std::string &path, Settings &s, const Settings *changes, std::string &error)
{
    const fs::path dir = u8path(path).parent_path();
    std::vector<fs::path> found;
    if (!changes && (g_no_old_files || (legacy_settings(dir, found), found.empty()))) {
        g_no_old_files = true;
        return true;
    }
    std::error_code ec;
    fs::create_directories(dir, ec);
    const SettingsLock lock(path);
    Settings now;
    if (!read_settings(path, now, error))
        return false;
    s = now;
    found.clear();
    const Settings old = legacy_settings(dir, found);
    if (!changes && found.empty()) {
        g_no_old_files = true;
        return true; // another process took them in meanwhile; `s` has its result
    }
    merge(s, old); // an old file is newer than the settings file: an older TI Revive (a downgrade) wrote it
    if (changes)
        merge(s, *changes);
    const std::string t = settings_text(s);
    if (!u8write_atomic(path, std::vector<uint8_t>(t.begin(), t.end()), &error))
        return false;
    for (const auto &f : found)
        fs::remove(f, ec);
    g_no_old_files = true;
    return true;
}

Settings load_settings()
{
    Settings s;
    std::string error;
    const std::string path = plugin_file("settings");
    if (!path.empty() && read_settings(path, s, error))
        write_settings(path, s, nullptr, error); // a failed write leaves the old files to the next try; `s` has them
    return s;
}

std::string setting(const std::string &key)
{
    const Settings s = load_settings();
    const auto i = s.find(key);
    return i == s.end() ? std::string() : i->second;
}

bool set_settings(const Settings &changes, std::string &error)
{
    const std::string path = plugin_file("settings");
    if (path.empty()) { // not the current folder instead (review B24)
        error = "no plug-in folder (HOME / LOCALAPPDATA not set)";
        return false;
    }
    Settings s; // read under the lock
    return write_settings(path, s, &changes, error);
}

} // namespace vti::cc
