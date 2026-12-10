// portwait.h - the port helpers while no broker is there (#65; Windows, and the POSIX sign-in helper): what programs
// send to the ports is held, the first frame asks for one broker start, and the held frames go to that broker in order
// when it is there. No broker after 10 s: the held frames are dropped (notes that late would be wrong) and the next
// frame asks again. Whole midifeed.h frames only; a frame that does not fit is dropped, never cut, and so is every frame
// after it. The POSIX helper also queues what goes to a slow broker in one (add/took, #9). No OS calls: unit-tested.
#ifndef VTI_PORTWAIT_H
#define VTI_PORTWAIT_H
#include <stdint.h>
#include <string.h>
#include "midifeed.h"

#define VTI_PORTWAIT_RETRY_MS 10000
#define VTI_PORTWAIT_VOID_LEN 6 // an F4 frame per port, kept free at the end (see hold)

typedef struct {
    uint8_t buf[16384]; // a few seconds of notes at MIDI cable speed (3125 B/s), a bank dump does not fit
    int len, frames;
    int full;       // a frame was dropped for room: every later one is too, until the buffer is emptied
    int starting;   // a broker start was asked for at `since`
    uint32_t since; // ms, GetTickCount (wraps: unsigned difference)
    unsigned dropped;
} vti_portwait;

static inline void vti_portwait_init(vti_portwait *w)
{
    memset(w, 0, sizeof *w);
}

// one frame at the end of the buffer; 0 = dropped. Once one did not fit, every later one is dropped until the buffer
// is emptied: a later short frame (a SysEx tail) would fit and portout.h would splice two SysEx. A lone F4 per port
// voids a SysEx left open and skips its live data bytes after the flush (portout.h, E622).
static inline int vti_portwait_add(vti_portwait *w, const uint8_t *f, int n)
{
    if (!w->full && n > 0 && w->len + n > (int)sizeof w->buf - VTI_PORTWAIT_VOID_LEN) {
        static const uint8_t v[VTI_PORTWAIT_VOID_LEN] = {VTI_MIDIFEED_MARK, 1, 0xF4, VTI_MIDIFEED_MARK | 1, 1, 0xF4};
        memcpy(w->buf + w->len, v, sizeof v), w->len += (int)sizeof v;
        w->full = 1;
    }
    if (n <= 0 || w->full) {
        w->dropped++;
        return 0;
    }
    memcpy(w->buf + w->len, f, (size_t)n), w->len += n, w->frames++;
    return 1;
}

// the first `n` bytes went out (a non-blocking socket took them, #9): the rest moves up; empty, frames are taken again
static inline void vti_portwait_took(vti_portwait *w, int n)
{
    if (n <= 0)
        return;
    if (n > w->len)
        n = w->len;
    memmove(w->buf, w->buf + n, (size_t)(w->len - n));
    w->len -= n;
    if (!w->len)
        w->frames = w->full = 0;
}

// holds one frame; 1 = start a broker now
static inline int vti_portwait_hold(vti_portwait *w, const uint8_t *f, int n, uint32_t now_ms)
{
    int start = 0;
    if (!w->starting || now_ms - w->since > VTI_PORTWAIT_RETRY_MS) {
        w->dropped += w->frames; // stale (none held on a first start)
        w->len = w->frames = w->full = 0;
        w->starting = 1;
        w->since = now_ms;
        start = 1;
    }
    vti_portwait_add(w, f, n);
    return start;
}

// a broker is there: everything held to `out` in one piece, then nothing is starting any more. Held over 10 s (the
// start failed and no frame came since to retry): dropped like in hold, a late note-on would hang on the Virus
static inline void vti_portwait_flush(vti_portwait *w, void (*out)(void *, const uint8_t *, int), void *user,
                                      uint32_t now_ms)
{
    if (w->starting && now_ms - w->since > VTI_PORTWAIT_RETRY_MS)
        w->dropped += w->frames;
    else if (w->len)
        out(user, w->buf, w->len);
    w->len = w->frames = w->full = 0;
    w->starting = 0;
}

#endif
