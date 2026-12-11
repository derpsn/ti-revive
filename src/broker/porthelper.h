// porthelper.h - the MIDI ports without a broker (#65, option midi-signin, user 2026-12-07), macOS and Linux. By default
// the ports live in the broker (vtikeyport_*.c) and go with it 30 s after its last client and port message. With the
// option on, `tirevive-broker -ports-signin` runs from sign-in (Linux: tirevive-midi-ports.service, macOS: a
// LaunchAgent): it makes the ports and serves a socket (devslot.h vti_ports_sock_path). A broker that finds it there
// uses its ports instead of making its own; what programs send while no broker is there is held (portwait.h) and starts
// one. Both ways midifeed.h frames, as the Windows helper (src/midiports-win). Virus 1 only.
#pragma once
#include <stdint.h>

// --- the broker's side ---
// connected to the sign-in helper of user `uid`, or -1 (no helper: make the ports as before)
int vti_portlink_open(unsigned uid);
// the helper's frames (what programs send) to the Virus: portout.h, MIDI cable speed, vti_port_write; own thread
int vti_portlink_reader(int fd);
// one complete message to the helper's port `port` (cable: 0 "TI Revive MIDI", 1 "TI Revive Synth"); never blocks:
// a full socket costs the message (it runs on the USB reader thread). 1 = handed on.
int vti_portlink_send(int fd, int port, const uint8_t *msg, int n);

// --- the helper (`tirevive-broker -ports-signin`) ---
// `option_on`: midi-signin; off = exit 0 at once (the unit / agent runs at every sign-in)
int vti_porthelper_main(int option_on, int ctrl_cc);
// the helper's accept loop: refuse a new connection (1) or let it replace the current one (0). One broker at a time: a
// connect while a greeted broker is there is a second helper checking whether we run (it only needs the connect); one
// not greeted yet may be such a check and makes room; another user's connect never counts. `conn` = current or -1
static inline int vti_porthelper_refuse(int conn, int greeted, int peer_ok)
{
    return (conn >= 0 && greeted) || !peer_ok;
}

// the platform's ports for the helper (vtikeyport_linux.c, vtikeyport_mac.c): make them, and write what programs send
// to `back_fd` as midifeed frames; 0 = none made
int vti_ports_make(int back_fd);
// Virus 1's ports are there already: a broker that made its own (it started before the helper). Not a probe of the
// broker's socket: systemd's tirevive-broker.socket and the libusb package's launchd socket answer with no broker
int vti_ports_exist(void);
// one message from the broker to port `port` (cable 0/1), to the programs listening
void vti_ports_out(int port, const uint8_t *msg, int n);
