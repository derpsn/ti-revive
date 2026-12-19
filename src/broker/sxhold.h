// sxhold.h - one client's SysEx open on the wire holds the other clients' writes (T6, research R12-3, R3-2).
// Why: the original lets one program at a time open the Virus' raw pipe, so nothing else ever lands inside its dump.
// The broker serves several clients, and the Virus' host CPU parses every cable but 5 with one byte parser (E252): a
// note or a request of another client inside a running cable-3 dump ends or corrupts it (E270). So while one client's
// SysEx is open (F0 sent, F7 not yet), the others wait - bounded:
// until it ends, its client goes, 2 s pass without a byte from it (stale), or the waiter has waited 2 s. Its own
// writes are never held (the plug-in's events during its own dump go on cable 5, dumppacer.h). Plain C, no platform
// headers: both brokers use it; times are the broker's ms clock (wraps fine as uint32_t differences).
#pragma once
#include <stddef.h>
#include <stdint.h>

#define VTI_SX_HOLD_MS 2000

typedef struct {
    const void *who; // the client whose SysEx is open on the wire, NULL = none
    uint32_t last;   // ms: its last write
} vti_sxhold;

// 1 = client c's write waits (it started waiting at `start`)
static inline int vti_sx_waits(const vti_sxhold *h, const void *c, uint32_t now, uint32_t start)
{
    return h->who && h->who != c && now - h->last < VTI_SX_HOLD_MS && now - start < VTI_SX_HOLD_MS;
}

// after client c's write `d` (USB-MIDI packets) went to the Virus. `open` is the client's own: one bit for each cable
// with a SysEx open on the wire. Not the filter's vti_sxwatch: that also follows what was refused or failed
static inline void vti_sx_wrote(vti_sxhold *h, const void *c, uint16_t *open, const uint8_t *d, int len, uint32_t now)
{
    for (int i = 0; i + 3 < len; i += 4) {
        const int cin = d[i] & 0xF;
        const uint16_t bit = (uint16_t)(1u << (d[i] >> 4));
        if (cin >= 0x5 && cin <= 0x7)
            *open &= (uint16_t)~bit;
        else if (cin == 0x4 && (d[i + 1] == 0xF0 || d[i + 2] == 0xF0 || d[i + 3] == 0xF0))
            *open |= bit;
    }
    if (*open)
        h->who = c, h->last = now;
    else if (h->who == c)
        h->who = NULL;
}

// client c leaves or its SysEx is lost: 1 = it left a SysEx open on the wire (the caller logs it), and it holds nobody from now on
static inline int vti_sx_gone(vti_sxhold *h, const void *c)
{
    if (h->who != c)
        return 0;
    h->who = NULL;
    return 1;
}

// client c's write was refused or failed: the rest of its SysEx may never come, so it holds nobody for it
static inline void vti_sx_lost(vti_sxhold *h, const void *c, uint16_t *open)
{
    *open = 0;
    vti_sx_gone(h, c);
}
