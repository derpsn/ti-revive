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
                if (c.type == p.type && c.get("Parameter") == p.param &&
                    (p.was.empty() || c.get("NormalBack") == p.was) &&
                    (p.cond.empty() || c.get("Condition").find(p.cond) != std::string::npos)) {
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
    static const std::string B = "BG_Page_Browser.png";
    static const std::string O = "BG_Page_Osc.png";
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
        {E, "Knob", "Softknobs/Softknob 1", 47, 291, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 1", 24, 380, 110, 14, ""},
        {E, "Knob", "Softknobs/Softknob 2", 183, 291, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 2", 160, 380, 110, 14, ""},
        {E, "Knob", "Softknobs/Softknob 3", 318, 291, 64, 64, "KNB_Easy_Soft.png"},
        {E, "TextSlider", "Soft Knobs/Name 3", 295, 380, 110, 14, ""},
        // the effects have no name fields: knob and label sit in the middle of the space below the title
        {E, "Knob", "Delay/Send", 439, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Reverb/Send", 529, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Chorus/Mix", 620, 303, 64, 64, "KNB_Easy_Soft.png"},
        {E, "Knob", "Chorus/Mix2", 620, 303, 64, 64, "KNB_Easy_Soft.png"},
        // Browser (round 1): one toolbar line per list - bank menu, previous / next keys, and for the upper list the
        // category filter and a search box as high as the menus, 8 px between all of them; the bitmaps only this
        // page uses keep their names
        {B, "PatchBrowser", "Browser 0/Selected Bank", 19, 32, 671, 178, ""},
        {B, "HierarchicMenu", "Browser 0/Selected Bank", 19, 7, 386, 23, ""},
        {B, "DecButton", "Browser 0/Selected Bank", 413, 7, 22, 23, "BTN_Browser_Prev.png"},
        {B, "IncButton", "Browser 0/Selected Bank", 443, 7, 22, 23, "BTN_Browser_Next.png"},
        {B, "Menu", "Repository Actions/Category Filter", 473, 7, 76, 23, ""},
        {B, "RadioButton", "Repository Actions/Search", 557, 7, 23, 23, ""},
        {B, "SearchEdit", "Repository Actions/Search", 580, 7, 110, 23, ""},
        {B, "HierarchicMenu", "Browser 1/Selected Bank", 19, 218, 386, 23, ""},
        {B, "DecButton", "Browser 1/Selected Bank", 413, 218, 22, 23, "BTN_Browser_Prev.png"},
        {B, "IncButton", "Browser 1/Selected Bank", 443, 218, 22, 23, "BTN_Browser_Next.png"},
        // Osc (round 1): oscillator 2's FM / sync knobs sit in a titled panel high enough for their labels below
        // them, the FM mode menu inside it
        {O, "Container", "", 275, 136, 158, 100, "", "BG_Osc_FM.png"},
        {O, "Container", "", 275, 136, 158, 100, "", "BG_Osc_HSaw_Sync.png"},
        // the narrow Noise and Punch cards: a smaller knob below the title
        {O, "Knob", "Noise Oscillator/Color", 286, 281, 38, 38, "KNB_Osc_Small.png"},
        {O, "Knob", "Patch Common/Punch Intensity", 286, 367, 38, 38, "KNB_Osc_Small.png"},
        {O, "Menu", "Oscillator 2/FM Mode", 288, 209, 117, 23, ""},
        {O, "IncButton", "Oscillator 2/FM Mode", 402, 212, 17, 9, ""},
        {O, "DecButton", "Oscillator 2/FM Mode", 402, 222, 17, 9, ""},
        {O, "Menu", "Oscillator 2 Wavetable/FM Mode WaveTable", 288, 209, 117, 23, ""},
        {O, "IncButton", "Oscillator 2 Wavetable/FM Mode WaveTable", 402, 212, 17, 9, ""},
        {O, "DecButton", "Oscillator 2 Wavetable/FM Mode WaveTable", 402, 222, 17, 9, ""},
    };
    return p;
}

} // namespace vti
