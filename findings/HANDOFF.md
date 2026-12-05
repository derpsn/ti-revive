# HANDOFF - current state

_The current state only, rewritten on every update (not appended): round, machines, who waits on whom, open tasks,
NEXT. At most 150 lines; the Stop hook (`.claude/hooks/handoff-check.sh`) refuses a longer file. What happened and
how goes into the dated log [`log/2026-12.md`](log/2026-12.md) (newest first); older logs are in [`log/`](log/).
Device/protocol knowledge goes into [`evidence.md`](evidence.md). Update this file in the same commit as the work._

Last update: 2026-12-05: #61 asked about the 1-bar shift (issuecomment-7435448916); #63 recordings re-checked (1 ms gaps every ~12 ms in bad only). Before: 2026-12-04: gui_duplicate_editors skips without a Virus (cause: none reachable). Before: rc5 on our Mac: Logic 11 notify works (value texts asked during automation), Live #63 path clean. Before: v0.8.46-rc5 out (dc21d940, CI 47370247575 green; user go 'new RC for the Linux user', Logic 11 test of the notify fix still open), #62 reply with rc5 posted. Before: #62 cause found + tile fix (gui_hidpi_tiles), #63 new (Mac audio holes, analysed). Before: #37 probe says notify needed, #61 + #62 new (replies posted, notify fix in CI). Before: #37 'unit on' files read, Control Center Quit crash fixed. Before: v0.8.46-rc4 out, #37 asked for the probe log. Before: E613 + value text probe for #37 (Logic 10.6.3). Before: 2026-12-04: #37 rc3 answered (auval crashes at close on Catalina, crash report asked), Mac pkg name with the version. Before: 2026-12-03: #51 FIXED by 0.8.45 (edy013: Virus answers in the second session, RAM D 128/128, drops 0), reply -7385489780, closed with the user. Before: 2026-12-03: #37 validation failure not reproduced on our Mac (auval passes); panel-value fix not built on macOS yet. Before: 2026-12-02: audit 10/15/20 run in the win11 VM (E612). Before: 2026-11-28: 0.8.45 released (merge 871438d9, tag v0.8.45, user go after the round checklist 10/10); next round on round-0.8.46. Details of the code review (66/67), the audit (20/20) and the test round in log/2026-11.md (2026-11-28 entries).

## Where things stand

- **0.8.45** tagged 2026-11-28 on the merge 871438d9 (release CI 46140888754 all green, Latest,
  8 assets; site rebuilt by hand, site.yml 46141515479, live page shows 0.8.45). rc3 (f63a7dd8) was tested: Linux hil.sh x3 + L1-L3 LC4, win11 hil-win + W1 W2 WC4,
  Mac hil-mac + M1 M2 MC4, all pass (MC5 sleep dropped by the user). Round 0.8.46 on branch round-0.8.46 (from main, VERSION 0.8.46).
- Open from 0.8.45: (1) win11 VM hil-win H1 once with the first 3 notes nearly silent after the cold start right after
  the VM boot (sent on time; not on Linux/Mac, not repeated): rerun hil-win after a fresh VM boot. (2) ASIO buffer
  cannot be set in Ableton Live (Live uses the driver panel; ours is text only): a buffer choice in controlPanel.
- Our TI2 Desktop: on Linux (back from the win11 VM 2026-12-02 after E612, broker socket active, lsusb sees it; units on %t = /run/user since rc3); it was on the Mac 16:40-~18:00 for the #41 Logic test and was FROZEN on arrival there (power cycle; cause open). User flashed ROM Z on it in early November (E500). From a VM: VM=win11 scripts/vm.sh detach, then systemctl --user start tirevive-broker.socket.
- E591 fixes A-E DONE (E592, user 2026-11-24 'implement all'): efcbd2e (A-C), df67e27 (D broker), E commit (re-send cables once, then display warning). 946 tests; TI2 hil.sh ALL PASS + --idle-first clean with the new plug-in AND new broker (installed in ~/.local/lib/tirevive, backup vtibroker.bak-rc8). Not run: a Virus that really stops answering, D on macOS. rc9 (user 2026-11-25 go): release text + What's New for E591/E592 added, tag v0.8.44-rc9; CI 45626198935 green (11 jobs, pre-release 8 assets); posted #51 -7166973072, #48 -7166973580, #37 -7166974106 (2026-11-25). Linux: rc9 by install.sh (plug-in 11c8f137, broker 756b6fe9). win11: MSI /quiet exit 0 (VST3 fd22e21a), VM shut down. Mac: pkg 95e67abe + INSTALL-COMMAND.txt + "Install test build.command" in ~/Downloads/TI-Revive-0.8.44-rc9, user installs. Waits: edy013 (#51 RAM D fill), encoderaudio (#48 rc9; hub must stay, answered 11-25 why reopening helps + hub-port tip; open: check whether a session reopen also restarts the broker MIDI IN read), packman83 (#37 rc9 Logic).
- Issues 2026-11-24 late (with the user): #37 asked for rc8, #48 asked (no SysEx replies in exactly the distorted sessions, cured by a Virus off/on?), #40 answered, #43 + #38 closed. Open (2026-11-27): 60 53 51 48 40 37 32.
- Issues 2026-11-25 (with the user): only #48 new (Virus on a USB3 hub, nothing seen at the drop) -> posted: connect directly, retest (issuecomment-7164087174). #47 + #45 reach 7 quiet days on 11-26, #53 on 11-30.
- REAPER test of the rc8 code DONE 2026-11-24 (log): keep-rest on = 0 fades / 0 jumps at 512, 2048 and with Anticipative FX (Logic-like 12.4k read-ahead, 1 Play only; off: fades + blocks pulled back); duplicate-track takeover 2 s. Maybe 4-5 more Anticipative Plays.
- Linux: ~/.vst3 = dev build 10e55b71 (9a87ec5: rc8 + E592 fixes; broker c5441638 installed), for the user's REAPER test 2026-11-24; REAPER 7.86 portable, 7.83 backup in ~/.local/opt/dl/reaper/backup-7.83-20261124); rc7 code 52fa05f5 in work/plugin-backup-rc7-52fa05f5; 40329e7a in work/plugin-backup-rc6b-40329e7a, rc6 code in work/plugin-backup-rc6-85bf0974. Backups: work/plugin-backup-ce68817b (rc3 code),
  work/rc2-plugin-backup, My Patches.mid in work/lib-test. ALSA test: Sound Core3D off in PipeWire with
  pactl set-card-profile alsa_card.pci-0000_07_00.0 off, back with output:analog-stereo+input:iec958-stereo.
- win11 VM: 0.8.46-rc2 MSI installed (E610/E611), shut down (use Stop-Computer: virsh shutdown is ignored). Audit
  test files in C:\vti\audit (asiohost.exe with `pairs`, difftest*.exe, t10 scripts; copies in work/vm-audit-20261202). TUNED 2026-11-14 (E533): vCPUs pinned to P-cores
  4-7, emulator 2-3, topology 1/2/2, no emulated sound / SPICE USB redirect / balloon, evmcs+avic off, ISOs off;
  guest High performance, USB selective suspend off (AC). Backup: work/vm/win11-before-tuning-20261114.xml.
  2026-11-19: emulated sound card BACK (ich9 -> SPICE audio, user wanted sound in the VM);
  before hil-win timing runs consider removing it again (backup without it: work/vm/win11-before-sound-20261119.xml).
  Before VM timing tests: `sudo cpupower frequency-set -g performance` (user; on since 2026-11-15 08:10).
  win10 VM: snapshot `pre-i36` (0.8.36). No spare USB controller for VFIO (user: no extra hardware for now).
- Mac (macOS 27.2.1): runs the test build pkg f4092089 (1d3b029, settled nudge; ~/Downloads/TI-Revive-0.8.44-nudge2), not rc6. Before: pkg aba91689 (0.8.43 + E566 fix; hil-mac ALL PASS). The 0.8.43 RELEASE folder
  work/rel-0.8.43/mx/TI-Revive-0.8.43-release (pkg aded39c3) is not pushed yet (Mac asleep): scripts/mac.sh push to
  ~/Downloads when awake, the user installs. rc1/rc3 not pushed (no SSH answer). Option files there: live-later.on
  (left from M2), klog.on, noteprobe.on, live-notes.on, diag.on.
- Private-data check (user 2026-11-15): `.claude/hooks/private-data.py` runs as git pre-commit/commit-msg/pre-push
  hook (installed here with `--install`, worktrees share it) and as Claude PreToolUse hook for `gh` posts; personal
  words in the git-ignored work/private-patterns.txt. A block means: move it to work/HANDOFF-private.md. 33 unit tests (93633f8: heredocs count only for gh stdin bodies).
- Worktrees: ../virus-ti-re-round = round-0.8.46 (SDK as a hard-link copy, nested .git files removed); old branch notes in log/2026-12.md.

## Open issues (checked with the user 2026-12-05; check GitHub only together with the user)

| Issue | Topic | Waits on | Last from us |
|---|---|---|---|
| #64 | NEW: Linux (Ubuntu, TI1, #62 reporter): MIDI In silent while the PC is on. CAUSE (E614): snd-usb-audio links the Virus at every probe, never unlinks. Test build: `~/.local/lib/tirevive/vtibroker -free-midi-in` (freemidi.h); own TI2: command + recovery OK, MIDI In untested (no keyboard) | reporter: run -free-midi-in on rc7, does MIDI In play the Virus? (issuecomment-7442974687) | 2026-12-05 |
| #63 | macOS 15.8.3, Live 12, rc4: audio holes on the first start, fine after a Live restart; not reproduced on our Mac with rc5 | reporter: 4 questions (audio device, re-add, CC, 0.8.45) | 2026-12-04 |
| #61 | Windows 11, Cubase 16, RME FF400: recording shifted exactly one bar, arp sync off | reporter: 4 questions + logs (no rush) | 2026-12-05 |
| #37 | Catalina libusb pkg, Logic 10.6.3: rc6 (SIGPIPE fix for auval exit 141, AU probe for the frozen track value) | reporter: auval with the Virus off, 10 s automation log | 2026-12-04 |
| #65 | ours (user 2026-12-05): Windows MIDI ports tracking; option midi-preview (Control Center Options, off) lets the helper load Microsoft's preview Tools copy of the API (midi2source.h, settingsline.h); MSI installs the helper on 25H2+ without the System32 check. Built + unit-tested on Linux; the helper (MSVC) only in CI; not run on the VM yet | us: CI build, VM test (Tools installed there), then a test build | 2026-12-05 |
| #40, #32 | ours (macOS audio path, licence): community questions | anyone | 2026-11-24 |

Closed issues and their history: log/2026-11.md (2026-11-22 entry). Quiet-issue rule: 7 days after our last
request, close with the AGENTS.md message, only in a joint check with the user (#40 is ours: no closing).

## Not verified on hardware

Full list: `python3 -I scripts/evidence.py list --no-hardware` (libusb stall level 2, Windows error 433, setup
unplug step on the Access driver, Mac "Virus TI MIDI" played through, Keyboard/Polar unlink, Mac pkg refusing < 14.4).

## Still open from round 0.8.42 (the full list moved to log/2026-11.md, 2026-11-19)

- Linux MIDI ports: no message seen through them yet (Desktop has no keys; the sim's virtual Keyboard could).
- Update check: not run on Windows (curl.exe via CreateProcess). hil-win (LOW): H1's hung first audio read after
  power-on + attach; drift limit 100 ppm vs 11 s items.
- Proposed (sim list): freeze guard (73 00 10 vv vs stream rate), single re-sync after a detected +64 (E492/E498),
  burst guard, fewer broker resets (E495), lower safety-net floor.

## Standing notes

- Weekly releases: one round per week, one test run (risk.py, hil.sh, checklist artifact via scripts/checklist.py). Raise native/CMakeLists.txt VERSION at every round start.
- Coverage: `scripts/coverage.py` (recipe in `findings/testing.md`). Mutation: `risk.py` names the files for
  `scripts/mutation.py`.
- Never `nativehost --stress*` on the real Virus at small blocks (E438). Never `virsh screenshot` with a Virus in a VM.
- One VM at a time (30 GB host). The tirevive-hil task in win11 runs hil-win in the console session; Live or the
  Control Center open in the VM make it stop ("close first").
- Xvfb grabs of the Control Center stay black (GTK, no WM): check its look on the user's desktop.
- Stop hook (handoff-check.sh + handoff-turn.py): a turn that edits the repo, commits, pushes, posts on GitHub or
  starts CI without touching this file is stopped once to update it.

## NEXT
- **#64 rc7:** TAGGED v0.8.46-rc7 on eca7ac94 (-free-midi-in, E614), CI 47551953436 GREEN (10 jobs, pre-release 8 assets, flag checked in the Linux tarball); reply POSTED (issuecomment-7442974687). Waits on the reporter. If MIDI In plays again: make it an opt-in setting (udev after snd-usb-audio binds; the Virus is then no Linux sound card while TI Revive is idle).
- **#37 rc5 answer (packman83 2026-12-04 20:05, work/issue37-rc5):** auval 'crashed validation' = exit code 141 = SIGPIPE (no crash report for it): the plug-in's broker socket had MSG_NOSIGNAL only; FIX vti_no_sigpipe (SO_NOSIGPIPE on macOS, sendtimeout.h, test red->green on Linux; Apple branch only on Mac CI); user 2026-12-04: 'make the AU fix first and create a new RC'. Plus AU probe (user chose 'Fix + AU probe'): auprobe.h (2 tests) counts what the host reads from the AU (property IDs, value reads, notices sent), one 'AU probe:' diag line a second via the vti.auprobe message (VirusPlugin::notify); Linux ctest green; dev-mac CI 47418284657 green (auval VTIr + VTIs); no Mac CI runs vtitests. TAGGED v0.8.46-rc6 on f58a1d23, release CI 47420297355 GREEN (10 jobs, pre-release 8 assets incl. mac-libusb zip). Reply POSTED (user "post it", issuecomment-7423882960: exit 141 explained, auval again, 10 s automation log, what freezes, another AU in 10.6.3). Waits on packman83. Value still frozen in Logic 10.6.3, rc5 log: text asked 0-3/s (rc4: 0, Logic 11: 78-240).
- **WAITING (2026-12-04 evening, user: 'we wait for the answers'):** v0.8.46-rc5 (dc21d940) is out and was tested on our Mac (Logic 11 Read/Latch/Touch, Live #63 path). Replies posted: #62 rc5 test (icaria36), #63 4 questions (sbostock76), #37 auval exit code + rc5 value test in Logic 10.6.3 (packman83); #61 still waits on m67bauer-collab. Next session: check those four issues with the user, nothing on our side until then. Before the 0.8.46 release: release text in build.yml, risk.py checklist round, HANDOFF trim (149 lines).
- **#37 rc2 regressions (packman83 2026-12-02 21:57, TOP PRIORITY, user 2026-12-03):** values now match, but (1) Logic validation fails (TI only with the Virus on per reporter, Snow always) and (2) the track panel value freezes during playback. (1) NOT REPRODUCED 2026-12-03 on our Mac (macOS 27.2.1, ~/tirevive-auval, auval in the GUI session via open *.command): 0.8.45 and rc2 pass auval -v and -strict for VTIr + VTIs, Virus on AND off, rc2 libusb package too (x86_64 under Rosetta); the round-trip guess was wrong (getParamValueByString kept for typed values). Needs the reporter's auval output on Catalina. (2) fix a9570879 (TIReviveAU::GetProperty: text of the AU's own value, not the controller copy automation never updates): dev-mac CI 47048272124 green (auval both units); pkg e67f9fd1 in ~/Downloads/TI-Revive-0.8.46-test-42906e7c on our Mac, installed by the user: Logic automation Read, value in the track header follows playback (user 2026-12-03, macOS 27.2.1, TI2) = (2) FIXED on our Mac, not on Catalina. v0.8.46-rc3 tagged on da8d4b8f (user 2026-12-03 'inform the user with a new catalina build'), CI 47050231388 green (11 jobs, pre-release 8 assets); reply posted (issuecomment-7370016019: rc3, libusb zip, asks for 4 auval files Virus on/off + Plug-in Manager screenshot). Waits on packman83. 
- **#37 rc3 (packman83 2026-12-03, files in work/issue37-rc3):** (1) Logic 10.6.3 / Catalina: auval passes EVERY test with the Virus off, then crashes when it closes the unit (last line 'closing without the close sequence (owner 1, open 0, present 0)'; Snow: 'audio not available (-1)' AFTER the close = something still runs). Nothing in the rc2 diff runs at unload; cause open. Asked for the auvaltool crash report from ~/Library/Logs/DiagnosticReports + auval with the Virus on (issuecomment-7402302336, 2026-12-04).  (2) the track value still freezes in Logic 10.6.3 (rc3 fix works in Logic on macOS 27). E613 (REA): the original AU reports values to the host only when Virus Control calls automate/begin/end itself; whether it does so for HOST automation is not traced (stripped Mac bundle). gui_duplicate_editors failure SOLVED 2026-12-04: it failed only when no Virus answered (takeover lines need a device; reproduced with XDG_RUNTIME_DIR pointing to an empty folder); now skips (77) without 'device connected'; the -1 is the normal Virus 2 try (also in passing runs), not related to auval. Probe built (textprobe.h, one diag line a second while automation arrives: values in vs value texts asked, 4 tests): TAGGED v0.8.46-rc4 on 38cccf77 (with the pkg version name; user 2026-12-04 'provide already the version too'), CI 47278311841 green (10 jobs, pre-release 8 assets; all 3 Mac zips hold 'TI Revive 0.8.46.pkg', main pkg title 'TI Revive 0.8.46' checked); reply posted (issuecomment-7403164777: 10 s automation + Save logs, crash report still asked). Waits on packman83; fix only after his log (option: report host automation back from a timer like the original's automate path, Latch/Touch must not record it). (3) wish done: Mac package named 'TI Revive <version>.pkg' + distribution title with the version (Catalina's plain component pkg has no title, Installer shows the file name); NOT built on a Mac yet. Hand-made INSTALL-COMMAND.txt / 'Install test build.command' must use the new name.
- **#37 rc3 'unit on' files (packman83 2026-12-04 07:38, work/issue37-auval-on):** VTIr run: device never present (whole run 'device not yet connected'), again crash at close as owner (owner 1, present 0, then 'audio not available (-1)' = the worker opened the broker during the close); VTIs run: connected (OS 5.0.8.00, close sequence sent), AU VALIDATION SUCCEEDED. So the crash = an owner instance closing with no Virus present; still no auvaltool crash report (his .crash is the Control Center). Control Center crash (rc2, menu Quit, UUID matched, REA): VSTGUI closes the window (onClosed -> release_ui, the frame frees the pages), then onQuit -> release_ui again -> dynamic_cast on the freed skin page. FIXED in ccapp.cpp (page pointers nulled, 1d984699); Linux build only, not run on a Mac. Reply posted (issuecomment-7408136448): auvaltool report + rc4 probe log asked again. Waits on packman83.
- **#37 rc4 probe result (packman83 2026-12-04 08:29, work/issue37-rc4/log.txt):** Logic 10.6.3 sends automation (id 153, 1-2 values/s) but asks for the value text 0 times = it redraws the track header only on a parameter-change notify. Proposed fix (user decides): AU marks host-automated params, a main-thread timer (<=30/s) sends AUParameterListenerNotify; test on our Mac in Logic 11 Read + Latch (must not re-record) before an rc. Also reported: 'Virus TI no longer listed as an audio interface' since rc3: rc2->rc3 changed only plug-in files; the libusb package captures the whole Virus by design (E511/E561), so ask what he saw with rc2. He asks where the auvaltool report is: /Library/Logs/DiagnosticReports or Console.app. Replies POSTED (user 'do it'): #37 -7410767762, #61 -7410768106, #62 -7410768560; all three wait on the reporters. Notify fix BUILT: 54dc281e (pendingids.h + 4 tests, tirevive_au.mm SetParameter/onTimer); dev-mac CI 47330378768 GREEN (auval VTIr + VTIs succeeded on the runner); pkg ce79b700 in ~/Downloads/TI-Revive-0.8.46-test-54dc281e on our Mac (user double-clicks 'Install test build.command'). NEXT: user installs, Logic 11: automation Read (value follows) + Latch/Touch (nothing re-recorded) rc5 TESTED on our Mac (work/rc5-mac): Logic 11 automation id 153 -> 'text asked' 78-240 per probe line (rc4 in 10.6.3: 0) = the notify reaches Logic; user: done, no problems; Latch/Touch: user 2026-12-04 'latch and touch was working' (nothing re-recorded) = notify fix verified in Logic 11. packman83 2026-12-04 16:09: Archive.zip (work/issue37-archive) = vtibroker wakeups notice (198/s, no action) + Apple AVCAssistant crash, NOT the auval report; Virus back in the audio list after a restart. No report may exist (Logic only says 'crashed validation'; the Terminal run just stops after our close line; no exit/abort in our code; a report only comes from a crash signal). Reply POSTED (-7417536916): auval Virus off + 'echo exit code $?' (139/134/hang), rc5 libusb pkg value test. Waits on packman83.
- **#61 (m67bauer-collab, test report):** TI2, Cubase 16 Pro, Win11, RME Fireface 400 (hears the Virus through the RME inputs, buffer 256): 'sync and timing bad' vs the original = the RECORDING lands 1 bar shifted, the Virus' own arp only sometimes in sync (2026-12-05). Too large for latency; guess (untested): song position/count-in, or the original's host table E364 (0x1801c5f20: per DAW/version flags TimeInfo/Event latency compensation; shifts F2/clock by 3072 frames where the DAW does not, Cubase >= 4500 listed) that TI Revive does not copy (transport.h same for every DAW); 3072 frames = ~70 ms, so it could explain the arp, not a whole bar. Next after his answer: REA the Cubase row + the unnamed flag. Asked 2026-12-05 (issuecomment-7435448916): what is recorded, always 1 bar / other tempos / arp+synced FX off, count-in, drift or fixed, logs. Waits: reporter.
- **#62 (icaria36):** TI1, Ubuntu 26.04, Bitwig 6.1.10, 0.8.45: editor crash with the Virus connected, only on his two high-res displays. Kernel line: segfault at 1c in libcairo 1.18.4 = cairo_surface_mark_dirty(NULL) (REA; same lib here): VSTGUI's PixelAccess dtor after a failed lockPixels. Ours: an enlarged copy over cairo's 32767 px; only the 83x10624 strip can, scale > 3.08 (Bitwig scaling x ui-zoom). Fix: copies over tile_limit() come as tiles (viruseditor.cpp sharpen, test gui_hidpi_tiles red->green); TI2 connected (Linux, xvfb): pre-fix build (2cbb7ad2) zoom 3.5 = the SAME crash (segfault at 1c, libcairo [86f7c]), zoom 2/3 clean; fixed build zoom 2 + 3.5 clean, zoom 2 screenshots old vs new pixel-identical. His scale unknown. Workaround VTI_NATIVE_NO_HIDPI=1. In v0.8.46-rc5; reply POSTED (-7416932276): asked whether Bitwig still crashes. Waits on icaria36.
- **#63 (new, sbostock76):** TI2 Desktop, M4 Pro, macOS 15.8.3, Live 12.4.16, rc4: defects on the first plug-in open after Live start, clean after a restart (like #53). work/issue63: plug-in stats identical bad/good (drops 0, filled 0, margin 256); bad.wav has exact-zero holes of 23-66 frames every 485/529/529 frames for 0.71 s, then 512-periodic defects (good.wav none) = the data Core Audio hands our IOProc. Bad session followed a fresh broker start (Control Center Nerd mode opened the device, flash read). Our Mac (macOS 27.2.1, TI2, installed 0.8.46 test 42906e7c, nativehost --notes 20 s via a Terminal .command): fresh broker start and warm broker both clean (no mid-note holes, no 512 rhythm) = NOT reproduced; rc5 + Live 12 (48 kHz, block 128) after a fresh broker start opened by Control Center Nerd mode (broker log 17:20:30, flash read 17:20:57) = the reporter's path: drops 0, filled 0, marker found, user heard no crackle = NOT reproduced. Reply POSTED (-7417414521, rc5 + 4 questions). Waits on sbostock76.
- Audit 2026-11-29 (whole repo) DONE: 29 fixed, 3 skipped with reason, findings/audit-2026-11-29.md (skin items 2/13/14/27
  on skin-modern). Linux ctest green. MSI rollback (19) RUN 2026-12-02 (E611); 10/15/20 RUN 2026-12-02 in the VM (E612); macOS scripts (9, 11, 12, 29) not run: need the user on the Mac.
- Side project (user 2026-11-27): the Modern skin on branch `skin-modern` (pushed); state in findings/skin-modern.md there.
- **Settings in one file (user 2026-12-01, round-0.8.46):** `<plug-in folder>/settings`, one key=value line each
  (native/src/cc/settings.{h,cpp}); the old flag and state files are taken in at the first read and removed;
  mac-usb-audio.on, diag.on, update.txt stay files. Linux ctest green (gui tests with the TI2). NOT run: Windows,
  macOS, the Control Center by hand. Merging skin-modern: skin_modern() must read setting("skin-modern").

0. **rc9 waits (2026-11-25): superseded** (#48 closed 12-02, #51 and #37 asked for 0.8.46-rc2 / 0.8.45, see the 2026-12-02 line above). Still open: the broker reset (D) on macOS, a Virus that really stops answering.
0b. **Code review fixes (2026-11-25) done:** 69 review items, 62 fixed, 7 skipped with reason (work/review-todo-
   2026-11-25.md); commits f609a75, beb1df0 (E593), 92af40a, debc889, 0654c5e; vtitests 963 + brokertests 4 + vlatests 3
   pass on Linux. Windows pipe B4-B6/D17 RUN 2026-12-02 in the win11 VM with nativehost normal + elevated (E611; not with a
   real DAW, not a foreign pipe owner); ASIO stop-from-callback (D3); macOS broker/keyport (B8). Left:
   directmon.h `which` param (needs plug-in caller), plug-in still waits 3 s on Broker::audio (late replies now dropped),
   store_patch refusing an unsynced RAM bank ("Not saved") is kept, decided by the user 2026-11-26.
0c. **0.8.44 (2026-11-26): research fix run T1-T23 + clean sync, all tested, MERGED main fd5c1eb, tag v0.8.44.**
   Details: findings/log/2026-11.md "Round 0.8.44 tests and release". Release CI 45894541189: native-windows unit test
   failed once (bank file save race, Windows), rerun passed: RELEASED 2026-11-26 21:09 UTC, Latest, 8 assets. Fix c133b9c
   on round-0.8.45 (not in 0.8.44). Site rebuilt (site.yml 45956400000, live: 0.8.44, 1081 tests). Release installed:
   Linux (install.sh), win11 VM (setup /quiet exit 0, VST3 28eebf43, VM shut down). Mac asleep: push
   work/rel-0.8.44/mx/TI-Revive-0.8.44-release to ~/Downloads when awake, user double-clicks the install command. #37 rc9 analysed (E605): kept rest stacks
   across Plays without a pre-shift; NOT fixed (user 2026-11-27): a start right on the notes is Access' own limit,
   README + site now advise a pre-roll of a bar or two. Answered 2026-11-27 (issuecomment-7215812242). User: keep #37 OPEN. 2026-11-27 13:22 packman83 agreed
   (pre-roll) and reported knob automation in Logic coarse + Logic lagging (E607: editor partial repaints 25-35 ms on his
   Mac, up to 7.3 s per 10 s on the main thread); no reply posted yet. DECIDED (user 2026-11-27): no quick fix;
   editor render pipeline rework in 0.8.45 (1 profile on the Mac, 2 frame pacing, 3 one redraw path, 4 CI render budget).
   Mac measured (E608): M3 repaints 0.3-1.6 ms. BUT the user reproduced the coarse lane on our Mac (15:23, screenshot
   work/ui-perf/mac/shot2.png: [1] Filter1 Cutoff blocky, [3] smooth) with cheap draws -> drawing is NOT the cause there;
   E609: Logic lag reproduced (AU host 180 % CPU, Apple AU bridge parameter traffic); Logic only: unchanged pitch bend,
   RPN, pan, volume sent again and again; Live clean as VST3 AND as AU. After a Logic restart NOT reproduced (heavy Latch
   on 4 parts, the old heavy project): the lockup was likely an after-effect of our `sample` runs. Back to E607 for
   packman83 (slow repaints on his old Mac): framepace WIRED (viruseditor mark/flush_dirty, 16 ms frame timer), log
   line + longest repaint + held back; Linux: 4 pages identical partial vs full (nativehost, real TI2). v0.8.45-rc1 PRE-RELEASED
   (tag on 1362ced, CI 46022038430 all 11 jobs green incl. native-windows = c133b9c's test; 8 assets); #37 reply posted
   (-7221820890, libusb package). Waits: packman83 (Latch test + log). Installed on Linux 2026-11-27 (install.sh, VST3 eebfee77,
   broker bf7f7e04 = package); user: looks fine in REAPER. Not installed: win11 VM, Mac (Virus on Linux now). Rule: no `sample` on a playing DAW (E609). framepace.h
   (pacer + dirty rects, tests) committed, not wired in. Mac: 0.8.44 release installed 2026-11-27, Virus on the Mac.
1. **Quiet issues:** #47 + #45 closed 2026-11-26, #42 2026-11-27, #48 + #53 2026-12-02, #60 2026-12-03 (user decided, 6 d 18 h after our log request; E606 Mac audio fallback by model UID 133E:0815 is in since round-0.8.45). #51 closed 2026-12-03 as fixed (0.8.45). Open: 40 37 32. Idea from #51: first read of the 24 user ROM banks took 3341 s (~2 min 15 s per bank, once; then 3.6 s): check whether it can be faster.
2. **#37 after A+B (code in since rc8, E589), decided as a known limit (E605):** parked, only if users report it with a pre-roll: a burst without a Play window (setActive alone, Play again
   without stop, buffer switch, Logic live/not-live switch) waits 0.5 s (design C: ungate the pre-shift, needs a
   per-block trace first); our own 6 ms process() stall at block 64 during the bank sync. Not heard in Logic yet.
3. Release text (build.yml + infopage.h): written for marker, pre-shift, first Play, #51, library saves, xrun crossfade,
   Logic nudge, E581, keep-rest, #51 handover, E591/E592 (rc9); add anything later before the final tag. Local build shows a stale hash in its version line
   (cmake configure-time; cosmetic).
4. Website: rebuild (FAQ 'Every note sounds twice' is in build.py + README since 694a51e) after tirevive-site-check;
   fix the Mac install gaps (Open Anyway for pkg AND .command, restart after parking drivers, Access .pkg); check on
   our Mac with a Safari download first.
   Wish (#39, timemachine70 2026-11-20, answered issuecomment-7039532288): resize the plug-in window by dragging
   (today only right-click > Size 100-200 %, viruseditor.h canResize false); a later round.
7. Open from round 0.8.42: the 53 ms stall on the sim's Virus 2 (sim wants a rerun with VTISIM_WARMUP=1); two real
   Viruses, and two on Windows/macOS, untested (Mac Core Audio pick by USB serial unverified); Live on macOS may host
   waiting instances in another process ("another program's plug-in" lines, not checked); W2's largest ASIO buffer not
   in the log; Windows MIDI ports wait for Windows' own MIDI Services API: NOT in Windows yet (2026-12-05: win11 VM 26300.9974 26H2 has midisrv but no System32 Windows.Devices.Midi2.dll, no pending update; microsoft/MIDI In-box Preview 15 of 12-04 "locks the API for shipping", no date/KB; its Tools installer puts the DLL only next to its apps, snapshot pre-midi-preview15 = before that install). #50 follow-up: fix
   core_audio_pick from the next log (E563: second start fails; AudioDeviceStart on two Virus devices in one process).
