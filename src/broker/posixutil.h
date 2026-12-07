// posixutil.h - small helpers the macOS and Linux port code shares (vtikeyport_linux.c, vtikeyport_mac.c,
// porthelper_posix.c). Header only.
#pragma once
#include <stdint.h>
#include <time.h>

// milliseconds on CLOCK_MONOTONIC (wall-clock changes do not move it)
static inline int64_t vti_mono_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
