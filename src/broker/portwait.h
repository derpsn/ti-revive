// portwait.h - the Windows port helper while no broker is there (#65): what programs send to the ports is held, the
// first frame asks for one broker start, and the held frames go to that broker in order when it is there. No broker
// after 10 s: the held frames are dropped (notes that late would be wrong) and the next frame asks again. Whole
// midifeed.h frames only; a frame that does not fit is dropped, never cut. No Windows calls: unit-tested.
#ifndef VTI_PORTWAIT_H
#define VTI_PORTWAIT_H
#include <stdint.h>
#include <string.h>

#define VTI_PORTWAIT_RETRY_MS 10000

typedef struct {
    uint8_t buf[16384]; // a few seconds of notes at MIDI cable speed (3125 B/s), a bank dump does not fit
    int len, frames;
    int starting;   // a broker start was asked for at `since`
    uint32_t since; // ms, GetTickCount (wraps: unsigned difference)
    unsigned dropped;
} vti_portwait;

static inline void vti_portwait_init(vti_portwait *w)
{
    memset(w, 0, sizeof *w);
}

// holds one frame; 1 = start a broker now
static inline int vti_portwait_hold(vti_portwait *w, const uint8_t *f, int n, uint32_t now_ms)
{
    int start = 0;
    if (!w->starting || now_ms - w->since > VTI_PORTWAIT_RETRY_MS) {
        w->dropped += w->frames; // stale (none held on a first start)
        w->len = w->frames = 0;
        w->starting = 1;
        w->since = now_ms;
        start = 1;
    }
    if (n <= 0 || w->len + n > (int)sizeof w->buf)
        w->dropped++;
    else
        memcpy(w->buf + w->len, f, (size_t)n), w->len += n, w->frames++;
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
    w->len = w->frames = 0;
    w->starting = 0;
}

#endif
