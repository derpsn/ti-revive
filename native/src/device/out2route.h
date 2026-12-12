// out2route.h - where USB 2 of the Virus goes in a block. Out 2 is an inactive bus by default, so a host may pass
// Out 1 only, or Out 2 without channels or buffers (Maschine 3: Out 1 stayed silent, issue #74, found and first
// patched by GitHub user joelcarlo, E653). The ring read always delivers USB 1 and USB 2 together: without a usable
// Out 2, USB 2 goes into a spare buffer nobody reads, and Out 1 plays.
#pragma once
#include <cstddef>

namespace vti {

// out2 / channels: the host's Out 2 (null / 0 when the block has no such bus); spare_l/r: `spare_frames` frames each,
// allocated in setupProcessing. False: a block larger than the spare and no Out 2 - the block stays silent, the audio
// thread never allocates.
inline bool usb2_target(float *const *out2, int channels, float *spare_l, float *spare_r, size_t spare_frames, int n,
                        float *dst[2])
{
    if (out2 && channels >= 2 && out2[0] && out2[1]) {
        dst[0] = out2[0], dst[1] = out2[1];
        return true;
    }
    if (n < 0 || (size_t)n > spare_frames || !spare_l || !spare_r)
        return false;
    dst[0] = spare_l, dst[1] = spare_r;
    return true;
}

} // namespace vti
