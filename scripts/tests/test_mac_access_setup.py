"""src/installer-mac/Set up Access Virus TI files.command, run for real with stubbed macOS commands: `sudo` runs only
`find` (so nothing outside the test's home folder is touched), `pkgutil` lays out an empty Access installer, and
`-user root` means the user running the test. Run: python3 -I -m unittest discover -s scripts/tests"""
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "..", "..", "src", "installer-mac", "Set up Access Virus TI files.command")
STUBS = {
    "sudo": '[ "$1" != find ] || exec "$@"',
    "pkgutil": 'c="$3/Core_components.pkg/Payload/Library/Application Support/Access Music/Virus TI/Common"\n'
               'mkdir -p "$c/Virus Control.bundle" && touch "$c/firmware.bin"',
    "find": 'for a; do shift; [ "$a" != root ] || a=$(/usr/bin/id -un); set -- "$@" "$a"; done\nexec /usr/bin/find "$@"',
    "chown": 'printf "%s\\n" "$@" >> "$CHOWN_LOG"',
}


@unittest.skipIf(sys.platform == "win32", "the Mac package scripts, not used on Windows")
class MacAccessSetup(unittest.TestCase):
    # security review 2026-12-18 C4: root would hand over a system file that a link in the folder points to
    def test_only_files_with_one_name_are_given_back(self):
        with tempfile.TemporaryDirectory() as d:
            bin_, docs = os.path.join(d, "bin"), os.path.join(d, "home", "Documents", "Access Music")
            os.makedirs(bin_)
            os.makedirs(docs)
            for name, body in STUBS.items():
                with open(os.path.join(bin_, name), "w") as f:
                    f.write(f"#!/bin/sh\n{body}\n")
                os.chmod(os.path.join(bin_, name), 0o755)
            pkg, system = os.path.join(d, "suite.pkg"), os.path.join(d, "system-file")
            for path in (pkg, system, os.path.join(docs, "library.mid")):
                open(path, "w").close()
            os.link(system, os.path.join(docs, "hard"))
            os.symlink(system, os.path.join(docs, "soft"))
            log = os.path.join(d, "chown.log")
            env = dict(os.environ, PATH=bin_ + os.pathsep + os.environ["PATH"], HOME=os.path.join(d, "home"), CHOWN_LOG=log)
            r = subprocess.run(["bash", SCRIPT], input=pkg + "\n", env=env, capture_output=True, text=True)
            self.assertEqual(r.returncode, 0, r.stderr)
            with open(log) as f:
                args = f.read().splitlines()
            self.assertEqual(sorted(a for a in args if a.startswith(d)), [docs, os.path.join(docs, "library.mid")])
            self.assertIn("-h", args)  # a file swapped for a link in between: the link, not its target


if __name__ == "__main__":
    unittest.main()
