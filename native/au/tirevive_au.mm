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

namespace Steinberg {
namespace Vst {

class TIReviveAU : public AUWrapper
{
public:
	TIReviveAU (ComponentInstanceRecord* ci) : AUWrapper (ci) {}

	// the wrapper answers ParameterStringFromValue but never sets this flag, so Logic showed 0..1 instead of the
	// Virus' own value text (getParamStringByValue, #37)
	ComponentResult GetParameterInfo (AudioUnitScope inScope, AudioUnitParameterID inParameterID,
	                                  AudioUnitParameterInfo& outParameterInfo) override
	{
		ComponentResult r = AUWrapper::GetParameterInfo (inScope, inParameterID, outParameterInfo);
		if (r == noErr)
			outParameterInfo.flags |= kAudioUnitParameterFlag_ValuesHaveStrings;
		return r;
	}

	// Logic asks for the text of the CURRENT value (inValue NULL) and the wrapper then takes the controller's copy,
	// which automation playback never updates (it sets the AU's value, no listener call): the track's value froze
	// (#37, rc2). The AU's own value is the one Logic plays.
	ComponentResult GetProperty (AudioUnitPropertyID inID, AudioUnitScope inScope, AudioUnitElement inElement,
	                             void* outData) override
	{
		if (inID == kAudioUnitProperty_ParameterStringFromValue && inScope == kAudioUnitScope_Global && outData)
		{
			auto* ps = static_cast<AudioUnitParameterStringFromValue*> (outData);
			AudioUnitParameterValue now = 0;
			if (!ps->inValue && GetParameter (ps->inParamID, kAudioUnitScope_Global, 0, now) == noErr)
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
};

} // namespace Vst
} // namespace Steinberg

extern "C" {
__attribute__ ((visibility ("default"))) void* TIReviveVirusControlFactory (const AudioComponentDescription* inDesc)
{
	return Steinberg::Vst::AUFactory<Steinberg::Vst::TIReviveAU>::Factory (inDesc);
}
}
