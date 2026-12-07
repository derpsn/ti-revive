// portout.h - what a program sends INTO the output ports "TI Revive MIDI" (cable 0, the Virus' DIN MIDI Out) and
// "TI Revive Synth" (cable 1, the synth), as the original drivers offered them (E620, #65). The original's Mac driver
// forwarded everything to EP 0x05 with the port's cable; we do the same with two exceptions: status F4 (the DSPs'
// private commands) and F5 (stamped traffic, a flood wraps the DSP queue) are dropped with their data (E622). Whole
// messages only, so the broker's client check (ctrlguard.h vti_write_blocked: Multi 72 00 00-03) sees each SysEx in one
// write. Nothing on this path reaches flash or the bootloader: that is USB vendor requests only (E459, E622).
// Plain C, no I/O; the platform port code feeds it, the unit test calls it.
#pragma once
#include <stdint.h>

#define VTI_PORTOUT_SYSEX_MAX 65536 // bytes of one SysEx; a longer one is dropped (a Virus bank is 128 single messages)

typedef void (*vti_portout_cb)(void *user, const uint8_t *packets, int len); // one whole message, 4-byte packets

typedef struct {
    uint8_t cable;
    uint8_t run;     // running status (a channel status), 0 = none
    uint8_t m[3];    // the message being collected, status first
    int have, need;  // bytes of it so far / in all
    int drop;        // data bytes after F4/F5 are dropped
    int sx, sxn;     // inside a SysEx; its bytes in sxb
    uint8_t sxb[VTI_PORTOUT_SYSEX_MAX];
    uint8_t pk[(VTI_PORTOUT_SYSEX_MAX / 3 + 1) * 4];
} vti_portout;

static inline void vti_portout_init(vti_portout *p, uint8_t cable)
{
    p->cable = cable;
    p->run = 0;
    p->have = p->need = p->drop = p->sx = p->sxn = 0;
}

static inline void vti_portout_packet(vti_portout *p, int cin, uint8_t a, uint8_t b, uint8_t c, vti_portout_cb cb, void *u)
{
    const uint8_t pk[4] = {(uint8_t)(p->cable << 4 | cin), a, b, c};
    cb(u, pk, 4);
}

static inline void vti_portout_sysex(vti_portout *p, vti_portout_cb cb, void *u)
{
    int o = 0;
    for (int i = 0; i < p->sxn; i += 3) {
        const int rest = p->sxn - i;
        const int cin = rest > 3 ? 0x4 : rest == 3 ? 0x7 : rest == 2 ? 0x6 : 0x5; // go on / end with 3, 2, 1
        p->pk[o] = (uint8_t)(p->cable << 4 | cin);
        for (int k = 0; k < 3; k++)
            p->pk[o + 1 + k] = k < rest ? p->sxb[i + k] : 0;
        o += 4;
    }
    cb(u, p->pk, o);
}

// `n` bytes as a program sent them (any split); `cb` gets each whole message
static inline void vti_portout_feed(vti_portout *p, const uint8_t *b, int n, vti_portout_cb cb, void *u)
{
    for (int i = 0; i < n; i++) {
        const uint8_t x = b[i];
        if (x >= 0xF8) { // realtime: at once, also inside a SysEx or a message (MIDI allows it there)
            vti_portout_packet(p, 0xF, x, 0, 0, cb, u);
            continue;
        }
        if (x == 0xF7) {
            if (p->sx && p->sxn < VTI_PORTOUT_SYSEX_MAX) {
                p->sxb[p->sxn++] = x;
                vti_portout_sysex(p, cb, u);
            }
            p->sx = 0; // a stray F7 or one after an overflow: nothing to send
            continue;
        }
        if (x & 0x80) { // any other status ends a SysEx unsent (MIDI: void) and the message before it
            p->sx = p->drop = p->have = 0;
            if (x == 0xF0) {
                p->run = 0;
                p->sx = 1;
                p->sxn = 0;
                p->sxb[p->sxn++] = x;
            } else if (x == 0xF4 || x == 0xF5) { // E622: never to the Virus
                p->run = 0;
                p->drop = 1;
            } else if (x == 0xF6) { // tune request, alone
                p->run = 0;
                vti_portout_packet(p, 0x5, x, 0, 0, cb, u);
            } else if (x >= 0xF1) { // MTC quarter frame, song position, song select: no running status
                p->run = 0;
                p->m[0] = x;
                p->have = 1;
                p->need = x == 0xF2 ? 3 : 2;
            } else {
                p->run = x;
                p->m[0] = x;
                p->have = 1;
                p->need = (x & 0xF0) == 0xC0 || (x & 0xF0) == 0xD0 ? 2 : 3;
            }
            continue;
        }
        if (p->sx) { // data of a SysEx; past the buffer the whole SysEx is dropped at its F7
            if (p->sxn < VTI_PORTOUT_SYSEX_MAX)
                p->sxb[p->sxn++] = x;
            else
                p->sx = 0;
            continue;
        }
        if (p->drop)
            continue;
        if (!p->have) { // running status, or a stray data byte
            if (!p->run)
                continue;
            p->m[0] = p->run;
            p->have = 1;
            p->need = (p->run & 0xF0) == 0xC0 || (p->run & 0xF0) == 0xD0 ? 2 : 3;
        }
        p->m[p->have++] = x;
        if (p->have == p->need) {
            const uint8_t st = p->m[0];
            const int cin = st < 0xF0 ? st >> 4 : p->need == 3 ? 0x3 : 0x2;
            vti_portout_packet(p, cin, st, p->m[1], p->need == 3 ? p->m[2] : 0, cb, u);
            p->have = 0;
        }
    }
}

// A token bucket at MIDI cable speed per port (rule 2: never faster than a cable into the Virus' MIDI In could be)
typedef struct {
    double rate, burst, tokens; // bytes per second, bytes at once, bytes left
    int64_t last_ms;
} vti_rate;

static inline void vti_rate_init(vti_rate *r, double rate, double burst)
{
    r->rate = rate;
    r->burst = r->tokens = burst;
    r->last_ms = -1;
}

// takes `bytes` at `now_ms`; returns how long the caller waits before sending them (0 = now)
static inline int vti_rate_wait_ms(vti_rate *r, int bytes, int64_t now_ms)
{
    if (r->last_ms >= 0 && now_ms > r->last_ms)
        r->tokens += (double)(now_ms - r->last_ms) * r->rate / 1000.0;
    if (now_ms > r->last_ms)
        r->last_ms = now_ms;
    if (r->tokens > r->burst)
        r->tokens = r->burst;
    r->tokens -= bytes;
    if (r->tokens >= 0)
        return 0;
    const double ms = -r->tokens * 1000.0 / r->rate;
    return (int)ms + (ms > (int)ms);
}

// a port's bucket: MIDI cable speed in bytes per second, 1000 bytes at once (design-midi-ports.md)
static inline void vti_portout_rate_init(vti_rate *r) { vti_rate_init(r, 3125, 1000); }

// one whole message of `len` packet bytes (vti_portout_cb) at `now_ms`: how long the port waits before sending it
static inline int vti_portout_pace(vti_rate *r, int len, int64_t now_ms)
{
    return vti_rate_wait_ms(r, len / 4 * 3, now_ms); // at most 3 MIDI bytes a packet
}
