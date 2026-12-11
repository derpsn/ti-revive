// seqevent.h - Linux: one MIDI message from keyport.h's filters as an ALSA sequencer event, for the broker's MIDI ports
// (vtikeyport_linux.c). The kernel's own structs (sound/asequencer.h), no alsa-lib: the broker stays a plain binary
// with libusb linked in. The event goes at once (direct, no queue) to whoever subscribed to the port. A SysEx piece
// (USB-MIDI sends SysEx 3 bytes at a time) becomes a variable-length event with its bytes right behind it: that is
// how the kernel reads a write() on /dev/snd/seq. Plain C, no I/O; the unit test calls it.
#pragma once
#include <sound/asequencer.h>
#include <stdint.h>
#include <string.h>

// `msg`: one channel or system message, or a SysEx piece; `port`: the source port. Returns the bytes to write to
// `out` (0: nothing to send - incomplete, undefined, or no room).
static inline int vti_seq_encode(const uint8_t *msg, int n, int port, uint8_t *out, int cap)
{
    struct snd_seq_event ev;
    if (n < 1 || cap < (int)sizeof ev)
        return 0;
    memset(&ev, 0, sizeof ev);
    ev.flags = SNDRV_SEQ_TIME_STAMP_TICK | SNDRV_SEQ_TIME_MODE_REL | SNDRV_SEQ_EVENT_LENGTH_FIXED;
    ev.queue = SNDRV_SEQ_QUEUE_DIRECT;
    ev.source.port = (unsigned char)port;
    ev.dest.client = SNDRV_SEQ_ADDRESS_SUBSCRIBERS;
    ev.dest.port = SNDRV_SEQ_ADDRESS_UNKNOWN;
    const uint8_t st = msg[0];
    // bytes per status (0 = no such message here): 8x-Ex by the high nibble, Fx by the low one
    static const uint8_t chan_len[7] = {3, 3, 3, 3, 2, 2, 3};
    static const uint8_t sys_len[16] = {0, 2, 3, 2, 0, 0, 1, 0, 1, 0, 1, 1, 1, 0, 1, 1};
    if (st >= 0x80 && st < 0xF0) {
        if (n < chan_len[(st >> 4) - 8])
            return 0;
        const unsigned char ch = st & 0x0F;
        switch (st >> 4) {
        case 0x8: ev.type = SNDRV_SEQ_EVENT_NOTEOFF; break;
        case 0x9: ev.type = SNDRV_SEQ_EVENT_NOTEON; break;
        case 0xA: ev.type = SNDRV_SEQ_EVENT_KEYPRESS; break;
        case 0xB: ev.type = SNDRV_SEQ_EVENT_CONTROLLER; break;
        case 0xC: ev.type = SNDRV_SEQ_EVENT_PGMCHANGE; break;
        case 0xD: ev.type = SNDRV_SEQ_EVENT_CHANPRESS; break;
        default: ev.type = SNDRV_SEQ_EVENT_PITCHBEND; break;
        }
        if (st >> 4 <= 0xA) {
            ev.data.note.channel = ch;
            ev.data.note.note = msg[1];
            ev.data.note.velocity = msg[2];
        } else {
            ev.data.control.channel = ch;
            if (st >> 4 == 0xB) {
                ev.data.control.param = msg[1];
                ev.data.control.value = msg[2];
            } else if (st >> 4 == 0xE) {
                ev.data.control.value = (msg[1] | msg[2] << 7) - 8192;
            } else {
                ev.data.control.value = msg[1];
            }
        }
    } else if (st > 0xF0 && st != 0xF7) {
        const int need = sys_len[st & 0x0F];
        if (!need || n < need)
            return 0;
        switch (st) {
        case 0xF1: ev.type = SNDRV_SEQ_EVENT_QFRAME; ev.data.control.value = msg[1]; break;
        case 0xF2: ev.type = SNDRV_SEQ_EVENT_SONGPOS; ev.data.control.value = msg[1] | msg[2] << 7; break;
        case 0xF3: ev.type = SNDRV_SEQ_EVENT_SONGSEL; ev.data.control.value = msg[1]; break;
        case 0xF6: ev.type = SNDRV_SEQ_EVENT_TUNE_REQUEST; break;
        case 0xF8: ev.type = SNDRV_SEQ_EVENT_CLOCK; break;
        case 0xFA: ev.type = SNDRV_SEQ_EVENT_START; break;
        case 0xFB: ev.type = SNDRV_SEQ_EVENT_CONTINUE; break;
        case 0xFC: ev.type = SNDRV_SEQ_EVENT_STOP; break;
        case 0xFE: ev.type = SNDRV_SEQ_EVENT_SENSING; break;
        default: ev.type = SNDRV_SEQ_EVENT_RESET; break; // 0xFF
        }
    } else { // F0, F7 or data bytes: a piece of a SysEx (vti_dinport_filter passes code index 4-7 pieces as they come)
        if (cap < (int)sizeof ev + n)
            return 0;
        ev.type = SNDRV_SEQ_EVENT_SYSEX;
        ev.flags = (ev.flags & ~SNDRV_SEQ_EVENT_LENGTH_MASK) | SNDRV_SEQ_EVENT_LENGTH_VARIABLE;
        ev.data.ext.len = (unsigned int)n;
        memcpy(out, &ev, sizeof ev);
        memcpy(out + sizeof ev, msg, (size_t)n);
        return (int)sizeof ev + n;
    }
    memcpy(out, &ev, sizeof ev);
    return (int)sizeof ev;
}

// The other way, for the output ports (#65): one event of a read() on /dev/snd/seq (a variable-length one with its bytes
// behind it) back to MIDI bytes. `*used` = the bytes of `in` it took (0: not a whole event yet). Returns the MIDI bytes in
// `msg`, 0 for an event that is no MIDI (subscription notices and the like) or a SysEx longer than `cap`.
// shortcut: the sequencer's NOTE (with duration), CONTROL14, NRPN/RPN events are skipped, upgrade if a program sends them
static inline int vti_seq_decode(const uint8_t *in, int len, uint8_t *msg, int cap, int *used)
{
    struct snd_seq_event ev;
    *used = 0;
    if (len < (int)sizeof ev)
        return 0;
    memcpy(&ev, in, sizeof ev);
    int extra = 0, padded = 0;
    if ((ev.flags & SNDRV_SEQ_EVENT_LENGTH_MASK) == SNDRV_SEQ_EVENT_LENGTH_VARIABLE) {
        extra = (int)ev.data.ext.len;
        if (extra < 0 || extra > len)
            return 0;
        // a read() pads the bytes to whole events (snd_seq_expand_var_event's size_aligned; 84 bytes for a 6-byte SysEx
        // and a note, measured 2026-12-07), a write() does not
        padded = (extra + (int)sizeof ev - 1) / (int)sizeof ev * (int)sizeof ev;
        if (len - (int)sizeof ev < padded)
            return 0;
    }
    *used = (int)sizeof ev + padded;
    const uint8_t ch = ev.data.note.channel & 0x0F; // note and control share the channel's place
    uint8_t m[3];
    int n = 0;
    switch (ev.type) {
    case SNDRV_SEQ_EVENT_NOTEON: m[0] = 0x90; n = 3; break;
    case SNDRV_SEQ_EVENT_NOTEOFF: m[0] = 0x80; n = 3; break;
    case SNDRV_SEQ_EVENT_KEYPRESS: m[0] = 0xA0; n = 3; break;
    case SNDRV_SEQ_EVENT_CONTROLLER: m[0] = 0xB0; n = 3; break;
    case SNDRV_SEQ_EVENT_PGMCHANGE: m[0] = 0xC0; n = 2; break;
    case SNDRV_SEQ_EVENT_CHANPRESS: m[0] = 0xD0; n = 2; break;
    case SNDRV_SEQ_EVENT_PITCHBEND: m[0] = 0xE0; n = 3; break;
    case SNDRV_SEQ_EVENT_QFRAME: m[0] = 0xF1; n = 2; break;
    case SNDRV_SEQ_EVENT_SONGPOS: m[0] = 0xF2; n = 3; break;
    case SNDRV_SEQ_EVENT_SONGSEL: m[0] = 0xF3; n = 2; break;
    case SNDRV_SEQ_EVENT_TUNE_REQUEST: m[0] = 0xF6; n = 1; break;
    case SNDRV_SEQ_EVENT_CLOCK: m[0] = 0xF8; n = 1; break;
    case SNDRV_SEQ_EVENT_START: m[0] = 0xFA; n = 1; break;
    case SNDRV_SEQ_EVENT_CONTINUE: m[0] = 0xFB; n = 1; break;
    case SNDRV_SEQ_EVENT_STOP: m[0] = 0xFC; n = 1; break;
    case SNDRV_SEQ_EVENT_SENSING: m[0] = 0xFE; n = 1; break;
    case SNDRV_SEQ_EVENT_RESET: m[0] = 0xFF; n = 1; break;
    case SNDRV_SEQ_EVENT_SYSEX:
        if (extra > cap)
            return 0;
        memcpy(msg, in + sizeof ev, (size_t)extra);
        return extra;
    default:
        return 0;
    }
    if (m[0] < 0xF0)
        m[0] |= ch;
    if (m[0] >> 4 <= 0xA) {
        m[1] = ev.data.note.note & 0x7F;
        m[2] = ev.data.note.velocity & 0x7F;
    } else if (m[0] >> 4 == 0xB) {
        m[1] = (uint8_t)(ev.data.control.param & 0x7F);
        m[2] = (uint8_t)(ev.data.control.value & 0x7F);
    } else if (m[0] >> 4 == 0xE || m[0] == 0xF2) { // 14 bits; pitch bend is stored around 0
        const int v = ev.data.control.value + (m[0] == 0xF2 ? 0 : 8192);
        m[1] = (uint8_t)(v & 0x7F);
        m[2] = (uint8_t)(v >> 7 & 0x7F);
    } else {
        m[1] = (uint8_t)(ev.data.control.value & 0x7F);
    }
    if (n > cap)
        return 0;
    memcpy(msg, m, (size_t)n);
    return n;
}
