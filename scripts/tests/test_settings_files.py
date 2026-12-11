"""Since 0.8.46 the plug-in's options live in one settings file (native/src/cc/settings.h). The flag files of 0.8.45
and older (live-notes.off, timing-classic.on, ...) are taken in once and removed, so code that still looks for such a
file directly loses the user's choice: timing-classic and outdelay-changes did (found 2026-12-01). Only diag.cpp (the
table of old names) and settings.cpp (the import) may name them.
Run: python3 -I -m unittest discover -s scripts/tests"""
import os
import re
import unittest

ROOT = os.path.realpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
ALLOWED = {os.path.join("native", "src", "cc", "diag.cpp"), os.path.join("native", "src", "cc", "settings.cpp")}


def option_files():
    with open(os.path.join(ROOT, "native", "src", "cc", "diag.cpp"), encoding="utf-8") as f:
        text = f.read()
    # {"name", "file", ... in plugin_options()
    return sorted(set(re.findall(r'\{"[a-z-]+", "([a-z-]+\.(?:on|off))"', text)))


class OldOptionFiles(unittest.TestCase):
    def test_the_table_is_found(self):
        self.assertIn("timing-classic.on", option_files())
        self.assertIn("diag.off", option_files())

    def test_no_code_reads_an_old_option_file(self):
        names = option_files()
        found = []
        for top in (os.path.join(ROOT, "native"), os.path.join(ROOT, "src")):
            for d, dirs, files in os.walk(top):
                dirs[:] = [x for x in dirs if x not in ("external", "tests") and not x.startswith("build")]
                for fn in files:
                    if not fn.endswith((".c", ".cpp", ".h", ".mm", ".inc")):
                        continue
                    path = os.path.join(d, fn)
                    rel = os.path.relpath(path, ROOT)
                    if rel in ALLOWED:
                        continue
                    with open(path, encoding="utf-8", errors="replace") as f:
                        for no, line in enumerate(f, 1):
                            found += [f"{rel}:{no}: {n}" for n in names if f'"{n}"' in line]
        self.assertEqual(found, [])


if __name__ == "__main__":
    unittest.main()
