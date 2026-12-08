// tirevive_au.mm - the Audio Unit (AUv2) of "TI Revive" for Logic Pro / GarageBand: Steinberg's AU
// wrapper (VST3 SDK, MIT; compiled as part of this file) around the VST3 plug-in, which the component carries as
// Contents/Resources/plugin.vst3.
//
// It replaces the classic TI Revive Audio Unit (the bridge that ran the original Access plug-in under Rosetta) and
// has its codes (aumu / VTIr / TIRv), so Logic and GarageBand projects made with "Virus TI (TI Revive)" open with it.
// Those projects stored the plug-in state under the AU preset key "data" (tirbridge_au.cpp); the wrapper expects
// "Processor State". RestoreState translates the old form; the content is the original's state format, which the
// plug-in reads unchanged.
#include "public.sdk/source/vst/auwrapper/auwrapper.mm"
#include "device/auprobe.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>

namespace Steinberg {
namespace Vst {

class TIReviveAU : public AUWrapper
{
public:
	TIReviveAU (ComponentInstanceRecord* ci) : AUWrapper (ci) {}

	// the wrapper answers ParameterStringFromValue but never sets this flag, so Logic showed 0..1 instead of the
	// Virus' own value text (getParamStringByValue, #37). IsHighResolution as the original AU sets it for its 0..1
	// parameters (E621): without it Logic records automation in 1 % steps, which skips 2, 7, 12, 16.. of 0..127 (#37)
	ComponentResult GetParameterInfo (AudioUnitScope inScope, AudioUnitParameterID inParameterID,
	                                  AudioUnitParameterInfo& outParameterInfo) override
	{
		if (inScope == kAudioUnitScope_Global)
			probe.info (inParameterID);
		ComponentResult r = AUWrapper::GetParameterInfo (inScope, inParameterID, outParameterInfo);
		if (r == noErr)
		{
			outParameterInfo.flags |= kAudioUnitParameterFlag_ValuesHaveStrings | kAudioUnitParameterFlag_IsHighResolution;
			// the wrapper makes every parameter CustomUnit with our "Part NN/" units text; the original AU, JUCE and
			// iPlug2 say Generic for parameters without a label (E621). Logic 10.6.3's track header followed only
			// after a hover (#37 video): Generic as the original, and no "Part 01/" after the lane values. The
			// wrapper's cache keeps its own reference; the one it retained for this copy is ours to give back.
			// Unit name: an empty string, not none, as the original AU sets it from Virus Control's empty label (E639)
			outParameterInfo.unit = kAudioUnitParameterUnit_Generic;
			if (outParameterInfo.unitName)
				CFRelease (outParameterInfo.unitName);
			outParameterInfo.unitName = CFSTR ("");
		}
		return r;
	}

	// Logic asks for the text of the CURRENT value (inValue NULL) and the wrapper then takes the controller's copy,
	// which automation playback never updates (it sets the AU's value, no listener call): the track's value froze
	// (#37, rc2). The AU's own value is the one Logic plays.
	ComponentResult GetProperty (AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement,
	                             void* outData) override
	{
		probe.prop (inID);
		if (inID == kAudioUnitProperty_ParameterStringFromValue && inScope == kAudioUnitScope_Global && outData)
		{
			auto* ps = static_cast<AudioUnitParameterStringFromValue*> (outData);
			AudioUnitParameterValue now = 0;
			if (!ps->inValue && AUWrapper::GetParameter (ps->inParamID, kAudioUnitScope_Global, 0, now) == noErr)
			{
				AudioUnitParameterStringFromValue q = *ps;
				q.inValue = &now;
				ComponentResult r = AUWrapper::GetProperty (inID, inScope, inElement, &q);
				ps->outString = q.outString;
				return r;
			}
		}
		return AUWrapper::GetProperty (inID, inScope, inElement, outData);
	}

	// What the host sets is not announced back: no other AU layer does (JUCE, iPlug2, DPF, Steinberg, Apple's SDK,
	// the original's wrapper, E639), and the echo from rc5 to rc14 did not make Logic 10.6.3 ask for the value text
	// (#37 rc11 probe: 0 text requests during playback). The probe still counts what the host sets and reads.
	ComponentResult SetParameter (AudioUnitParameterID inID, AudioUnitScope inScope, AudioUnitElement inElement,
	                              AudioUnitParameterValue inValue, UInt32 inBufferOffsetInFrames) override
	{
		if (inScope == kAudioUnitScope_Global && !inOwnEdit)
			probe.set (inID);
		return AUWrapper::SetParameter (inID, inScope, inElement, inValue, inBufferOffsetInFrames);
	}

	// the plug-in's own edits (UI, MIDI-mapped controllers) reach SetParameter above through the wrapper's
	// AUParameterSet, synchronously on the same thread: they are not host automation, so the probe skips them (#37)
	tresult PLUGIN_API performEdit (ParamID tag, ParamValue valueNormalized) override
	{
		inOwnEdit = true;
		tresult r = AUWrapper::performEdit (tag, valueNormalized);
		inOwnEdit = false;
		return r;
	}

	void onTimer (Timer* t) override
	{
		AUWrapper::onTimer (t);
		sendProbeLine ();
	}

	// the host reads a value (Logic's track header may read it instead of asking for its text: AU probe, #37)
	ComponentResult GetParameter (AudioUnitParameterID inID, AudioUnitScope inScope, AudioUnitElement inElement,
	                              AudioUnitParameterValue& outValue) override
	{
		if (inScope == kAudioUnitScope_Global)
			probe.get (inID);
		return AUWrapper::GetParameter (inID, inScope, inElement, outValue);
	}

	ComponentResult RestoreState (CFPropertyListRef inData) override
	{
		if (inData && CFGetTypeID (inData) == CFDictionaryGetTypeID ())
		{
			CFDictionaryRef dict = static_cast<CFDictionaryRef> (inData);
			CFStringRef processor = CFSTR ("Processor State");
			CFTypeRef old = CFDictionaryGetValue (dict, CFSTR (kAUPresetDataKey));
			CFMutableDictionaryRef m = nullptr;
			if (!CFDictionaryContainsKey (dict, processor) && old && CFGetTypeID (old) == CFDataGetTypeID () &&
			    (m = CFDictionaryCreateMutableCopy (nullptr, 0, dict)))
			{
				CFDictionarySetValue (m, processor, old); // no "Controller State": single component plug-in
				ComponentResult r = AUWrapper::RestoreState (m);
				CFRelease (m);
				return r;
			}
		}
		return AUWrapper::RestoreState (inData);
	}

private:
	// the AU probe's line goes straight into the plug-in's diag.log (its folder, its line format): the plug-in cannot
	// be messaged, SingleComponentEffect hides IConnectionPoint (rc6 logged nothing, #37). At most once a second.
	void sendProbeLine ()
	{
		const auto ms = std::chrono::duration_cast<std::chrono::milliseconds> (
		    std::chrono::steady_clock::now ().time_since_epoch ()).count ();
		const std::string l = probe.line ((uint32_t)ms);
		const char* home = getenv ("HOME");
		if (l.empty () || !home || !*home)
			return;
		const std::string dir = std::string (home) + "/Library/Application Support/virus-ti-native/";
		char settings[8192] = {}; // shortcut: the first 8 KB, plugin-log sorts before the long tips-seen list
		if (FILE* f = fopen ((dir + "settings").c_str (), "rb"))
		{
			fread (settings, 1, sizeof settings - 1, f);
			fclose (f);
		}
		if (!vti::au_log_allowed (settings))
			return;
		if (FILE* f = fopen ((dir + "diag.log").c_str (), "a"))
		{
			fprintf (f, "%lld Virus TI native: %s\n", (long long)time (nullptr), l.c_str ());
			fclose (f);
		}
	}

	static inline thread_local bool inOwnEdit = false; // UI thread and audio thread (MIDI-mapped CCs) each have one
	vti::AuProbe probe;
};

} // namespace Vst
} // namespace Steinberg

extern "C" {
__attribute__ ((visibility ("default"))) void* TIReviveVirusControlFactory (const AudioComponentDescription* inDesc)
{
	return Steinberg::Vst::AUFactory<Steinberg::Vst::TIReviveAU>::Factory (inDesc);
}
}
