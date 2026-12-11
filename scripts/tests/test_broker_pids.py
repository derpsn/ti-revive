"""broker_pids in the hardware-run scripts (review 2026-12-10 #6): `pgrep -x tirevive-broker` also matched the #65
sign-in port helper (`tirevive-broker -ports-signin`), which the scripts then waited for or killed; nothing starts that
one again. The function is cut out of each script and run in bash with stand-in pgrep and ps (no real processes)."""
import os
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
SCRIPTS = ["scripts/hil.sh", "scripts/hil-mac.command", "scripts/mac-libusb-test.command"]
# pid -> command line, as ps -o args= prints it
PROCS = {"101": "/usr/lib/tirevive/tirevive-broker -ports-signin",
         "102": "/usr/lib/tirevive/tirevive-broker",
         "103": "/Library/Application Support/TI Revive/tirevive-broker -v -stay"}


def broker_pids(script):
    with open(os.path.join(ROOT, script)) as f:
        func = re.search(r"^broker_pids\(\) \{\n.*?^\}\n", f.read(), re.S | re.M).group(0)
    with tempfile.TemporaryDirectory() as d:
        with open(os.path.join(d, "pgrep"), "w") as f:
            f.write("#!/bin/sh\necho 101; echo 102; echo 103\n")
        cases = "".join('    %s) echo "%s" ;;\n' % (p, a) for p, a in PROCS.items())
        with open(os.path.join(d, "ps"), "w") as f:
            f.write('#!/bin/sh\ncase "$4" in\n%sesac\n' % cases)
        for n in ("pgrep", "ps"):
            os.chmod(os.path.join(d, n), 0o755)
        env = dict(os.environ, PATH=d + os.pathsep + os.environ.get("PATH", ""))
        out = subprocess.run(["bash", "-c", func + "broker_pids"], env=env, capture_output=True, text=True, check=True)
    return out.stdout.split()


@unittest.skipIf(sys.platform == "win32", "Linux/Mac hardware scripts; the stand-in ps/pgrep do not run under Windows bash (rc22 CI)")
class BrokerPids(unittest.TestCase):
    def test_the_sign_in_helper_is_left_out(self):
        for s in SCRIPTS:
            with self.subTest(script=s):
                self.assertEqual(broker_pids(s), ["102", "103"])


if __name__ == "__main__":
    unittest.main()
