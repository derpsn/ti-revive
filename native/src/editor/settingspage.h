// settingspage.h - TI Revive's settings on the Patch Utility section's CONFIG page (user 2026-12-01: in the empty
// space of that page, no button of our own, so the original's controls stay 1:1). Cards in the page's look (framed,
// with a title bar): the skin and the Control Center's options (cc/diag.h plugin_options), and what the setting under
// the mouse does. All of them are lines of the settings file (cc/settings.h). The plug-in and the Control Center do
// not tell each other about a change: each reads the file when it shows its page (a known gap the user accepted,
// 2026-12-01: no polling of the file).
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
};

// the CONFIG page's own cards (frame coordinates), which ours keep clear of: the original's I/O configuration and
// INFO (BG_Page_Preferences), the Modern skin's Audio and Info cards one under the other (modernlayout page_cards)
inline const std::vector<SetRect> &config_taken(bool modern)
{
    static const std::vector<SetRect> orig = {{211, 48, 332, 84}, {211, 369, 671, 97}};
    static const std::vector<SetRect> mod = {{216, 48, 685, 204}};
    return modern ? mod : orig;
}
inline constexpr SetRect kSettingsArea{204, 48, 697, 419}; // the page area (the Modern skin's pages stand 12 px further right)
inline constexpr int kSettingsTitle = 18, kSettingsPad = 8;

// the service's and the Control Center's own options (MIDI ports without the plug-in, test-build updates, the Wayland
// experiment): they stay on the Control Center's Options page, the CONFIG page has room for the plug-in's
inline bool service_option(const std::string &name)
{
    return name == "midi-preview" || name == "free-midi-in" || name == "midi-signin" || name == "ctrl-cc" ||
           name == "update-check-rc" || name == "wayland";
}

// `on(name)`: an option's current value; `modern`: the skin now shown (its free space differs)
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
    const int row = modern ? 20 : 24, pad = modern ? 6 : kSettingsPad;
    auto height = [&](const SettingCard &c) { return kSettingsTitle + 2 * pad + (int)c.rows.size() * row; };
    if (modern) { // below Audio and Info: Plug-in with the note under it, Timing beside them
        look.r = {216, 260, 338, height(look)};
        p.note = {216, look.r.y + look.r.h + 8, 338, 467 - (look.r.y + look.r.h + 8)};
        timing.r = {562, 260, 339, height(timing)};
    } else { // the note right of I/O configuration; Plug-in and Timing between it and INFO, as wide as INFO
        p.note = {550, 48, 332, 84};
        look.r = {211, 139, 331, std::max(height(look), height(timing))};
        timing.r = {550, 139, 332, look.r.h};
    }
    for (SettingCard *c : {&look, &timing})
        for (size_t i = 0; i < c->rows.size(); i++) {
            const int y = c->r.y + kSettingsTitle + pad + (int)i * row;
            c->rows[i].row = {c->r.x + 6, y, c->r.w - 12, row};
            c->rows[i].box = {c->r.x + c->r.w - 12 - 96, y + 2, 96, row - 4};
        }
    p.cards = {std::move(look), std::move(timing)};
    return p;
}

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
