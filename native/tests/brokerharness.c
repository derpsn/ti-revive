// brokerharness.c - the POSIX broker's client message handling (src/broker/vtibroker_posix.c) without a Virus, for
// test_brokermsg.cpp (Linux, own binary brokertests): the whole broker is compiled in here so the tests reach its
// static client thread; the device (vticore.c), the libusb audio stream and the MIDI ports are stubs below, so
// nothing opens USB. A test serves one end of a socketpair as a broker client and talks protocol over the other.
#include <pthread.h>
#include <stdlib.h>
#include <unistd.h>
#define main vtibroker_main
static void bh_exit(void) __attribute__((noreturn)); // the broker's exit() ends only its thread here
#define exit(code) bh_exit()
static int bh_unlock(pthread_mutex_t *m); // a test can hold a client's thread right after an unlock (bh_pause_audio)
#define pthread_mutex_unlock(m) bh_unlock(m)
#include "../../src/broker/vtibroker_posix.c"
#undef pthread_mutex_unlock
#undef main
#undef exit

static int g_fake_dev;
// the stub device's own lock: the broker no longer holds g_cs_dev while it writes (T5)
static pthread_mutex_t g_bh = PTHREAD_MUTEX_INITIALIZER;
static int g_controls;             // g_bh: control requests that reached the stub device
static int g_writes;               // g_bh
static uint8_t g_last[VTIMSG_MAX]; // g_bh: the last write's bytes
static int g_last_len;
static int g_busy;     // g_bh: 1 = the "Virus" refuses OUT packets, a write waits until 0 (or keep() says stop)
static int g_inside;   // g_bh: writes (the link on/off too) waiting inside the device now
static int g_stopped;  // g_bh: writes that ended because keep() said stop

static int g_opening;  // g_bh: an open is going on (its give-back after a stop included)
static int g_exits, g_exit_while_opening; // g_bh
// refuses the handshake while g_busy, asking keep() every ms like vticore does per second
vti *vti_open_keep(vti_rx_cb cb, void *user, vti_keep_fn keep, void *u)
{
    (void)cb, (void)user;
    int go = 1;
    pthread_mutex_lock(&g_bh);
    g_opening = 1;
    while (g_busy && go) {
        pthread_mutex_unlock(&g_bh);
        go = !keep || keep(u);
        usleep(go ? 1000 : 50000); // given up: the interfaces go back, which takes a while
        pthread_mutex_lock(&g_bh);
    }
    g_opening = 0;
    pthread_mutex_unlock(&g_bh);
    return go ? (vti *)&g_fake_dev : NULL;
}
static void bh_exit(void) // the process would be gone: note what it left behind, give back the locks
{
    pthread_mutex_lock(&g_bh);
    g_exits++;
    g_exit_while_opening |= g_opening;
    pthread_mutex_unlock(&g_bh);
    pthread_mutex_unlock(&g_cs_dev);
    pthread_mutex_unlock(&g_cs_tx);
    pthread_mutex_unlock(&g_cs_open);
    pthread_exit(NULL);
}
static int g_left_open, g_closed; // vti_leave_open was called before the close; closes
void vti_leave_open(vti *v) { (void)v, g_left_open = 1; }
void vti_close(vti *v) { (void)v, g_closed++; }
int vti_is_dead(vti *v) { return v == NULL; }
static int g_unlinked; // g_bh: the last user had unlinked the Virus
int vti_linked(vti *v)
{
    (void)v;
    pthread_mutex_lock(&g_bh);
    int n = !g_unlinked;
    pthread_mutex_unlock(&g_bh);
    return n;
}
static char g_hubs[256]; // what the stub device reports as the hubs above it (E660), bh_hubs
const char *vti_hubs(vti *v) { return v ? g_hubs : ""; }
void bh_hubs(const char *t) { snprintf(g_hubs, sizeof g_hubs, "%s", t); }
int vti_reenumerate(vti *v) { return (void)v, -1; }
int vti_free_midi_in_usb(int wait) { (void)wait; return -1; } // -free-midi-in (#64): never run by the harness
int vti_setting_on(const char *key) { (void)key; return 0; }
void vti_settings_text(char *buf, size_t size) { (void)size; buf[0] = 0; }
void vti_libusb(vti *v, struct libusb_context **ctx, struct libusb_device_handle **h)
{
    (void)v;
    *ctx = NULL, *h = NULL;
}
void vti_set_tap(vti_tap_cb cb) { (void)cb; }
// g_bh held: waits while g_busy, asking keep() every ms like the retry loop does per timeout; 0 or "stopped"
static int wait_busy(vti_keep_fn keep, void *u)
{
    g_inside++;
    int r = 0;
    while (g_busy) {
        pthread_mutex_unlock(&g_bh);
        int go = !keep || keep(u);
        usleep(1000);
        pthread_mutex_lock(&g_bh);
        if (!go) {
            g_stopped++;
            r = -3;
            break;
        }
    }
    g_inside--;
    return r;
}
// counts the write on entry
int vti_write_keep(vti *v, uint8_t ep, const uint8_t *data, int len, vti_keep_fn keep, void *u)
{
    (void)v, (void)ep;
    pthread_mutex_lock(&g_bh);
    g_writes++;
    memcpy(g_last, data, (size_t)len);
    g_last_len = len;
    int r = wait_busy(keep, u);
    pthread_mutex_unlock(&g_bh);
    return r;
}
int vti_link(vti *v, int on, vti_keep_fn keep, void *u) // no part of g_writes: those are the messages
{
    (void)v;
    pthread_mutex_lock(&g_bh);
    int r = wait_busy(keep, u);
    if (!r)
        g_unlinked = !on;
    pthread_mutex_unlock(&g_bh);
    return r;
}
int vti_write(vti *v, uint8_t ep, const uint8_t *data, int len) { return vti_write_keep(v, ep, data, len, NULL, NULL); }
int vti_control(vti *v, uint8_t rt, uint8_t req, uint16_t val, uint16_t idx, uint8_t *d, uint16_t len)
{
    (void)v, (void)rt, (void)req, (void)val, (void)idx, (void)d, (void)len;
    pthread_mutex_lock(&g_bh);
    g_controls++; // a request that got as far as the Virus (audit 2026-11-29 #5: a refused one must not)
    pthread_mutex_unlock(&g_bh);
    return -1;
}
int bh_controls(void)
{
    pthread_mutex_lock(&g_bh);
    int n = g_controls;
    pthread_mutex_unlock(&g_bh);
    return n;
}
int vla_start(struct libusb_context *ctx, struct libusb_device_handle *h, uint32_t rate, vla_in_fn in, vla_out_fn out,
              void *user)
{
    (void)ctx, (void)h, (void)rate, (void)in, (void)out, (void)user;
    return -1;
}
static int g_hold_stop, g_in_stop; // g_bh: vla_stop waits while g_hold_stop; calls waiting in it now
static int g_paused;               // g_bh: an audio request is in the pause of bh_pause_audio
int bh_clients(void);
static int g_stuck;                // the stream's transfers never came back
void vla_stop(void)
{
    pthread_mutex_lock(&g_bh);
    g_in_stop++;
    while (g_hold_stop) {
        pthread_mutex_unlock(&g_bh);
        usleep(1000);
        pthread_mutex_lock(&g_bh);
    }
    g_in_stop--;
    pthread_mutex_unlock(&g_bh);
}
int vla_stuck_on(struct libusb_device_handle *h) { return (void)h, g_stuck; }
static int g_pause_audio;         // g_bh: the next audio request pauses once it gives g_cs_dev back
static __thread int tl_in_audio;  // this thread is in that request
int vla_running(void) // the audio request asks this first, under g_cs_dev
{
    pthread_mutex_lock(&g_bh);
    tl_in_audio = g_pause_audio;
    g_pause_audio = 0;
    pthread_mutex_unlock(&g_bh);
    return g_shm && g_shm->streaming;
}
static int bh_unlock(pthread_mutex_t *m)
{
    const int r = pthread_mutex_unlock(m);
    if (m == &g_cs_dev && tl_in_audio) { // the worst moment: another client leaves here, all of its clean-up runs
        tl_in_audio = 0;
        const int before = bh_clients();
        pthread_mutex_lock(&g_bh);
        g_paused = 1;
        pthread_mutex_unlock(&g_bh);
        for (int i = 0; i < 2000 && bh_clients() == before; i++)
            usleep(1000);
        pthread_mutex_lock(&g_cs_dev); // the leaving client holds it until its audio stop is done
        pthread_mutex_unlock(&g_cs_dev);
    }
    return r;
}
int vla_rate_lost(void) { return 0; }
int vla_switch_rate(uint32_t rate, void (*before_start)(uint32_t rate)) { return (void)rate, (void)before_start, -2; }
uint32_t vla_rate(void) { return 44100; }
void vti_keyport_start(void) {}
void vti_keyport_send(const uint8_t *msg, int n) { (void)msg, (void)n; }
void vti_dinport_send(const uint8_t *msg, int n) { (void)msg, (void)n; }
int vti_porthelper_main(int option_on, int ctrl_cc) { return (void)option_on, (void)ctrl_cc, 0; } // -ports-signin (#65): never run here
void vti_keyport_log_counts(void) {}

// ---- what the tests call ----
void bh_device(int open) // a "Virus" for the client thread: only vti_write above is ever called on it
{
    pthread_mutex_lock(&g_cs_tx); // both, as the broker does: a client that left may still be at its unlink
    pthread_mutex_lock(&g_cs_dev);
    g_dev = open ? (vti *)&g_fake_dev : NULL;
    pthread_mutex_unlock(&g_cs_dev);
    pthread_mutex_unlock(&g_cs_tx);
    pthread_mutex_lock(&g_bh);
    g_writes = g_stopped = g_unlinked = 0;
    pthread_mutex_unlock(&g_bh);
}

int bh_open(void) // the device thread's open, on the calling thread; 1 = the Virus is open
{
    pthread_mutex_lock(&g_cs_open);
    pthread_mutex_lock(&g_cs_tx);
    pthread_mutex_lock(&g_cs_dev);
    open_device();
    const int r = g_dev != NULL;
    pthread_mutex_unlock(&g_cs_dev);
    pthread_mutex_unlock(&g_cs_tx);
    pthread_mutex_unlock(&g_cs_open);
    return r;
}

int bh_opening(void)
{
    pthread_mutex_lock(&g_bh);
    int n = g_opening;
    pthread_mutex_unlock(&g_bh);
    return n;
}

void bh_signal(void) // the broker gets a SIGTERM (its signal thread, with a signal of the test's own)
{
    static sigset_t set;
    sigemptyset(&set);
    sigaddset(&set, SIGUSR1);
    pthread_sigmask(SIG_BLOCK, &set, NULL);
    pthread_mutex_lock(&g_bh);
    g_exits = g_exit_while_opening = 0;
    pthread_mutex_unlock(&g_bh);
    pthread_t t;
    pthread_create(&t, NULL, signal_thread, &set);
    pthread_kill(t, SIGUSR1);
    pthread_detach(t);
}

int bh_exited(void) // 0 = not yet, 1 = exited, 2 = exited in the middle of an open
{
    pthread_mutex_lock(&g_bh);
    int n = g_exits ? 1 + g_exit_while_opening : 0;
    pthread_mutex_unlock(&g_bh);
    return n;
}

void bh_restart(void) { g_quit = 0; } // after bh_signal, once it exited: the next test's broker runs

void bh_busy(int on) // the "Virus" refuses (1) or takes (0) OUT packets
{
    pthread_mutex_lock(&g_bh);
    g_busy = on;
    pthread_mutex_unlock(&g_bh);
}

void bh_unlinked(void)
{
    pthread_mutex_lock(&g_bh);
    g_unlinked = 1;
    pthread_mutex_unlock(&g_bh);
}

// an audio stream that runs: its memory is the harness's own, never the shared memory of the user's real broker
void bh_streaming(int on)
{
    static vti_audio_shm shm;
    pthread_mutex_lock(&g_cs_dev);
    g_shm = on ? &shm : NULL;
    shm.streaming = on;
    pthread_mutex_unlock(&g_cs_dev);
}

int bh_is_streaming(void)
{
    pthread_mutex_lock(&g_cs_dev);
    int n = g_shm && g_shm->streaming;
    pthread_mutex_unlock(&g_cs_dev);
    return n;
}

// the next audio request waits after it gave the device lock back until a client has left; bh_paused = it waits there
void bh_pause_audio(void)
{
    pthread_mutex_lock(&g_bh);
    g_pause_audio = 1;
    g_paused = 0;
    pthread_mutex_unlock(&g_bh);
}

int bh_paused(void)
{
    pthread_mutex_lock(&g_bh);
    int n = g_paused;
    pthread_mutex_unlock(&g_bh);
    return n;
}

void bh_hold_stop(int on) // the stream's stop does not end while on
{
    pthread_mutex_lock(&g_bh);
    g_hold_stop = on;
    pthread_mutex_unlock(&g_bh);
}

int bh_in_stop(void)
{
    pthread_mutex_lock(&g_bh);
    int n = g_in_stop;
    pthread_mutex_unlock(&g_bh);
    return n;
}

void bh_rx(const uint8_t *data, int len) { on_rx(NULL, VTI_EP_MI04_IN, data, len); } // as the USB reader thread does

// closes the device as the device thread and the exits do; 1 = its handle was left open for the lost transfers
int bh_close(int stuck)
{
    pthread_mutex_lock(&g_cs_tx);
    pthread_mutex_lock(&g_cs_dev);
    g_stuck = stuck;
    g_left_open = g_closed = 0;
    close_device();
    const int r = g_closed == 1 && !g_dev ? g_left_open : -1;
    g_stuck = 0;
    pthread_mutex_unlock(&g_cs_dev);
    pthread_mutex_unlock(&g_cs_tx);
    return r;
}

int bh_inside(void)
{
    pthread_mutex_lock(&g_bh);
    int n = g_inside;
    pthread_mutex_unlock(&g_bh);
    return n;
}

int bh_stopped(void)
{
    pthread_mutex_lock(&g_bh);
    int n = g_stopped;
    pthread_mutex_unlock(&g_bh);
    return n;
}

void bh_serve(int fd) // as main() does for an accepted connection
{
    client *c = calloc(1, sizeof *c);
    c->fd = fd;
    pthread_mutex_init(&c->wr, NULL);
    pthread_t t;
    pthread_create(&t, NULL, client_thread, c);
    pthread_detach(t);
    // T22: return once the thread holds its slot, so tests see clients in their slots in creation order (before T23
    // the next owner was chosen by slot, and a late slot handed the Virus to the wrong one: 2 s, -1).
    for (int i = 0; i < 2000; i++) {
        int in = 0;
        pthread_mutex_lock(&g_cs_clients);
        for (int k = 0; k < MAX_CLIENTS; k++)
            in |= g_clients[k] == c;
        pthread_mutex_unlock(&g_cs_clients);
        if (in)
            return;
        usleep(1000);
    }
}

int bh_clients(void)
{
    int n = 0;
    pthread_mutex_lock(&g_cs_clients);
    for (int i = 0; i < MAX_CLIENTS; i++)
        n += g_clients[i] != NULL;
    pthread_mutex_unlock(&g_cs_clients);
    return n;
}

int bh_observers(void) { return __atomic_load_n(&g_obs_count, __ATOMIC_SEQ_CST); }

int bh_writes(uint8_t *last, int *len) // the number of writes that reached the Virus, and the last one
{
    pthread_mutex_lock(&g_bh);
    int n = g_writes;
    memcpy(last, g_last, (size_t)g_last_len);
    *len = g_last_len;
    pthread_mutex_unlock(&g_bh);
    return n;
}

int bh_send(int fd, int len) // send_msg of `len` payload bytes to fd (a client that is not served), its result
{
    static uint8_t zero[2 * VTIMSG_MAX];
    client c = {0};
    c.fd = fd;
    pthread_mutex_init(&c.wr, NULL);
    int r = send_msg(&c, VTIMSG_STATE, zero, len, NULL, 0);
    pthread_mutex_destroy(&c.wr);
    return r;
}
