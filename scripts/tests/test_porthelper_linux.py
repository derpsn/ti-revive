"""#65: the Linux sign-in port helper end to end without a Virus (scripts/porthelper-test.py). Skipped where the broker
is not built (make -C src/broker) or there is no ALSA sequencer / alsa-utils (CI runners)."""
import os
import shutil
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
BROKER = os.path.join(HERE, "..", "..", "work", "build", "linux", "tirevive-broker")


@unittest.skipUnless(sys.platform.startswith("linux") and os.path.exists("/dev/snd/seq") and os.access(BROKER, os.X_OK)
                     and all(shutil.which(t) for t in ("aconnect", "aseqsend", "aseqdump")),
                     "needs the built Linux broker, an ALSA sequencer and alsa-utils")
class SignInPortHelper(unittest.TestCase):
    def test_ports_hold_start_and_relay(self):
        p = subprocess.run([sys.executable, "-I", os.path.join(HERE, "..", "porthelper-test.py"), BROKER],
                           capture_output=True, text=True, timeout=60)
        if p.returncode == 77:  # a broker of the installed TI Revive runs: its ports lead to the real Virus
            self.skipTest(p.stdout.strip())
        self.assertEqual(p.returncode, 0, p.stdout + p.stderr)


if __name__ == "__main__":
    unittest.main()
