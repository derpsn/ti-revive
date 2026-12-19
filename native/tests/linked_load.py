#!/usr/bin/env python3
"""A loaded patch stays as it is (E676): linked_load.py NATIVEHOST PLUGIN.vst3

With both filters selected the editor links their resonances. Loading a patch whose two differ set Filter 2's to
Filter 1's, in the editor and in the project saved next. Loads a state with 20 and 60, saves it and compares all bytes.
No Virus: an empty runtime folder, so no broker is found. Exit 77 (skipped) without the Access files.
"""
import os
import subprocess
import sys
import tempfile

RESO1, RESO2, SELECT = 51, 52, 259  # offsets in a part's 524-byte single dump


def main():
    host, plugin = sys.argv[1], os.path.realpath(sys.argv[2])
    with tempfile.TemporaryDirectory() as tmp:
        env = dict(os.environ, XDG_RUNTIME_DIR=tmp, VTI_NO_SETUP_TIPS="1")

        def run(*args):
            r = subprocess.run([host, plugin, "--seconds", "1", *args], env=env, timeout=60, text=True,
                               errors="replace", stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
            if "cannot read" in r.stdout and "Access Music" in r.stdout:
                print(r.stdout + "no Access files: skipped")
                sys.exit(77)
            if r.returncode or "cannot connect to the TI Revive broker" not in r.stdout:
                sys.exit(r.stdout + "FAIL: nativehost failed or reached a broker")

        first, made, again = (os.path.join(tmp, n) for n in ("first", "made", "again"))
        run("--save", first)
        state = bytearray(open(first, "rb").read())
        at = state.find(bytes.fromhex("f000203301"))
        while at >= 0 and state[at + 6:at + 9] != b"\x10\x00\x00":
            at = state.find(bytes.fromhex("f000203301"), at + 1)
        if at < 0:
            sys.exit("FAIL: no dump of part 1 in the saved state")
        for select in (0, 2):
            state[at + RESO1], state[at + RESO2], state[at + SELECT] = 20, 60, select
            state[at + 265] = sum(state[at + 5:at + 265]) & 0x7F
            state[at + 522] = sum(state[at + 5:at + 522]) & 0x7F
            open(made, "wb").write(state)
            run("--state", made, "--save", again)
            back = open(again, "rb").read()
            diff = [(i - at, a, b) for i, (a, b) in enumerate(zip(state, back)) if a != b]
            if len(back) != len(state) or diff:
                sys.exit(f"FAIL: Select {select}: (offset in the dump, loaded, saved) {diff}")
    print("ok")


main()
