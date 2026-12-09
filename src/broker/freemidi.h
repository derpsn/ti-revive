// freemidi.h - `tirevive-broker -free-midi-in` (Linux, #64): give the Virus' MIDI In back to the Virus itself.
// Linux' snd-usb-audio links the Virus when it binds it (boot quirk "midi send enable", raw 4E 73 52 01 on EP 0x05,
// sound/usb/quirks.c) and sends it again at every interface probe (card.c). While linked, the Virus passes its MIDI In
// only to USB, not to its own sound engine (E392 (3), E517), so a keyboard on its MIDI In stays silent whenever the
// computer is on. This takes all five interfaces (taking only 3 and 4 leaves a dead card, E113), sends the original
// driver's unlink once (E524), and releases them WITHOUT re-attaching, since any probe links again. Until a replug or
// the next TI Revive session the Virus is then not a Linux sound card. 3 and 4 first: a running broker holds them,
// so the claim of 3 fails before anything else was detached. Header-only so the order is tested without hardware.
#pragma once

typedef struct {
    int (*detach)(void *ctx, int iface); // the kernel driver off; its result is not checked (none bound is fine)
    int (*claim)(void *ctx, int iface);
    int (*unlink)(void *ctx);
    int (*release)(void *ctx, int iface);
    int (*attach)(void *ctx, int iface); // only after a failure: nothing was unlinked, so the card comes back
} vti_freemidi_ops;

// 0 = unlink sent; else the first error (a refused claim: nothing sent). On an error every interface this detached
// gets its kernel driver back, so a failed unlink never leaves the Virus without a sound card until a replug.
static inline int vti_free_midi_in(const vti_freemidi_ops *ops, void *ctx)
{
    static const int order[5] = {3, 4, 0, 1, 2};
    int detached[5] = {0};
    int n = 0, err = 0;
    for (; n < 5; n++) {
        detached[n] = ops->detach(ctx, order[n]) == 0;
        if ((err = ops->claim(ctx, order[n])))
            break;
    }
    if (!err)
        err = ops->unlink(ctx);
    for (int i = 0; i < n; i++)
        ops->release(ctx, order[i]);
    for (int i = 0; err && i < 5; i++)
        if (detached[i])
            ops->attach(ctx, order[i]);
    return err;
}

// vti_free_midi_in_usb's result when no Virus is there (libusb errors are negative)
#define VTI_FREEMIDI_NO_VIRUS 1

// the exit code of `tirevive-broker -free-midi-in[-auto]`: for the auto start (login, plug-in, install.sh) no Virus means
// nothing to unlink, not a failed unit; the udev rule starts it again when the Virus is plugged in (#64). Nor does a
// refused claim (LIBUSB_ERROR_BUSY, -6): a running broker holds the Virus, and it unlinks at its own end (E643)
static inline int vti_free_midi_in_exit(int r, int automatic)
{
    return r == 0 || (automatic && (r == VTI_FREEMIDI_NO_VIRUS || r == -6)) ? 0 : 1;
}

// the plug-in/start trigger (tirevive-free-midi-in.service, #64): snd-usb-audio may still be loading or probing when
// the unit starts, and each probe links again, so wait until it holds interface 4 (its last probe). `bound` answers
// libusb_kernel_driver_active's way (1 = bound). 1 = bound, 0 = gave up after `tries` naps (unlink anyway)
static inline int vti_wait_kernel_bound(int (*bound)(void *ctx, int iface), void (*nap)(void *ctx), void *ctx, int tries)
{
    for (int i = 0; i < tries; i++) {
        if (bound(ctx, 4) == 1)
            return 1;
        nap(ctx);
    }
    return 0;
}
