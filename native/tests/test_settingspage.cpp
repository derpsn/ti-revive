// The plug-in's Settings page (editor/settingspage.h): every option of the Control Center that is not the service's
// (service_option) is on it once, plus the skin; the rows stay inside their cards, in the CONFIG page's free
// space in both skins.
#include "check.h"
#include "editor/settingspage.h"
#include <set>
using namespace vti;

TEST(settingspage_has_every_option_once)
{
    const SettingsPage p = settings_page(true, [](const std::string &n) { return n == "live-notes"; });
    std::set<std::string> keys;
    int rows = 0;
    for (const auto &c : p.cards)
        for (const auto &r : c.rows) {
            keys.insert(r.key);
            rows++;
            CHECK(!r.title.empty() && !r.hint.empty() && r.value >= 0 && r.value < (int)r.choices.size());
        }
    // every option is on the page or left to the Control Center by name: a new one is never forgotten
    int service = 0;
    for (const auto &o : cc::plugin_options()) {
        if (service_option(o.name))
            service++;
        else
            CHECK(keys.count(o.name) == 1);
    }
    CHECK(service == 5 && rows == (int)cc::plugin_options().size() - service + 1 && (int)keys.size() == rows);
    CHECK(p.cards[0].rows[0].key == "skin" && p.cards[0].rows[0].value == 1); // Modern
    for (const auto &c : p.cards)
        for (const auto &r : c.rows)
            if (r.key == "live-notes")
                CHECK(r.value == 1);
            else if (r.key != "skin")
                CHECK(r.value == 0);
    CHECK(settings_page(false, [](const std::string &) { return false; }).cards[0].rows[0].value == 0);
}

TEST(settingspage_geometry)
{
    auto inside = [](const SetRect &in, const SetRect &out) {
        return in.x >= out.x && in.y >= out.y && in.x + in.w <= out.x + out.w && in.y + in.h <= out.y + out.h;
    };
    for (bool modern : {false, true}) {
        const SettingsPage p = settings_page(modern, [](const std::string &) { return false; });
        std::vector<SetRect> ours = {p.note};
        CHECK(p.cards.size() == 2 && p.note.h >= 80); // room for a long note at a readable size
        for (const auto &c : p.cards) {
            ours.push_back(c.r);
            CHECK(inside(c.r, kSettingsArea));
            for (const auto &r : c.rows)
                CHECK(inside(r.row, c.r) && inside(r.box, r.row));
        }
        CHECK(inside(p.note, kSettingsArea));
        // clear of the CONFIG page's own cards and of each other
        for (size_t i = 0; i < ours.size(); i++) {
            for (const SetRect &t : config_taken(modern))
                CHECK(!ours[i].meets(t));
            for (size_t j = i + 1; j < ours.size(); j++)
                CHECK(!ours[i].meets(ours[j]));
        }
    }
    // the hit test: a dropdown, the label beside it, nothing
    const SettingsPage p = settings_page(false, [](const std::string &) { return false; });
    const SettingRow &r = p.cards[1].rows[2];
    SettingsHit h = settings_hit(p, r.box.x + 2, r.box.y + 2);
    CHECK(h.card == 1 && h.row == 2 && h.on_box);
    h = settings_hit(p, r.row.x + 2, r.row.y + 2);
    CHECK(h.card == 1 && h.row == 2 && !h.on_box);
    CHECK(settings_hit(p, 0, 0).card == -1);
}

TEST(settingspage_applies)
{
    CHECK(setting_applies("skin") == Applies::Now && setting_applies("slip-restart") == Applies::Now);
    CHECK(setting_applies("snow-idle-slow") == Applies::Service);
    CHECK(setting_applies("live-notes") == Applies::NextLoad && setting_applies("plugin-log") == Applies::NextLoad);
    CHECK(std::string(applies_text(Applies::NextLoad)).find("next time") != std::string::npos);
}
