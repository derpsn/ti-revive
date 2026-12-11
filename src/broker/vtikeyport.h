// vtikeyport.h - the Virus as MIDI sources for the DAW, as the Access driver had them (keyport.h): "TI Revive Synth" for
// the Virus keys (cable 1, #29) and "TI Revive MIDI" for what comes in at its DIN MIDI In (cable 0, E517, E521). macOS:
// CoreMIDI virtual sources (vtikeyport_mac.c); Linux: ALSA sequencer ports (vtikeyport_linux.c). No driver, there while
// the broker runs. Both ways since #65 (E620: the original's ports were MIDI In and Out): what a program sends to a port
// goes through portout.h (whole messages, F4/F5 dropped, MIDI cable speed) to vti_port_write; nothing on that path
// reaches flash or the bootloader (USB vendor requests only, E459, E622).
#pragma once
#include <stdint.h>

// the broker: one whole message (4-byte USB-MIDI packets, cable 0 or 1) from an output port to the Virus, EP 0x05
int vti_port_write(const uint8_t *packets, int len); // 0 = sent; else refused (rule 2) or not sent (logged once)
void vti_keyport_start(void);                     // in the background; a failure is only logged
// one complete channel message, from a USB reader thread, one call at a time (the broker's port lock)
void vti_keyport_send(const uint8_t *msg, int n);
void vti_dinport_send(const uint8_t *msg, int n); // the bytes of one cable-0 packet (a SysEx piece too), same thread
void vti_keyport_log_counts(void);                // what went to macOS, for the log when the broker exits
#ifdef __APPLE__
// `tirevive-broker -midiports UID`: the helper a root broker starts in its user's session (keyporthelper.h, #37); returns
// the exit code when the broker closes its standard input
int vti_keyport_helper_main(const char *uid_arg);
#endif
