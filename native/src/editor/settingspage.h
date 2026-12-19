// settingspage.h - TI Revive's settings in the Options window, opened from the "?" menu (user 2026-12-12: the
// editor's pages show only the original's own controls; 2026-12-01 to 12-11 the cards stood in the CONFIG page's
// free space). Cards (framed, with a title bar): the skin and the Control Center's options (cc/diag.h
// plugin_options), and what the setting under the mouse does. All of them are lines of the settings file
// (cc/settings.h). The plug-in and the Control Center do not tell each other about a change: each reads the file when
// it shows its page (a known gap the user accepted, 2026-12-01: no polling of the file).
#pragma once
#include "cc/diag.h"
#include <algorithm>
#include <functional>
#include <string>
#include <vector>

namespace vti {

struct SetRect {
    int x = 0, y = 0, w = 0, h = 0;
    bool has(int px, int py) const { return px >= x && px < x + w && py >= y && py < y + h; }
    bool meets(const SetRect &o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
};

// when a change takes effect
enum class Applies { Now, Service, NextLoad };

inline Applies setting_applies(const std::string &key)
{
    if (key == "skin" || key == "slip-restart") // the editor is rebuilt / read when the Virus' audio slips
        return Applies::Now;
    if (cc::option_applies_at_once(key)) // snow-idle-slow: the service reads it every 2 s
        return Applies::Service;
    return Applies::NextLoad; // the timing is set up when an instance loads; the log opens then
}

inline const char *applies_text(Applies a)
{
    return a == Applies::Now       ? "Takes effect at once."
           : a == Applies::Service ? "Takes effect within 2 seconds."
                                   : "Takes effect the next time the plug-in is loaded (reopen the project).";
}

struct SettingRow {
    std::string key, title, hint;
    std::vector<std::string> choices; // the dropdown's entries
    int value = 0;                    // the index of the current one
    SetRect row, box;                 // the whole line (hover) and the dropdown (click)
};

struct SettingCard {
    std::string title;
    SetRect r;
    std::vector<SettingRow> rows;
};

struct SettingsPage {
    std::vector<SettingCard> cards;
    SetRect note; // what the setting under the mouse does and when it applies
    SetRect window, close; // the Options window in the editor and its close button
};

inline constexpr int kEditorW = 907, kEditorH = 513; // the layout the window is centred in (both skins)
inline constexpr int kSettingsTitle = 18, kSettingsPad = 8;
inline constexpr int kOptionsTitle = 28; // the window's title bar, with its close button

// the service's and the Control Center's own options (MIDI ports without the plug-in, test-build updates, the Wayland
// experiment): they stay on the Control Center's Options page, the plug-in's window has the plug-in's
inline bool service_option(const std::string &name)
{
    return name == "midi-preview" || name == "free-midi-in" || name == "midi-signin" || name == "ctrl-cc" ||
           name == "update-check-rc" || name == "wayland";
}

// `on(name)`: an option's current value; `modern`: the skin now shown (the Skin row's value; the places are the same)
inline SettingsPage settings_page(bool modern, const std::function<bool(const std::string &)> &on)
{
    SettingsPage p;
    SettingCard look{"Plug-in", {}, {}}, timing{"Timing", {}, {}};
    look.rows.push_back({"skin", "Skin", "The editor's look: the original Virus Control, or TI Revive's Modern skin.",
                         {"Original", "Modern"}, modern ? 1 : 0, {}, {}});
    for (const auto &o : cc::plugin_options()) {
        const std::string name = o.name;
        if (service_option(name))
            continue;
        SettingRow r{name, o.title, o.hint, {"Off", "On"}, on(name) ? 1 : 0, {}, {}};
        // the plug-in's own things beside the skin; what changes when notes are sent in the timing card
        const bool general = name == "plugin-log" || name == "update-check" || name == "snow-idle-slow";
        (general ? look : timing).rows.push_back(std::move(r));
    }
    // Plug-in and Timing side by side, the note under both; the window as large as they need, in the middle
    const int row = 24, pad = kSettingsPad, edge = 12, gap = 8, card_w = 332, note_h = 84;
    auto height = [&](const SettingCard &c) { return kSettingsTitle + 2 * pad + (int)c.rows.size() * row; };
    const int card_h = std::max(height(look), height(timing));
    p.window.w = 2 * edge + 2 * card_w + gap;
    p.window.h = kOptionsTitle + gap + card_h + gap + note_h + edge;
    p.window.x = (kEditorW - p.window.w) / 2;
    p.window.y = (kEditorH - p.window.h) / 2;
    p.close = {p.window.x + p.window.w - 26, p.window.y + 4, 20, 20};
    look.r = {p.window.x + edge, p.window.y + kOptionsTitle + gap, card_w, card_h};
    timing.r = {look.r.x + card_w + gap, look.r.y, card_w, card_h};
    p.note = {look.r.x, look.r.y + card_h + gap, 2 * card_w + gap, note_h};
    for (SettingCard *c : {&look, &timing})
        for (size_t i = 0; i < c->rows.size(); i++) {
            const int y = c->r.y + kSettingsTitle + pad + (int)i * row;
            c->rows[i].row = {c->r.x + 6, y, c->r.w - 12, row};
            c->rows[i].box = {c->r.x + c->r.w - 12 - 96, y + 2, 96, row - 4};
        }
    p.cards = {std::move(look), std::move(timing)};
    return p;
}

// a click that closes the window: on its close button or beside the window
inline bool options_closes(const SettingsPage &p, int x, int y) { return p.close.has(x, y) || !p.window.has(x, y); }

// the row under a point: card and row index, or {-1, -1}
struct SettingsHit {
    int card = -1, row = -1;
    bool on_box = false;
};
inline SettingsHit settings_hit(const SettingsPage &p, int x, int y)
{
    for (size_t c = 0; c < p.cards.size(); c++)
        for (size_t r = 0; r < p.cards[c].rows.size(); r++)
            if (p.cards[c].rows[r].row.has(x, y))
                return {(int)c, (int)r, p.cards[c].rows[r].box.has(x, y)};
    return {};
}

} // namespace vti
