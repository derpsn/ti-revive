// seqretry.h - may a failed open of /dev/snd/seq be tried again (Linux, #70, E643)? With ctrl-cc the broker starts at
// sign-in, a moment before logind gives the session's user access to the sequencer (EACCES), and then runs until
// sign-out: one failed open used to leave it without ports for good. Header-only so it is tested without ALSA.
#pragma once
#include <errno.h>

static inline int vti_seq_open_retry(int err)
{
    return err == EACCES || err == EPERM || err == ENOENT; // no access yet, or snd-seq not loaded yet
}
