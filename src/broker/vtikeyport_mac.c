// vtikeyport_mac.c - see vtikeyport.h. A broker of the user (the normal package) makes the CoreMIDI sources itself; the
// libusb package's root LaunchDaemon cannot (its sources are not in the user's session, #37, E544), so it starts a
// helper in the user's session and feeds it the messages (keyporthelper.h, midifeed.h). Both ways since #65 (E620: the
// original's Mac driver had 1 source + 1 destination per port): CoreMIDI destinations of the same names take what
// programs send; their read proc writes it as midifeed frames into a pipe (our own, or the helper's standard output to
// the root broker), and a reader thread hands it to portout.h and on to the Virus (vti_port_write), as on Linux.
#include "vtikeyport.h"
#include "keyporthelper.h"
#include "porthelper.h"
#include "midifeed.h"
#include "portout.h"
#include "posixutil.h"
#include "owneruid.h"
#include "vticore.h"
#include "devslot.h"
#include <CoreFoundation/CoreFoundation.h>
#include <CoreMIDI/CoreMIDI.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <mach/mach_time.h>
#include <pthread.h>
#include <pwd.h>
#include <spawn.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

// DAWs remember a port by this number, also when it comes back after the broker was gone (it exits 30 s after its last
// client): it must stay the same. "VTI1" for the keys, "VTI0" for MIDI In (the cable numbers); Virus N of several
// "VTN1" / "VTN0" (devslot.h, #45)

// [0] "TI Revive Synth" (cable 1), [1] "TI Revive MIDI" (cable 0)
static _Atomic(MIDIEndpointRef) g_source[2];
static atomic_uint g_sent[2], g_failed[2]; // for the log: did the messages get as far as macOS (#29)
static char g_name[2][32] = {"TI Revive Synth", "TI Revive MIDI"}; // Virus N: "TI Revive N Synth" (names_init)

static void names_init(void)
{
    vti_slot_port_name(g_name[0], sizeof g_name[0], "Synth", vti_slot);
    vti_slot_port_name(g_name[1], sizeof g_name[1], "MIDI", vti_slot);
}

// --- the way back (#65): what programs send to the destinations ---
static _Atomic(MIDIEndpointRef) g_dest[2]; // same order as g_source
static atomic_int g_back_fd = -1;          // the read proc writes frames here: our pipe, or (helper) standard output
static atomic_uint g_in[2];                // messages from programs handed on to the Virus (broker side)

// one reader's ports: each reader has its own, a new helper's reader must not reset what an old one still paces (#4)
typedef struct {
    vti_portout out; // port = cable out.cable of the feed
    vti_rate rate;
} back_port;

typedef struct {
    int fd;
    back_port p[2];
} back_state;

// one whole message from a program, at MIDI cable speed (portout.h), to the Virus; `user` = its back_port
static void to_virus(void *user, const uint8_t *packets, int len)
{
    back_port *bp = (back_port *)user;
    const int wait = vti_portout_pace(&bp->rate, len, vti_mono_ms());
    if (wait > 0)
        usleep((useconds_t)wait * 1000); // the program's MIDI waits here, like on a cable
    const int sent = vti_port_write(packets, len) == 0;
    const int k = vti_keyport_mac_source(bp->out.cable);
    if (sent && k >= 0 && atomic_fetch_add(&g_in[k], 1) == 0)
        vti_log("MIDI port \"%s\": first message from a program to the Virus\n", g_name[k]);
}

static void back_frame(void *user, int port, const uint8_t *msg, int n)
{
    back_state *st = (back_state *)user;
    vti_portout_feed(&st->p[port].out, msg, n, to_virus, &st->p[port]);
}

// the broker's reader: frames from the pipe until its writer (our read proc, or the helper) is gone
static void *back_reader(void *arg)
{
    back_state *st = (back_state *)arg;
    vti_midifeed_reader r;
    vti_midifeed_init(&r);
    uint8_t buf[4096];
    for (;;) {
        const ssize_t n = read(st->fd, buf, sizeof buf);
        if (n > 0)
            vti_midifeed_read(&r, buf, (int)n, back_frame, st);
        else if (n == 0 || errno != EINTR)
            break;
    }
    close(st->fd);
    free(st);
    return NULL;
}

static int start_back_reader(int fd)
{
    back_state *st = (back_state *)malloc(sizeof *st); // big (two SysEx buffers): not on a stack
    pthread_t t;
    if (st) {
        st->fd = fd;
        for (int k = 0; k < 2; k++) {
            vti_portout_init(&st->p[k].out, (uint8_t)k); // a new helper: no message left half
            vti_portout_rate_init(&st->p[k].rate);
        }
    }
    if (!st || pthread_create(&t, NULL, back_reader, st) != 0) {
        vti_log("MIDI port: no reader thread, the ports only send to the DAW\n");
        free(st);
        close(fd);
        return 0;
    }
    pthread_detach(t);
    return 1;
}

// CoreMIDI's thread: each packet's bytes as frames of 1-3 to the reader (blocking: when the reader waits at cable
// speed, the program's MIDI waits too); `ref` = the feed port (cable)
static void write_all_fd(int fd, const uint8_t *b, int n)
{
    while (n > 0) {
        const ssize_t w = write(fd, b, (size_t)n);
        if (w < 0 && errno == EINTR)
            continue;
        if (w <= 0)
            return; // the reader is gone: the message goes nowhere
        b += w;
        n -= (int)w;
    }
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations" // MIDI 1.0 calls: the port speaks MIDI 1.0, macOS 10.x and up

static void dest_read(const MIDIPacketList *list, void *ref, void *conn_ref)
{
    (void)conn_ref;
    const int fd = atomic_load(&g_back_fd), port = (int)(intptr_t)ref;
    if (fd < 0)
        return;
    const MIDIPacket *p = &list->packet[0];
    for (UInt32 i = 0; i < list->numPackets; i++, p = MIDIPacketNext(p))
        for (int at = 0; at < p->length; at += 3) {
            uint8_t f[5];
            const int len = vti_midifeed_frame(port, p->data + at, p->length - at < 3 ? p->length - at : 3, f, 5);
            write_all_fd(fd, f, len);
        }
}

static MIDIEndpointRef make_dest(MIDIClientRef client, int k, SInt32 id)
{
    MIDIEndpointRef dst = 0;
    CFStringRef name = CFStringCreateWithCString(NULL, g_name[k], kCFStringEncodingUTF8);
    const int port = k == 0 ? 1 : 0; // [0] Synth = cable 1
    OSStatus st = MIDIDestinationCreate(client, name, dest_read, (void *)(intptr_t)port, &dst);
    CFRelease(name);
    if (st != noErr) {
        vti_log("MIDI port \"%s\": no destination (%d), it only sends to the DAW\n", g_name[k], (int)st);
        return 0;
    }
    st = MIDIObjectSetIntegerProperty(dst, kMIDIPropertyUniqueID, id);
    if (st != noErr)
        vti_log("MIDI port \"%s\": destination's unique ID not set (%d)\n", g_name[k], (int)st);
    return dst;
}

static MIDIEndpointRef make_source(MIDIClientRef client, int k, SInt32 id)
{
    MIDIEndpointRef src = 0;
    CFStringRef name = CFStringCreateWithCString(NULL, g_name[k], kCFStringEncodingUTF8);
    OSStatus st = MIDISourceCreate(client, name, &src);
    CFRelease(name);
    if (st != noErr) {
        vti_log("MIDI port \"%s\": no source (%d)\n", g_name[k], (int)st);
        return 0;
    }
    st = MIDIObjectSetIntegerProperty(src, kMIDIPropertyUniqueID, id);
    if (st != noErr) // another process has it (a second broker): the port still works, a DAW may not remember it
        vti_log("MIDI port \"%s\": unique ID not set (%d)\n", g_name[k], (int)st);
    return src;
}

// both sources; 0 when CoreMIDI gave none
static int make_sources(void)
{
    MIDIClientRef client = 0;
    OSStatus st = MIDIClientCreate(CFSTR("TI Revive"), NULL, NULL, &client);
    if (st != noErr) {
        vti_log("MIDI port: no CoreMIDI client (%d)\n", (int)st);
        return 0;
    }
    // both, as the original's Mac driver had them (E521 (4)); one failing leaves the other
    MIDIEndpointRef keys = make_source(client, 0, vti_slot_port_id(1, vti_slot));
    MIDIEndpointRef keys_in = make_dest(client, 0, vti_slot_dest_id(1, vti_slot)); // #65: programs to the synth
    if (keys) {
        atomic_store(&g_source[0], keys);
        atomic_store(&g_dest[0], keys_in);
        vti_log("MIDI port \"%s\" is there (Virus keys to the DAW%s)\n", g_name[0], keys_in ? ", and back" : "");
    }
    MIDIEndpointRef din = make_source(client, 1, vti_slot_port_id(0, vti_slot));
    MIDIEndpointRef din_in = make_dest(client, 1, vti_slot_dest_id(0, vti_slot)); // #65: to the Virus' MIDI Out
    if (din) {
        atomic_store(&g_source[1], din);
        atomic_store(&g_dest[1], din_in);
        vti_log("MIDI port \"%s\" is there (the Virus' MIDI In to the DAW%s)\n", g_name[1], din_in ? ", and back" : "");
    }
    return keys || din;
}

// MIDIClientCreate can wait for the MIDI server: not on the broker's start-up path
static void *start_thread(void *arg)
{
    (void)arg;
    int p[2];
    if (pipe(p) == 0) { // #65: the destinations' way to our reader, there before CoreMIDI can call the read proc
        fcntl(p[0], F_SETFD, FD_CLOEXEC);
        fcntl(p[1], F_SETFD, FD_CLOEXEC);
        if (start_back_reader(p[0]))
            atomic_store(&g_back_fd, p[1]);
        else
            close(p[1]);
    }
    make_sources();
    return NULL;
}

// --- the root broker's side: the helper in the user's session (keyporthelper.h) ---
static int g_link_fd = -1;          // #65: the sign-in helper's ports (porthelper.h) instead of our own
static int g_via_helper;            // set once in vti_keyport_start, before the USB reader runs
static unsigned g_owner;            // the user the helper runs for
static char g_self[PATH_MAX];       // this program, the helper's binary
static int g_helper_fd = -1;        // the helper's standard input; written and restarted under the broker's port lock
static int64_t g_helper_started = -1; // ms, CLOCK_MONOTONIC

// reaps one helper when it ends, however long that takes (a look at the next start missed one that closed its input but
// had not ended yet, or the last one: a zombie for as long as the broker runs)
static void *helper_reap(void *pid)
{
    while (waitpid((pid_t)(intptr_t)pid, NULL, 0) < 0 && errno == EINTR) {
    }
    return NULL;
}

static void helper_start(void)
{
    g_helper_started = vti_mono_ms();
    char uid[16];
    const char *argv[VTI_KEYPORT_HELPER_ARGS];
    if (!vti_keyport_helper_argv(argv, uid, sizeof uid, g_self, g_owner))
        return;
    int p[2], back[2] = {-1, -1};
    if (pipe(p)) {
        vti_log("MIDI ports: no pipe for the helper (%s)\n", strerror(errno));
        return;
    }
    if (pipe(back)) // #65: the helper's standard output, what programs send to its destinations
        back[0] = back[1] = -1;
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_adddup2(&fa, p[0], 0);
    posix_spawn_file_actions_addclose(&fa, p[0]);
    posix_spawn_file_actions_addclose(&fa, p[1]);
    // only its standard input, output and error reach the helper: not the clients' sockets, the listener, USB or the
    // trace file (a client's socket kept open in the helper would not see the broker close it)
    if (back[1] >= 0) {
        posix_spawn_file_actions_adddup2(&fa, back[1], 1);
        posix_spawn_file_actions_addclose(&fa, back[0]);
        posix_spawn_file_actions_addclose(&fa, back[1]);
    } else {
        posix_spawn_file_actions_addinherit_np(&fa, 1);
    }
    posix_spawn_file_actions_addinherit_np(&fa, 2);
    posix_spawnattr_t at;
    posix_spawnattr_init(&at);
    posix_spawnattr_setflags(&at, POSIX_SPAWN_CLOEXEC_DEFAULT);
    pid_t pid = -1;
    const int err = posix_spawn(&pid, argv[0], &fa, &at, (char *const *)argv, environ);
    posix_spawnattr_destroy(&at);
    posix_spawn_file_actions_destroy(&fa);
    close(p[0]);
    if (back[1] >= 0)
        close(back[1]); // the helper has it: our reader sees the end when the helper ends
    if (err) {
        close(p[1]);
        if (back[0] >= 0)
            close(back[0]);
        vti_log("MIDI ports: helper not started (%s)\n", strerror(err));
        return;
    }
    if (back[0] >= 0) {
        fcntl(back[0], F_SETFD, FD_CLOEXEC);
        start_back_reader(back[0]);
    }
    // never block the USB reader thread: a stuck helper costs messages, not the Virus' input
    fcntl(p[1], F_SETFL, fcntl(p[1], F_GETFL) | O_NONBLOCK);
    fcntl(p[1], F_SETFD, FD_CLOEXEC);
    g_helper_fd = p[1];
    pthread_t t;
    if (pthread_create(&t, NULL, helper_reap, (void *)(intptr_t)pid) == 0)
        pthread_detach(t);
    vti_log("MIDI ports: helper started in the session of user %u (pid %d)\n", g_owner, (int)pid);
}

void vti_keyport_start(void)
{
    names_init();
    g_owner = vti_owner_uid((unsigned)geteuid(), (unsigned)getuid(),
                            vti_owner_env(getenv("VTI_OWNER_UID"), getenv("SUDO_UID")));
    // #65: the sign-in helper's ports (option midi-signin) when it runs, also for the root service; Virus 1 only
    const int link = vti_slot == 1 ? vti_portlink_open(g_owner) : -1;
    if (link >= 0 && vti_portlink_reader(link)) {
        g_link_fd = link;
        return;
    }
    if (link >= 0)
        close(link);
    if (vti_keyport_via_helper((unsigned)geteuid(), g_owner)) {
        char raw[PATH_MAX];
        uint32_t rsize = sizeof raw;
        if (_NSGetExecutablePath(raw, &rsize) != 0 || !realpath(raw, g_self)) {
            vti_log("MIDI ports: own path unknown, no helper\n");
            return;
        }
        g_via_helper = 1;
        helper_start();
        return;
    }
    pthread_t t;
    if (pthread_create(&t, NULL, start_thread, NULL) == 0)
        pthread_detach(t);
    else
        vti_log("MIDI port: thread not started\n");
}

static void helper_send(int k, const uint8_t *msg, int n)
{
    if (g_helper_fd < 0) {
        if (!vti_keyport_restart_due(vti_mono_ms(), g_helper_started))
            return;
        helper_start();
        if (g_helper_fd < 0)
            return;
    }
    uint8_t frame[8];
    const int len = vti_midifeed_frame(k == 0 ? 1 : 0, msg, n, frame, sizeof frame); // [0] Synth = feed port 1
    if (len <= 0)
        return;
    const ssize_t w = write(g_helper_fd, frame, (size_t)len);
    if (w == len) {
        if (atomic_fetch_add(&g_sent[k], 1) == 0)
            vti_log("MIDI port \"%s\": first message handed to the helper\n", g_name[k]);
        return;
    }
    if (w < 0 && errno != EAGAIN) { // the helper ended (logout, crash): started again at a later message
        vti_log("MIDI ports: the helper is gone (%s)\n", strerror(errno));
        close(g_helper_fd);
        g_helper_fd = -1;
    }
    atomic_fetch_add(&g_failed[k], 1);
}

static void send_to(int k, const uint8_t *msg, int n)
{
    if (g_link_fd >= 0) { // [0] Synth = cable 1
        if (vti_portlink_send(g_link_fd, k == 0 ? 1 : 0, msg, n)) {
            if (atomic_fetch_add(&g_sent[k], 1) == 0)
                vti_log("MIDI port \"%s\": first message handed to the sign-in helper\n", g_name[k]);
        } else {
            atomic_fetch_add(&g_failed[k], 1);
        }
        return;
    }
    if (g_via_helper) {
        helper_send(k, msg, n);
        return;
    }
    const MIDIEndpointRef src = atomic_load(&g_source[k]);
    if (!src)
        return;
    _Alignas(MIDIPacketList) Byte buf[64];
    MIDIPacketList *list = (MIDIPacketList *)buf;
    MIDIPacket *pkt = MIDIPacketListInit(list);
    // A real time stamp, not 0: with 0 Live's MIDI In light blinks but the notes never reach the track (#29, E423)
    pkt = MIDIPacketListAdd(list, sizeof buf, pkt, mach_absolute_time(), (ByteCount)n, msg);
    const OSStatus st = pkt ? MIDIReceived(src, list) : (OSStatus)-1;
    if (st == noErr) {
        if (atomic_fetch_add(&g_sent[k], 1) == 0)
            vti_log("MIDI port \"%s\": first message handed to macOS\n", g_name[k]);
    } else if (atomic_fetch_add(&g_failed[k], 1) == 0) { // once: this runs per message on the USB reader thread
        vti_log("MIDI port \"%s\": message not handed to macOS (%d)\n", g_name[k], (int)st);
    }
}

void vti_keyport_send(const uint8_t *msg, int n) { send_to(0, msg, n); }
void vti_dinport_send(const uint8_t *msg, int n) { send_to(1, msg, n); }

// the sign-in helper (porthelper.h, #65): our sources and destinations, what programs send as frames to `back_fd`
int vti_ports_exist(void)
{
    MIDIObjectRef obj;
    MIDIObjectType type;
    return MIDIObjectFindByUniqueID(vti_slot_port_id(1, 1), &obj, &type) == noErr; // Virus 1's "TI Revive Synth"
}

int vti_ports_make(int back_fd)
{
    names_init();
    atomic_store(&g_back_fd, back_fd);
    return make_sources();
}

void vti_ports_out(int port, const uint8_t *msg, int n)
{
    const int k = vti_keyport_mac_source(port);
    if (k >= 0)
        send_to(k, msg, n);
}

void vti_keyport_log_counts(void)
{
    for (int k = 0; k < 2; k++)
        if (g_link_fd >= 0)
            vti_log("MIDI port \"%s\": %u messages handed to the sign-in helper, %u not\n", g_name[k],
                    atomic_load(&g_sent[k]), atomic_load(&g_failed[k]));
        else if (g_via_helper)
            vti_log("MIDI port \"%s\": %u messages handed to the helper, %u not; %u from programs to the Virus\n",
                    g_name[k], atomic_load(&g_sent[k]), atomic_load(&g_failed[k]), atomic_load(&g_in[k]));
        else if (atomic_load(&g_source[k]))
            vti_log("MIDI port \"%s\": %u messages handed to macOS, %u failed; %u from programs to the Virus\n",
                    g_name[k], atomic_load(&g_sent[k]), atomic_load(&g_failed[k]), atomic_load(&g_in[k]));
}

// --- the helper (tirevive-broker -midiports UID, started by the root broker through launchctl asuser) ---
static void on_frame(void *user, int port, const uint8_t *msg, int n)
{
    (void)user;
    const int k = vti_keyport_mac_source(port);
    if (k >= 0)
        send_to(k, msg, n);
}

int vti_keyport_helper_main(const char *uid_arg)
{
    const unsigned uid = vti_keyport_helper_uid(uid_arg);
    if (uid == 0) {
        vti_log("midiports: no user number, exiting\n");
        return 2;
    }
    // root only had to start it in the user's session: the ports themselves need no rights
    if (geteuid() == 0) {
        const struct passwd *pw = getpwuid((uid_t)uid);
        if (!pw || initgroups(pw->pw_name, (int)pw->pw_gid) || setgid(pw->pw_gid) || setuid((uid_t)uid) ||
            setuid(0) == 0) {
            vti_log("midiports: could not give up root for user %u, exiting\n", uid);
            return 2;
        }
    }
    atomic_store(&g_back_fd, 1); // #65: what programs send to our destinations goes to the root broker's reader
    if (!make_sources())
        return 1;
    vti_midifeed_reader r;
    vti_midifeed_init(&r);
    uint8_t buf[256];
    for (;;) {
        const ssize_t n = read(0, buf, sizeof buf);
        if (n > 0) {
            vti_midifeed_read(&r, buf, (int)n, on_frame, NULL);
        } else if (n == 0 || errno != EINTR) {
            break; // the broker closed the pipe (its exit, a crash too): the ports go with it, as before
        }
    }
    vti_keyport_log_counts();
    return 0;
}

#pragma clang diagnostic pop
