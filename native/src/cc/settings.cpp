// settings.cpp - see settings.h.
#include "settings.h"
#include "diag.h"
#include "editor/infopage.h"
#include "editor/setuptips.h"
#include "model/utf8.h"
#include <filesystem>
#include <sstream>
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

// `s` (the file's content) with the old files taken in and `changes` on top, written; the old files are removed only
// once the file is written, so nothing is lost. Without changes and old files nothing is written.
static bool write_settings(const std::string &path, Settings &s, const Settings *changes, std::string &error)
{
    std::vector<fs::path> found;
    const Settings old = legacy_settings(u8path(path).parent_path(), found);
    if (!changes && found.empty())
        return true;
    merge(s, old); // an old file is newer than the settings file: an older TI Revive (a downgrade) wrote it
    if (changes)
        merge(s, *changes);
    std::error_code ec;
    fs::create_directories(u8path(path).parent_path(), ec);
    const std::string t = settings_text(s);
    if (!u8write_atomic(path, std::vector<uint8_t>(t.begin(), t.end()), &error))
        return false;
    for (const auto &f : found)
        fs::remove(f, ec);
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
    // shortcut: read, change, write is not locked; two writers at the same moment can lose one change (a click in
    // the Control Center while the plug-in saves its size). Upgrade to a lock file if a report ever shows that.
    const std::string path = plugin_file("settings");
    if (path.empty()) { // not the current folder instead (review B24)
        error = "no plug-in folder (HOME / LOCALAPPDATA not set)";
        return false;
    }
    Settings s;
    return read_settings(path, s, error) && write_settings(path, s, &changes, error);
}

} // namespace vti::cc
