// keyport.h - what the broker's MIDI port passes from the Virus to the DAW (#29). The original's plug-in never carried the
// Virus keys: the Access driver's "Virus TI Synth" port did, and the DAW track sent them back through the plug-in (Setup
// Guide, E391); with Local off (E392) that is the only way a key sounds. Keys, wheels, pressure and pedals leave the
// Virus on EP 0x85 cable 1 (E392 3, global 0x3B). Channel messages only: SysEx on that cable is the Virus talking to the
// host (bank data outside a session, the handshake reply). Plain C for the broker, no I/O; the unit test calls it.
#pragma once
#include <stdint.h>

typedef void (*vti_keyport_cb)(void *user, const uint8_t *msg, int n);

// `packets`: one IN transfer, 4-byte USB-MIDI packets
static inline void vti_keyport_filter(uint8_t ep, const uint8_t *packets, int len, vti_keyport_cb cb, void *user)
{
    if (ep != 0x85)
        return;
    for (int i = 0; i + 4 <= len; i += 4) {
        const uint8_t *p = packets + i;
        if (p[0] >> 4 != 1) // cable 1, also skips padding
            continue;
        const int cin = p[0] & 0x0F, st = p[1];
        if (cin < 0x8 || cin > 0xE || (st & 0xF0) >> 4 != cin) // CIN 8..E carry the status' high nibble: else garbled
            continue;
        const int n = cin == 0xC || cin == 0xD ? 2 : 3;
        if (p[2] & 0x80 || (n == 3 && p[3] & 0x80))
            continue;
        cb(user, p + 1, n);
    }
}

// The Virus' DIN MIDI In, "TI Revive MIDI" (E517, #39): with the plug-in link up the Virus sends what arrives there only
// to USB, EP 0x85 cable 0, and plays none of it itself. The original's Mac driver gave cable 0 its own source and
// passed every code index but 0 and 1 (E521 (4)): SysEx in its pieces and single bytes too, as they come from a
// keyboard or another device. `cb` gets the packet's MIDI bytes; a SysEx piece is not a whole message.
// Does a cable-0 packet hold what its code index says? The Virus sometimes puts its DSP's one-byte acknowledgement F4
// into the middle of a frame, and every later header is then off by one (E630): bytes from inside other messages land
// on cable 0, and bare data bytes would reach the DAW as running status. Status bytes stand only where they belong.
static inline int vti_din_packet_ok(int cin, const uint8_t *m, int n)
{
    int data_from = 1; // bytes from here on must be data
    switch (cin) {
    case 0x2: if (m[0] != 0xF1 && m[0] != 0xF3) return 0; break;   // MTC quarter frame, song select
    case 0x3: if (m[0] != 0xF2) return 0; break;                   // song position
    case 0x4: data_from = m[0] == 0xF0; break;                     // SysEx start or continue: F0 only first
    case 0x5: return m[0] == 0xF7 || m[0] == 0xF6;                 // SysEx end with 1 byte, tune request
    case 0x6: case 0x7:                                            // SysEx ends: F7 last, F0 only first
        if (m[n - 1] != 0xF7) return 0;
        n--, data_from = m[0] == 0xF0;
        break;
    case 0xF: return m[0] >= 0xF8 && m[0] != 0xF9 && m[0] != 0xFD; // real-time only
    default:                                                       // 8..E: a channel message fits its code index
        if (m[0] >> 4 != cin) return 0;
    }
    for (int i = data_from; i < n; i++)
        if (m[i] & 0x80) return 0;
    return 1;
}

// `in_sysex` (one per port, starts at 0) remembers an F0 without its F7 yet: a SysEx piece without an F0 before it is
// stray data from a shifted stream (E630), and a channel message ends a SysEx as in MIDI 1.0.
static inline void vti_dinport_filter(uint8_t ep, const uint8_t *packets, int len, int *in_sysex, vti_keyport_cb cb,
                                      void *user)
{
    // bytes per code index (USB-MIDI 1.0 table 4-1): 2/3 system common, 4 SysEx on, 5-7 SysEx ends, 8-E channel, F one byte
    static const uint8_t bytes[16] = {0, 0, 2, 3, 3, 1, 2, 3, 3, 3, 3, 3, 2, 2, 3, 1};
    if (ep != 0x85)
        return;
    for (int i = 0; i + 4 <= len; i += 4) {
        const uint8_t *p = packets + i;
        const int cin = p[0] & 0x0F;
        if (p[0] >> 4 != 0 || !bytes[cin]) // cable 0 only; code index 0/1 are reserved (and padding)
            continue;
        const int n = bytes[cin];
        if (!vti_din_packet_ok(cin, p + 1, n))
            continue;
        if (cin >= 0x4 && cin <= 0x7 && p[1] != 0xF6) { // a SysEx piece (CIN 5 may also be a tune request)
            if (p[1] == 0xF0)
                *in_sysex = 1;
            else if (!*in_sysex)
                continue;
            if (cin != 0x4)
                *in_sysex = 0;
        } else if (cin != 0xF) // real-time bytes may come inside a SysEx
            *in_sysex = 0;
        cb(user, p + 1, n);
    }
}
