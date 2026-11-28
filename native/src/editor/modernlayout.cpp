// modernlayout.cpp - see modernlayout.h
#include "editor/modernlayout.h"

namespace vti {

namespace {

// the page containers with this background, wherever they sit in the layout
void pages(std::vector<Element> &in, const std::string &back, std::vector<Element *> &out)
{
    for (auto &e : in) {
        if (e.get("NormalBack") == back)
            out.push_back(&e);
        pages(e.children, back, out);
    }
}

} // namespace

int apply_patches(EditorLayout &layout, const std::vector<LayoutPatch> &patches)
{
    int n = 0;
    for (const auto &p : patches) {
        std::vector<Element *> found;
        pages(layout.elements, p.page, found);
        for (Element *page : found)
            for (auto &c : page->children)
                if (c.type == p.type && c.get("Parameter") == p.param) {
                    c.x = p.x, c.y = p.y, c.w = p.w, c.h = p.h;
                    if (!p.back.empty())
                        c.attr["NormalBack"] = p.back;
                    n++;
                }
    }
    return n;
}

const std::vector<LayoutPatch> &modern_patches()
{
    // Easy: the volume, filter and envelope groups fill the top card with larger controls; soft knobs and effects
    // below in panels of their own (user review 2026-11-28: "a lot of free space", "not so boring")
    static const std::string E = "BG_Page_Easy.png";
    static const std::vector<LayoutPatch> p = {
        {E, "MaskedKnob", "Oscillators/Volume+Saturation", 29, 105, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Oscillators/Volume+Saturation", 52, 139, 34, 12, ""},
        {E, "MaskedKnob", "Suboscillator/Volume", 117, 105, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Suboscillator/Volume", 140, 139, 34, 12, ""},
        {E, "MaskedKnob", "Ring Modulator/Volume", 205, 105, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Ring Modulator/Volume", 228, 139, 34, 12, ""},
        {E, "MaskedKnob", "Filter 1/Cutoff", 310, 72, 150, 150, "KNB_Easy_Cutoff.png"},
        {E, "LP4Response", "Filter 1/Cutoff", 345, 116, 81, 59, ""},
        {E, "HP4Response", "Filter 1/Cutoff", 345, 116, 81, 59, ""},
        {E, "BP4Response", "Filter 1/Cutoff", 345, 116, 81, 59, ""},
        {E, "BS4Response", "Filter 1/Cutoff", 345, 116, 81, 55, ""},
        {E, "VerticalKnob", "Filter 1/Mode", 364, 111, 42, 9, ""},
        {E, "TextSlider", "Filter 1/Cutoff", 369, 175, 32, 12, ""},
        {E, "MaskedKnob", "Filter 1/Resonance", 492, 107, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Filter 1/Resonance", 515, 141, 34, 12, ""},
        {E, "Knob", "Amp Envelope/Attack", 620, 72, 52, 52, "KNB_Easy_Env.png"},
        {E, "Knob", "Amp Envelope/Decay", 620, 167, 52, 52, "KNB_Easy_Env.png"},
        {E, "Knob", "Softknobs/Softknob 1", 65, 336, 46, 46, "KNB_Easy_Soft_Small.png"},
        {E, "TextSlider", "Soft Knobs/Name 1", 33, 386, 110, 14, ""},
        {E, "Knob", "Softknobs/Softknob 2", 203, 336, 46, 46, "KNB_Easy_Soft_Small.png"},
        {E, "TextSlider", "Soft Knobs/Name 2", 171, 386, 110, 14, ""},
        {E, "Knob", "Softknobs/Softknob 3", 337, 336, 46, 46, "KNB_Easy_Soft_Small.png"},
        {E, "TextSlider", "Soft Knobs/Name 3", 309, 386, 110, 14, ""},
        {E, "Knob", "Delay/Send", 457, 330, 52, 52, "KNB_Easy_Soft.png"},
        {E, "Knob", "Reverb/Send", 537, 330, 52, 52, "KNB_Easy_Soft.png"},
        {E, "Knob", "Chorus/Mix", 617, 330, 52, 52, "KNB_Easy_Soft.png"},
        {E, "Knob", "Chorus/Mix2", 617, 330, 52, 52, "KNB_Easy_Soft.png"},
    };
    return p;
}

} // namespace vti
