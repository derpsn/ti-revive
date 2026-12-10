// t37plugin.cpp - test instrument for issue #37 (branch test-37-name only, never shipped): the parameter list of
// TI Revive (names, ids, units, flags, the hidden MIDI-map controllers, IMidiMapping) without anything else: no sound,
// no Virus, no editor. Wrapped as an Audio Unit by the same au/tirevive_au.mm, so Logic sees our stack minus the
// plug-in's run-time behaviour. Variants by words in ~/Library/Application Support/t37-au/mode, read at load:
//   nohidden   no Aftertouch/Pitchbend and no hidden "CC n Ch m" parameters
//   nomidimap  IMidiMapping answers no controller
//   reverse    register part 16 first, part 1 last
//   only3      per part only Filter 1 Cutoff, Filter 1 Resonance, Filter 2 Cutoff
//   parts=K    only parts 1..K
//   pad=N      N filler parameters (ids 0..N-1) before all others
//   rofill=N   N read-only fillers (ids 100..) before the part parameters
//   keep=A-B   per part only the entries at offset A..B-1 from the part's first id, plus Filter 1 Cutoff
#include "public.sdk/source/main/pluginfactory.h"
#include "public.sdk/source/vst/vstsinglecomponenteffect.h"
#include "pluginterfaces/vst/ivstmidicontrollers.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/base/ustring.h"
#include "access/accessfiles.h"
#include "model/remotedevice.h"
#include "device/hostmidi.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace {
const ParamID MIDI_MAP_BASE = 0x100000; // as virusplugin.cpp

std::string read_mode()
{
    std::string m;
    if (const char *home = getenv("HOME"))
        if (FILE *f = fopen((std::string(home) + "/Library/Application Support/t37-au/mode").c_str(), "rb")) {
            char b[256] = {};
            fread(b, 1, sizeof b - 1, f);
            fclose(f);
            m = b;
        }
    return m;
}

class T37Plugin : public SingleComponentEffect, public IMidiMapping {
public:
    static FUnknown *create(void *) { return (IAudioProcessor *)new T37Plugin; }

    tresult PLUGIN_API initialize(FUnknown *context) override
    {
        if (SingleComponentEffect::initialize(context) != kResultOk)
            return kResultFalse;
        addEventInput(STR16("Midi In"), 16);
        addAudioOutput(STR16("Out 1"), SpeakerArr::kStereo);
        const std::string mode = read_mode();
        auto has = [&](const char *w) { return mode.find(w) != std::string::npos; };
        midimap_ = !has("nomidimap");
        std::string err;
        std::vector<vti::AutomationEntry> autom;
        vti::RemoteDevice dev;
        auto files = vti::AccessFiles::open("", err);
        const vti::DeviceFiles df = files ? files->files_for(vti::DeviceType::TI) : vti::device_files(vti::DeviceType::TI);
        if (!files || !dev.load(files->get(df.remotedevice), err) || !vti::load_automation(files->get(df.automation), autom, err))
            fprintf(stderr, "t37: %s\n", err.c_str());
        if (has("only3"))
            autom.erase(std::remove_if(autom.begin(), autom.end(), [](const vti::AutomationEntry &e) {
                            return e.path != "Filter 1/Cutoff" && e.path != "Filter 1/Resonance" && e.path != "Filter 2/Cutoff";
                        }), autom.end());
        // parts=K: only parts 1..K; keep=A-B: per part only the entries at offset A..B-1 (id - 128 - 640 * (part - 1)),
        // plus Filter 1 Cutoff, so the test lane is always there
        auto num = [&](const char *key, int def) {
            const size_t p = mode.find(key);
            return p == std::string::npos ? def : atoi(mode.c_str() + p + strlen(key));
        };
        const int parts = num("parts=", 16), ka = num("keep=", 0);
        const size_t kp = mode.find("keep=");
        const size_t dash = kp == std::string::npos ? kp : mode.find('-', kp);
        const int kb = dash == std::string::npos ? 1 << 30 : atoi(mode.c_str() + dash + 1);
        autom.erase(std::remove_if(autom.begin(), autom.end(), [&](const vti::AutomationEntry &e) {
                        const int off = e.id - 128 - 640 * (e.part - 1);
                        return e.part > parts || (e.path != "Filter 1/Cutoff" && (off < ka || off >= kb));
                    }), autom.end());
        if (has("reverse"))
            std::stable_sort(autom.begin(), autom.end(),
                             [](const vti::AutomationEntry &a, const vti::AutomationEntry &b) { return a.part > b.part; });
        // pad=N: N plain automatable fillers with ids 0..N-1, which the AU list (sorted by id) puts first
        for (int i = 0; i < num("pad=", 0) && i < 128; i++) {
            char name[32];
            snprintf(name, sizeof name, "Pad %d", i);
            parameters.addParameter(UString128(name), nullptr, 0, 0.0, ParameterInfo::kCanAutomate, i);
        }
        // rofill=N: N read-only fillers (ids 100..100+N-1): does Logic count them for the list position?
        for (int i = 0; i < num("rofill=", 0) && i < 28; i++) {
            char name[32];
            snprintf(name, sizeof name, "Reserved %d", i);
            parameters.addParameter(UString128(name), nullptr, 0, 0.0, ParameterInfo::kIsReadOnly, 100 + i);
        }
        for (auto &e : autom) {
            char title[128], units[16];
            snprintf(title, sizeof title, "[%d] %s", e.part, vti::automation_title(dev, e).c_str());
            snprintf(units, sizeof units, "Part %02d/", e.part);
            parameters.addParameter(UString128(title), UString128(units), 0, 0.0, ParameterInfo::kCanAutomate, e.id);
        }
        if (!has("nohidden")) {
            for (int ch = 0; ch < 16; ch++) {
                parameters.addParameter(STR16("Aftertouch"), STR16("Aftertouch"), 0, 0.0, ParameterInfo::kCanAutomate,
                                        MIDI_MAP_BASE + ch * 0x1000 + 0x80);
                parameters.addParameter(STR16("Pitchbend"), STR16("Pitchbend"), 0, 0.5, ParameterInfo::kCanAutomate,
                                        MIDI_MAP_BASE + ch * 0x1000 + 0x81);
            }
            for (int ch = 0; ch < 16; ch++)
                for (int cc = 0; cc < 120; cc++) {
                    char name[32];
                    snprintf(name, sizeof name, "CC %d Ch %d", cc, ch + 1);
                    parameters.addParameter(UString128(name), nullptr, 0, 0.0, ParameterInfo::kIsHidden,
                                            MIDI_MAP_BASE + ch * 0x1000 + cc);
                }
        }
        fprintf(stderr, "t37: mode \"%s\", %zu part parameters\n", mode.c_str(), autom.size());
        if (const char *home = getenv("HOME")) /* what was registered, for the test notes */
            if (FILE *f = fopen((std::string(home) + "/Library/Application Support/t37-au/last").c_str(), "w")) {
                fprintf(f, "mode \"%s\": %zu part parameters\n", mode.c_str(), autom.size());
                fclose(f);
            }
        return kResultOk;
    }

    tresult PLUGIN_API setBusArrangements(SpeakerArrangement *, int32, SpeakerArrangement *outs, int32 n) override
    {
        return n == 1 && outs[0] == SpeakerArr::kStereo ? kResultTrue : kResultFalse;
    }
    tresult PLUGIN_API canProcessSampleSize(int32 s) override { return s == kSample32 ? kResultTrue : kResultFalse; }

    tresult PLUGIN_API process(ProcessData &data) override // silence; parameter changes only land in the controller
    {
        if (data.inputParameterChanges)
            for (int32 i = 0; i < data.inputParameterChanges->getParameterCount(); i++)
                if (IParamValueQueue *q = data.inputParameterChanges->getParameterData(i)) {
                    int32 off;
                    ParamValue v;
                    if (q->getPointCount() > 0 && q->getPoint(q->getPointCount() - 1, off, v) == kResultTrue)
                        setParamNormalized(q->getParameterId(), v);
                }
        for (int32 b = 0; b < data.numOutputs; b++)
            for (int32 c = 0; c < data.outputs[b].numChannels; c++)
                std::fill(data.outputs[b].channelBuffers32[c], data.outputs[b].channelBuffers32[c] + data.numSamples, 0.f);
        return kResultOk;
    }

    tresult PLUGIN_API getMidiControllerAssignment(int32 bus, int16 channel, CtrlNumber ctl, ParamID &id) override
    {
        if (!midimap_ || bus != 0 || channel < 0 || channel > 15 || !vti::mapped_controller(ctl))
            return kResultFalse;
        id = MIDI_MAP_BASE + channel * 0x1000 + ctl;
        return kResultTrue;
    }

    OBJ_METHODS(T37Plugin, SingleComponentEffect)
    DEFINE_INTERFACES
    DEF_INTERFACE(IMidiMapping)
    END_DEFINE_INTERFACES(SingleComponentEffect)
    REFCOUNT_METHODS(SingleComponentEffect)

private:
    bool midimap_ = true;
};
} // namespace

BEGIN_FACTORY_DEF("TI Revive", "https://github.com/derpsn/ti-revive", "")
DEF_CLASS2(INLINE_UID(0x7A1E5C3B, 0x4D2F4E61, 0x9B0C8A17, 0x2F643737), PClassInfo::kManyInstances,
           kVstAudioEffectClass, "T37 Test", 0, Vst::PlugType::kInstrumentSynth, "0.0.1", kVstVersionString,
           T37Plugin::create)
END_FACTORY
