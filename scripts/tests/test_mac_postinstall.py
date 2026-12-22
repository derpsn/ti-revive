"""src/installer-mac/scripts/postinstall with no user at the Mac's screen (audit 2026-11-17 #9): at the login
window, over ssh or from MDM, /dev/console belongs to root, USER_ID stayed empty and the libusb package fell through to
the branch that removes the libusb service, then reported success. It must stop with an error and leave the service
alone. Runs the real script with stubbed macOS commands (on Linux the /Library paths do not exist, nothing is
touched). Run: python3 -I -m unittest discover -s scripts/tests"""
import os
import plistlib
import re
import shutil
import stat
import subprocess
import tempfile
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
POSTINSTALL = os.path.join(HERE, "..", "..", "src", "installer-mac", "scripts", "postinstall")


def run(console_user, libusb, bootstrap_fails=False, home=None):
    """Run postinstall from a temp folder (with the libusb marker if `libusb`); return (exit code, command log).
    rm, mkdir and touch are stubbed too, so the script never deletes anything of this machine."""
    d = tempfile.mkdtemp()
    try:
        shutil.copy(POSTINSTALL, os.path.join(d, "postinstall"))
        if libusb:
            open(os.path.join(d, "libusb-audio"), "w").close()
        bin_ = os.path.join(d, "bin")
        os.mkdir(bin_)
        log = os.path.join(d, "log")
        fail = '[ "$1" != bootstrap ]' if bootstrap_fails else "true"
        stubs = {"stat": f'echo "{console_user}"', "id": 'echo 501',
                 "launchctl": f'echo "launchctl $*" >> "{log}"; {fail}',
                 "killall": "true", "sleep": "true", "chown": "true", "chmod": "true",
                 "install": "true", "find": "true",
                 "sudo": '[ "$1" = -u ] || exit 1; AS_USER=$2; export AS_USER; shift 2; exec "$@"',
                 # what the account database says the home folder is (none: the command fails, as for no user)
                 "dscl": f'echo "NFSHomeDirectory: {home}"' if home else "false"}
        for name in ("rm", "touch", "chown", "pkill", "mkdir"):  # logged: where the script would delete, create, hand over
            stubs[name] = f'echo "{name} $*${{AS_USER:+ (as $AS_USER)}}" >> "{log}"'
        for name, body in stubs.items():
            p = os.path.join(bin_, name)
            with open(p, "w") as f:
                f.write(f"#!/bin/sh\n{body}\n")
            os.chmod(p, os.stat(p).st_mode | stat.S_IEXEC)
        env = dict(os.environ, PATH=bin_ + os.pathsep + os.environ["PATH"])
        r = subprocess.run(["bash", os.path.join(d, "postinstall")], env=env, capture_output=True, text=True)
        calls = open(log).read() if os.path.exists(log) else ""
        return r.returncode, calls + r.stderr
    finally:
        shutil.rmtree(d)


@unittest.skipIf(sys.platform == "win32", "the Mac package scripts, not used on Windows")
class MacPostinstall(unittest.TestCase):
    def test_libusb_package_without_a_console_user_stops(self):
        code, out = run("root", libusb=True)
        self.assertEqual(code, 1)
        self.assertNotIn("bootout system", out)  # the service is left as it is
        self.assertIn("log in", out.lower())

    # audit 5: a service launchd refused must fail the install, after one retry, not report success
    def test_libusb_bootstrap_failure_is_retried_then_fails(self):
        code, out = run("alice", libusb=True, bootstrap_fails=True)
        self.assertNotEqual(code, 0)
        self.assertEqual(out.count("launchctl bootstrap system"), 2)
        self.assertIn("could not start", out)

    # audit 2026-11-29 #9: the home folder is not always /Users/<short name>
    def test_per_user_paths_follow_the_real_home_folder(self):
        code, out = run("user", libusb=True, home="/Volumes/Data/people/user")
        self.assertEqual(code, 0)
        self.assertIn("/Volumes/Data/people/user/Library/Audio/Plug-Ins/VST3/TI Revive.vst3", out)
        self.assertIn("touch /Volumes/Data/people/user/Library/Application Support/virus-ti-native/mac-usb-audio.on", out)
        self.assertNotIn("/Users/user", out)

    def test_without_an_answer_the_home_folder_is_the_usual_one(self):
        code, out = run("user", libusb=True)
        self.assertEqual(code, 0)
        self.assertIn("touch /Users/user/Library/Application Support/virus-ti-native/mac-usb-audio.on", out)

    # audit 2026-11-29 #29: root hands over what it made, never a tree and never through a link
    def test_no_tree_is_handed_over(self):
        code, out = run("user", libusb=True)
        self.assertNotIn("chown -R", out)

    # security review 2026-12-18 C7: the folder is the user's, so a link there could point root's write anywhere
    def test_switch_file_is_written_as_the_user(self):
        code, out = run("user", libusb=True)
        opt = "/Users/user/Library/Application Support/virus-ti-native"
        self.assertEqual([line for line in out.splitlines() if opt in line],
                         [f"mkdir -p {opt} (as user)", f"touch {opt}/mac-usb-audio.on (as user)"])

    def test_libusb_bootstrap_success(self):
        code, out = run("alice", libusb=True)
        self.assertEqual(code, 0)
        self.assertEqual(out.count("launchctl bootstrap system"), 1)

    # review finding 6 (round 0.8.46): the libusb branch quits every tirevive-broker; the #65 sign-in port helper
    # (same name) must be started after that, or it stays dead until the next login
    def test_ports_helper_starts_after_the_libusb_branch_quits_the_broker(self):
        code, out = run("alice", libusb=True)
        self.assertEqual(code, 0)
        kill = out.index("pkill -x tirevive-broker")
        self.assertGreater(out.index("launchctl bootstrap gui/501 /Library/LaunchAgents/io.github.derpsn.tirevive.midiports.plist"), kill)

    # review finding 21 (round 0.8.46): only root's old /tmp log (name until 0.8.45) goes, never the user broker's
    # current /tmp/tirevive-broker-<uid>.log
    def test_old_root_log_removed_current_log_kept(self):
        code, out = run("alice", libusb=True)
        self.assertEqual(code, 0)
        self.assertIn("rm -f /tmp/tirevive-vtibroker.log", out)
        self.assertNotIn("/tmp/tirevive-broker", out)
        uninstall = os.path.join(os.path.dirname(POSTINSTALL), "..", "Uninstall TI Revive.command")
        for path in (POSTINSTALL, uninstall):
            for line in open(path):
                if "rm " in line:
                    self.assertNotIn("/tmp/tirevive-broker", line, path)

    # security review 2026-12-18 P2: launchd opened one fixed name in /tmp for every account, and through a link there;
    # the helper opens its own log (porthelper_posix.c)
    def test_launchd_logs_to_no_file_in_tmp(self):
        with open(POSTINSTALL) as f:
            self.assertNotRegex(f.read(), r"<key>Standard(Error|Out)Path</key>\s*<string>/tmp/")

    # audit 2026-12-22 #3: without ProcessType launchd throttles a job's CPU and I/O (launchd.plist(5)), and these two
    # carry notes. Read from the script's text: /Library does not exist here, so no plist is written
    def test_jobs_that_carry_notes_are_not_throttled_by_launchd(self):
        with open(POSTINSTALL) as f:
            jobs = [plistlib.loads(p.encode()) for p in re.findall(r"<<PLIST\n(.*?)\nPLIST\n", f.read(), re.S)]
        self.assertEqual({j["Label"]: j.get("ProcessType") for j in jobs},
                         {"$SVC": "Interactive", "$PORTS": "Interactive"})

    def test_normal_package_without_a_console_user_still_succeeds(self):
        code, _ = run("root", libusb=False)
        self.assertEqual(code, 0)


if __name__ == "__main__":
    unittest.main()
