// diag.h - Control Center "Nerd mode", part 1: TI Revive's logs and debug switches without a terminal.
// Only local files and the broker's log are touched; nothing is sent to the Virus.
#pragma once
#include <cstdint>
#include <ctime>
#include <string>
#include <vector>

namespace vti::cc {

// The plug-in's folder (diag.off / diag.log live there): Windows %LOCALAPPDATA%\virus-ti-native, macOS
// ~/Library/Application Support/virus-ti-native, Linux ~/.local/share/virus-ti-native.
std::string plugin_dir();
std::string plugin_log_path();
// `name` in plugin_dir(); empty when there is no plug-in folder (HOME / LOCALAPPDATA not set): never a path relative
// to the current folder
std::string plugin_file(const std::string &name);
// `t` as local time in strftime's `fmt` (localtime_r / localtime_s: localtime's buffer is shared between threads);
// `fallback` when the time cannot be converted
std::string local_time(const char *fmt, time_t t, const char *fallback = "undated");

// The plug-in writes diag.log unless the option plugin-log is off (checked when the plug-in starts). On by default
// since 0.8.41 (before, diag.on switched it on; such a file changes nothing now and is removed when the log is
// switched off). The same switch as the option "plugin-log" below.
bool plugin_log_enabled();
bool set_plugin_log(bool on, std::string &error);

// diag.log is on for everyone, so it is kept small: over kPluginLogLimit bytes it becomes diag.log.1 (an older .1 is
// replaced). True when it rotated. The plug-in checks at start and every 10 s.
constexpr unsigned long long kPluginLogLimit = 4ull * 1024 * 1024;
bool rotate_log(const std::string &path, unsigned long long limit);

// The options of nerd mode (A/B tests against the original): "<name>=on|off" in the settings file (settings.h), read
// when a plug-in instance starts; not set = default_on. `name` is what tirevive-cc takes, `label` what the Control
// Center shows. `file` is the flag file of 0.8.45 and older (taken into the settings once): an option that is on by
// default was switched OFF by its file.
struct PluginOption {
    const char *name, *file, *label;
    bool default_on = false;
    const char *title = "", *hint = ""; // the Control Center's Options page: a short title and one line on what it does
};
const std::vector<PluginOption> &plugin_options();
bool plugin_option(const std::string &name);                                  // false for an unknown name
// refuses an unknown name. `state` gets the start of the status message: "<title>: on", and ", <title>: off" for the
// option this really switched off (option_excludes); option_when says how it goes on
bool set_plugin_option(const std::string &name, bool on, std::string &error, std::string *state = nullptr);
// true for an option TI Revive's service reads by itself (snow-idle-slow every 2 s, free-midi-in when a session
// ends), so a change applies without restarting the plug-in
bool option_applies_at_once(const std::string &name);
// when a change of the option applies, the end of "<title>: on - ..." (no full stop)
const char *option_when(const std::string &name);
// the option switched off when `name` is switched on (free-midi-in vs ctrl-cc, #70/#64), else nullptr
const char *option_excludes(const std::string &name);

// macOS libusb audio (E511, #37): the plug-in reads the Virus' audio from TI Revive's root service instead of Core
// Audio. No Options page switch: only the separate libusb package writes mac-usb-audio.on (with its service), so the
// normal package never takes this path.
bool mac_usb_audio();

// the Modern skin: skin-modern=on in the settings file (the plug-in's Options window; skin-modern.on until 0.8.45) or
// $VTI_SKIN_MODERN ("0" = off). It has no files: every picture is drawn live (src/editor/modernskin.inc).
bool skin_modern();
bool set_skin_modern(bool on, std::string &error);
// Linux: the editor offers Wayland to the host: the option "wayland" or $VTI_NATIVE_WAYLAND ("0" = off)
bool wayland_editor();

// Where the broker logs: a file on Windows (%TEMP%\tirevive-broker.log) and macOS (/tmp/tirevive-broker-<uid>.log), the user
// journal on Linux (systemd unit tirevive-broker). For display.
std::string broker_log_location();
// macOS: the broker of user `uid` logs to /tmp; the libusb package's root service to a root-only folder (audit #6)
std::string mac_broker_log(bool usb_audio, unsigned uid);

// The last `n` lines of a text file / of the broker's log (empty if there is none).
std::vector<std::string> tail_file(const std::string &path, size_t n);
std::vector<std::string> broker_log_tail(size_t n);

// Replaces the home folder with "~" and the user name with "<user>" (logs end up in public bug reports).
std::string anonymize(const std::string &text);

// One text file for a bug report: system, TI Revive version, the end of the plug-in and broker logs, anonymized.
bool collect_logs(const std::string &out_path, const std::string &version, std::string &error);

} // namespace vti::cc
