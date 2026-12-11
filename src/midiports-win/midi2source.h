// midi2source.h - which copy of the Windows MIDI Services API the MIDI port helper takes (#65). Windows' own copy
// always (user 2026-11-15); another one - the copy Microsoft's preview Tools installer puts next to its apps, or one
// next to the helper - only when the user switched on "midi-preview" (user 2026-12-05), until Windows ships the API.
#pragma once

enum { VTI_MIDI2_NONE = 0, VTI_MIDI2_SYSTEM = 1, VTI_MIDI2_PREVIEW = 2 };

static inline int vti_midi2_source(int found, int system_provided, int preview_on)
{
    if (!found)
        return VTI_MIDI2_NONE;
    if (system_provided)
        return VTI_MIDI2_SYSTEM;
    return preview_on ? VTI_MIDI2_PREVIEW : VTI_MIDI2_NONE;
}
