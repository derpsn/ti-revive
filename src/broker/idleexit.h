// idleexit.h - when the broker quits: `limit` after its last client AND its last MIDI port message (#65: a program
// that plays the Virus over the ports keeps it, like a client), never with -stay. Clock values in any unit (Windows
// passes GetTickCount ms, POSIX time() s); unsigned difference, so a wrapping clock is fine.
#ifndef VTI_IDLEEXIT_H
#define VTI_IDLEEXIT_H
#include <stdint.h>

// `port_traffic`: a port message went either way since the last call. Updates *last_busy; 1 = quit now.
static inline int vti_idle_exit(int stay, int clients, int port_traffic, uint32_t now, uint32_t *last_busy,
                                uint32_t limit)
{
    if (clients || port_traffic)
        *last_busy = now;
    return !stay && now - *last_busy > limit;
}

#endif
