"""The CI workflows (.github/workflows) install their tools at exact versions (audit #16): a release build must not
pick up whatever a package index serves that day."""
import glob
import os
import re
import subprocess
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
WORKFLOWS = sorted(glob.glob(os.path.join(HERE, "..", "..", ".github", "workflows", "*.yml")))


def lines():
    for path in WORKFLOWS:
        with open(path, encoding="utf-8") as f:
            for n, line in enumerate(f, 1):
                yield f"{os.path.basename(path)}:{n}", line.split(" #")[0]


class Workflows(unittest.TestCase):
    def test_pip_installs_are_pinned(self):
        for where, line in lines():
            if re.search(r"\bpip3? install\b", line):
                for spec in re.findall(r'"([A-Za-z0-9_.-]+[^"]*)"|\s([A-Za-z0-9_.-]+[<>=!~][^\s]*)', line):
                    spec = spec[0] or spec[1]
                    self.assertRegex(spec, r"^[A-Za-z0-9_.-]+==[0-9][0-9.]*$", where)

    def test_powershell_modules_are_pinned(self):
        for where, line in lines():
            if "Install-Module" in line:
                self.assertIn("-RequiredVersion", line, where)
                self.assertNotIn("-MinimumVersion", line, where)

    def test_every_workflow_limits_its_token(self):  # audit #34
        for path in WORKFLOWS:
            with open(path, encoding="utf-8") as f:
                self.assertRegex(f.read(), r"(?m)^permissions:", os.path.basename(path))

    def test_only_the_deploy_job_may_publish_the_site(self):  # security review 2026-12-18 C8; only the text shows it
        with open(os.path.join(HERE, "..", "..", ".github", "workflows", "site.yml"), encoding="utf-8") as f:
            before, deploy = f.read().split("\n  deploy:\n", 1)
        self.assertNotRegex(before, r":\s*write\b")
        self.assertEqual(re.findall(r"(?m)^ +([a-z-]+): write$", deploy), ["pages", "id-token"])

    def test_no_version_written_into_a_workflow(self):  # audit #34: dev-mac built "0.8.18-dev" for months
        for where, line in lines():
            self.assertNotRegex(line, r"\b\d+\.\d+\.\d+-dev\b", where)


@unittest.skipIf(os.name == "nt", "the step runs on ubuntu only; bash on the Windows runner did not run it (rc1 CI)")
class ReleaseTag(unittest.TestCase):
    """audit 2026-11-29 #8: a tag run stops when the tag, the plug-in's version and the release text disagree.
    The step's own script, run in a scratch checkout."""

    def script(self):
        with open(os.path.join(HERE, "..", "..", ".github", "workflows", "build.yml"), encoding="utf-8") as f:
            text = f.read()
        block = text.split("- name: The tag matches the plug-in's version and the release text\n", 1)[1]
        block = block.split("run: |\n", 1)[1].split("\n      - ", 1)[0]
        return "\n".join(line[10:] for line in block.splitlines())

    def run_step(self, tag, cmake="1.2.3", notes="1.2.3"):
        with tempfile.TemporaryDirectory() as d:
            os.makedirs(os.path.join(d, "native"))
            os.makedirs(os.path.join(d, ".github", "workflows"))
            with open(os.path.join(d, "native", "CMakeLists.txt"), "w") as f:
                f.write(f"cmake_minimum_required(VERSION 3.25)\nproject(virus-ti-native VERSION {cmake} LANGUAGES C CXX)\n")
            with open(os.path.join(d, ".github", "workflows", "build.yml"), "w") as f:
                f.write(f"          **New in {notes}: something.**\n")
            return subprocess.run(["bash", "-c", self.script()], cwd=d, capture_output=True, text=True,
                                  env=dict(os.environ, GITHUB_REF_NAME=tag)).returncode

    def test_matching_tag_passes(self):
        self.assertEqual(self.run_step("v1.2.3"), 0)

    def test_tag_other_than_the_plugin_version_fails(self):
        self.assertEqual(self.run_step("v1.2.4"), 1)
        self.assertEqual(self.run_step("v1.2.4-rc1"), 1)

    def test_old_release_text_fails_only_for_a_final_tag(self):
        self.assertEqual(self.run_step("v1.2.3", notes="1.2.2"), 1)
        self.assertEqual(self.run_step("v1.2.3-rc2", notes="1.2.2"), 0)

    def test_the_step_runs_on_tags_only(self):
        with open(os.path.join(HERE, "..", "..", ".github", "workflows", "build.yml"), encoding="utf-8") as f:
            after = f.read().split("- name: The tag matches the plug-in's version and the release text\n", 1)[1]
        self.assertEqual(after.splitlines()[0].strip(), "if: github.ref_type == 'tag'")


@unittest.skipIf(os.name == "nt", "the step runs on ubuntu only")
class ReleaseNotes(unittest.TestCase):
    """review item 49: the shell ran what the release text had in `backticks` or $(...); it is text only."""

    def test_the_text_is_not_run_by_the_shell(self):
        with open(os.path.join(HERE, "..", "..", ".github", "workflows", "build.yml"), encoding="utf-8") as f:
            block = f.read().split("- name: Create release\n", 1)[1].split("run: |\n", 1)[1]
        script = "\n".join(line[10:] for line in block.split("          pre=\n", 1)[0].splitlines())
        self.assertIn("**New in ", script)
        script = script.replace("**New in ", "Press `touch ran`, $(touch ran) or $HOME.\n**New in ", 1)
        with tempfile.TemporaryDirectory() as d:
            subprocess.run(["bash", "-e", "-c", script], cwd=d, check=True,
                           env=dict(os.environ, GITHUB_REF_NAME="v1.2.3-rc4", GITHUB_REPOSITORY="owner/repo"))
            self.assertEqual(os.listdir(d), ["notes.md"])
            with open(os.path.join(d, "notes.md"), encoding="utf-8") as f:
                notes = f.read()
        self.assertTrue(notes.startswith("**TI Revive 1.2.3-rc4** - "))
        self.assertIn("(https://github.com/owner/repo#readme)", notes)
        self.assertIn("Press `touch ran`, $(touch ran) or $HOME.\n", notes)


if __name__ == "__main__":
    unittest.main()
