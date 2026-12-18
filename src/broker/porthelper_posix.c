// porthelper_posix.c - see porthelper.h. macOS and Linux.
#ifdef __linux__
#define _GNU_SOURCE // struct ucred
#endif
#include "porthelper.h"
#include "devslot.h"
#include "midifeed.h"
#include "portout.h"
#include "posixutil.h"
#include "portwait.h"
#include "vticore.h"
#include "vtikeyport.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif

extern char **environ;

static void ports_path(char *out, size_t cap, unsigned uid)
{
    vti_ports_sock_path(out, cap, uid, getenv("XDG_RUNTIME_DIR"));
}

// the other end is this user (or root): on macOS the socket is in /tmp, where another user could have made the name
static int peer_is(int fd, unsigned uid)
{
#ifdef __APPLE__
    uid_t u;
    gid_t g;
    return getpeereid(fd, &u, &g) == 0 && ((unsigned)u == uid || u == 0);
#else
    struct ucred c;
    socklen_t len = sizeof c;
    return getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &c, &len) == 0 && ((unsigned)c.uid == uid || c.uid == 0);
#endif
}

// ---- the broker's side ----

int vti_portlink_open(unsigned uid)
{
    struct sockaddr_un sa = {.sun_family = AF_UNIX};
    ports_path(sa.sun_path, sizeof sa.sun_path, uid);
    const int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return -1;
    if (connect(fd, (struct sockaddr *)&sa, sizeof sa) != 0) { // no helper (the option is off): the usual case
        close(fd);
        return -1;
    }
    if (!peer_is(fd, uid)) {
        vti_log("MIDI ports: %s belongs to another user, making our own ports\n", sa.sun_path);
        close(fd);
        return -1;
    }
    fcntl(fd, F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
    int one = 1; // a helper that is gone must not end the broker (macOS has no MSG_NOSIGNAL)
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
    // the greeting: one byte that is no frame marker (the reader skips it). It tells the helper a broker is here, not a
    // second helper checking whether one runs; only then does it hand over what it held
    const uint8_t hello = 0;
    if (write(fd, &hello, 1) != 1) {
        close(fd);
        return -1;
    }
    vti_log("MIDI ports: using the ports of the sign-in helper (%s, #65)\n", sa.sun_path);
    return fd;
}

static vti_portout g_lout[2]; // cable k; only the link reader thread touches them
static vti_rate g_lrate[2];
static unsigned g_lin[2]; // messages from programs to the Virus, for the log; the link reader thread

static void link_to_virus(void *user, const uint8_t *packets, int len)
{
    const int port = (int)(intptr_t)user;
    const int wait = vti_portout_pace(&g_lrate[port], len, vti_mono_ms());
    if (wait > 0)
        usleep((useconds_t)wait * 1000); // the program's MIDI waits here, like on a cable
    if (vti_port_write(packets, len) == 0 && g_lin[port]++ == 0)
        vti_log("MIDI port %s: first message from a program to the Virus (through the sign-in helper)\n",
                port ? "Synth" : "MIDI");
}

static void link_frame(void *user, int port, const uint8_t *msg, int n)
{
    (void)user;
    vti_portout_feed(&g_lout[port], msg, n, link_to_virus, (void *)(intptr_t)port);
}

static void *link_reader(void *arg)
{
    const int fd = (int)(intptr_t)arg;
    vti_midifeed_reader r;
    vti_midifeed_init(&r);
    uint8_t buf[4096];
    for (;;) {
        const ssize_t n = read(fd, buf, sizeof buf);
        if (n > 0)
            vti_midifeed_read(&r, buf, (int)n, link_frame, NULL);
        else if (n == 0 || errno != EINTR)
            break;
    }
    // shortcut: the helper ended (sign-out, crash) while this broker runs: no ports until the next broker; it could
    // make its own ports here if that ever matters
    vti_log("MIDI ports: the sign-in helper is gone (%u + %u messages from programs to the Virus)\n", g_lin[1],
            g_lin[0]);
    return NULL;
}

int vti_portlink_reader(int fd)
{
    for (int k = 0; k < 2; k++) {
        vti_portout_init(&g_lout[k], (uint8_t)k);
        vti_portout_rate_init(&g_lrate[k]);
    }
    pthread_t t;
    if (pthread_create(&t, NULL, link_reader, (void *)(intptr_t)fd) != 0)
        return 0;
    pthread_detach(t);
    return 1;
}

static int write_nb(void *user, const uint8_t *b, int n)
{
#ifdef MSG_NOSIGNAL
    const ssize_t w = send((int)(intptr_t)user, b, (size_t)n, MSG_DONTWAIT | MSG_NOSIGNAL);
#else
    const ssize_t w = send((int)(intptr_t)user, b, (size_t)n, MSG_DONTWAIT);
#endif
    if (w < 0)
        return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR ? 0 : -1;
    return (int)w;
}

int vti_portlink_send(int fd, int port, const uint8_t *msg, int n)
{
    static vti_midifeed_out o; // the broker serializes its USB reader threads here (g_cs_ports)
    int ok = 1;
    for (int at = 0; at < n; at += 3) {
        uint8_t f[5];
        const int len = vti_midifeed_frame(port, msg + at, n - at < 3 ? n - at : 3, f, (int)sizeof f);
        ok &= vti_midifeed_send(&o, f, len, write_nb, (void *)(intptr_t)fd);
    }
    return ok;
}

// ---- the helper ----

typedef struct {
    int conn;    // the broker, or -1
    int greeted; // conn sent its greeting (vti_portlink_open): a broker, not a second helper's check
    vti_portwait wait;
    vti_portwait out; // to the broker, as its socket takes it: it reads at cable speed, the loop must not wait (#9)
    int64_t t0;
    unsigned uid;
} helper;

// what was held for the broker: into the empty queue (both buffers are the same size)
static void flush_to(void *user, const uint8_t *b, int n)
{
    vti_portwait *o = (vti_portwait *)user;
    if (n > 0 && n <= (int)sizeof o->buf - o->len)
        memcpy(o->buf + o->len, b, (size_t)n), o->len += n;
}

// as much of the queue as the socket takes now; an error: poll sees the broker gone next
static void send_queued(helper *h)
{
    vti_portwait_took(&h->out, write_nb((void *)(intptr_t)h->conn, h->out.buf, h->out.len));
}

static void drop_conn(helper *h)
{
    close(h->conn);
    h->conn = -1;
    vti_portwait_init(&h->out);
}

// no broker answers: Linux' systemd (tirevive-broker.socket) or the libusb package's launchd socket starts one at a
// connect; else (macOS' normal package, Linux without systemd) start this program as the plug-in does
static void start_broker(helper *h, const char *why)
{
    struct sockaddr_un sa = {.sun_family = AF_UNIX};
    vti_sock_path(sa.sun_path, sizeof sa.sun_path, h->uid, "", getenv("XDG_RUNTIME_DIR"));
    const int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (s >= 0 && connect(s, (struct sockaddr *)&sa, sizeof sa) == 0) {
        close(s); // the broker takes it as a client that left at once
        vti_log("ports-signin: %s, the broker's socket was asked to start one\n", why);
        return;
    }
    if (s >= 0)
        close(s);
    char self[PATH_MAX];
#ifdef __APPLE__
    char raw[PATH_MAX];
    uint32_t size = sizeof raw;
    if (_NSGetExecutablePath(raw, &size) != 0 || !realpath(raw, self))
        return;
#else
    const ssize_t n = readlink("/proc/self/exe", self, sizeof self - 1);
    if (n <= 0)
        return;
    self[n] = 0;
#endif
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&fa, 1, "/dev/null", O_WRONLY, 0);
#ifdef __APPLE__ // the broker's log, as when the plug-in starts it (broker.cpp)
    char log[64];
    vti_broker_log_path(log, sizeof log, h->uid, "");
    const int lfd = vti_log_open(log, h->uid);
    if (lfd >= 0) // else the broker runs without a log
        posix_spawn_file_actions_adddup2(&fa, lfd, 2);
    else
        posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
#endif
    posix_spawnattr_t at;
    posix_spawnattr_init(&at);
    sigset_t def; // the helper ignores both; the broker starts with the defaults, as when the plug-in starts it
    sigemptyset(&def);
    sigaddset(&def, SIGPIPE);
    sigaddset(&def, SIGCHLD);
    posix_spawnattr_setsigdefault(&at, &def);
    posix_spawnattr_setflags(&at, POSIX_SPAWN_SETSID | POSIX_SPAWN_SETSIGDEF);
    char *argv[] = {self, NULL};
    pid_t pid;
    const int e = posix_spawn(&pid, self, &fa, &at, argv, environ);
    posix_spawnattr_destroy(&at);
    posix_spawn_file_actions_destroy(&fa);
#ifdef __APPLE__
    if (lfd >= 0)
        close(lfd);
#endif
    if (e)
        vti_log("ports-signin: %s, the broker did not start (%s)\n", why, strerror(e));
    else
        vti_log("ports-signin: %s, started the broker\n", why);
}

// a message a program sent to the ports: to the broker, or held until one is there
static void from_program(void *user, int port, const uint8_t *msg, int n)
{
    helper *h = (helper *)user;
    uint8_t f[5];
    const int len = vti_midifeed_frame(port, msg, n, f, (int)sizeof f);
    if (len <= 0)
        return;
    if (h->conn >= 0 && h->greeted)
        vti_portwait_add(&h->out, f, len); // full: dropped whole, never spliced (portwait.h)
    else if (vti_portwait_hold(&h->wait, f, len, (uint32_t)(vti_mono_ms() - h->t0)))
        start_broker(h, "a program sends");
}

static void to_programs(void *user, int port, const uint8_t *msg, int n)
{
    (void)user;
    vti_ports_out(port, msg, n);
}

int vti_porthelper_main(int option_on, int ctrl_cc)
{
    if (!option_on && !ctrl_cc)
        return 0;
    signal(SIGCHLD, SIG_IGN); // started brokers are reaped by the system
    signal(SIGPIPE, SIG_IGN);
    static helper h; // the hold buffer is 16 KB
    h.conn = -1;
    h.uid = (unsigned)getuid();
#ifdef __APPLE__ // its own log: launchd would open a fixed name in /tmp, which another account can make first
    char log[64];
    vti_ports_log_path(log, sizeof log, h.uid);
    const int lfd = vti_log_open(log, h.uid);
    if (lfd >= 0) {
        dup2(lfd, 2);
        close(lfd);
    }
#endif
    if (ctrl_cc) // #70: the panel as a controller needs a broker from sign-in on; it stays while the option is on
        start_broker(&h, "the panel as MIDI controller is on");
    if (!option_on)
        return 0;
    h.t0 = vti_mono_ms();
    vti_portwait_init(&h.wait);
    vti_portwait_init(&h.out);
    struct sockaddr_un sa = {.sun_family = AF_UNIX};
    ports_path(sa.sun_path, sizeof sa.sun_path, h.uid);
    int s = socket(AF_UNIX, SOCK_STREAM, 0);
    if (connect(s, (struct sockaddr *)&sa, sizeof sa) == 0) { // one per user
        vti_log("ports-signin: a helper is running already\n");
        return 0;
    }
    close(s);
    unlink(sa.sun_path);
    s = socket(AF_UNIX, SOCK_STREAM, 0);
    // a broker it starts outlives it: an inherited listener would answer the next helper's check above
    fcntl(s, F_SETFD, FD_CLOEXEC);
    const mode_t um = umask(077);
    const int bound = bind(s, (struct sockaddr *)&sa, sizeof sa);
    umask(um);
    if (bound || chmod(sa.sun_path, 0600) || listen(s, 4)) {
        vti_log("ports-signin: socket %s: %s\n", sa.sun_path, strerror(errno));
        return 1;
    }
    // after the listener (a second helper still sees this one), before our ports: a second set of the same names would
    // hold what programs send while that broker never comes to us. A broker started meanwhile connects; it waits in the
    // backlog until the loop below accepts it
    if (vti_ports_exist()) {
        vti_log("ports-signin: a broker with its own ports runs; waiting until it exits\n");
        while (vti_ports_exist())
            sleep(1);
    }
    int p[2]; // what programs send, from the platform's port threads to this loop
    if (pipe(p) || fcntl(p[0], F_SETFD, FD_CLOEXEC) || fcntl(p[1], F_SETFD, FD_CLOEXEC) || !vti_ports_make(p[1])) {
        vti_log("ports-signin: no MIDI ports\n");
        unlink(sa.sun_path);
        return 1;
    }
    vti_log("ports-signin: the MIDI ports are there; a program's first message starts the broker (#65)\n");
    vti_midifeed_reader from_ports, from_broker;
    vti_midifeed_init(&from_ports);
    vti_midifeed_init(&from_broker);
    uint8_t buf[4096];
    for (;;) {
        const short want = (short)(POLLIN | (h.out.len ? POLLOUT : 0));
        // no room in the queue for one read's frames (+ a frame begun in the last read): a program's MIDI waits in
        // the pipe, as when this loop wrote blocking (a bank dump loses nothing), and the Virus' MIDI still goes out
        const int room = (int)sizeof h.out.buf - h.out.len >= (int)sizeof buf + 8 + VTI_PORTWAIT_VOID_LEN;
        struct pollfd pf[3] = {{s, POLLIN, 0}, {room ? p[0] : -1, POLLIN, 0}, {h.conn, want, 0}};
        if (poll(pf, 3, -1) < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (h.conn >= 0 && (pf[2].revents & (POLLIN | POLLHUP | POLLERR))) {
            const ssize_t n = read(h.conn, buf, sizeof buf);
            if (n > 0) {
                if (!h.greeted) {
                    h.greeted = 1;
                    const int held = h.wait.len;
                    const unsigned dropped = h.wait.dropped;
                    vti_portwait_flush(&h.wait, flush_to, &h.out, (uint32_t)(vti_mono_ms() - h.t0));
                    if (!held)
                        vti_log("ports-signin: a broker is there\n");
                    else
                        vti_log(h.wait.dropped != dropped
                                    ? "ports-signin: a broker is there, %d bytes held over 10 s dropped\n"
                                    : "ports-signin: a broker is there, %d bytes held for it handed on\n",
                                held);
                }
                vti_midifeed_read(&from_broker, buf, (int)n, to_programs, NULL);
            } else if (n == 0 || errno != EINTR) {
                drop_conn(&h);
                if (h.greeted)
                    vti_log("ports-signin: the broker left; the ports stay\n");
            }
        }
        if (h.conn >= 0 && (pf[2].revents & POLLOUT))
            send_queued(&h);
        if (pf[0].revents & POLLIN) {
            const int c = accept(s, NULL, NULL);
            if (c >= 0 && vti_porthelper_refuse(h.conn, h.greeted, peer_is(c, h.uid))) {
                close(c);
            } else if (c >= 0) {
                if (h.conn >= 0)
                    drop_conn(&h);
                h.conn = c;
                h.greeted = 0;
                fcntl(c, F_SETFD, FD_CLOEXEC);
                vti_midifeed_init(&from_broker);
            }
        }
        if (pf[1].revents & POLLIN) {
            const ssize_t n = read(p[0], buf, sizeof buf);
            if (n > 0)
                vti_midifeed_read(&from_ports, buf, (int)n, from_program, &h);
        }
    }
    return 1;
}
