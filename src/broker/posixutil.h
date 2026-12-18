// posixutil.h - small helpers the macOS and Linux port code shares (vtikeyport_linux.c, vtikeyport_mac.c,
// porthelper_posix.c, the plug-in's broker.cpp). Header only.
#pragma once
#include <fcntl.h>
#include <stdint.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

// milliseconds on CLOCK_MONOTONIC (wall-clock changes do not move it)
static inline int64_t vti_mono_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

// a log in /tmp opened for appending, -1 when it cannot be had: another account may have made the name first, so only
// a regular file of user `uid` under this one name counts (no link to another of their files, no pipe to block on).
// Never 0..2: a spawned program's file actions replace those
static inline int vti_log_open(const char *path, unsigned uid)
{
    int fd = open(path, O_WRONLY | O_CREAT | O_APPEND | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC, 0644);
    struct stat st;
    if (fd >= 0 && (fstat(fd, &st) || !S_ISREG(st.st_mode) || (unsigned)st.st_uid != uid || st.st_nlink != 1)) {
        close(fd);
        return -1;
    }
    if (fd >= 0 && fd <= 2) {
        const int up = fcntl(fd, F_DUPFD_CLOEXEC, 3);
        close(fd);
        fd = up;
    }
    return fd;
}
