#!/usr/bin/env python3
"""Hardware-free test of `tirevive-broker -ports-signin` (#65, porthelper_posix.c) on Linux: a temporary HOME (option
midi-signin) and XDG_RUNTIME_DIR, a fake broker socket that only counts connects (nothing opens the Virus), ALSA tools
(aconnect, aseqsend, aseqdump) as the programs. Usage: porthelper-test.py BROKER (work/build/linux/tirevive-broker)."""
import os, socket, subprocess, sys, tempfile, time

BROKER = sys.argv[1]
uid = os.getuid()
ok = True


def check(cond, what):
    global ok
    print(("PASS " if cond else "FAIL ") + what)
    ok &= bool(cond)


def revive_clients():
    out = subprocess.run(["aconnect", "-l"], capture_output=True, text=True).stdout
    return {int(line.split()[1].rstrip(":")) for line in out.splitlines()
            if line.startswith("client ") and "'TI Revive" in line}


# A running TI Revive broker has ports of the same name, and behind them the real Virus: never send there. Exit 77
# (skip) instead; the unit test (test_porthelper_linux.py) reports it as skipped.
if revive_clients():
    print("SKIP: a TI Revive broker or helper is running (its ports lead to a real Virus); close it and try again")
    sys.exit(77)


def ports_client():
    new = revive_clients()  # only ours: there was none before the test (checked above)
    return min(new) if len(new) == 1 else None


t = tempfile.mkdtemp()
home, run = os.path.join(t, "home"), os.path.join(t, "run")
os.makedirs(os.path.join(home, ".local/share/virus-ti-native"))
os.makedirs(run, mode=0o700)
env = dict(os.environ, HOME=home, XDG_RUNTIME_DIR=run)

# 1. option off: ends at once, no ports
p = subprocess.run([BROKER, "-ports-signin"], env=env, capture_output=True, timeout=5)
check(p.returncode == 0 and ports_client() is None, "option off: exit 0 at once, no ports")

with open(os.path.join(home, ".local/share/virus-ti-native/settings"), "w") as f:
    f.write("midi-signin=on\n")
# a fake broker socket: the helper's start request is a connect to it
fake = socket.socket(socket.AF_UNIX)
fake.bind(os.path.join(run, f"vtibroker-{uid}.sock"))
fake.listen(4)
fake.settimeout(3)
settings = os.path.join(home, ".local/share/virus-ti-native/settings")
# 1b. the panel as a controller (#70, ctrl-cc on, midi-signin off): one broker start request at sign-in, then exit
with open(settings, "w") as f:
    f.write("ctrl-cc=on\n")
p = subprocess.run([BROKER, "-ports-signin"], env=env, capture_output=True, timeout=5)
try:
    c, _ = fake.accept()
    c.close()
    started = True
except socket.timeout:
    started = False
check(p.returncode == 0 and started and ports_client() is None, "ctrl-cc on: one broker start request, exit 0, no ports")
with open(settings, "w") as f:
    f.write("midi-signin=on\n")
# a broker that made its own ports before the helper ran: a second helper (own HOME and runtime folder) stands in for
# it, its ALSA client "TI Revive" is all the helper looks at
home2, run2 = os.path.join(t, "home2"), os.path.join(t, "run2")
os.makedirs(os.path.join(home2, ".local/share/virus-ti-native"))
os.makedirs(run2, mode=0o700)
with open(os.path.join(home2, ".local/share/virus-ti-native/settings"), "w") as f:
    f.write("midi-signin=on\n")
blocker = subprocess.Popen([BROKER, "-ports-signin"], env=dict(env, HOME=home2, XDG_RUNTIME_DIR=run2),
                           stderr=subprocess.DEVNULL, stdout=subprocess.DEVNULL)
for _ in range(30):
    if ports_client():
        break
    time.sleep(0.1)
other = ports_client()
log = open(os.path.join(t, "helper.log"), "w")
helper = subprocess.Popen([BROKER, "-ports-signin"], env=env, stderr=log, stdout=log)
try:
    # 0. other ports are there: the helper waits, no second set of "TI Revive" ports
    time.sleep(2)
    check(other is not None and revive_clients() == {other} and helper.poll() is None,
          f"a broker's own ports there ({other}): the helper waits, makes none ({revive_clients()})")
    blocker.terminate()
    blocker.wait(5)
    client = None
    for _ in range(30):
        client = ports_client()
        if client:
            break
        time.sleep(0.1)
    check(client is not None, f"option on: ALSA client 'TI Revive' there once the other ports are gone ({client})")

    # 2. a program's note with no broker: one start request, the note held
    subprocess.run(["aseqsend", "-p", f"{client}:1", "90 3C 64"], check=True)
    subprocess.run(["aseqsend", "-p", f"{client}:1", "80 3C 00"], check=True)
    pokes = 0
    try:
        c, _ = fake.accept()
        c.close()
        pokes += 1
        fake.settimeout(0.5)
        c, _ = fake.accept()
        c.close()
        pokes += 1
    except socket.timeout:
        pass
    check(pokes == 1, f"one broker start request for two notes ({pokes})")

    second = subprocess.run([BROKER, "-ports-signin"], env=env, capture_output=True, timeout=5)
    check(second.returncode == 0 and helper.poll() is None, "a second helper (while notes are held) exits 0")

    # 3. the broker connects: the held notes come first, in order
    b = socket.socket(socket.AF_UNIX)
    b.connect(os.path.join(run, f"tirevive-ports-{uid}.sock"))
    b.sendall(b"\0")  # the broker's greeting (vti_portlink_open)
    b.settimeout(2)
    got = b""
    while len(got) < 10:
        got += b.recv(64)
    check(got == bytes([0xA1, 3, 0x90, 0x3C, 0x64, 0xA1, 3, 0x80, 0x3C, 0x00]), f"held frames handed on: {got.hex()}")

    # 4. live: a program's message goes straight on; the broker's message reaches a program on "TI Revive MIDI"
    subprocess.run(["aseqsend", "-p", f"{client}:0", "B0 07 40"], check=True)
    got = b""
    while len(got) < 5:
        got += b.recv(64)
    check(got == bytes([0xA0, 3, 0xB0, 0x07, 0x40]), f"live frame to the broker: {got.hex()}")
    # a SysEx and a note behind it (end to end; aseqsend's events come in separate read()s here, so the padded
    # SysEx-then-note in one read() is covered by test_seqevent.cpp, not by this step)
    subprocess.run(["aseqsend", "-p", f"{client}:0", "F0 00 20 33 01 F7 90 3C 64"], check=True)
    want = bytes([0xA0, 3, 0xF0, 0x00, 0x20, 0xA0, 3, 0x33, 0x01, 0xF7, 0xA0, 3, 0x90, 0x3C, 0x64])
    got = b""
    try:
        while len(got) < len(want):
            got += b.recv(64)
    except socket.timeout:
        pass
    check(got == want, f"SysEx then a note to the broker: {got.hex()}")
    # a long SysEx (40 bytes): 3-byte frames in order, the last one shorter
    sx = bytes([0xF0, 0x00, 0x20, 0x33, 0x01]) + bytes(range(34)) + bytes([0xF7])
    subprocess.run(["aseqsend", "-p", f"{client}:0", sx.hex(" ")], check=True)
    want = b"".join(bytes([0xA0, len(sx[i:i + 3])]) + sx[i:i + 3] for i in range(0, len(sx), 3))
    got = b""
    try:
        while len(got) < len(want):
            got += b.recv(256)
    except socket.timeout:
        pass
    check(got == want, f"40-byte SysEx to the broker as {len(want) // 5 + 1} frames: {got.hex()}")
    dump = subprocess.Popen(["aseqdump", "-p", f"{client}:0"], stdout=subprocess.PIPE, text=True)
    time.sleep(0.5)
    b.sendall(bytes([0xA0, 3, 0x90, 0x40, 0x50]))
    time.sleep(0.5)
    dump.terminate()
    out = dump.communicate()[0]
    check("Note on" in out and "64" in out, "broker frame reached a program on 'TI Revive MIDI'")

    # 5. the broker leaves: the ports stay, the next note asks again
    b.close()
    time.sleep(0.3)
    check(ports_client() == client and helper.poll() is None, "broker left: ports and helper stay")
    fake.settimeout(3)
    subprocess.run(["aseqsend", "-p", f"{client}:1", "90 3E 64"], check=True)
    pokes = 0
    try:
        c, _ = fake.accept()
        c.close()
        pokes += 1
        fake.settimeout(0.5)
        c, _ = fake.accept()
        c.close()
        pokes += 1
    except socket.timeout:
        pass
    check(pokes == 1, f"after the broker left, the next note asks for a broker again, once ({pokes})")
    # a new broker greets: the held note comes
    b = socket.socket(socket.AF_UNIX)
    b.connect(os.path.join(run, f"tirevive-ports-{uid}.sock"))
    b.sendall(b"\0")
    b.settimeout(2)
    got = b""
    try:
        while len(got) < 5:
            got += b.recv(64)
    except socket.timeout:
        pass
    check(got == bytes([0xA1, 3, 0x90, 0x3E, 0x64]), f"the new broker gets the held note: {got.hex()}")
    b.close()
finally:
    blocker.kill()
    helper.terminate()
    helper.wait(5)
    log.close()
    print(open(os.path.join(t, "helper.log")).read())
print("ALL PASS" if ok else "SOME FAILED")
sys.exit(0 if ok else 1)
