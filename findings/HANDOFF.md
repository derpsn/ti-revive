# HANDOFF - current state

_The current state only, rewritten on every update (not appended): round, machines, who waits on whom, open tasks,
NEXT. At most 150 lines; the Stop hook (`.claude/hooks/handoff-check.sh`) refuses a longer file. What happened and
how goes into the dated log [`log/2026-12.md`](log/2026-12.md) (newest first); older logs are in [`log/`](log/).
Device/protocol knowledge goes into [`evidence.md`](evidence.md). Update this file in the same commit as the work._

Last update: 2026-12-16 (Sound School: init baseline, note button). Round **0.8.47** on branch round-0.8.47 (VERSION 0.8.47), all pushed,
working tree clean. TI2 on Linux, broker socket on, all VMs off. Newest pre-release **v0.8.47-rc8** (tag on
0371cb69, CI 49361608965 green 11/11), NOT installed anywhere (Linux still rc7). After rc8 on the branch: Sound School
phases 1+2 (2b0c20b4). E667 (Ctrl+click resets Osc Shape to pulse, as the original; user: keep it). rc8 has:
- ASIO buffer menu 64..2048 (E664), ASIO 2048 chop fix (unit-tested only), envelope displays with Access's geometry
  (E657), Modern skin font/browser fixes, hub notice (#77), library folders (#76). Details: log 12-14.
START HERE next session: `git pull` on round-0.8.47; then
(0) Sound School on the TI2: user 12-16: window + look "great" (design B). NEW, installed on Linux (~/.vst3, rc7
    in .bak-rc7), not yet seen: "Set it for me" = the lesson's sound so far on the init patch, values in step order
    (E668; test checks all 171 Set steps land and show); page AND tab switching (best_view); "Play a note" button
    (note 48 on the part's channel, toggles, stops on leave/part change/close; VirusPlugin::lesson_note, the Panic
    path). User 12-16: Set during a held note needed a new note (E669: a dump reaches new notes only); the first fix
    (restart at once) failed: queued notes go between a dump's pieces (R12-8); now the restart waits for
    lesson_settled() (dump written, queue empty; 2 s cap).
    User: arp/effects/vibrato values from Set did not take effect (E670); now every value also goes out as its own
    parameter message behind the dump (all Set buttons); arp-further switches the arp on. Not heard yet. User checks: Set during the note, no hanging note, Env 3 tab switches.
(1) user smoke test REAPER/Bitwig: hover at sizes != 100 %, skin switch, both looks; Bitwig VTI_NATIVE_NO_HOVER_POLL=1 (E656).
(2) GitHub with the user: #37 (packman83: macOS resize handle, task 8); #67 reaches 7 days on 12-17 (quiet-issue
    close in the joint check). #68/#69 closed (quiet) 12-16, #63 closed as solved 12-15.
(3) then rc9 (tag + CI; Sound School in), install Linux + win11 silent + Mac push; round test (risk.py --round
    0.8.47, hil.sh, checklist; asio.log "out queued" ~512 at 2048 on Windows, LCD hub notice, Mac) and the release
    routine for 0.8.47. Cubase cannot be tested any more (user).
(4) **Sound School** (user 12-15; was "TI Pro"; texts from work/kb/ti-pro-guide.md; concept artifact "Sound School
    concept"): native/src/editor/soundschool.h/.cpp, viruseditor.cpp school_*, VirusPlugin::lesson_set/restore.
    Phase 1 (Read steps, frames, page, part lock + pause) and 2 (Set = Randomize path, one dump + one undo step; copy
    at start, "Put my sound back / Keep this sound"; locked sections reported) DONE, reviewed, mutation 94 %. 2
    lessons (osc 9 steps, filters 5). Phase 3 next: Try (wait for the knob's range), Listen (Before/After), Show me
    (slow knob turn, bounded rate), "Hold a note" (new note path via the audio thread: plan it, TI2 test with the user
    first, rule 2). Later: more lessons from the guide, ROM Tutorial 1/2 load (location unverified), German.

## Where things stand

- **0.8.46** = Latest since 2026-12-11 (tag on merge 6f234876, CI 48803595011, site live main 25f99565; log 12-11).
- **ROM burning stays out** (user 2026-12-14, E665: the original enters the bootloader on device select, re-seen in
  win10ref). Reddit user (TI2 Keyboard): RAM route. Complexity meter: DSP-only, no USB path (E666), no meter. In work:
  Sound School lessons come from work/kb/ti-pro-guide.md (plain-language, 284 tips, own words, rule 1).
- **0.8.47-rc2..rc7** (2026-12-12..14, details in the log): rc2 Modern skin alpha + Options window + #74/#75; rc3-rc7
  hub notice and library folders (#76). Native Wayland NOT in release builds (user decision). The mac CI job got
  cancelled in rc5/rc7 without a failing step: `gh run rerun --failed` fixed both.
- Installed: rc7 on Linux (install.sh); win11 VM has the CI test build 49284643218 (after rc7). Mac: unreachable 2026-12-14 (asleep); download the
  rc7 mac zip, `scripts/mac.sh push <unpacked folder> Downloads/`; user installs (sudo).

## Machines

- **Our TI2 Desktop:** on Linux (after the 0.8.46 checklist 2026-12-11). User flashed ROM Z in early November (E500).
  To move it into a VM: `VM=win11 scripts/vm.sh detach`, then `systemctl --user start tirevive-broker.socket`.
- **Linux (this PC):** rc7 installed 2026-12-14 (CI artifact, install.sh; ~/.vst3 plug-in has 49c565cc); the round 6 build in
  TI Revive.vst3.bak-round6, rc2 in .bak-rc2, 0.8.46 in .bak-0.8.46. Test folders: ~/TI-Revive-Library-Test. Broker etc. from 0.8.46 install.sh in ~/.local/lib/tirevive.
  Settings: free-midi-in=on (since 2026-12-11). REAPER 7.86 portable (7.83 backup in ~/.local/opt/dl/reaper/).
  ALSA test: Sound Core3D off with `pactl set-card-profile alsa_card.pci-0000_07_00.0 off`, back with
  `output:analog-stereo+input:iec958-stereo`.
- **win11 VM:** 0.8.47 CI test build 49284643218 installed (ASIO menu, 2026-12-14; vti-click/vti-shot now run under conhost --headless, new task vti-live), shut down (use Stop-Computer; virsh shutdown is
  ignored). Tuned 2026-11-14 (E533, pinned P-cores, backup work/vm/win11-before-tuning-20261114.xml); emulated sound
  card back since 2026-11-19 (backup without it: work/vm/win11-before-sound-20261119.xml). Before timing runs:
  `sudo cpupower frequency-set -g performance`. Never taskkill the MIDI helper (wedges midisrv, E633). Audit files
  in C:\vti\audit (copies in work/vm-audit-20261202). win10 VM: snapshot `pre-i36` only.
- **Windows bare metal (this PC dual-booted, 2026-12-06):** bootstrap done (round-0.8.46 checkout, Python 3.13,
  hooks, memory); rc14 installed there, Live 12, Microsoft's preview MIDI Tools, midi-preview on. Pull first next time.
- **Mac (macOS 27.2.1, Logic 12.4 + 13.0.1, Live 12, GarageBand 10.4.15):** 0.8.46 waiting for the user's install
  (see above). Older test files in ~/Downloads/t37-full and option files (live-late, klog.on, noteprobe.on,
  live-notes.on, diag.on) may still sit in its TI Revive folder. Big Sur MacBook (Logic 10.7.4): MAC=bigsur works.

## Open issues (checked with the user 2026-12-14; check GitHub only together with the user)

| Issue | Topic | Waits on | Last from us |
|---|---|---|---|
| #76 | joeysaleri, Windows: Documents on D:, imports went to C:. DONE in rc7 (E663): Windows Documents known folder, CC LIBRARIES page (save place, up to 5 folders), all in one sorted Personal Libraries list, duplicates numbered; user tested rc7 on Linux (works). Reply posted (-7697422446) incl. Mac-remark correction; asks whether imports land on D: | reporter | 2026-12-14 |
| #65 | ours: Windows MIDI ports via Windows MIDI Services (preview only; option midi-preview/midi-signin). Funkmastabuzz: ports work (rc17); free-midi-in in 0.8.46 = what he asked for, keys untested by us | testers with keys; Windows shipping the API | 2026-12-11 |
| #37 | packman83, Catalina libusb pkg, Logic 10.6.3: 0.8.46 on his rc21 project = "(free)" lane, Logic sends nothing (E655: the announced move, position 53); told to re-pick the lane, asked again for a project made with the original Access AU | packman83 | 2026-12-13 |
| #67 | swestphal-noise, Win11, Cubase 15, Polar: own keys silent in a session (E392/E520); pointed to the preview ports. README:471 "not yet with a Virus that has keys" is stale | reporter | 2026-12-10 |
| #40, #32 | ours (macOS audio path, licence): community questions | anyone | 2026-11-24 |

Quiet-issue rule: 7 days after our last request, close with the AGENTS.md message, only in a joint check with the user
(#40, #32, #65 are ours: no closing). Closed issues: log/2026-11.md, log/2026-12.md (#74 + #75 closed 2026-12-14, both confirmed fixed by joelcarlo with rc2; #77 closed 2026-12-14 as solved: board hub, E662; #68/#69 closed quiet 2026-12-16).

## Round 0.8.47: open tasks

1. Done this round: #74/#75 (rc2; with #75 VTI_NATIVE_DEBUG/_STATS need VTI_NATIVE_STDERR=1), hub notice (#77, LCD
   + macOS at the round test), library folders (#76, E663; Windows D: untested). Keep numbering below.
3. **ASIO buffer in Live/Cubase: DONE 2026-12-14** (E664): controlPanel = menu 64..2048 (setting asio-buffer),
   preferred size, reset request; Live 11 in the win11 VM follows at once (128/512/2048), Live setup tip on Windows.
   Cubase cannot be tested any more (user 2026-12-14). At 2048 the broker cut each block (outfill.h): fixed 2026-12-14,
   cushion 512 at every size; check asio.log "out queued" ~512 at 2048 in the round test.
4. **Modern skin: FIRST VERSION (user 2026-12-13 evening: "really nice first version"):** rounds 6-6n. Rules in
   skin-modern.md: per-kind name gaps (NAME_GAP 8 knob/wheel/key, LABEL_GAP 4 menus; COMMON page 7), R1 middle
   line + one name line (on/off keys: own name line), centring pattern (content on the full card height, TITLE_GAP 5),
   standard header (HEADER_Y/H), cards never align across cards except user-named pairs, one wheel spot Osc/Filter,
   envelopes = Access's geometry (E657 HIGH, captured 2026-12-14), dimmed editor behind start/sync/error
   pages, filter wheel scope grid with the curve on its lines (6r). Rounds 6-6r committed (scripts/skin-watch.sh =
   rebuild + reopen nativehost on save), ctest 15/15 Linux, live check 0 wrong TI/Snow. PERFORMANCE committed (E658,
   user: "works great" in their window): partial repaints from the static layer, string widths cached, picture cache
   (stripcache.h, no text in bitmaps); Xvfb drags 1.35 -> 0.20 ms per area. NEXT: Win/mac build + DAW check of the skin.
   Before: **FIRST ALPHA (user 2026-12-12: "all works and looks good"):** round 5 5ac81a27 (IBM Plex Sans
   bundled, names at their controls, SAT TYPE, tab face centred, no "[]"; Osc 3 / Unison centring reverted) + Options
   window: our settings off the CONFIG page (both skins), "?" menu "TI Revive Options..." opens a modal window
   (settingspage.h window layout, viruseditor open/close_options; X, Esc, click beside). ctest 15/15 Linux. In rc2.
   Open: Browser names squeezed (user to look); Modern CONFIG page lower half empty now; Esc not exercised; keys other than
   Esc reach the editor under the window; Windows/macOS look not seen (Windows font path fix compiled in
   rc2, not seen drawing Plex); Snow shots; README/site do not show the Modern skin yet. skin-modern.md.
5. **Wayland:** tested only in the SDK's EditorHost; NOT in release builds (Ubuntu 22.04 too old: wayland-client
   1.20 < 1.22, protocols 1.25 < 1.33). DECIDED (user 2026-12-12): keep it so; maybe move the Linux build to 24.04
   later (drops Ubuntu 22.04 / Debian 12). Open: a real Wayland DAW, resize.
6. **hil-win rerun after a fresh VM boot** (0.8.45: first 3 notes nearly silent once after a cold start; not seen in
   the rc25 run, drift-only fails there).
8. **Modern skin resize handle does nothing on macOS** (#37, Catalina, 0.8.47 rc; tested on Linux only, Windows
   unseen). Same report: Modern fonts look unevenly transparent on his old Mac (screenshots in #37).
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
- Branch test-37-name on origin: delete with the user. Pester/pwsh: re-fetch into the scratchpad when needed.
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
