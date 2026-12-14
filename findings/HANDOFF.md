# HANDOFF - current state

_The current state only, rewritten on every update (not appended): round, machines, who waits on whom, open tasks,
NEXT. At most 150 lines; the Stop hook (`.claude/hooks/handoff-check.sh`) refuses a longer file. What happened and
how goes into the dated log [`log/2026-12.md`](log/2026-12.md) (newest first); older logs are in [`log/`](log/).
Device/protocol knowledge goes into [`evidence.md`](evidence.md). Update this file in the same commit as the work._

Last update: 2026-12-14 end of session. Round **0.8.47** on branch round-0.8.47 (VERSION 0.8.47), pushed (353c49be);
**v0.8.47-rc5** tagged (29bbef45; CI 49255471307: mac job cancelled, rerun running, release pending); Linux has rc5 from the run artifact, user tests; win11 VM + #76 reply after. Today: GitHub check with the user (#74/#75 confirmed + closed,
#77 diagnosed E659 and answered), the original's hub handling found (E660), USB hub notice built (option A, E661:
broker walks the hubs read-only, INFO hub=, plug-in LCD notice after the bank sync; Windows broker PASS with our TI2
behind QEMU's usb-hub in the VM; user: rely on that for now). 13-12: Modern skin first version, ponytail-review with
11 fixes (d1f2989c..de04c06a). Linux ctest 19/19. The installed builds (Linux ~/.vst3, win11 VM = rc2, Mac) are OLDER
than the review fixes and the hub notice.

START HERE next session: `git pull` on round-0.8.47; then (0) build + install the current tree on Linux, user smoke
test in REAPER/Bitwig: hover at a size other than 100 %, skin switch in Options, both looks; (0a) the user's Bitwig
test with `VTI_NATIVE_NO_HOVER_POLL=1` (hover still follows = hoverpoll.h can go, E656); (0b) open from the review:
the original's 225 px envelope not measured (E657); cc::setting() can rewrite the settings file on a read; the font
map per thread is never freed (61b34d4e); (1) CI dev build Win/mac (also builds the hub notice on macOS for the first
time; the LCD notice is looked at in the round test); did the Mac get rc2; (2) GitHub with the user: #77 waits on the
reporter's parent chain, #76 wish (library folder) to look at, packman83 on #37; (3) next round tasks below (Browser
clipping with Plex, the two ctest tests without the fake flag, ASIO buffer for Live, README:329 "the original gives
the same advice" vs E660), then the round test (risk.py, hil.sh, checklist) and the release routine for 0.8.47.

## Where things stand

- **0.8.46** = Latest since 2026-12-11 (tag on merge 6f234876, CI 48803595011; site rebuilt, live main 25f99565).
  It contains everything of rc8-rc25: #37 full AU parameter list 0..10371 like the original (E647-E649, E651),
  free-midi-in on all OS (E650), ports without the plug-in + midi-signin (#65, E628), Wayland answer fix (#73, E652),
  editor pictures per instance (E638), Linux sequencer retry (E643), review 2026-12-10 fixes.
- **0.8.47-rc2** (2026-12-12, CI 49025094583 10/10 green, pre-release 8 assets): Modern skin FIRST ALPHA (IBM Plex
  Sans bundled; choose it in the new Options window; original look stays the default), "TI Revive Options..." window
  from the "?" menu (CONFIG page shows only the original's controls again), #74 (E653), #75 (E654). Release text
  "New in 0.8.47" in build.yml and What's New 0.8.47 in infopage.h written. rc1 (d7bbc374) = tag without a release
  (CI 49023509409: M_PI on MSVC in ringdrag.h; VSTGUI Wayland needs newer libs than Ubuntu 22.04; mac-libusb clone
  flake), fixed in d478e0f0. Native Wayland is NOT in release builds (built only where wayland-client >= 1.22 and
  wayland-protocols >= 1.33; decided by the user to keep it so).
- Installed rc4: Linux (install.sh), win11 VM (setup.exe /quiet). Mac: unreachable 2026-12-14 (asleep); download the
  rc4 mac zip, `scripts/mac.sh push <unpacked folder> Downloads/`; user installs (sudo).

## Machines

- **Our TI2 Desktop:** on Linux (after the 0.8.46 checklist 2026-12-11). User flashed ROM Z in early November (E500).
  To move it into a VM: `VM=win11 scripts/vm.sh detach`, then `systemctl --user start tirevive-broker.socket`.
- **Linux (this PC):** rc5 installed 2026-12-14 (CI artifact, install.sh; ~/.vst3 plug-in has 29bbef45); the round 6 build in
  TI Revive.vst3.bak-round6, rc2 in .bak-rc2, 0.8.46 in .bak-0.8.46. Test folders: ~/TI-Revive-Library-Test. Broker etc. from 0.8.46 install.sh in ~/.local/lib/tirevive.
  Settings: free-midi-in=on (since 2026-12-11). REAPER 7.86 portable (7.83 backup in ~/.local/opt/dl/reaper/).
  ALSA test: Sound Core3D off with `pactl set-card-profile alsa_card.pci-0000_07_00.0 off`, back with
  `output:analog-stereo+input:iec958-stereo`.
- **win11 VM:** 0.8.47-rc4 installed (setup.exe /quiet exit 0, VST3 has 1811149f, 2026-12-14), shut down (use Stop-Computer; virsh shutdown is
  ignored). Tuned 2026-11-14 (E533, pinned P-cores, backup work/vm/win11-before-tuning-20261114.xml); emulated sound
  card back since 2026-11-19 (backup without it: work/vm/win11-before-sound-20261119.xml). Before timing runs:
  `sudo cpupower frequency-set -g performance`. Never taskkill the MIDI helper (wedges midisrv, E633). Audit files
  in C:\vti\audit (copies in work/vm-audit-20261202). win10 VM: snapshot `pre-i36` only.
- **Windows bare metal (this PC dual-booted, 2026-12-06):** bootstrap done (round-0.8.46 checkout, Python 3.13,
  hooks, memory); rc14 installed there, Live 12, Microsoft's preview MIDI Tools, midi-preview on. Pull first next time.
- **Mac (macOS 27.2.1, Logic 12.4 + 13.0.1, Live 12, GarageBand 10.4.15):** 0.8.46 waiting for the user's install
  (see above). Older test files in ~/Downloads/t37-full and option files (live-late, klog.on, noteprobe.on,
  live-notes.on, diag.on) may still sit in its TI Revive folder. Big Sur MacBook (Logic 10.7.4): MAC=bigsur works.
- Private-data hook and folder layout: see memory; branch test-37-name still on origin: delete with the user.

## Open issues (checked with the user 2026-12-14; check GitHub only together with the user)

| Issue | Topic | Waits on | Last from us |
|---|---|---|---|
| #77 | kphaimany, Win11 26H2, TI Desktop, Live 12.4, 0.8.46: error 31 on eps 85/86 (E659). SOLVED by the reporter (rear USB 3.2 port + 48 kHz); E662: the log ties it to the port (error 31 also at 48 kHz on the old port, none in 1.5 h on the new one). Correction posted (-7690841726): asked for 44.1 kHz on the new port + parent chain of both ports | reporter | 2026-12-14 |
| #76 | joeysaleri, Windows: Documents on D:, imports went to C:. DONE in code (E663, ef013479 + 2e483f1a): Windows Documents known folder + CC Options "Library folders" (Save in: Choose... / Restore default; page seen on Xvfb via ffmpeg -window_id grab, looks right). Test folders for the user in ~/TI-Revive-Library-Test; plug-in browser check needs the current build in ~/.vst3. Clarification (Mac remark = load places) not posted | user (check page + browser), then us (post) | 2026-12-14 |
| #65 | ours: Windows MIDI ports via Windows MIDI Services (preview only; option midi-preview/midi-signin). Funkmastabuzz: ports work (rc17); free-midi-in in 0.8.46 = what he asked for, keys untested by us | testers with keys; Windows shipping the API | 2026-12-11 |
| #37 | packman83, Catalina libusb pkg, Logic 10.6.3: 0.8.46 on his rc21 project = "(free)" lane, Logic sends nothing (E655: the announced move, position 53); told to re-pick the lane, asked again for a project made with the original Access AU | packman83 | 2026-12-13 |
| #69 | ericsmith83, macOS 26.6.2, Logic 11.2.2, behind a hub: Core Audio start fails (EAGAIN), USB drops = USB path (E644); tests a direct USB-B to USB-C cable | reporter | 2026-12-09 |
| #68 | DerWhistler, Windows, REAPER, 0.8.45: Virus stopped answering mid-session (E641); power cycle + direct USB advised | reporter | 2026-12-09 |
| #67 | swestphal-noise, Win11, Cubase 15, Polar: own keys silent in a session (E392/E520); pointed to the preview ports. README:471 "not yet with a Virus that has keys" is stale | reporter | 2026-12-10 |
| #63 | sbostock76, macOS 15.8.3, Live 12: audio holes on the first open; settle_clock (E635) in since rc14; not reproduced here | reporter | 2026-12-08 |
| #61 | m67bauer-collab, Win11, Cubase 16, RME: recording one bar late, arp sync off; guess: original's host table E364 (untested); our last comment asked nothing new | reporter (4 questions of 12-05) | 2026-12-06 |
| #40, #32 | ours (macOS audio path, licence): community questions | anyone | 2026-11-24 |

Quiet-issue rule: 7 days after our last request, close with the AGENTS.md message, only in a joint check with the user
(#40, #32, #65 are ours: no closing). Closed issues: log/2026-11.md, log/2026-12.md (#74 + #75 closed 2026-12-14, both confirmed fixed by joelcarlo with rc2).

## Round 0.8.47: open tasks

1. **#74 (E653) and #75 (E654): DONE**, in rc2, confirmed in Maschine by joelcarlo, closed 2026-12-14. Note: with
   #75, VTI_NATIVE_DEBUG/_STATS in a DAW also need VTI_NATIVE_STDERR=1 (native/README.md).
2. **USB hub notice (#77, E660, E661): DONE in code** (043dda7b); Windows broker PASS in the VM; LCD notice and macOS
   at the round test.
3. **ASIO buffer in Ableton Live** (open since 0.8.45): Live only offers the driver's panel; our controlPanel()
   (native/asio/asiodriver.cpp:441) is a text box. Needs a buffer choice + kAsioResetRequest; Live's reaction untested.
4. **Modern skin: FIRST VERSION (user 2026-12-13 evening: "really nice first version"):** rounds 6-6n. Rules in
   skin-modern.md: per-kind name gaps (NAME_GAP 8 knob/wheel/key, LABEL_GAP 4 menus; COMMON page 7), R1 middle
   line + one name line (on/off keys: own name line), centring pattern (content on the full card height, TITLE_GAP 5),
   standard header (HEADER_Y/H), cards never align across cards except user-named pairs, one wheel spot Osc/Filter,
   envelopes like the original look (E657 open: Access capture at D0/S127), dimmed editor behind start/sync/error
   pages, filter wheel scope grid with the curve on its lines (6r). Rounds 6-6r committed (scripts/skin-watch.sh =
   rebuild + reopen nativehost on save), ctest 15/15 Linux, live check 0 wrong TI/Snow. PERFORMANCE committed (E658,
   user: "works great" in their window): partial repaints from the static layer, string widths cached, picture cache
   (stripcache.h, no text in bitmaps); Xvfb drags 1.35 -> 0.20 ms per area. NEXT: Win/mac build + DAW check of the skin.
   Before: **FIRST ALPHA (user 2026-12-12: "all works and looks good"):** round 5 5ac81a27 (IBM Plex Sans
   bundled, names at their controls, SAT TYPE, tab face centred, no "[]"; Osc 3 / Unison centring reverted) + Options
   window: our settings off the CONFIG page (both skins), "?" menu "TI Revive Options..." opens a modal window
   (settingspage.h window layout, viruseditor open/close_options; X, Esc, click beside). ctest 15/15 Linux. In rc2.
   Open: Browser names clip with Plex; Modern CONFIG page lower half empty now; Esc not exercised; keys other than
   Esc reach the editor under the window; gui_wayland_answer + gui_editor_reopen run without
   VTI_NATIVE_FAKE_PRESENT (may reach the Virus); Windows/macOS look not seen (Windows font path fix compiled in
   rc2, not seen drawing Plex); Snow shots; README/site do not show the Modern skin yet. skin-modern.md.
5. **Wayland:** tested only in the SDK's EditorHost; NOT in release builds (Ubuntu 22.04 too old: wayland-client
   1.20 < 1.22, protocols 1.25 < 1.33). DECIDED (user 2026-12-12): keep it so; maybe move the Linux build to 24.04
   later (drops Ubuntu 22.04 / Debian 12). Open: a real Wayland DAW, resize.
6. **hil-win rerun after a fresh VM boot** (0.8.45: first 3 notes nearly silent once after a cold start; not seen in
   the rc25 run, drift-only fails there).
7. Small: broker minute line says "out of range (silence)" for good 48 kHz packets (E662); vticore.h VTI_EP_MI03_IN
   comment 'hardware CCs' (only outside a session); library folders (E663) not seen on Win/mac; README:471 (#67); local build version line shows a stale hash (cosmetic).

## Not verified on hardware

Full list: `python3 -I scripts/evidence.py list --no-hardware`. Notably: free-midi-in with keys (E650), ports with a
keyed Virus, Linux sequencer retry at a real sign-in (E643: check the journal for "trying the sequencer again"),
ctrl-cc on Windows/macOS (E642), editor first-draw speed on Windows/macOS (E638), two Viruses at once.

## Standing notes

- Weekly releases: one round per week, one test run (risk.py, hil.sh, checklist artifact via scripts/checklist.py).
  Raise native/CMakeLists.txt VERSION at every round start. Release text = heredoc in build.yml + infopage.h What's New.
- Coverage: `scripts/coverage.py` (recipe in findings/testing.md). Mutation: `risk.py` names the files for
  `scripts/mutation.py`. Test rules: findings/testing.md "Writing tests that catch bugs" (red-green by hand).
- Pester on Linux: portable pwsh 7.7.1 + Pester 5.9.1 in the session scratchpad (gone after a reboot).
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
- **#51 idea:** the first read of the 24 user ROM banks took ~2 min 15 s per bank: check whether it can be faster.
- **CI speed (user 2026-12-08: later):** Intel Mac jobs are the slowest path; build their x86_64 on macos-15, ccache
  filled on main for tag runs, ctest -j. Details log 2026-12-08.
- **Windows setup.exe:** website favicon (bar+TI), Control Center/plug-in icons not done.
- **Wish #39:** drag-resize (free resize exists in the Modern skin now). Mac install gaps: Open Anyway for pkg +
  .command, restart after parking drivers.
- **From round 0.8.42:** sim's 53 ms stall on Virus 2 (rerun with VTISIM_WARMUP=1); Mac Core Audio pick by USB
  serial unverified; Live on macOS may host waiting instances in another process; W2's largest ASIO buffer not in the
  log; #50 core_audio_pick second start (E563); update check not run on Windows; sim proposals: freeze guard
  (73 00 10 vv vs stream rate), single re-sync after +64 (E492/E498), burst guard, fewer broker resets (E495).
- **Windows MIDI Services:** not in Windows yet (2026-12-05: 26H2 has midisrv but no System32
  Windows.Devices.Midi2.dll; In-box Preview 15 "locks the API for shipping", no date).
