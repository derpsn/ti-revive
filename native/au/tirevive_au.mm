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
#include "device/pendingids.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include <chrono>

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

	// Logic 10.6.3 redraws a track's value only when the AU announces a change; the wrapper announces only the
	// plug-in's own edits, never what the host sets (#37 rc4 probe: automation in, 0 value texts asked). So what the
	// host sets is announced back from the wrapper's 20 ms UI timer; the wrapper's own listener then also updates the
	// controller copy. Risk to check per host: Latch/Touch recording these back (Logic 11 on our Mac before an rc).
	ComponentResult SetParameter (AudioUnitParameterID inID, AudioUnitScope inScope, AudioUnitElement inElement,
	                              AudioUnitParameterValue inValue, UInt32 inBufferOffsetInFrames) override
	{
		if (inScope == kAudioUnitScope_Global)
		{
			hostSet.mark (inID);
			probe.set (inID);
		}
		return AUWrapper::SetParameter (inID, inScope, inElement, inValue, inBufferOffsetInFrames);
	}

	void onTimer (Timer* t) override
	{
		AUWrapper::onTimer (t);
		if (!paramListenerRef)
			return;
		hostSet.drain ([this] (uint32_t id) {
			AudioUnitEvent e = {};
			e.mEventType = kAudioUnitEvent_ParameterValueChange;
			e.mArgument.mParameter = {GetComponentInstance (), id, kAudioUnitScope_Global, 0};
			AUEventListenerNotify (paramListenerRef, nullptr, &e);
			probe.notice ();
		});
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
	// the AU probe's line goes to the plug-in, which writes it into its diag log (VirusPlugin::notify)
	void sendProbeLine ()
	{
		const auto ms = std::chrono::duration_cast<std::chrono::milliseconds> (
		    std::chrono::steady_clock::now ().time_since_epoch ()).count ();
		const std::string l = probe.line ((uint32_t)ms);
		FUnknownPtr<IConnectionPoint> cp (editController);
		if (l.empty () || !cp)
			return;
		IPtr<IMessage> m = owned (new HostMessage);
		m->setMessageID ("vti.auprobe");
		m->getAttributes ()->setBinary ("line", l.data (), (uint32)l.size ());
		cp->notify (m);
	}

	vti::AuProbe probe;
	vti::PendingIds<1024> hostSet; // ~1500 parameters, few automated at once: collisions rare (pendingids.h)
};

} // namespace Vst
} // namespace Steinberg

extern "C" {
__attribute__ ((visibility ("default"))) void* TIReviveVirusControlFactory (const AudioComponentDescription* inDesc)
{
	return Steinberg::Vst::AUFactory<Steinberg::Vst::TIReviveAU>::Factory (inDesc);
}
}
