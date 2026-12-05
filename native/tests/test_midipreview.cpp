// Windows MIDI ports with Microsoft's preview (#65, user 2026-12-05 "i would go for 2"): Windows' own copy of the
// Windows MIDI Services API always wins; another copy (Microsoft's preview Tools installer, or one next to the helper)
// only with the option midi-preview=on in the settings file. Hardware-free: the choice and the settings line.
#include "check.h"
extern "C" {
#include "settingsline.h"
#include "../../src/midiports-win/midi2source.h"
}

TEST(midi2_source_system_copy_always)
{
    CHECK(vti_midi2_source(1, 1, 0) == VTI_MIDI2_SYSTEM);
    CHECK(vti_midi2_source(1, 1, 1) == VTI_MIDI2_SYSTEM);
}

TEST(midi2_source_preview_only_with_the_option)
{
    CHECK(vti_midi2_source(1, 0, 0) == VTI_MIDI2_NONE); // found, not Windows' own: refused as before
    CHECK(vti_midi2_source(1, 0, 1) == VTI_MIDI2_PREVIEW);
    CHECK(vti_midi2_source(0, 0, 1) == VTI_MIDI2_NONE); // nothing found
    CHECK(vti_midi2_source(0, 0, 0) == VTI_MIDI2_NONE);
}

TEST(settings_flag_whole_line_only)
{
    CHECK(vti_settings_flag_on("midi-preview=on", "midi-preview"));
    CHECK(vti_settings_flag_on("# TI Revive settings\nlive-notes=off\r\nmidi-preview=on\r\n", "midi-preview"));
    CHECK(!vti_settings_flag_on("midi-preview=off\n", "midi-preview"));
    CHECK(!vti_settings_flag_on("xmidi-preview=on\n", "midi-preview"));
    CHECK(!vti_settings_flag_on("midi-preview=onx\n", "midi-preview"));
    CHECK(!vti_settings_flag_on("", "midi-preview"));
    CHECK(!vti_settings_flag_on(nullptr, "midi-preview"));
}
