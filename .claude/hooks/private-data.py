#!/usr/bin/env python3
"""Keeps private data out of everything that goes public: commits, pushes and GitHub posts.

Private things (correspondence, the maintainer's machines, accounts, backups, personal folders) belong in the
git-ignored work/HANDOFF-private.md, never in the repository, its history, issues or release notes.

Two layers, one rule set:
  git hooks   --git pre-commit | commit-msg FILE | pre-push REMOTE URL   (exit 1 stops git)
              Installed into the repository's hooks folder with --install. They see every commit, however it is
              made, and pre-push checks each new commit on its own, because a line added and removed again still
              ends up in the public history.
  Claude Code PreToolUse (Bash), JSON on stdin (exit 2 blocks the call): gh posts that never pass through git
              (issue/PR comments, PR and release texts, --body/--body-file/-F/--notes-file, gh api fields) and the
              message of an inline `git commit -m`. Wrappers (timeout, env, flock, sh -c, ( ), $( )) are seen through,
              and `git commit/push --no-verify` is refused, because it would skip the git hooks.

Rules: generic ones below (home folders with a real user name, private IP addresses, e-mail addresses), plus the
personal words in work/private-patterns.txt (git-ignored, one per line; "re:" starts a regular expression; # starts
a comment). That file is private on purpose: listing the words here would publish them. PRIVATE_PATTERNS points to
another file. PRIVATE_DATA_OK=1 lets a deliberate case through; only the user decides that.
Only added lines are checked, so text that is already public does not block unrelated work.
"""
import json
import os
import re
import shlex
import stat
import subprocess
import sys

ZERO = "0" * 40
# The hook's own source and its test fixtures contain example paths and addresses on purpose.
EXEMPT_FILES = {".claude/hooks/private-data.py", "scripts/tests/test_private_data_hook.py"}

PLACEHOLDER_USERS = {"runner", "user", "u", "x", "you", "me", "name", "username", "shared", "public", "default",
                     "example"}
NOT_EMAIL_TLDS = {"png", "jpg", "jpeg", "gif", "svg", "webp", "ico", "pdf"}
# the project identity, GitHub's and the AI co-author trailer's noreply addresses and placeholders; anchored, so
# x@derpsn.evil.com still counts
ALLOWED_EMAIL = re.compile(r"^(?:callmederpsn@proton\.me|[\w.+-]+@users\.noreply\.github\.com|git@github\.com"
                           r"|noreply@anthropic\.com"
                           r"|[\w.+-]+@example\.(?:com|org))$", re.I)
# "macOS 10.15.7.1" is a version, not an address (a bare 10.15.7.1 still counts: it could be either)
# whole words: "ser-ver" and "dri-ver" are no version prefix (audit 2026-11-29 #7)
VERSION_BEFORE = re.compile(r"(?:macos|os x|version|\bver\.?|build|firmware|\bv)\s*$", re.I)
# where a home folder path may start: not inside a word, a file name or a URL (after "//"), but after a ":" (PATH
# lists, host:/path) and right after a compiler option like -I, also after a quote or "=" (CFLAGS="-I/..."); not
# after any "-x", that would reach into host names and words (https://my-x/home/...)
PATH_START = r"(?:(?<![\w./])|(?<=[\s=\"']-[A-Za-z]))"

GENERIC = [
    # also under a prefix (/var/home, /mnt/c/Users in WSL, /System/Volumes/Data/Users), not inside a URL
    # the name's first character is any letter ([^\W\d]), not only an ASCII one
    ("home folder with a user name", re.compile(PATH_START + r"(?:/[\w.-]+)*?/home/([^\W\d][\w.-]*)")),
    ("macOS home folder with a user name", re.compile(PATH_START + r"(?:/[\w.-]+)*?/Users/([^\W\d_][\w.-]*)")),
    ("home folder in a file:// link", re.compile(r"file://(?:/[\w.-]+)*?/(?:home|Users)/([^\W\d][\w.-]*)")),
    ("Windows home folder with a user name", re.compile(r"\b[A-Za-z]:[\\/]{1,2}Users[\\/]{1,2}([^\W\d_][\w.-]*)",
                                                         re.I)),
    # RFC 1918 and 100.64.0.0/10 (carrier-grade NAT, Tailscale)
    ("private IP address", re.compile(
        r"(?<![\d.])(?:192\.168|10\.\d{1,3}|172\.(?:1[6-9]|2\d|3[01])|100\.(?:6[4-9]|[7-9]\d|1[01]\d|12[0-7]))"
        r"\.\d{1,3}\.\d{1,3}(?!\d|\.\d)")),  # a full stop after it ends the sentence, not the address
    ("private IPv6 address", re.compile(r"(?<![\w:])f[cd][0-9a-f]{2}(?::[0-9a-f]{0,4}){1,6}:[0-9a-f]{1,4}(?![\w:])", re.I)),
    ("e-mail address", re.compile(r"[A-Za-z0-9._%+-]+@[A-Za-z0-9-]+(?:\.[A-Za-z0-9-]+)*\.([A-Za-z]{2,})\b")),
]

ADVICE = ("Move it to work/HANDOFF-private.md, or write it without the private part (~/ instead of a home folder, "
          "'the maintainer's NAS' instead of names). A deliberate case needs the user's OK, then PRIVATE_DATA_OK=1.")


def git(*args):
    r = subprocess.run(["git", *args], capture_output=True, text=True, errors="replace")
    return r.stdout if r.returncode == 0 else ""


def default_pattern_file():
    common = git("rev-parse", "--path-format=absolute", "--git-common-dir").strip()
    if common:
        return os.path.join(os.path.dirname(common.rstrip("/")), "work", "private-patterns.txt")
    root = os.environ.get("CLAUDE_PROJECT_DIR") or os.getcwd()
    return os.path.join(root, "work", "private-patterns.txt")


def load_personal(path):
    rules = []
    try:
        with open(path, encoding="utf-8") as f:
            lines = f.read().splitlines()
    except OSError:
        return rules
    for line in lines:
        word = line.strip()
        if not word or word.startswith("#"):
            continue
        rules.append(re.compile(word[3:] if word.startswith("re:") else re.escape(word), re.I))
    return rules


def find(text, personal):
    """Returns (rule, match) for every private thing in one line of text."""
    hits = []
    for name, rx in GENERIC:
        for m in rx.finditer(text):
            if name == "e-mail address":
                if m.group(1).lower() in NOT_EMAIL_TLDS or ALLOWED_EMAIL.search(m.group(0)):
                    continue
            elif name == "private IP address":
                if VERSION_BEFORE.search(text[max(0, m.start() - 12):m.start()]):
                    continue
            elif "IP" not in name and m.group(1).lower() in PLACEHOLDER_USERS:
                continue
            hits.append((name, m.group(0)))
    for rx in personal:
        for m in rx.finditer(text):
            hits.append(("personal word from private-patterns.txt", m.group(0)))
    return hits


def added_lines(diff):
    """(file, line) for each added line of a unified diff."""
    path = None
    in_hunk = False  # inside a hunk "+++ x" is an added line "++ x", not a file header
    for line in diff.splitlines():
        if line.startswith("diff "):
            in_hunk = False
        elif line.startswith("@@"):
            in_hunk = True
        elif line.startswith("+++ ") and not in_hunk:
            path = line[6:] if line.startswith("+++ b/") else None
        elif line.startswith("+") and path is not None:
            yield path, line[1:]


def scan_diff(diff, personal, where=""):
    out = []
    for path, line in added_lines(diff):
        if path in EXEMPT_FILES:
            continue
        for rule, text in find(line, personal):
            out.append(f"{where}{path}: {rule}: {text}")
    return out


def scan_text(text, personal, where):
    return [f"{where}: {rule}: {hit}" for line in text.splitlines() for rule, hit in find(line, personal)]


def report(findings, code):
    if not findings or os.environ.get("PRIVATE_DATA_OK") == "1":
        return 0
    print("Private data check: this would make private data public:", file=sys.stderr)
    for f in findings[:30]:
        print("  " + f, file=sys.stderr)
    if len(findings) > 30:
        print(f"  ... and {len(findings) - 30} more", file=sys.stderr)
    print(ADVICE, file=sys.stderr)
    return code


# ---- git hooks ----

def commits_to_push(local, remote):
    known = remote != ZERO and subprocess.run(["git", "cat-file", "-e", remote + "^{commit}"],
                                              capture_output=True).returncode == 0
    revs = git("rev-list", local, "^" + remote) if known else git("rev-list", local, "--not", "--remotes")
    return revs.split()


def git_mode(args, personal):
    kind = args[0] if args else ""
    if kind == "pre-commit":
        return report(scan_diff(git("diff", "--cached", "-U0", "--no-color", "--no-ext-diff"), personal), 1)
    if kind == "commit-msg":
        with open(args[1], encoding="utf-8", errors="replace") as f:
            msg = "\n".join(l for l in f.read().splitlines() if not l.startswith("#"))
        return report(scan_text(msg, personal, "commit message"), 1)
    if kind == "pre-push":
        findings = []
        for line in sys.stdin.read().splitlines():
            parts = line.split()
            if len(parts) != 4 or parts[1] == ZERO:  # malformed, or a branch deletion
                continue
            for c in commits_to_push(parts[1], parts[3]):
                short = c[:9]
                findings += scan_text(git("log", "-1", "--format=%B", c), personal, f"commit {short} message")
                # the addresses a push makes public with every commit (audit 2026-11-29 #7)
                findings += scan_text(git("log", "-1", "--format=%ae %ce", c), personal, f"commit {short} author")
                if len(git("rev-list", "--parents", "-1", c).split()) <= 2:  # merges: their own commits count
                    findings += scan_diff(git("diff-tree", "-p", "-U0", "--no-color", "--root", "--no-commit-id",
                                              c), personal, f"commit {short} ")
        return report(findings, 1)
    print(f"private-data.py: unknown git mode {kind!r}", file=sys.stderr)
    return 0


def install():
    hooks = git("rev-parse", "--path-format=absolute", "--git-path", "hooks").strip()
    if not hooks:
        print("private-data.py --install: not in a git repository", file=sys.stderr)
        return 1
    os.makedirs(hooks, exist_ok=True)
    me = os.path.abspath(__file__)
    for name in ("pre-commit", "commit-msg", "pre-push"):
        path = os.path.join(hooks, name)
        with open(path, "w") as f:
            f.write("#!/bin/sh\n# Installed by .claude/hooks/private-data.py --install: no private data in public.\n"
                    f'exec python3 -I "{me}" --git {name} "$@"\n')
        os.chmod(path, os.stat(path).st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
        print("installed " + path)
    return 0


# ---- Claude Code PreToolUse ----

BODY_FILE_FLAGS = {"--body-file", "-F", "--notes-file", "--input"}
BODY_FLAGS = {"--body", "-b", "--notes", "-n", "--title", "-t", "-m", "--message", "-f", "--field", "--raw-field"}


def segments(command):
    """The simple commands of a shell line, split at ; & | ( ) and backticks (quotes respected), so the commands
    inside ( ... ), $( ... ) and `...` count on their own."""
    lex = shlex.shlex(command, posix=True, punctuation_chars=";&|()`")
    lex.whitespace_split = True
    seg = []
    try:
        for tok in lex:
            if tok and set(tok) <= set(";&|()`"):
                if seg:
                    yield seg
                seg = []
            else:
                seg.append(tok)
    except ValueError:  # unbalanced quotes: the shell will complain, not us
        return
    if seg:
        yield seg


def read_file(path):
    try:
        with open(os.path.expanduser(path), encoding="utf-8", errors="replace") as f:
            return f.read()
    except OSError:
        return ""


def read_body_file(path, unreadable):
    """A gh body file's text; a path the check cannot read (missing, /dev/stdin, <(...), a fifo) goes to `unreadable`,
    since gh would still post what it reads there (review finding 22, round 0.8.46)."""
    p = os.path.realpath(os.path.expanduser(path))
    if os.path.isfile(p) and not p.startswith(("/dev/", "/proc/")):
        try:
            with open(p, encoding="utf-8", errors="replace") as f:
                return f.read()
        except OSError:
            pass
    unreadable.append(path)
    return ""


# Commands that run the command after them: name -> options that take a value, number of positional arguments
WRAPPERS = {"timeout": ({"-s", "--signal", "-k", "--kill-after"}, 1), "env": ({"-u", "--unset", "-C", "--chdir"}, 0),
            "command": (set(), 0), "exec": (set(), 0), "nice": ({"-n", "--adjustment"}, 0), "nohup": (set(), 0),
            "time": (set(), 0), "sudo": ({"-u", "-g", "-h", "-p", "-C"}, 0),
            "flock": ({"-w", "--timeout", "-E", "--conflict-exit-code"}, 1)}
SHELLS = {"sh", "bash", "zsh", "dash"}
# git commit options whose value is the next word (so "-m -n" is a message, not --no-verify)
COMMIT_VALUE_FLAGS = {"-m", "--message", "-F", "--file", "-C", "--reuse-message", "-c", "--reedit-message", "-t",
                      "--template", "--author", "--date", "--fixup", "--squash", "--trailer", "--cleanup"}


def unwrap(seg):
    """The command a wrapper (VAR=x, timeout, env, flock, ...) runs; ["sh", "-c", CMD] for flock -c CMD."""
    while seg:
        if re.match(r"^[A-Za-z_][A-Za-z0-9_]*=", seg[0]):  # VAR=value, also after env
            seg = seg[1:]
            continue
        name = os.path.basename(seg[0])
        if name not in WRAPPERS:
            return seg
        value_opts, positional = WRAPPERS[name]
        seg = seg[1:]
        while seg and seg[0].startswith("-") and seg[0] != "-":
            opt = seg.pop(0)
            if opt == "--":
                break
            if name == "flock" and opt in ("-c", "--command"):
                return ["sh", "-c", seg[0]] if seg else []
            if opt in value_opts and seg:
                seg.pop(0)
        seg = seg[positional:]
    return seg


def simple_commands(command, depth=0):
    """Every simple command of a shell line with its wrappers removed, also inside sh -c '...'."""
    for seg in segments(command):
        seg = unwrap(seg)
        if seg and os.path.basename(seg[0]) in SHELLS and "-c" in seg[1:-1]:
            if depth < 3:
                yield from simple_commands(seg[seg.index("-c") + 1], depth + 1)
        elif seg:
            yield seg


def git_subcommand(seg):
    """(subcommand, its index) of a git command line, past -C DIR, -c KEY=VALUE and other global options."""
    i = 1
    while i < len(seg):
        if seg[i] in ("-C", "-c", "--git-dir", "--work-tree", "--namespace"):
            i += 2
        elif seg[i].startswith("-"):
            i += 1
        else:
            return seg[i], i
    return "", i


def skips_hooks(seg):
    """True for git commit/push with --no-verify (commit: also -n, alone or in a cluster like -anm)."""
    if not seg or seg[0] != "git":
        return False
    sub, i = git_subcommand(seg)
    if sub not in ("commit", "push"):
        return False
    args = iter(seg[i + 1:])
    for tok in args:
        if tok == "--" or tok.startswith("<<"):  # after << comes the heredoc text, not options
            break
        if tok == "--no-verify":
            return True
        if sub != "commit":
            continue
        if tok in COMMIT_VALUE_FLAGS:
            next(args, None)
        elif re.match(r"^-[A-Za-z]+$", tok):
            # a cluster ends at its first option with a value (-mn is the message "n")
            if "n" in re.split(r"[mFCctu]", tok[1:], maxsplit=1)[0]:
                return True
    return False


def texts_to_check(seg, unreadable):
    """The texts a gh or git commit command would publish (file contents, not their paths); body files it cannot
    read go to `unreadable`."""
    if not seg:
        return []
    is_gh = seg[0] == "gh"
    is_commit = seg[0] == "git" and git_subcommand(seg)[0] == "commit"
    if not (is_gh or is_commit):
        return []
    out = []
    i = 1
    while i < len(seg):
        tok = seg[i]
        flag, eq, val = tok.partition("=")
        if flag in BODY_FILE_FLAGS | BODY_FLAGS and (is_gh or flag in ("-m", "--message")):
            arg = val if eq else (seg[i + 1] if i + 1 < len(seg) else "")
            if not eq:
                i += 1
            if flag in BODY_FILE_FLAGS:
                key, kv, v = arg.partition("=")
                if kv and flag == "-F":  # gh api -F key=@file or key=value
                    out.append(read_body_file(v[1:], unreadable) if v.startswith("@") else v)
                elif arg != "-":  # "-": stdin, checked in claude_mode
                    out.append(read_body_file(arg, unreadable))
            else:
                out.append(arg)
        elif is_gh and not tok.startswith("-"):
            out.append(tok)
            if os.path.isfile(os.path.expanduser(tok)):  # gh gist create FILE: the file is what gets published
                out.append(read_file(tok))
        i += 1
    return out


def claude_mode(personal):
    try:
        command = json.load(sys.stdin).get("tool_input", {}).get("command", "")
    except (ValueError, AttributeError):
        return 0
    if not command or not re.search(r"""(^|[\s;&|(`'"])(gh|git)\s""", command):
        return 0
    findings = []
    # gh ... --body "$(cat FILE)": the check sees the command, not what it prints (audit 2026-11-29 #7)
    if re.search(r"(?:^|[\s;&|(])gh\s[^\n]*\s(?:" + "|".join(sorted(BODY_FLAGS, key=len, reverse=True)) +
                 r")[\s=][^\n]*(?:\$\(|`)", command):
        findings.append("gh text from $(...) or `...`: the check cannot read it; use --body-file FILE or a heredoc")
    for seg in simple_commands(command):
        if skips_hooks(seg):
            findings.append("git commit/push --no-verify skips the private-data git hooks; commit without it")
        unreadable = []
        for text in texts_to_check(seg, unreadable):
            findings += scan_text(text, personal, " ".join(seg[:2]))
        findings += ["gh body file " + p + ": the check cannot read it; use --body-file with a regular file so it can be "
                     "checked" for p in unreadable]
        if seg[:1] != ["gh"] or not any(a in BODY_FILE_FLAGS and b == "-" for a, b in zip(seg, seg[1:])):
            continue
        # gh reads its body from stdin: a heredoc, a "< FILE" redirect, or a pipe the hook cannot see into
        files = [b for a, b in zip(seg, seg[1:]) if a == "<"]
        files += [t[1:] for t in seg if t.startswith("<") and not t.startswith("<<") and len(t) > 1]
        files = [p for p in files if os.path.isfile(os.path.expanduser(p))]  # not a body text like "<WIP>"
        for path in files:
            findings += scan_text(read_file(path), personal, "gh body from " + path)
        if "<<" in command:
            findings += scan_text(command.split("<<", 1)[1].split("\n", 1)[-1], personal, "gh heredoc body")
        elif not files:
            findings.append("gh body from a pipe: the check cannot read it; use --body-file FILE or a heredoc")
    return report(findings, 2)


def main(argv):
    if argv[:1] == ["--install"]:
        return install()
    personal = load_personal(os.environ.get("PRIVATE_PATTERNS") or default_pattern_file())
    if argv[:1] == ["--git"]:
        return git_mode(argv[1:], personal)
    return claude_mode(personal)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
