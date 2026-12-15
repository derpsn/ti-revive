// soundschool.cpp - see soundschool.h: the lesson parser and the lessons shipped with the plug-in. The texts are our own
// words, shortened from work/kb/ti-pro-guide.md (which follows the Access manuals' facts, not their text; rule 1).
#include "editor/soundschool.h"
#include <set>
#include <sstream>

namespace vti {

namespace {

std::string trim(const std::string &s)
{
    const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

std::vector<std::string> split(const std::string &s, char sep)
{
    std::vector<std::string> out;
    std::stringstream in(s);
    for (std::string f; std::getline(in, f, sep);)
        out.push_back(trim(f));
    if (!s.empty() && s.back() == sep)
        out.push_back("");
    return out;
}

} // namespace

std::vector<Lesson> parse_lessons(const std::string &text, std::string &err)
{
    std::vector<Lesson> out;
    std::set<std::string> ids;
    err.clear();
    auto fail = [&](int line, const std::string &why) {
        err = "line " + std::to_string(line) + ": " + why;
        return std::vector<Lesson>();
    };
    auto no_steps = [&]() { return !out.empty() && out.back().steps.empty(); };
    std::stringstream in(text);
    int n = 0;
    for (std::string line; std::getline(in, line);) {
        n++;
        line = trim(line);
        if (line.empty() || line[0] == '#')
            continue;
        const size_t sp = line.find(' ');
        const std::string kind = line.substr(0, sp);
        const std::vector<std::string> f = split(sp == std::string::npos ? "" : line.substr(sp + 1), '|');
        if (f.size() != 3 || f[0].empty() || f[1].empty() || f[2].empty())
            return fail(n, "'" + kind + "' needs three fields separated by |");
        if (kind == "lesson") {
            if (no_steps())
                return fail(n, "lesson " + out.back().id + " has no steps");
            if (!ids.insert(f[0]).second)
                return fail(n, "lesson " + f[0] + " twice");
            out.push_back({f[0], f[1], f[2], {}});
        } else if (kind == "read") {
            if (out.empty())
                return fail(n, "a step before the first lesson");
            Step s{{}, f[1], f[2]};
            if (f[0] != "-")
                for (const std::string &p : split(f[0], ','))
                    if (!p.empty())
                        s.params.push_back(p);
            out.back().steps.push_back(std::move(s));
        } else // set, try, listen, show: not in this build; never shown as a plain text step
            return fail(n, "unknown step kind '" + kind + "'");
    }
    if (no_steps()) {
        err = "lesson " + out.back().id + " has no steps";
        return {};
    }
    return out;
}

const char *builtin_lessons()
{
    return R"(
lesson osc-first | Oscillators | Oscillators: first steps
read - | Where every sound starts | Every sound on the Virus starts in the oscillators. They make a raw, steady tone; the filter, the envelopes and the effects only shape it afterwards. If the raw tone is wrong, no filter will fix it. Each note has three oscillators: Osc 1, Osc 2 and a simpler Osc 3.
read - | Hear one oscillator alone | A knob is much easier to learn when nothing else hides it. The manuals suggest the ROM patch "Tutorial 1" for this: one plain oscillator. Load it, hold a note and try the oscillator knobs one by one.
read Oscillator 1/Mode | Pick the model first | Osc 1 and Osc 2 can each be one of eight models, from Classic (the plain waveforms) and HyperSaw (a big stack of saws) to the wavetable, grain and formant tables. Almost every knob below does something different in each model, so when a knob seems odd, look here first. Start with Classic.
read Oscillator 1/Shape | Shape: soft, buzzy, hollow | In the Classic model, Shape fully down gives a soft tone, exactly in the middle a bright, buzzy saw, fully up a hollow pulse; in between the tones blend. Turning up from the middle does not make the saw brighter, it moves towards the pulse. Hold a note and turn Shape slowly from bottom to top.
read Oscillator 1/WaveSelect, Oscillator 1/Pulsewidth | One knob, two jobs | The knob next to Shape changes its job with Shape. In the lower half it picks the soft wave: sine, triangle or one of 62 more. From the middle up it sets the pulse width: 50 % is a full square, more gets thinner and more nasal. If it seems to do nothing, Shape is on the other half.
read Oscillator 2/Detune | Detune makes it wide | Two oscillators slightly out of tune beat against each other and sound fuller and wider than one. Osc 2's Detune only tunes up. Put Osc 1 and Osc 2 on a saw and raise Detune a little, around 15: the sound starts to move and spread.
read Oscillator 3/Mode, Oscillator 3/Semitone | Osc 3, the helper | Osc 3 is a simpler oscillator with the Classic waves only. Its favourite job is a sub layer: a sine one octave down (Semitone -12) under the main sound makes a bass heavier. Set to Slave, it copies Osc 2 instead.

lesson filter-first | Filters | Filters: first steps
read - | What a filter does | A filter takes part of the sound away, most often the bright top. Closing it makes the sound darker and softer, opening it brighter and buzzier: that move is the famous filter sweep. The Virus has two filters per note.
read Filter 1/Cutoff | Cutoff: where it cuts | Cutoff sets the point where the filter starts to cut. On a low pass, a lower cutoff sounds darker. Hold a note and turn Cutoff slowly down and up again: this is the sweep.
read Filter 1/Resonance | Resonance: the ring | Resonance boosts the sound right at the cutoff. A little gives a sharper, more synth-like tone, a lot a whistling, squelchy ring. Keep your monitors down while you try it: a high resonance swept through the low range can give loud bass peaks.
read Filter 1/Envelope Amount, Filter 1/Cutoff | Leave the envelope room | The filter envelope moves the cutoff once on every key press, and Env Amount sets how far. With the cutoff wide open it has nowhere left to go. Start low, for example Cutoff 0 and Env Amount 127, play short notes and back off from there. The manuals suggest the ROM patch "Tutorial 2" for this.
read Filters/Balance | Which filter you hear | Filter Balance fades between the two filters: fully left only Filter 1, fully right only Filter 2. While you build a sound, turn it fully left to hear Filter 1 on its own.
)";
}

} // namespace vti
