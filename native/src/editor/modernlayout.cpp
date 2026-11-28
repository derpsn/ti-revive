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
    // Easy (user review 2026-11-28, round 4): the signal's way as the layout - sources, filter (the hero: a large
    // cutoff ring with a larger response display), amp - and six equal knobs below
    static const std::string E = "BG_Page_Easy.png";
    static const std::vector<LayoutPatch> p = {
        {E, "MaskedKnob", "Oscillators/Volume+Saturation", 18, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Oscillators/Volume+Saturation", 41, 115, 34, 12, ""},
        {E, "MaskedKnob", "Suboscillator/Volume", 103, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Suboscillator/Volume", 126, 115, 34, 12, ""},
        {E, "MaskedKnob", "Ring Modulator/Volume", 189, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Ring Modulator/Volume", 212, 115, 34, 12, ""},
        {E, "MaskedKnob", "Filter 1/Cutoff", 298, 33, 176, 176, "KNB_Easy_Cutoff.png"},
        {E, "LP4Response", "Filter 1/Cutoff", 334, 87, 104, 72, ""},
        {E, "HP4Response", "Filter 1/Cutoff", 334, 87, 104, 72, ""},
        {E, "BP4Response", "Filter 1/Cutoff", 334, 87, 104, 72, ""},
        {E, "BS4Response", "Filter 1/Cutoff", 334, 87, 104, 68, ""},
        {E, "VerticalKnob", "Filter 1/Mode", 356, 69, 60, 12, "FDR_Easy_Filter_Mode.png"},
        {E, "TextSlider", "Filter 1/Cutoff", 370, 165, 32, 12, ""},
        {E, "MaskedKnob", "Filter 1/Resonance", 484, 81, 80, 80, "KNB_Easy_Vol.png"},
        {E, "TextSlider", "Filter 1/Resonance", 507, 115, 34, 12, ""},
        {E, "Knob", "Amp Envelope/Attack", 617, 47, 52, 52, "KNB_Easy_Env.png"},
        {E, "Knob", "Amp Envelope/Decay", 617, 133, 52, 52, "KNB_Easy_Env.png"},
        {E, "Knob", "Softknobs/Softknob 1", 47, 279, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 1", 24, 368, 110, 14, ""},
        {E, "Knob", "Softknobs/Softknob 2", 183, 279, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 2", 160, 368, 110, 14, ""},
        {E, "Knob", "Softknobs/Softknob 3", 318, 279, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 3", 295, 368, 110, 14, ""},
        // the effects have no name fields: knob and label sit in the middle of the space below the title
        {E, "Knob", "Delay/Send", 439, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Reverb/Send", 529, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Chorus/Mix", 620, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Chorus/Mix2", 620, 303, 64, 64, "KNB_Easy_Soft.png"},
    };
    return p;
}

} // namespace vti
