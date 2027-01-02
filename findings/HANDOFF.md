# HANDOFF - current state

_The current state only, rewritten on every update (not appended): round, machines, who waits on whom, open tasks,
NEXT. At most 150 lines; the Stop hook (`.claude/hooks/handoff-check.sh`) refuses a longer file. What happened and
how goes into the dated log [`log/2027-01.md`](log/2027-01.md) (newest first); older logs are in [`log/`](log/).
Device/protocol knowledge goes into [`evidence.md`](evidence.md). Update this file in the same commit as the work._

Last update: 2027-01-02, second session (**PR #86 (mouse wheel, ylmrx) merged into the round branch + one host gesture per turn, works in REAPER (user); rc8 failed on CI, rc9 tagged, waits for a GitHub Mac machine; #84 confirmed with rc7; #61 m67bauer tests 0.8.47 first, on 01-03;** earlier: **three changes for rc7 on the branch: E698 Device ID of library patches, E699 each plug-in takes its own model, #37 part to library; rc7 published, replies posted in #37, #80, #84, #86;** 01-01: **E697 fixed after rc6 (latency announced once per value), pushed; #80 answered; the user is in Windows;** 12-31: **#41 cause found on the simulated Snow, E696:** `73 00 23 vv` goes out with device byte 00, a Virus with a Device ID other than 1 drops it = exactly his 3 ticks late; **fixed** (byte 0x10, transport.h), confirmed by the reporter, **v0.8.48-rc6** has it and the E694 fix, run 52924462161 green, 8 files, pre-release, no REAPER smoke test before it; #41 answered (-8248106834); 12-30: #41 arpeggio measured on our TI2, E694, and in Logic, E695, answered with a video; clock ticks held in the bank sync fixed on the branch, 23fe7ebb; #83 closed as its duplicate; 12-29: issues checked, #80 patch measured E692 and answered, #79 closed as quiet; **v0.8.48-rc5** tagged on 3e1ca70e, run 52476043685 green, pre-release with 8 files, on the Mac since 12-30, only the "transport:" log lines are new; 12-28: **v0.8.48-rc4** tagged on 1734e44e, run 52241878786 green after a rerun of the mac job, pre-release with 8 files; installed on the Mac, #82 works there in Live; issues checked, #81 answered; website rebuilt, shows rc4; checklist page now rc4). 0.8.47 is Latest; round **0.8.48** on branch round-0.8.48 (rc2 = d17e7c0c published,
only docs after it; vst3sdk submodule shows "m": local content only, never commit it). TI2 on Linux, VMs off.
E667 (Ctrl+click resets Osc Shape to pulse, as the original): keep. Details: log 12-14..19.

**Sound School: feature-complete, works on Linux (TI2) and macOS (user 12-17, rc9).** Files:
native/src/editor/soundschool.h/.cpp, soundschool_lessons.cpp, viruseditor.cpp school_*, VirusPlugin::lesson_*. Own
floating window (X11/Win32/Cocoa panel), 70 lessons / 19 topics; Read, Set (school_dump, E668, E670), Try, Show me,
Listen (Hear it before/after), Play a note (E669). test_access checks every step on the user's Access files. Review
fixes of 0afb7bda are in rc9, not checked one by one. Left out on purpose: ROM tutorial load, German.

**Resize grip (#37, E671): done** (both looks, editorsize.h, gui_test.sh grip): works in Logic + Live on our Mac (user 12-17)
and in REAPER on Windows (VM, Modern look).
START HERE next session: `git pull` on round-0.8.48. **Session closed by the user 01-02 ("we try tomorrow"), VMs off, no local job running. FIRST: is v0.8.48-rc9 out? `gh release view v0.8.48-rc9`. Its run 53345064494 (tag on 9023306e) is green but for the mac job: GitHub had no macOS arm64 machine, cancelled twice after 15 min; the third try was still queued when we closed and publishes rc9 by itself if it gets one. Not out: `gh run rerun 53345064494 --failed` (only that job; no new tag). rc8's tag stays without a release (a test of ours failed on CI). THEN: (a) check the 8 files; (b) unpack to ~/Downloads/TI-Revive-0.8.48-rc9 (linux, mac; INSTALL-COMMAND.txt into the mac folder), install.sh on Linux with REAPER closed (now: wheel dev build 05ba6bc6, same plug-in code; broker and tools rc7), push to the Mac (asleep 01-02, still rc5; the user installs); (c) the issues together with the user: tell ylmrx in #86 that rc9 is out and close #85 (text to the user first), m67bauer's test in #61 (announced for 01-03); (d) bare-metal Windows and the win11 VM with rc9. WAITS for: #37, #80 (answered 01-02 with rc7), #81/#82 (IvanSok tests). Tested: the wheel in REAPER on Linux with the TI2, user 01-02: "all working"; not on a Mac, not with a trackpad, not with our build on Windows.** Older (up to 12-31; rc6 is superseded by rc9): **#41 is SOLVED (christopherdoerr, rc6, real Snow with a Device ID other than 1; E696): answered and closed 12-31 (-8253282635). rc6 is in ~/Downloads/TI-Revive-0.8.48-rc6 (linux, mac), installed nowhere; the Mac was asleep: `scripts/mac.sh push ~/Downloads/TI-Revive-0.8.48-rc6/mac/TI-Revive-0.8.48-rc6-mac Downloads/`.** **Session closed by the user 12-31. The TI2 is on this PC (USB, 12-31). Next of ours: REAPER smoke test of rc6 here (sync fix E694, also a patch load under a running arpeggio), rc6 to the Mac, then the bare-metal Windows test with rc6. We WAIT for answers:** #81/#82 (IvanSok), #32 (two contributors), #80, #37; #41 is closed, its history: (rc5 log came 12-29 and is read, E694: clock 0.0 ms behind in the late take, start between sixteenths ruled out on our TI2; answered 12-30 with a video (-8213460919): he repeats it in an empty project with the click on the same bus and sends the audio file; tested in Logic on our Mac 12-30 with his start and settings: on the grid and on the click, not reproduced, E695;  our own bug, clock ticks held in the bank sync left the arp late until the next Play, is fixed on the branch and checked on the TI2, in no rc yet; open: a patch load under a sounding arpeggio), #80 (Tadream: both Viruses without a hub, full logs, which rc), #81/#82 (IvanSok tests), #37 (packman83). First step = check the issues with the user.
Then ours: the user's bare-metal Windows test, now with rc6 (has the sync fix; checklist link below: B10/B11 folder buttons + long lists, B12 volume #80; marks in rounds/0.8.48-rc4/marks), audit #6, the REAPER points of E689. rc5: on the Mac since 12-30, ran in Logic with the TI2 (E695), not on Linux or Windows; checklist page and website preview box still show rc4 (user says when). The 120 test libraries stay on the Mac for now (user's wish; Downloads + CC list). Done 12-21 (log 12-21): #79 Split checked (E680, asked the reporter), **Fixed 2027-01-01, after rc6, in no RC yet (E697): setActive announces each latency once; a host that restarts inside the announcement looped before (test host only, no DAW known). Tested on Linux with the pretended Virus, ctest 25/25; Windows, macOS and a DAW not run with the fix.**
#41 rc2 in Logic on our Mac (E681, on the grid; asked what they record), #37 Browser lists in Plex Mono (30501879).
Then:
(1) **#78** (E682, 12-22): the original has the late events at patch dumps too; our own stall of the sender thread per preset change is fixed (7.8 -> 2.2 ms, Linux
    simulation only). Open: a run on the real Virus, whether our error page comes too easily (50 ms tick is our choice, E205), the answer in #78.
    Thread and note path audit (user 12-22): list of 17 in audit-2026-12-22.md, 1 + 2 fixed (E682, E683), the user picks the order of the rest. Original (Wine) against TI Revive measured (E684): ours faster in
    both modes; a played note now and then 23 ms late: cause found (E685, takes the stamp of a queued F8/FE), fixed on Linux by livegate.h (E686); macOS/Windows need their window measured. #3 and #7 done by a sub agent, reviewed and merged (fa6e430b); ctest 16/16 without gui_, final build 0 late of 250 on the Virus. gui_ 9/9 passed 01-02 (TI2). Open tests: a DAW, macOS, Windows. #19 (notes late at Play/Stop) fixed in the shared code, measured on Linux only: 31 of 486 late before, 0 of 729 after (E687). Broker #9, #10 fixed by a sub agent, reviewed, merged; ctest 16/16; the new Linux broker ran 4 sessions, an idle exit and a signal exit on the Virus (not installed on this PC, Windows only compiled). #8 measured, no change needed (E688). #20-#22 fixed by a sub agent, reviewed, merged (84c91737), ctest 16/16, two sessions + SIGTERM of the new broker on the Virus. **rc3** (user 12-22): v0.8.48-rc3 tagged on d80bde6e (test build 51010089619 green), release run 51011625969 green, 8 files, pre-release. Replies posted 12-22 in #41, #78, #79 (Split not fixed), #37: WAITS for the reporters. Checklist https://claude.ai/artifact/Mdh9NQyN2WUvhJaL9f4yAE: START HERE = read the user's marks from its db (rounds/0.8.48-rc3/marks). rc3 is not installed on Linux, the VM or the Mac. NOW the user tests on bare-metal Windows. NEXT: #6; #5 (Logic) suggested lower, Live Mode covers it. Then GitHub with the user: answers in #79, #41, #37 (tell packman83 about the Plex Mono lists with the next rc).
(2) The private item in work/HANDOFF-private.md is postponed (user 12-22: stability first); it still comes BEFORE rc2 is installed on this PC.
(3) WAITS for the reporters' answers (user 12-22): rc2 on this PC (REAPER smoke test with the Virus) and in the win11 VM (#65 with the real Virus), editor tests in ctest
    with the user's OK, then the round's checklist. Next rc carries the Plex Mono lists (not seen on Mac/Windows yet).
(5) Before the release: "Not tested yet (0.8.48-rc2)" out of build.yml, What's New entry in infopage.h, site box "New in"
    (build.py NEW_IN, NEW_ITEMS: written anew at each release). Not tested in 0.8.47: M6, H4, H5, USB resets (15, 16:
    own yes first), L3 copied part by ear. More candidates: #78 (E672), library list refresh in a second plug-in.
REAPER/GNOME keyboard test without the Virus: work/reaper-gnome-test (README.txt). New habits: GitHub texts in two calls (write the file, then post it by its full path; the hook refuses anything else);
v* tags can no longer be moved or deleted (wrong tag = new number), main takes no force push.

## Where things stand

- **0.8.47** = Latest since 2026-12-19 (tag on merge 9356b59b, CI 50467051160, 8 files, site live from 7149c20d; log 12-19).
- **ROM burning stays out** (user 2026-12-14, E665: the original enters the bootloader on device select). Reddit
  user (TI2 Keyboard): RAM route. Complexity meter: DSP-only, no USB path (E666), no meter.
- Mac CI job cancelled without a failing step (rc5/rc7): `gh run rerun --failed` fixes it.
- Mac pushes: `scripts/mac.sh push <unpacked folder> Downloads/` (the Mac sleeps often), user installs.

## Machines

- **Our TI2 Desktop:** on this PC (Linux, USB) since 2026-12-31, on the Mac 12-30. User flashed ROM Z in early November (E500).
  To move it into a VM: `VM=win11 scripts/vm.sh detach`, then `systemctl --user start tirevive-broker.socket`.
- **Linux (this PC):** plug-in = dev build 05ba6bc6 since 2027-01-02 evening (rc7 in ~/.vst3/TI Revive.vst3.bak-0.8.48-rc7); the rest is v0.8.48-rc7 since 2027-01-02, by install.sh (0.8.47 broker and tools in *.bak-0.8.47); release 0.8.47 (9356b59b) from 12-19 (before: ab2d5914 in .bak-ab2d5914), rc9 install.sh 2026-12-17 (plug-in 4dde625d; rc7 in .bak-rc7, rc2 in .bak-rc2, 0.8.46 in
  .bak-0.8.46). Test folders: ~/TI-Revive-Library-Test. Broker etc. in ~/.local/lib/tirevive, from the same install.sh.
  Settings: free-midi-in=on (since 2026-12-11). REAPER 7.86 portable (7.83 backup in ~/.local/opt/dl/reaper/).
  ALSA test: Sound Core3D off with `pactl set-card-profile alsa_card.pci-0000_07_00.0 off`, back with
  `output:analog-stereo+input:iec958-stereo`.
- **win11 VM:** release 0.8.47 (9356b59b) installed 2026-12-19, not started in a DAW there (before: ab2d5914, rc9, CI test build 49284643218, 2026-12-14; vti-click/vti-shot now run under conhost --headless, new task vti-live), shut down (use Stop-Computer; virsh shutdown is
  ignored). Tuned 2026-11-14 (E533, pinned P-cores, backup work/vm/win11-before-tuning-20261114.xml); emulated sound
  card back since 2026-11-19 (backup without it: work/vm/win11-before-sound-20261119.xml). Before timing runs:
  `sudo cpupower frequency-set -g performance`. Never taskkill the MIDI helper (wedges midisrv, E633). Audit files
  in C:\vti\audit (copies in work/vm-audit-20261202). win10 VM: snapshot `pre-i36` only.
- **Windows bare metal (this PC dual-booted, 2026-12-06):** bootstrap done (round-0.8.46 checkout, Python 3.13,
  hooks, memory); rc14 installed there, Live 12, Microsoft's preview MIDI Tools, midi-preview on. Pull first next time.
- **Mac (macOS 27.2.1, Logic 12.4 + 13.0.1, Live 12, GarageBand 10.4.15):** v0.8.48-rc5 installed (user 2026-12-30; TI2 plugged in there since then).
  Older test files in ~/Downloads/t37-full and option files (live-late, klog.on, noteprobe.on,
  live-notes.on, diag.on) may still sit in its TI Revive folder. Big Sur MacBook (Logic 10.7.4): MAC=bigsur works.

## Open issues (checked with the user 2026-12-30: #83 closed; check GitHub only together with the user)

| Issue | Topic | Waits on | Last from us |
|---|---|---|---|
| #82 | IvanSok, macOS 26.4, Live, 0.8.47: (1) Control Center LIBRARIES: CHANGE / ADD FOLDER do nothing: every Mac dialog without file types was dead (E690), patched; (2) long Personal Libraries list in an enlarged editor: long menus scroll now (E691); (3) blurry when resized = Access pictures, Modern look. Both fixes in rc4, not in rc3 | IvanSok: does it work there too | 2026-12-28 (-8142720976) |
| #81 | IvanSok: 5-pin MIDI In straight to the Virus while the plug-in is open? Not possible, linked Virus sends it to USB only (E392, as the original); 86 ms at buffer 64 is near our normal latency (README: 3584 + buffer), "Lower latency" option shortens it; iPad editor asked. k1yr5 (outside) answered first | IvanSok | 2026-12-28 (-8141639835) |
| #80 | Tadream, TI2 Keyboard + Snow, Windows 11, Cubase 12 Elements, a 0.8.48 test version (which rc unknown). (1) Level low, by now only with "M@trix1000" (ROM C), which also pops: on our TI2 as loud as in the original, not quiet, no pops with normal notes, very fast runs sound odd (the patch, E692; Init E689). (2) Both Viruses in one project no longer work, second one "Virus unavailable"; Snow alone works. Broker screenshot: Virus 1 loses 62 to 89 % of its audio packets and is reopened every 31 s (as #77, hub, E662), Virus 2 earlier error 5 on MI_00 ; 12-29: says no hub was used, version of 12-26 (rc3 likely); 12-31: new port + new cable, both Viruses work together; the Snow was quieter until they loaded TI Revive first, then TI Revive (Snow), now "loud and equal". Their two mixer pictures: track "TI Revive (Snow)" -12.5 dB is called the TI2, track "(original projects)" -20.5 dB the Snow, so each plug-in may have had the other Virus (a guess, no log) | Tadream: which display changes in the order that failed + bug reports (asked 01-01); fixed in rc7: each plug-in takes its own model (E699), asked to test it in the other loading order | 2027-01-02 (-8302617930) |
| #65 | ours: Windows MIDI ports via Windows MIDI Services (preview only; option midi-preview/midi-signin). Funkmastabuzz 12-16: on an 0.8.47 rc, ports still work; confirms he wants keys -> Virus while Ableton plays it over USB (= free-midi-in, all OS since 0.8.46 d9232275, E650). His log is of 12-09 (before the option, no "free MIDI In" line). 12-19: option works, keys play but cannot be recorded then (by design), terminal window after a reboot is our helper (E678); replied 12-19 (-7870668294) | nobody: 12-20 Funkmastabuzz confirms no terminal window at start-up with rc2 (E678), rest as before | 2026-12-20 |
| #85, #86 | ylmrx: mouse wheel turns knobs. PR merged into the round branch 01-02 with our fix on top (one host gesture per turn); in rc9. #84 closed by them 01-02: rc7 works on their TI2 Desktop with Device ID 2 (E698) | us: tell them rc9 is out (user's OK); then ylmrx (wheel automation in Renoise, asked), #85 closes with it | 2027-01-02 (#86 -8314280430) |
| #37 | packman83, Catalina libusb pkg, Logic 10.6.3: 0.8.46 on his rc21 project = "(free)" lane, Logic sends nothing (E655: the announced move, position 53); told to re-pick the lane, asked again for a project made with the original Access AU; 12-15 Modern resize handle did nothing in Logic -> grip in rc9 (E671), confirmed by them 12-19 in both looks; Browser fonts in Modern need work (other pages fine); sync lost after 20-30 min at buffer 256 (E674); 12-21: no sync loss on 0.8.47 so far | packman83 (both full logs after it happens again, Access AU project); 01-01: wants to save by dragging part 1-16 into the browser: RAM worked already, personal libraries added 01-02 in rc7, he was told, the Plex Mono lists too | 2027-01-02 (-8302617636) |
| #40, #32 | ours (macOS audio path, licence): community questions; #32: mikeroySoft 01-01 prefers MIT for their own projects, no objection to (A)GPL, the user answered; vmunoz82 + insolentconstruct not yet | anyone | 2027-01-01 |

Quiet-issue rule: 7 days after our last request, close with the AGENTS.md message, only in a joint check with the user
(#40, #32, #65 are ours: no closing). Closed issues: log/2026-11.md, log/2026-12.md (#79 closed quiet 2026-12-29, Split on a TI Polar not reproduced, E680; #78 closed 2026-12-28 with rc3 confirmed; #76 closed by the reporter 2026-12-14, works; #74 + #75 closed 2026-12-14, both confirmed fixed by joelcarlo with rc2; #77 closed 2026-12-14 as solved: board hub, E662; #68/#69 closed quiet 2026-12-16; #69 reporter then wrote it works now, our question 12-17 open; #67 closed quiet 2026-12-17).

## Open tasks carried over from round 0.8.47

- **v0.8.48-rc1 (user 12-19: "create an rc for the user", for #41):** published, run 50510724660 green, superseded by v0.8.48-rc2 (run 50515047372 green; user: "Start this two and provide then an rc2"), posted in #41 (-7871511174) and #65 (-7871511431), their tests, editor tests in ctest still to run with the user's OK; installed nowhere of ours yet, no smoke test; take the "Not tested yet (0.8.48-rc2)" line out of build.yml before the release.
- **Fixed on the round branch, smoke test + real Virus open:** Filter 2 Reso at a load (E676); clock/notes late after Play (#41, E677; default lead E679); freeze notice while notes keep coming (E679, unit test only).
  Logic on the Mac is the test that matters for E679. gui_duplicate_editors in ctest uses the real Virus when it is plugged in.
- **#65 terminal window at sign-in (E678):** fixed and seen in the win11 VM, confirmed by Funkmastabuzz with rc2 12-20 (that build is installed there, VM off); in rc2, not in rc1. Open: with the Virus.
- **To check (E689):** REAPER kept showing "[1] Patch Volume" -64 after the editor's amplifier VOLUME knob was turned up; REAPER also got stuck once 12-23 (0.8.47, cause unknown, no backtrace); its audio is on PulseAudio now (was ALSA hw:Creative).
- **Candidate:** bug report with the newest log lines first, or shorter: #41 lost the important part three times at GitHub's 65 kB.
1. Done this round: #74/#75 (rc2; with #75 VTI_NATIVE_DEBUG/_STATS need VTI_NATIVE_STDERR=1), hub notice (#77, LCD
   + macOS at the round test), library folders (#76, E663; Windows D: untested). Keep numbering below.
3. **ASIO buffer in Live/Cubase: DONE 2026-12-14** (E664): controlPanel = menu 64..2048 (setting asio-buffer),
   preferred size, reset request; Live 11 in the win11 VM follows at once (128/512/2048), Live setup tip on Windows.
   Cubase cannot be tested any more (user 2026-12-14). At 2048 the broker cut each block (outfill.h): fixed 2026-12-14,
   cushion 512 at every size; confirmed in the VM 12-19 (336..512 at 2048).
4. **Modern skin: FIRST VERSION (user 2026-12-13 evening: "really nice first version"):** rounds 6-6n. Rules in
   skin-modern.md: per-kind name gaps (NAME_GAP 8 knob/wheel/key, LABEL_GAP 4 menus; COMMON page 7), R1 middle
   line + one name line (on/off keys: own name line), centring pattern (content on the full card height, TITLE_GAP 5),
   standard header (HEADER_Y/H), cards never align across cards except user-named pairs, one wheel spot Osc/Filter,
   envelopes = Access's geometry (E657 HIGH, captured 2026-12-14), dimmed editor behind start/sync/error
   pages, filter wheel scope grid with the curve on its lines (6r). Rounds 6-6r committed (scripts/skin-watch.sh =
   rebuild + reopen nativehost on save), ctest 15/15 Linux, live check 0 wrong TI/Snow. PERFORMANCE committed (E658,
   user: "works great" in their window): partial repaints from the static layer, string widths cached, picture cache
   (stripcache.h, no text in bitmaps); Xvfb drags 1.35 -> 0.20 ms per area. NEXT: Win/mac build + DAW check of the skin.
   Before that: first alpha 2026-12-12, round 5 5ac81a27, Options window (log 12-12).
   Browser names: Plex Mono since 12-21 (#37); Modern CONFIG page lower half empty now; Esc not exercised; keys other than
   Esc reach the editor under the window; Windows/macOS look not seen (Windows font path fix compiled in
   rc2, not seen drawing Plex); Snow shots. skin-modern.md.
5. **Wayland:** tested only in the SDK's EditorHost; NOT in release builds (Ubuntu 22.04 too old: wayland-client
   1.20 < 1.22, protocols 1.25 < 1.33). DECIDED (user 2026-12-12): keep it so; maybe move the Linux build to 24.04
   later (drops Ubuntu 22.04 / Debian 12). Open: a real Wayland DAW, resize.
6. **hil-win rerun after a fresh VM boot** (0.8.45: first 3 notes nearly silent once after a cold start; not seen in
   the rc25 run, drift-only fails there).
8. **#37:** grip done (see top, E671); Browser lists in IBM Plex Mono 10 px (12-21, user OK on Linux; not seen on Mac/Windows yet, tell packman83 with the next rc).
7. Small (minute-line labels, README:329, README:471, isolated GUI tests: done 2026-12-14 evening); vticore.h VTI_EP_MI03_IN
   comment 'hardware CCs' (only outside a session); library folders (E663) not seen on Win/mac; local build version line shows a stale hash (cosmetic).

## Not verified on hardware

Full list: `python3 -I scripts/evidence.py list --no-hardware`. Notably: free-midi-in with keys (E650), ports with a
keyed Virus, Linux sequencer retry at a real sign-in (E643: check the journal for "trying the sequencer again"),
ctrl-cc on Windows/macOS (E642), editor first-draw speed on Windows/macOS (E638), two Viruses at once.

## Standing notes

- Weekly releases: one round per week, one test run (risk.py, hil.sh, checklist.py). Raise native/CMakeLists.txt VERSION at every round start. Release text = heredoc in build.yml + infopage.h What's New.
- Coverage: `scripts/coverage.py` (recipe in findings/testing.md). Mutation: `risk.py` names the files for
  `scripts/mutation.py`. Test rules: findings/testing.md "Writing tests that catch bugs" (red-green by hand).
- GitHub branches cleaned up 2026-12-18 (54 merged ones deleted). Kept: main, the round branch, skin-modern + round-0.8.46
  (go after the 0.8.47 release; issue links point to round-0.8.46), test-37-name (#37), latency-probe, midi-ports. Pester/pwsh: re-fetch into the scratchpad when needed.
- Never `nativehost --stress*` on the real Virus at small blocks (E438). Never `virsh screenshot` with a Virus in a VM.
- One VM at a time (30 GB host). The tirevive-hil task in win11 runs hil-win in the console session; Live or the
  Control Center open in the VM make it stop ("close first").
- Xvfb grabs of the Control Center stay black (GTK, no WM): check its look on the user's desktop.
- Stop hook (handoff-check.sh + handoff-turn.py): a turn that edits the repo, commits, pushes, posts on GitHub or
  starts CI without touching this file is stopped once to update it.

## Backlog

- **#37 known limit (E605):** a burst without a Play window waits 0.5 s; only if users report it with a pre-roll.
- **Code review 2026-11-25 leftovers:** directmon.h `which`, plug-in 3 s wait on Broker::audio, store_patch "Not
  saved" on an unsynced bank (kept, user 2026-11-26).
- **#51 idea:** the first read of the 24 user ROM banks took ~2 min 15 s per bank: faster? VSTGUI blink timer: log 12-19.
- **CI speed (user 2026-12-08: later):** Intel Mac jobs are the slowest path; build their x86_64 on macos-15, ccache
  filled on main for tag runs, ctest -j. Details log 2026-12-08.
- **Windows setup.exe:** website favicon (bar+TI), Control Center/plug-in icons not done.
- **Mac install gaps:** Open Anyway for pkg + .command, restart after parking drivers (#39 drag-resize: done, E671).
- **From round 0.8.42:** sim's 53 ms stall on Virus 2 (rerun with VTISIM_WARMUP=1); Mac Core Audio pick by USB serial unverified; Live on macOS may host waiting instances in another process; W2's largest ASIO buffer not in the
  log; #50 core_audio_pick second start (E563); update check not run on Windows; sim proposals: freeze guard
  (73 00 10 vv vs stream rate), single re-sync after +64 (E492/E498), burst guard, fewer broker resets (E495).
- **Windows MIDI Services:** not in Windows yet (2026-12-05: 26H2 has midisrv but no System32 Windows.Devices.Midi2.dll; In-box Preview 15 "locks the API for shipping", no date).
