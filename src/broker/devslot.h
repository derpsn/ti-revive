// devslot.h - several Viruses at once (#45): one broker per Virus, numbered 1..VTI_SLOTS_MAX. Broker N takes the N-th
// Virus in the order of a stable key per device (libusb: bus and port path; Windows: the parent device instance), so
// the same cable in the same port gives the same number after a restart; the original's plug-in kept one owner
// instance per Virus as well (E553). Slot 1 keeps today's names; slot N appends "-N" to its pipe, socket, audio
// memory and log. Plain C, no I/O; the unit test calls it.
#pragma once
#include <stdio.h>
#include <string.h>

#define VTI_SLOTS_MAX 4

// the "-slot N" argument: 1..VTI_SLOTS_MAX, 0 when missing or bad
static inline int vti_slot_parse(const char *s)
{
    if (!s || s[0] < '1' || s[0] > '0' + VTI_SLOTS_MAX || s[1])
        return 0;
    return s[0] - '0';
}

// the index in keys[] of the slot-th device in key order (equal keys: list order), -1 when there are fewer devices
static inline int vti_slot_pick(const char *const *keys, int n, int slot)
{
    for (int i = 0; i < n; i++) {
        int before = 0;
        for (int j = 0; j < n; j++) {
            const int c = strcmp(keys[j], keys[i]);
            before += c < 0 || (c == 0 && j < i);
        }
        if (before == slot - 1)
            return i;
    }
    return -1;
}

// "" for slot 1, "-N" otherwise
static inline void vti_slot_suffix(char out[4], int slot)
{
    out[0] = 0;
    if (slot > 1) {
        out[0] = '-';
        out[1] = (char)('0' + slot);
        out[2] = 0;
    }
}

// The broker's Unix socket for `uid` and slot suffix `sfx`: in `runtime_dir` ($XDG_RUNTIME_DIR, systemd's %t: only
// the user can create files there, audit 20) on Linux, else /tmp (no runtime dir, or macOS: the launchd service of
// the libusb package owns /tmp/vtibroker-<uid>.sock). Only an absolute runtime_dir counts.
static inline void vti_sock_path(char *out, size_t cap, unsigned uid, const char *sfx, const char *runtime_dir)
{
#ifdef __APPLE__
    runtime_dir = NULL;
#endif
    if (runtime_dir && runtime_dir[0] == '/')
        snprintf(out, cap, "%s/vtibroker-%u%s.sock", runtime_dir, uid, sfx);
    else
        snprintf(out, cap, "/tmp/vtibroker-%u%s.sock", uid, sfx);
}

// The log of a broker the plug-in or the port helper starts on macOS (broker.cpp, porthelper_posix.c; read by diag.cpp).
// Per user: in one shared file only the user who made it could start a broker (security review C3, 2026-12-18)
static inline void vti_broker_log_path(char *out, size_t cap, unsigned uid, const char *sfx)
{
    snprintf(out, cap, "/tmp/tirevive-broker-%u%s.log", uid, sfx);
}

// the log of the port helper started at sign-in on macOS (porthelper_posix.c), per user like the broker's
static inline void vti_ports_log_path(char *out, size_t cap, unsigned uid)
{
    snprintf(out, cap, "/tmp/tirevive-ports-%u.log", uid);
}

// #65: the socket of the port helper started at sign-in (option midi-signin, porthelper_posix.c), where a broker finds
// the ports; same folder rule as the broker's. Virus 1 only.
static inline void vti_ports_sock_path(char *out, size_t cap, unsigned uid, const char *runtime_dir)
{
#ifdef __APPLE__
    runtime_dir = NULL;
#endif
    if (runtime_dir && runtime_dir[0] == '/')
        snprintf(out, cap, "%s/tirevive-ports-%u.sock", runtime_dir, uid);
    else
        snprintf(out, cap, "/tmp/tirevive-ports-%u.sock", uid);
}

// a MIDI port or client name: "TI Revive <what>" for Virus 1, "TI Revive N <what>" for Virus N; `what` "" gives
// "TI Revive" / "TI Revive N". Until 0.8.42 "Virus TI ..." like the Access driver (renamed 2026-11-19, branding); on
// macOS DAWs keep finding the ports by their unique IDs (vti_slot_port_id, unchanged)
static inline void vti_slot_port_name(char *out, size_t cap, const char *what, int slot)
{
    char num[3] = "";
    if (slot > 1 && slot <= VTI_SLOTS_MAX) {
        num[0] = ' ';
        num[1] = (char)('0' + slot);
        num[2] = 0;
    }
    snprintf(out, cap, "TI Revive%s%s%s", num, *what ? " " : "", what);
}

// the CoreMIDI unique ID DAWs remember a port by: "VTI<cable>" for Virus 1 (unchanged), "VT<N><cable>" for Virus N
static inline int vti_slot_port_id(int cable, int slot)
{
    return slot > 1 ? (0x5654 << 16) | (('0' + slot) << 8) | ('0' + cable) : (0x565449 << 8) | ('0' + cable);
}

// the same for the output ports (#65, CoreMIDI destinations): "VTO<cable>" for Virus 1, "VO<N><cable>" for Virus N
static inline int vti_slot_dest_id(int cable, int slot)
{
    return slot > 1 ? (0x564F << 16) | (('0' + slot) << 8) | ('0' + cable) : (0x56544F << 8) | ('0' + cable);
}
