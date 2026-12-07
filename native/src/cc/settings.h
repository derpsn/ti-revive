// settings.h - the user's choices in one file, <plug-in folder>/settings (since 0.8.46, user 2026-12-01): one
// "key=value" line each, readable and editable by hand. Until 0.8.45 each choice was a file of its own (an empty
// live-notes.off, ui-zoom holding the number, info-page.state, ...); the first read or write takes those in once and
// removes them. The plug-in, the Control Center and the broker (snow-idle-slow, src/broker/idlepace.h) read it.
// Files of their own stay: update.txt (the update check's cache), mac-usb-audio.on (the macOS libusb package's root
// script writes it, it is no user choice) and diag.on (the Windows ASIO driver's log switch).
#pragma once
#include <map>
#include <string>

namespace vti::cc {

using Settings = std::map<std::string, std::string>;

// "key=value" lines; blank lines, '#' lines and lines without a key are skipped, a CR before the line end goes
Settings parse_settings(const std::string &text);
std::string settings_text(const Settings &s); // empty values are left out
// all settings; empty without a plug-in folder or a readable file
Settings load_settings();
std::string setting(const std::string &key); // "" when not set
// sets the given keys ("" removes one) and writes the whole file through a temp file, so a reader sees the old or the
// new file; false + error (and nothing changed) when the file is there but unreadable or cannot be written
bool set_settings(const Settings &changes, std::string &error);
// the old files are looked for at the first read of a process only (review finding 18); the tests' new HOME looks again
void settings_look_for_old_files_again();

} // namespace vti::cc
