// hubpath.h - the USB hubs between the Virus and the computer (E660). The original Virus Control walks up from the
// Virus at every open and treats a Virus behind an external USB 2.0 hub specially (a transaction translator sits in
// between); we only look and tell: the broker logs the hubs and sends them in INFO ("hub=..."), the plug-in shows a
// notice. Read-only on every OS; the platform code supplies the tree walk (libusb parents, Windows CM_Get_Parent).
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "brokerinfo.h"

#define VTI_HUBS_MAX 5 // USB allows at most 5 hubs between a device and the root hub

typedef struct {
    uint16_t vid, pid, bcd_usb; // bcd_usb 0 = not known (Windows does not show it without opening the hub)
    char name[64];              // "" = not known
} vti_hub;

// nodes are the platform's handles (libusb_device *, DEVINST) as integers, 0 = none
typedef struct {
    uintptr_t (*parent)(void *ctx, uintptr_t node);
    int (*is_root)(void *ctx, uintptr_t node);
    void (*describe)(void *ctx, uintptr_t node, vti_hub *h);
} vti_hub_ops;

// the external hubs above the Virus, nearest first, up to the root hub (which is the computer's own port, not a hub
// the user plugged in); bounded by max, so a broken tree cannot loop
static inline int vti_hub_walk(const vti_hub_ops *ops, void *ctx, uintptr_t virus, vti_hub *hubs, int max)
{
    int n = 0;
    for (uintptr_t p = ops->parent(ctx, virus); p && n < max && !ops->is_root(ctx, p); p = ops->parent(ctx, p)) {
        memset(&hubs[n], 0, sizeof hubs[n]);
        ops->describe(ctx, p, &hubs[n++]);
    }
    return n;
}

// "Name (05e3:0610, USB 2.0); 2109:2817 (USB 2.1)": the length of what is in buf (cut to fit). Tabs and line breaks
// become spaces: the text goes into INFO's tab-separated fields and into one log line.
static inline int vti_hub_text(const vti_hub *hubs, int n, char *buf, int cap)
{
    if (cap <= 0)
        return 0;
    buf[0] = 0;
    int o = 0;
    for (int i = 0; i < n && o < cap - 1; i++) {
        char usb[16] = "", one[128]; // one hub's text, then cut into buf (no snprintf into a buffer too small for it)
        if (hubs[i].bcd_usb)
            snprintf(usb, sizeof usb, ", USB %u.%u", (unsigned)(hubs[i].bcd_usb >> 8) & 0xf, (hubs[i].bcd_usb >> 4) & 0xf);
        const int r = hubs[i].name[0] ? snprintf(one, sizeof one, "%s%.63s (%04x:%04x%s)", i ? "; " : "", hubs[i].name,
                                                 hubs[i].vid, hubs[i].pid, usb)
                                      : snprintf(one, sizeof one, "%s%04x:%04x (%s)", i ? "; " : "", hubs[i].vid,
                                                 hubs[i].pid, usb[0] ? usb + 2 : "USB");
        if (r <= 0)
            break;
        const int k = r < cap - 1 - o ? r : cap - 1 - o;
        memcpy(buf + o, one, (size_t)k);
        buf[o += k] = 0;
    }
    for (int i = 0; i < o; i++)
        if (buf[i] == '\t' || buf[i] == '\n' || buf[i] == '\r')
            buf[i] = ' ';
    return o;
}

// the INFO text, "key=value" fields separated by tabs: "version=..." and, behind a hub, "\thub=<vti_hub_text>" (older
// plug-ins read only version=). Returns its length in `buf` (n > 0), cut to fit: it is sent as is
static inline int vti_info_text_hubs(char *buf, int n, const char *hubs)
{
    const int r = hubs && hubs[0] ? snprintf(buf, (size_t)n, "version=%s\thub=%s", TIREVIVE_VERSION, hubs)
                                  : snprintf(buf, (size_t)n, "version=%s", TIREVIVE_VERSION);
    return r < 0 ? 0 : r < n ? r : n - 1;
}
