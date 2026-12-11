"""Tests for .claude/hooks/private-data.py (no private data in commits, pushes or GitHub posts).
Run: python3 -I -m unittest discover -s scripts/tests"""
import json
import os
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
HOOK = os.path.join(HERE, "..", "..", ".claude", "hooks", "private-data.py")
ZERO = "0" * 40


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.repo = os.path.join(self.tmp.name, "repo")
        os.makedirs(os.path.join(self.repo, "work"))
        self.patterns = os.path.join(self.repo, "work", "private-patterns.txt")
        with open(self.patterns, "w") as f:
            f.write("# private words, one per line\n\nsecretname\nre:host-[0-9]+\n")
        self.git("init", "-q", "-b", "main")
        self.commit("a.txt", "start\n", "start")

    def tearDown(self):
        self.tmp.cleanup()

    def git(self, *args, check=True):
        env = dict(os.environ, GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1", GIT_AUTHOR_NAME="t", GIT_AUTHOR_EMAIL="t@t", GIT_COMMITTER_NAME="t",
                   GIT_COMMITTER_EMAIL="t@t")
        return subprocess.run(["git", "-C", self.repo, *args], check=check, env=env, capture_output=True,
                              text=True).stdout.strip()

    def write(self, path, text):
        with open(os.path.join(self.repo, path), "w") as f:
            f.write(text)

    def commit(self, path, text, message):
        self.write(path, text)
        self.git("add", path)
        self.git("commit", "-q", "--no-verify", "-m", message)
        return self.git("rev-parse", "HEAD")

    def run_hook(self, *args, stdin="", env_extra=None):
        env = dict(os.environ, CLAUDE_PROJECT_DIR=self.repo)
        env.pop("PRIVATE_PATTERNS", None)
        if env_extra:
            env.update(env_extra)
        return subprocess.run([sys.executable, "-I", HOOK, *args], input=stdin, capture_output=True, text=True,
                              cwd=self.repo, env=env)


class Rules(Base):
    """What counts as private: generic rules in the script, personal words from the ignored file."""

    def staged(self, text):
        self.write("b.txt", text)
        self.git("add", "b.txt")
        return self.run_hook("--git", "pre-commit")

    def test_clean_change_passes(self):
        self.assertEqual(self.staged("the Virus answers on endpoint 0x85\n").returncode, 0)

    def test_home_path_blocks(self):
        r = self.staged("log in /home/alice/virus/log.txt\n")
        self.assertEqual(r.returncode, 1)
        self.assertIn("b.txt", r.stderr)
        self.assertIn("/home/alice", r.stderr)

    def test_placeholder_homes_pass(self):
        self.assertEqual(self.staged("/home/runner/work /home/user/x /home/u/.local /home/x C:/Users/x ~/x $HOME/x /home/<you>\n")
                         .returncode, 0)

    def test_mac_and_windows_homes_block(self):
        self.assertEqual(self.staged("/Users/bob/Library\n").returncode, 1)
        self.assertEqual(self.staged("C:\\Users\\bob\\AppData\n").returncode, 1)

    def test_homes_under_a_prefix_block(self):  # audit #11: WSL mounts, Fedora Silverblue
        self.assertEqual(self.staged("/mnt/c/Users/bob/AppData\n").returncode, 1)
        self.assertEqual(self.staged("/var/home/alice/x\n").returncode, 1)
        self.assertEqual(self.staged("/System/Volumes/Data/Users/bob/x\n").returncode, 1)

    def test_web_links_with_home_pass(self):
        self.assertEqual(self.staged("https://docs.example.com/home/intro https://x.org/Users/Guide\n").returncode, 0)

    def test_added_line_looking_like_a_header_keeps_the_scan(self):  # audit #11
        self.assertEqual(self.staged("++ not a header\n/home/alice/x\n").returncode, 1)

    def test_shared_mac_and_windows_dirs_pass(self):
        self.assertEqual(self.staged("/Users/Shared/x C:\\Users\\Public\\x /Users/runner/x\n").returncode, 0)

    def test_private_ip_blocks(self):
        self.assertEqual(self.staged("ssh 192.168.1.20\n").returncode, 1)
        self.assertEqual(self.staged("host 172.20.0.5\n").returncode, 1)

    def test_version_numbers_pass(self):
        self.assertEqual(self.staged("macOS 10.15.7, OS 5.1.7.00, build 10.0.22631\n").returncode, 0)

    def test_email_blocks_but_project_and_noreply_pass(self):
        self.assertEqual(self.staged("mail me at jane.doe@mail.example.net\n").returncode, 1)
        self.assertEqual(self.staged("callmederpsn@proton.me 1+x@users.noreply.github.com a@example.com\n")
                         .returncode, 0)

    def test_more_home_and_address_shapes_block(self):  # audit 2026-11-28 #2, one line per shape
        for line in ("C:/Users/alice/AppData", "file:///home/alice/log.txt", "/home/Alice/x", "tailnet 100.101.5.7",
                     "ula fd12:3456:789a::1", "ula fc00:0:0:1::2", "x@derpsn.evil.com", "derpsn.fan@mail.example.net",
                     "noreply.alice@mail.example.net", "10.15.7.1"):
            self.assertEqual(self.staged(line + "\n").returncode, 1, line)

    def test_shapes_that_look_private_but_are_not_pass(self):
        for line in ("100.63.1.1 and 100.128.0.1", "macOS 10.15.7.1", "version 10.0.0.5", "fe80::1 2001:db8::1 the range fc00::/7",
                     "1+alice@users.noreply.github.com", "Co-Authored-By: Claude <noreply@anthropic.com>", "file:///home/user/x"):
            self.assertEqual(self.staged(line + "\n").returncode, 0, line)

    def test_shapes_the_2026_11_29_audit_found_block(self):  # audit 2026-11-29 #7, one line per shape
        for line in ("the NAS is at 192.168.178.20.", "file server 192.168.178.20 holds it", "driver 10.0.0.5",
                     "rsync nas:/home/alice/backup .", "PATH=/usr/bin:/home/alice/bin", "gcc -I/home/alice/include",
                     "/home/\u00e9lodie/x", "C:\\Users\\\u00d6mer\\x", "/Users/\u00c9lodie/x"):
            self.assertEqual(self.staged(line + "\n").returncode, 1, line)

    def test_compiler_option_after_quote_or_equals_blocks(self):  # review 2026-12-10 #12: only "\s-I" counted
        for line in ('CFLAGS="-I/home/alice/inc"', "CFLAGS=-I/home/alice", "LDFLAGS='-L/home/alice/lib'"):
            self.assertEqual(self.staged(line + "\n").returncode, 1, line)

    def test_hyphen_letter_inside_a_url_or_name_passes(self):  # the wider option rule must not reach into words
        for line in ("https://my-x/home/guide", "see docs-a/home.html"):
            self.assertEqual(self.staged(line + "\n").returncode, 0, line)

    def test_shapes_next_to_them_still_pass(self):
        for line in ("ver. 10.0.0.5 and ver 10.0.0.6", "https://x.org:8080/home/guide", "see https://docs.example.com/home/intro.",
                     "a-b/home.html", "git@github.com:derpsn/ti-revive.git"):
            self.assertEqual(self.staged(line + "\n").returncode, 0, line)

    def test_pre_push_scans_the_author_address(self):  # audit 2026-11-29 #7: user.name was checked, the address not
        base = self.git("rev-parse", "HEAD")
        self.write("d.txt", "clean\n")
        self.git("add", "d.txt")
        self.git("commit", "-q", "--no-verify", "-m", "clean", "--author", "t <jane.doe@mail.example.net>")
        head = self.git("rev-parse", "HEAD")
        r = self.run_hook("--git", "pre-push", "origin", "url",
                          stdin=f"refs/heads/main {head} refs/heads/main {base}\n")
        self.assertEqual(r.returncode, 1)
        self.assertIn("author", r.stderr)

    def test_personal_word_blocks_case_insensitive(self):
        r = self.staged("written by SecretName\n")
        self.assertEqual(r.returncode, 1)
        self.assertIn("private-patterns.txt", r.stderr)

    def test_personal_regex_blocks(self):
        self.assertEqual(self.staged("on host-42 today\n").returncode, 1)

    def test_comment_and_blank_lines_are_not_patterns(self):
        self.assertEqual(self.staged("# private words, one per line\n").returncode, 0)

    def test_removed_lines_do_not_count(self):
        self.commit("c.txt", "secretname\n", "old")
        self.write("c.txt", "clean\n")
        self.git("add", "c.txt")
        self.assertEqual(self.run_hook("--git", "pre-commit").returncode, 0)

    def test_missing_pattern_file_keeps_generic_rules(self):
        os.remove(self.patterns)
        self.assertEqual(self.staged("secretname\n").returncode, 0)
        self.assertEqual(self.staged("/home/alice/x\n").returncode, 1)

    def test_pattern_file_from_env(self):
        other = os.path.join(self.tmp.name, "p.txt")
        with open(other, "w") as f:
            f.write("otherword\n")
        self.write("b.txt", "otherword\n")
        self.git("add", "b.txt")
        self.assertEqual(self.run_hook("--git", "pre-commit", env_extra={"PRIVATE_PATTERNS": other}).returncode, 1)

    def test_override_env_lets_it_through(self):
        self.write("b.txt", "/home/alice/x\n")
        self.git("add", "b.txt")
        self.assertEqual(self.run_hook("--git", "pre-commit", env_extra={"PRIVATE_DATA_OK": "1"}).returncode, 0)


class GitHooks(Base):
    def test_commit_msg_blocks(self):
        msg = os.path.join(self.tmp.name, "MSG")
        with open(msg, "w") as f:
            f.write("Fix on host-7\n\n# a git comment line with secretname is ignored\n")
        self.assertEqual(self.run_hook("--git", "commit-msg", msg).returncode, 1)

    def test_commit_msg_ignores_git_comment_lines(self):
        msg = os.path.join(self.tmp.name, "MSG")
        with open(msg, "w") as f:
            f.write("Clean message\n# secretname in a comment\n")
        self.assertEqual(self.run_hook("--git", "commit-msg", msg).returncode, 0)

    def test_pre_push_scans_new_commits(self):
        base = self.git("rev-parse", "HEAD")
        head = self.commit("d.txt", "path /home/alice/x\n", "add d")
        r = self.run_hook("--git", "pre-push", "origin", "url",
                          stdin=f"refs/heads/main {head} refs/heads/main {base}\n")
        self.assertEqual(r.returncode, 1)
        self.assertIn("d.txt", r.stderr)

    def test_pre_push_scans_commit_messages(self):
        base = self.git("rev-parse", "HEAD")
        head = self.commit("d.txt", "clean\n", "message about secretname")
        r = self.run_hook("--git", "pre-push", "origin", "url",
                          stdin=f"refs/heads/main {head} refs/heads/main {base}\n")
        self.assertEqual(r.returncode, 1)

    def test_pre_push_new_branch_scans_only_its_own_commits(self):
        self.commit("old.txt", "/home/alice/old\n", "old leak already on the remote")
        self.git("update-ref", "refs/remotes/origin/main", "HEAD")
        self.git("checkout", "-q", "-b", "topic")
        head = self.commit("e.txt", "clean\n", "clean")
        r = self.run_hook("--git", "pre-push", "origin", "url",
                          stdin=f"refs/heads/topic {head} refs/heads/topic {ZERO}\n")
        self.assertEqual(r.returncode, 0, r.stderr)

    def test_pre_push_branch_delete_passes(self):
        r = self.run_hook("--git", "pre-push", "origin", "url",
                          stdin=f"(delete) {ZERO} refs/heads/topic {self.git('rev-parse', 'HEAD')}\n")
        self.assertEqual(r.returncode, 0)

    def test_install_writes_the_three_git_hooks(self):
        r = self.run_hook("--install")
        self.assertEqual(r.returncode, 0, r.stderr)
        hooks = self.git("rev-parse", "--git-path", "hooks")
        hooks = hooks if os.path.isabs(hooks) else os.path.join(self.repo, hooks)
        for name in ("pre-commit", "commit-msg", "pre-push"):
            path = os.path.join(hooks, name)
            self.assertTrue(os.access(path, os.X_OK), name)
            with open(path) as f:
                self.assertIn("private-data.py", f.read())


class ClaudeHook(Base):
    """PreToolUse (Bash): GitHub posts that do not go through git."""

    def bash(self, command):
        return self.run_hook(stdin=json.dumps({"tool_name": "Bash", "tool_input": {"command": command}}))

    def test_other_commands_pass(self):
        self.assertEqual(self.bash("ls /home/alice").returncode, 0)

    def test_gh_body_file_blocks(self):
        body = os.path.join(self.tmp.name, "reply.md").replace(os.sep, "/")  # Windows: the hook splits like a POSIX shell, which eats backslashes
        with open(body, "w") as f:
            f.write("Thanks! Logs are in /home/alice/logs\n")
        r = self.bash(f"gh issue comment 41 --body-file {body}")
        self.assertEqual(r.returncode, 2)
        self.assertIn("HANDOFF-private", r.stderr)

    def test_gh_short_body_file_flag_blocks(self):
        body = os.path.join(self.tmp.name, "reply.md").replace(os.sep, "/")
        with open(body, "w") as f:
            f.write("seen on host-3\n")
        self.assertEqual(self.bash(f"gh pr create --title t -F {body}").returncode, 2)

    def test_gh_inline_body_blocks(self):
        self.assertEqual(self.bash('gh issue comment 41 --body "from secretname"').returncode, 2)

    def test_gh_clean_body_passes(self):
        body = os.path.join(self.tmp.name, "reply.md").replace(os.sep, "/")
        with open(body, "w") as f:
            f.write("Thanks, rc3 fixed it.\n")
        self.assertEqual(self.bash(f"gh issue comment 41 --body-file {body}").returncode, 0)

    def test_gh_release_notes_file_blocks(self):
        body = os.path.join(self.tmp.name, "notes.md").replace(os.sep, "/")
        with open(body, "w") as f:
            f.write("built on host-9\n")
        self.assertEqual(self.bash(f"gh release create v1 --notes-file {body}").returncode, 2)

    def test_gh_read_only_passes(self):
        self.assertEqual(self.bash("gh issue view 41 --json body").returncode, 0)

    def test_git_commit_inline_message_blocks(self):
        self.assertEqual(self.bash('git commit -m "fix from secretname"').returncode, 2)

    def test_gh_body_from_heredoc_blocks(self):
        self.assertEqual(self.bash("gh issue comment 41 --body-file - <<'EOF'\nfrom secretname\nEOF").returncode, 2)

    def test_gh_body_from_redirected_file_blocks(self):  # audit #11
        body = os.path.join(self.tmp.name, "reply.md").replace(os.sep, "/")
        with open(body, "w") as f:
            f.write("from secretname\n")
        self.assertEqual(self.bash(f"gh issue comment 41 --body-file - < {body}").returncode, 2)
        self.assertEqual(self.bash(f"gh api repos/o/r/issues --input - <{body}").returncode, 2)

    def test_gh_clean_redirected_file_passes(self):
        body = os.path.join(self.tmp.name, "reply.md").replace(os.sep, "/")
        with open(body, "w") as f:
            f.write("Thanks, rc3 fixed it.\n")
        self.assertEqual(self.bash(f"gh issue comment 41 --body-file - < {body}").returncode, 0)

    def test_gh_body_from_pipe_blocks(self):  # audit #11: the hook cannot see what a pipe sends
        r = self.bash("cat reply.md | gh issue comment 41 -F -")
        self.assertEqual(r.returncode, 2)
        self.assertIn("pipe", r.stderr)
        self.assertEqual(self.bash('cat reply.md | gh pr create -F - --title "<WIP> fix"').returncode, 2)

    def test_gh_body_from_command_substitution_blocks(self):  # audit 2026-11-29 #7: the hook saw "$(cat f)", not f
        r = self.bash('gh issue comment 5 --body "$(cat /tmp/reply.md)"')
        self.assertEqual(r.returncode, 2)
        self.assertIn("--body-file", r.stderr)
        self.assertEqual(self.bash("gh issue comment 5 --body `cat /tmp/reply.md`").returncode, 2)
        self.assertEqual(self.bash('v=$(gh release view --json tagName); echo "$v"').returncode, 0)  # reads only

    # review finding 22 (round 0.8.46): a body file the hook cannot read was skipped, so it went out unchecked
    def test_gh_unreadable_body_file_blocks(self):
        for cmd in ("gh issue comment 41 --body-file /dev/stdin < reply.md",
                    "gh issue comment 41 --body-file <(cat reply.md)",
                    "gh issue comment 41 --body-file=/dev/fd/3 3< reply.md",
                    "gh pr create --title t -F /nonexistent/reply.md",
                    "gh api repos/o/r/issues/1/comments -F body=@/dev/stdin",
                    "gh issue comment 41 -F - < <(cat reply.md)"):
            r = self.bash(cmd)
            self.assertEqual(r.returncode, 2, cmd)
        self.assertIn("regular file", self.bash("gh issue comment 41 --body-file /dev/stdin").stderr)

    def test_gh_stdin_body_from_clean_heredoc_passes(self):
        self.assertEqual(self.bash("gh issue comment 41 -F - <<'EOF'\nThanks, rc3 fixed it.\nEOF").returncode, 0)
        self.assertEqual(self.bash("gh issue comment 41 -F - <<'EOF'\nfrom secretname\nEOF").returncode, 2)

    def test_gh_api_field_from_clean_file_passes(self):
        body = os.path.join(self.tmp.name, "reply.md").replace(os.sep, "/")
        with open(body, "w") as f:
            f.write("Thanks, rc3 fixed it.\n")
        self.assertEqual(self.bash(f"gh api repos/o/r/issues/1/comments -F body=@{body}").returncode, 0)
        self.assertEqual(self.bash("gh api repos/o/r/issues -F title=hello").returncode, 0)

    def test_gh_file_argument_is_read(self):  # gh gist create FILE publishes the file, not its name
        body = os.path.join(self.tmp.name, "notes.md").replace(os.sep, "/")
        with open(body, "w") as f:
            f.write("from secretname\n")
        self.assertEqual(self.bash(f"gh gist create {body}").returncode, 2)

    def test_heredoc_not_read_by_gh_passes(self):
        cmd = "python3 - <<'EOF'\nprint('the hook checks gh posts; secretname stays local')\nEOF"
        self.assertEqual(self.bash(cmd).returncode, 0)

    def test_no_verify_refused(self):  # audit 2026-11-28 #1: it would skip the git hooks
        for cmd in ("git commit --no-verify -m x", "git commit -n -m x", "git commit -anm x", "git push --no-verify",
                    "git -C /tmp/r commit --no-verify -m x", "timeout 30 git push --no-verify origin b"):
            r = self.bash(cmd)
            self.assertEqual(r.returncode, 2, cmd)
            self.assertIn("no-verify", r.stderr)

    def test_no_verify_lookalikes_pass(self):
        for cmd in ('git commit -m "-n"', "git push -n origin b", 'git commit -m "no --no-verify here"',
                    "git log --no-verify", "git commit -F - <<'EOF'\nhooks: refuse --no-verify\nEOF"):
            self.assertEqual(self.bash(cmd).returncode, 0, cmd)

    def test_wrapped_commands_are_scanned(self):  # audit 2026-11-28 #1
        for cmd in ('timeout 30 gh issue comment 1 --body "from secretname"',
                    'env A=b gh issue comment 1 --body "from secretname"',
                    'command gh issue comment 1 --body "from secretname"',
                    '(gh issue comment 1 --body "from secretname")',
                    'echo $(gh issue comment 1 --body "from secretname")',
                    'git -C /tmp/r commit -m "from secretname"',
                    'git -c user.name=x commit -m "from secretname"',
                    'flock /tmp/l git commit -m "from secretname"',
                    'flock -w 5 /tmp/l timeout 9 git commit -m "from secretname"',
                    'bash -c \'gh issue comment 1 --body "from secretname"\''):
            self.assertEqual(self.bash(cmd).returncode, 2, cmd)

    def test_wrapped_clean_commands_pass(self):
        self.assertEqual(self.bash('flock /tmp/l git commit -m "tools: fix (audit 1)"').returncode, 0)
        self.assertEqual(self.bash("timeout 30 gh issue view 41").returncode, 0)

    def test_bad_json_passes(self):
        self.assertEqual(self.run_hook(stdin="not json").returncode, 0)


if __name__ == "__main__":
    unittest.main()
