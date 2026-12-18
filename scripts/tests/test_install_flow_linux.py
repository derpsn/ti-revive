"""The whole Linux install and uninstall (src/installer-linux/install.sh, uninstall.sh) in a temporary HOME. sudo,
systemctl, udevadm, yabridgectl, msiextract, ldd and xdg-user-dir are stand-ins on PATH that only record their arguments, and the
udev rule paths point into the temp folder (TIREVIVE_UDEV_RULE, TIREVIVE_FREE_MIDI_RULE), so nothing of this machine is
touched.
Run: python3 -I -m unittest discover -s scripts/tests"""
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "..", "src", "installer-linux")
sys.path.insert(0, HERE)
from test_install_linux import pe_header  # noqa: E402

STUBS = {
    # privileged steps: record only. sudo runs nothing, so the rule never reaches /etc.
    "sudo": 'echo "sudo $*" >> "$T/calls"',
    "udevadm": 'echo "udevadm $*" >> "$T/calls"',
    # is-active: what $T/active lists (none = no broker runs)
    "systemctl": 'echo "systemctl $*" >> "$T/calls"; '
                 'case "$*" in *is-active*) for a; do :; done; grep -qx "$a" "$T/active" 2>/dev/null ;; esac',
    "yabridgectl": 'echo "yabridgectl $*" >> "$T/calls"',
    "ldd": "true",
    "xdg-user-dir": 'echo "$HOME/Documents"',
    # an unpacked 64-bit Access .msi: Common/ with the DLL, the ROM file and the Control Center, manuals, libraries
    "msiextract": '[ -f "$1" ] || exit 1; c="Access Music/Virus TI/Common"; mkdir -p "$c" "Access Music/Virus TI/Documentation" '
                  '"PersonalFiles/Access Music/Virus TI/Patches"; cp "$T/dll64" "$c/Virus Control.dll"; '
                  ': > "$c/firmware.bin"; : > "$c/Virus Control Center.exe"; : > "Access Music/Virus TI/Documentation/m.pdf"; '
                  ': > "PersonalFiles/Access Music/Virus TI/Patches/Factory.mdb"',
}


@unittest.skipIf(sys.platform == "win32", "the Linux installer, not used on Windows")
class InstallFlow(unittest.TestCase):
    def setUp(self):
        self.t = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, self.t)
        self.home = os.path.join(self.t, "home")
        os.makedirs(os.path.join(self.home, "Documents"))
        with open(os.path.join(self.t, "dll64"), "wb") as f:
            f.write(pe_header(64))
        # the release package as linux-build-release.sh lays it out
        self.pkg = os.path.join(self.t, "pkg")
        for d in ("bin", "systemd", "udev", "native/TI Revive.vst3/Contents/x86_64-linux",
                  "native/TI Revive.vst3/Contents/Resources"):
            os.makedirs(os.path.join(self.pkg, d))
        for s in ("install.sh", "uninstall.sh"):
            shutil.copy(os.path.join(SRC, s), self.pkg)
        for u in ("tirevive-broker.socket", "tirevive-broker.service", "tirevive-broker@.socket",
                  "tirevive-broker@.service", "tirevive-free-midi-in.service", "tirevive-midi-ports.service"):
            shutil.copy(os.path.join(SRC, u), os.path.join(self.pkg, "systemd"))
        for r in ("70-tirevive-virus-ti.rules", "71-tirevive-free-midi-in.rules"):
            shutil.copy(os.path.join(SRC, r), os.path.join(self.pkg, "udev"))
        for b in ("tirevive-broker", "tirevive-control-center"):
            open(os.path.join(self.pkg, "bin", b), "w").close()
        with open(os.path.join(self.pkg, "bin", "tirevive-cc"), "w") as f:  # records the option switch
            f.write('#!/bin/sh\necho "tirevive-cc $*" >> "$T/calls"\n')
        open(os.path.join(self.pkg, "native/TI Revive.vst3/Contents/x86_64-linux/TI Revive.so"), "w").close()
        open(os.path.join(self.pkg, "native/TI Revive.vst3/Contents/Resources/controller-cc.pdf"), "w").close()
        open(os.path.join(self.t, "Virus TI Software Suite 5.1.7.00 64-bit.msi"), "w").close()
        stubs = os.path.join(self.t, "stubs")
        os.mkdir(stubs)
        for name, body in STUBS.items():
            p = os.path.join(stubs, name)
            with open(p, "w") as f:
                f.write(f"#!/bin/sh\n{body}\n")
            os.chmod(p, 0o755)
        self.rule = os.path.join(self.t, "etc-rule")
        self.free_rule = os.path.join(self.t, "etc-free-rule")
        self.env = {"HOME": self.home, "T": self.t, "PATH": stubs + ":/usr/bin:/bin", "LANG": "C",
                    "TIREVIVE_UDEV_RULE": self.rule, "TIREVIVE_FREE_MIDI_RULE": self.free_rule,
                    "WINEPREFIX": os.path.join(self.home, ".wine")}

    def sh(self, script, *args, stdin=None):
        r = subprocess.run(["sh", os.path.join(self.pkg, script), *args], env=self.env, cwd=self.t,
                           capture_output=True, text=True, input=stdin)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        return r.stdout

    def calls(self):
        p = os.path.join(self.t, "calls")
        if not os.path.exists(p):
            return ""
        with open(p) as f:
            return f.read()

    def files(self):
        out = []
        for root, dirs, fs in os.walk(self.home):
            out += [os.path.relpath(os.path.join(root, x), self.home) for x in dirs + fs]
        return sorted(out)

    # audit 12: an installed rule that differs from the package's is replaced, even when the Virus is usable now
    def test_a_different_rule_is_replaced(self):
        with open(self.rule, "w") as f:
            f.write("# an older rule\n")
        self.sh("install.sh", "Virus TI Software Suite 5.1.7.00 64-bit.msi")
        self.assertIn(f"sudo install -m 0644 {self.pkg}/udev/70-tirevive-virus-ti.rules {self.rule}", self.calls())

    # #70 (E643): a missing rule is installed even when the Virus can be opened now (access left from before an
    # uninstall in the same session; the old skip left no rule, and every restart after it refused the Virus)
    def test_a_missing_rule_is_installed(self):
        self.sh("install.sh", "Virus TI Software Suite 5.1.7.00 64-bit.msi")
        self.assertIn(f"sudo install -m 0644 {self.pkg}/udev/70-tirevive-virus-ti.rules {self.rule}", self.calls())
        with open(os.path.join(self.pkg, "install.sh")) as f:
            self.assertNotIn("virus_accessible", f.read())

    def test_the_same_rule_is_left_alone(self):
        shutil.copy(os.path.join(SRC, "70-tirevive-virus-ti.rules"), self.rule)
        self.sh("install.sh", "Virus TI Software Suite 5.1.7.00 64-bit.msi")
        self.assertNotIn("sudo install", self.calls())

    # review item 17: the service Requires= its socket, so restarting the socket stopped the broker under a playing DAW
    def test_a_running_broker_keeps_its_socket(self):
        with open(os.path.join(self.t, "active"), "w") as f:
            f.write("tirevive-broker.service\n")
        out = self.sh("install.sh", "Virus TI Software Suite 5.1.7.00 64-bit.msi")
        restarts = [c for c in self.calls().splitlines() if " restart " in c]
        self.assertFalse([c for c in restarts if "tirevive-broker.socket" in c], restarts)
        self.assertTrue([c for c in restarts if f"tirevive-broker@{2}.socket" in c], restarts)
        self.assertIn("close your DAW", out)

    # audit 14: install then uninstall leaves nothing of TI Revive, and the patch libraries stay
    def test_install_then_uninstall_leaves_nothing(self):
        with open(self.rule, "w") as f:
            f.write("# an older rule\n")
        out = self.sh("install.sh", "Virus TI Software Suite 5.1.7.00 64-bit.msi")
        self.assertIn("set up in", out)
        # audit 20: the socket moved to %t; the restart puts an upgraded install's listener there at once
        self.assertIn("systemctl --user restart tirevive-broker.socket", self.calls())
        # #65: the MIDI ports from login (option midi-signin): enabled at every install, it ends at once when off
        self.assertIn("systemctl --user enable tirevive-midi-ports.service", self.calls())
        self.assertIn(".config/systemd/user/tirevive-midi-ports.service", self.files())
        lib = "Documents/Access Music/Virus TI/Patches/Factory.mdb"
        installed = self.files()
        for f in (".local/lib/tirevive/tirevive-broker", ".vst3/TI Revive.vst3", ".config/tirevive/access-dir",
                  ".vst3/TI Revive.vst3/Contents/Resources/controller-cc.pdf",  # the "?" menu's CC chart (#70)
                  ".config/systemd/user/tirevive-broker@.socket", lib,
                  ".local/share/tirevive/access/Access Music/Virus TI/Common/Virus Control.dll"):
            self.assertIn(f, installed)
        open(self.rule, "w").close()  # what sudo install would have left in /etc
        self.sh("uninstall.sh")
        left = [f for f in self.files() if "tirevive" in f.lower() or "ti revive" in f.lower()]
        self.assertEqual(left, [])
        self.assertIn(lib, self.files())
        self.assertIn(f"sudo rm -f {self.rule}", self.calls())
        self.assertIn("systemctl --user disable --now tirevive-broker.socket", self.calls())
        self.assertIn("systemctl --user disable --now tirevive-midi-ports.service", self.calls())
        # review finding 19: the port helper stops first, else it can spawn a broker after the sockets are gone
        c = self.calls()
        self.assertLess(c.index("disable --now tirevive-midi-ports.service"),
                        c.index("disable --now tirevive-broker.socket"))

    # #64: the optional rule for "MIDI In plays the Virus while TI Revive is closed" - asked, never assumed
    MSI = "Virus TI Software Suite 5.1.7.00 64-bit.msi"

    def test_free_midi_in_yes_installs_rule_unit_and_option(self):
        self.env["TIREVIVE_FREE_MIDI_IN"] = "yes"
        out = self.sh("install.sh", self.MSI)
        self.assertIn("MIDI In", out)  # the explanation comes before the sudo
        c = self.calls()
        self.assertIn(f"sudo install -m 0644 {self.pkg}/udev/71-tirevive-free-midi-in.rules {self.free_rule}", c)
        self.assertIn("systemctl --user enable tirevive-free-midi-in.service", c)
        self.assertIn("tirevive-cc option free-midi-in on", c)
        self.assertIn(".config/systemd/user/tirevive-free-midi-in.service", self.files())

    # review finding 7: the optional step must not abort the install (sudo cancelled, systemctl failing)
    def test_free_midi_in_failure_only_warns(self):
        self.env["TIREVIVE_FREE_MIDI_IN"] = "yes"
        stubs = os.path.join(self.t, "stubs")
        for name, fail in (("sudo", "*71-tirevive-free-midi-in*"), ("systemctl", "*free-midi-in*")):
            with open(os.path.join(stubs, name), "w") as f:
                f.write(f'#!/bin/sh\necho "{name} $*" >> "$T/calls"\ncase "$*" in {fail}) exit 1 ;; esac\n')
        r = subprocess.run(["sh", os.path.join(self.pkg, "install.sh"), self.MSI], env=self.env, cwd=self.t,
                           capture_output=True, text=True)
        self.assertEqual(r.returncode, 0, r.stdout + r.stderr)
        self.assertIn("warning", r.stderr.lower())
        self.assertIn(".vst3/TI Revive.vst3", self.files())

    def test_free_midi_in_no_touches_nothing(self):
        self.env["TIREVIVE_FREE_MIDI_IN"] = "no"
        self.sh("install.sh", self.MSI)
        c = self.calls()
        self.assertNotIn("71-tirevive-free-midi-in", c)
        self.assertNotIn("free-midi-in", c)

    def test_free_midi_in_not_asked_without_a_terminal(self):
        out = self.sh("install.sh", self.MSI, stdin="y\n")  # a pipe is no answer: silent installs stay as they are
        self.assertNotIn("free-midi-in", self.calls())
        self.assertNotIn("[y/N]", out)

    def test_free_midi_in_kept_once_chosen(self):
        shutil.copy(os.path.join(SRC, "71-tirevive-free-midi-in.rules"), self.free_rule)
        out = self.sh("install.sh", self.MSI)  # an update: not asked again, the rule stays, nothing needs sudo
        self.assertNotIn("[y/N]", out)
        self.assertNotIn("sudo install -m 0644 " + os.path.join(self.pkg, "udev/71"), self.calls())
        self.assertIn("systemctl --user enable tirevive-free-midi-in.service", self.calls())
        # the Control Center switch is the user's: an update must not turn a switched-off option on again
        self.assertNotIn("tirevive-cc option free-midi-in on", self.calls())

    def test_uninstall_removes_the_free_midi_in_rule(self):
        open(self.free_rule, "w").close()
        self.sh("uninstall.sh")
        self.assertIn(f"sudo rm -f {self.free_rule}", self.calls())
        self.assertIn("tirevive-free-midi-in.service", self.calls())
