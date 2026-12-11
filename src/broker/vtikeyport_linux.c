// vtikeyport_linux.c - see vtikeyport.h. Linux: two ports of an ALSA sequencer client "TI Revive", numbered as the
// kernel's own driver had them when it owned the Virus (E016: port 0 "Virus TI MIDI", port 1 "Virus TI Synth"); named
// "TI Revive MIDI" / "TI Revive Synth" since 0.8.43 (branding cleanup). The broker owns the Virus' interfaces through libusb, and with them gone
// from snd-usb-audio the kernel's ports are gone too. Straight on /dev/snd/seq with the kernel's ioctls (seqevent.h):
// no alsa-lib in the broker. PipeWire and JACK bridges pick sequencer ports up like any other. Both ports also take what
// programs send (#65): a reader thread hands it to portout.h and on to the Virus (vti_port_write).
#include "vtikeyport.h"
#include "seqevent.h"
#include "portout.h"
#include "posixutil.h"
#include "porthelper.h"
#include "midifeed.h"
#include "vticore.h"
#include "devslot.h"
#include "seqretry.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

#define PORT_MIDI 0  // cable 0: the DIN MIDI In / Out
#define PORT_SYNTH 1 // cable 1: the Virus keys / the synth

static atomic_int g_fd = -1;
static atomic_uint g_sent[2], g_failed[2]; // for the log: did the messages get as far as the sequencer
static atomic_uint g_in[2];                // messages from programs handed on to the Virus
static atomic_int g_made[2];
static vti_portout g_out[2]; // port k writes cable k; only the reader thread touches them
static vti_rate g_rate[2];
static char g_name[2][32] = {"TI Revive MIDI", "TI Revive Synth"}; // Virus N of several: "TI Revive N MIDI" (#45)
// #65 (porthelper.h): the broker uses the sign-in helper's ports (g_link_fd), or this process IS that helper and what
// programs send goes to it as frames (g_back_fd) instead of to the Virus
static int g_link_fd = -1, g_back_fd = -1;

static int make_port(int fd, int client, int port)
{
    struct snd_seq_port_info pi;
    memset(&pi, 0, sizeof pi);
    pi.addr.client = (unsigned char)client;
    pi.addr.port = (unsigned char)port;
    pi.flags = SNDRV_SEQ_PORT_FLG_GIVEN_PORT; // the kernel driver's numbers, not the next free ones
    snprintf(pi.name, sizeof pi.name, "%s", g_name[port]);
    pi.capability = SNDRV_SEQ_PORT_CAP_READ | SNDRV_SEQ_PORT_CAP_SUBS_READ | SNDRV_SEQ_PORT_CAP_WRITE |
                    SNDRV_SEQ_PORT_CAP_SUBS_WRITE; // both ways, as the original's ports (E620)
    pi.type = SNDRV_SEQ_PORT_TYPE_MIDI_GENERIC | SNDRV_SEQ_PORT_TYPE_HARDWARE | SNDRV_SEQ_PORT_TYPE_PORT;
    pi.midi_channels = 16;
    if (ioctl(fd, SNDRV_SEQ_IOCTL_CREATE_PORT, &pi) < 0) {
        vti_log("MIDI port \"%s\": not created (%s)\n", g_name[port], strerror(errno));
        return 0;
    }
    return 1;
}

// one whole message from a program, at MIDI cable speed (portout.h), to the Virus
static void to_virus(void *user, const uint8_t *packets, int len)
{
    const int port = (int)(intptr_t)user;
    const int wait = vti_portout_pace(&g_rate[port], len, vti_mono_ms());
    if (wait > 0)
        usleep((useconds_t)wait * 1000); // the program's MIDI waits here, like on a cable
    if (vti_port_write(packets, len) == 0 && atomic_fetch_add(&g_in[port], 1) == 0)
        vti_log("MIDI port \"%s\": first message from a program to the Virus\n", g_name[port]);
}

// the sign-in helper (#65): the program's message as frames to its main loop (a pipe; blocking, as on a cable)
static void to_helper_loop(int port, const uint8_t *msg, int n)
{
    for (int at = 0; at < n; at += 3) {
        uint8_t f[5];
        const int len = vti_midifeed_frame(port, msg + at, n - at < 3 ? n - at : 3, f, (int)sizeof f);
        if (len > 0 && write(g_back_fd, f, (size_t)len) != len)
            return;
    }
}

// What programs send to the ports (#65): every event to its port's portout.h, on its own thread (the rate may wait)
static void *reader(void *arg)
{
    const int fd = (int)(intptr_t)arg;
    static uint8_t buf[VTI_PORTOUT_SYSEX_MAX + 4096], msg[VTI_PORTOUT_SYSEX_MAX];
    int overflow = 0;
    for (;;) {
        struct pollfd pf = {fd, POLLIN, 0};
        if (poll(&pf, 1, -1) < 0 && errno != EINTR)
            break;
        const ssize_t r = read(fd, buf, sizeof buf);
        if (r < 0) {
            if (errno == ENOSPC && !overflow++) // the kernel's input pool ran over: events were lost
                vti_log("MIDI port: the sequencer dropped messages to the Virus (a program sent faster than MIDI)\n");
            if (errno == EAGAIN || errno == EINTR || errno == ENOSPC)
                continue;
            vti_log("MIDI port: reading the sequencer failed (%s), the ports no longer take messages\n", strerror(errno));
            break;
        }
        for (int at = 0; at < r;) {
            int used = 0;
            const int n = vti_seq_decode(buf + at, (int)r - at, msg, (int)sizeof msg, &used);
            if (!used)
                break;
            struct snd_seq_event ev;
            memcpy(&ev, buf + at, sizeof ev);
            const int port = ev.dest.port;
            if (n > 0 && (port == PORT_MIDI || port == PORT_SYNTH) && g_back_fd >= 0)
                to_helper_loop(port, msg, n);
            else if (n > 0 && (port == PORT_MIDI || port == PORT_SYNTH))
                vti_portout_feed(&g_out[port], msg, n, to_virus, (void *)(intptr_t)port);
            at += used;
        }
    }
    return NULL;
}

static int g_open_err; // errno of make_ports' last failed open of /dev/snd/seq, 0 after any other outcome

// Quick (no server to wait for, unlike CoreMIDI): runs on the broker's start-up path. `quiet`: a retry, the first
// failure was logged already
static int make_ports(int quiet)
{
    g_open_err = 0;
    vti_slot_port_name(g_name[0], sizeof g_name[0], "MIDI", vti_slot);
    vti_slot_port_name(g_name[1], sizeof g_name[1], "Synth", vti_slot);
    // non-blocking: the USB reader thread writes, and a full sequencer pool must cost a message, never a stall
    const int fd = open("/dev/snd/seq", O_RDWR | O_NONBLOCK | O_CLOEXEC); // the reader thread polls it
    if (fd < 0) {
        g_open_err = errno;
        if (!quiet)
            vti_log("MIDI port: no ALSA sequencer (/dev/snd/seq: %s)\n", strerror(g_open_err));
        return 0;
    }
    int client = -1;
    struct snd_seq_client_info ci;
    memset(&ci, 0, sizeof ci);
    if (ioctl(fd, SNDRV_SEQ_IOCTL_CLIENT_ID, &client) < 0 || client < 0) {
        vti_log("MIDI port: no sequencer client (%s)\n", strerror(errno));
        close(fd);
        return 0;
    }
    ci.client = client;
    if (ioctl(fd, SNDRV_SEQ_IOCTL_GET_CLIENT_INFO, &ci) == 0) {
        vti_slot_port_name(ci.name, sizeof ci.name, "", vti_slot);
        if (ioctl(fd, SNDRV_SEQ_IOCTL_SET_CLIENT_INFO, &ci) < 0) // the ports still work under the default name
            vti_log("MIDI port: client name not set (%s)\n", strerror(errno));
    }
    int any = 0;
    for (int k = 0; k < 2; k++) // both, as the kernel driver had them; one failing leaves the other
        if (make_port(fd, client, k)) {
            atomic_store(&g_made[k], 1);
            any = 1;
            vti_log("MIDI port \"%s\" is there (sequencer %d:%d, %s to the DAW and back)\n", g_name[k], client, k,
                    k == PORT_SYNTH ? "Virus keys" : "the Virus' MIDI In");
        }
    if (!any) {
        close(fd);
        return 0;
    }
    atomic_store(&g_fd, fd);
    for (int k = 0; k < 2; k++) {
        vti_portout_init(&g_out[k], (uint8_t)k);
        vti_portout_rate_init(&g_rate[k]);
    }
    pthread_t t;
    if (pthread_create(&t, NULL, reader, (void *)(intptr_t)fd) == 0)
        pthread_detach(t);
    else
        vti_log("MIDI port: no reader thread, the ports only send to the DAW\n");
    return 1;
}

// #70 (E643): with ctrl-cc the broker starts at sign-in, a moment before the session's user may open the sequencer,
// and stays until sign-out; one failed open left it without ports for good. Every 2 s, as the USB device
static int try_ports(void *ctx, int quiet)
{
    (void)ctx;
    return make_ports(quiet) ? 0 : g_open_err ? g_open_err : -1;
}
static void nap_2s(void *ctx)
{
    (void)ctx;
    sleep(2);
}
static void *retry_ports(void *arg)
{
    vti_log("MIDI port: trying the sequencer again every 2 s\n");
    vti_seq_wait(try_ports, nap_2s, NULL, (int)(intptr_t)arg);
    return NULL;
}

void vti_keyport_start(void)
{
    // #65: the sign-in helper's ports (option midi-signin) when it runs, else our own as before. Virus 1 only
    const int fd = vti_slot == 1 ? vti_portlink_open((unsigned)getuid()) : -1;
    if (fd >= 0 && vti_portlink_reader(fd)) {
        g_link_fd = fd;
        return;
    }
    if (fd >= 0)
        close(fd);
    pthread_t t;
    const int err = try_ports(NULL, 0);
    if (err && vti_seq_open_retry(err) && pthread_create(&t, NULL, retry_ports, (void *)(intptr_t)err) == 0)
        pthread_detach(t);
}

int vti_ports_exist(void)
{
    char want[sizeof ((struct snd_seq_client_info *)0)->name];
    vti_slot_port_name(want, sizeof want, "", 1);
    const int fd = open("/dev/snd/seq", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0)
        return 0;
    struct snd_seq_client_info ci;
    memset(&ci, 0, sizeof ci);
    ci.client = -1;
    int found = 0;
    while (!found && ioctl(fd, SNDRV_SEQ_IOCTL_QUERY_NEXT_CLIENT, &ci) == 0)
        found = strcmp(ci.name, want) == 0;
    close(fd);
    return found;
}

int vti_ports_make(int back_fd)
{
    g_back_fd = back_fd;
    // the sign-in helper starts with the session too (#70, E643): wait for access like the broker, before its loop
    const int err = try_ports(NULL, 0);
    if (err && vti_seq_open_retry(err))
        vti_log("MIDI port: trying the sequencer again every 2 s\n");
    return vti_seq_wait(try_ports, nap_2s, NULL, err);
}

static void send_to(int port, const uint8_t *msg, int n)
{
    if (g_link_fd >= 0) { // the sign-in helper's ports (#65)
        if (vti_portlink_send(g_link_fd, port, msg, n)) {
            if (atomic_fetch_add(&g_sent[port], 1) == 0)
                vti_log("MIDI port \"%s\": first message handed to the sign-in helper\n", g_name[port]);
        } else {
            atomic_fetch_add(&g_failed[port], 1);
        }
        return;
    }
    const int fd = atomic_load(&g_fd);
    if (fd < 0 || !atomic_load(&g_made[port]))
        return;
    uint8_t buf[sizeof(struct snd_seq_event) + 16];
    const int len = vti_seq_encode(msg, n, port, buf, (int)sizeof buf);
    if (len <= 0)
        return; // nothing a sequencer event can carry (vti_seq_encode drops incomplete and undefined messages)
    const ssize_t w = write(fd, buf, (size_t)len);
    if (w == len) {
        if (atomic_fetch_add(&g_sent[port], 1) == 0)
            vti_log("MIDI port \"%s\": first message handed to the sequencer\n", g_name[port]);
    } else if (atomic_fetch_add(&g_failed[port], 1) == 0) { // once: this runs per message on the USB reader thread
        vti_log("MIDI port \"%s\": message not handed to the sequencer (%s)\n", g_name[port],
                w < 0 ? strerror(errno) : "short write");
    }
}

void vti_keyport_send(const uint8_t *msg, int n) { send_to(PORT_SYNTH, msg, n); }
void vti_dinport_send(const uint8_t *msg, int n) { send_to(PORT_MIDI, msg, n); }
void vti_ports_out(int port, const uint8_t *msg, int n) { send_to(port == PORT_SYNTH ? PORT_SYNTH : PORT_MIDI, msg, n); }

void vti_keyport_log_counts(void)
{
    for (int k = 0; k < 2; k++)
        if (g_link_fd >= 0)
            vti_log("MIDI port \"%s\": %u messages handed to the sign-in helper, %u not\n", g_name[k],
                    atomic_load(&g_sent[k]), atomic_load(&g_failed[k]));
        else if (atomic_load(&g_made[k]))
            vti_log("MIDI port \"%s\": %u messages handed to the sequencer, %u failed; %u from programs to the Virus\n",
                    g_name[k], atomic_load(&g_sent[k]), atomic_load(&g_failed[k]), atomic_load(&g_in[k]));
}
