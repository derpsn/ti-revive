// seqretry.h - may a failed open of /dev/snd/seq be tried again (Linux, #70, E643)? With ctrl-cc the broker starts at
// sign-in, a moment before logind gives the session's user access to the sequencer (EACCES), and then runs until
// sign-out: one failed open used to leave it without ports for good. Header-only so it is tested without ALSA.
#pragma once
#include <errno.h>

static inline int vti_seq_open_retry(int err)
{
    return err == EACCES || err == EPERM || err == ENOENT; // no access yet, or snd-seq not loaded yet
}

// The wait itself (broker thread and sign-in helper): `first_err` is the first open's result (0 = it worked). While the
// error is worth another try: nap (2 s in the broker), try quietly again. 1 = the ports are there, 0 = gave up.
// `try_open` returns 0 when the ports were made, else the errno of the failed open (or -1 for any other failure).
static inline int vti_seq_wait(int (*try_open)(void *ctx, int quiet), void (*nap)(void *ctx), void *ctx, int first_err)
{
    for (int err = first_err; err; err = try_open(ctx, 1)) {
        if (!vti_seq_open_retry(err))
            return 0;
        nap(ctx);
    }
    return 1;
}
