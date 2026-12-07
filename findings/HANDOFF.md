# HANDOFF - current state

_The current state only, rewritten on every update (not appended): round, machines, who waits on whom, open tasks,
NEXT. At most 150 lines; the Stop hook (`.claude/hooks/handoff-check.sh`) refuses a longer file. What happened and
how goes into the dated log [`log/2026-12.md`](log/2026-12.md) (newest first); older logs are in [`log/`](log/).
Device/protocol knowledge goes into [`evidence.md`](evidence.md). Update this file in the same commit as the work._

Last update: 2026-12-07: #37 header: 4 SDK agents found nothing clearly wrong; leads: CustomUnit (wrapper) vs Generic (original E621/JUCE/iPlug2), ValuesHaveStrings w/o text asks, CC->param gestures from render thread. rc11 gets probe info counter (a4ab30e9) + unit Generic, no units text (d52082a5, user OK; AU not compiled yet, check in CI + Logic 11 on our Mac). Reply posted. #65 outputs work all 3 OS; release text committed (e64c6b4b); #65 reply drafted, user: post when rc11 is out. rc11 OUT (85f24629, CI 47767933124 green, 10 jobs, AU compiled, 8 assets). #65 reply posted (issuecomment-7474643709). Installed: Linux, win11 VM (exit 0, VM off). Mac: SSH timed out, pkg c91b4730 files ready in scratch rc11-mac (push when the Mac is awake). WAITING on packman (#37) rc11 log (rc11 link posted issuecomment-7474930439) (user 2026-12-07: 'We wait now for his response'; CC question not asked, maybe later); check rc11 in Logic 11 on our Mac (no Part 01/, every value, Latch/Touch). Before: 2026-12-07: #37 080f6763 log: hi-res OK, slip x3 -> faster retries (E624), header research. Before: 2026-12-06 22:00: user decisions: (1) #37 CI test build 47701657473 GREEN (all jobs), reply posted -7465071534; (2) no rc11 until #65 outputs are in; (3) #65 output ports on all 3 OS: forward everything, block only the firmware-update/bootloader path (+ existing ctrlguard.h rules: Original Patch, F4). REA DONE (E620 (3): original Mac driver sends host MIDI unfiltered to EP 0x05, cable = port; Windows driver not analysed); waiting:, sim session virus-ti-sim-61 asked which SysEx reaches flash/bootloader. Design in design-midi-ports.md (output ports); sim S151 = E622 (no MIDI path to flash/bootloader; O8 on the model asked); core src/broker/portout.h DONE (parser + packer, F4/F5 dropped, rate bucket 3125 B/s; 8 tests, vtitests 1171 green). Linux wiring DONE in code (ports WRITE caps, reader thread -> seqevent decode -> portout -> rate -> vti_port_write in vtibroker_posix.c: vti_write_blocked + tx_lock -> EP 0x05; vtitests 1173 green, broker make Linux + Windows OK); own TI2 (E623): port note plays with the link off (heard), not while the plug-in is linked (like DIN In, E517); rc10 broker restored. NEXT: macOS (MIDIDestinationCreate + keyporthelper path), Windows helper back-channel. Before: 2026-12-06 21:30 (Linux): issue check with the user: #69 NEW (Logic 11.2.2, macOS 26.6.2, TI Desktop, 0.8.45: first sync ~1 h, "Starting up" crawls with Logic on a USB interface) asked interface/rate/buffer/hub + logs (-7464827084); #65 Funkmastabuzz: ports inputs only -> E620: the original offers both ports as In AND Out (vtimidi.inf, Mac driver 0x3b70), user: then we do outputs; #37 rc9 log: Snow passes auval; automation skips 2/7/12/16 = Logic 1 % steps rounded onto 0-127 (likely), AU probe: Logic reads back once per set + gets our notice; FIX built in source (E621: original AU sets IsHighResolution, 0x6c20; tirevive_au.mm adds it; macOS only, not compiled: CI on the next tag, then Logic test). Before: 2026-12-06 20:00: #68 new (DerWhistler, TI Keyboard, Win11, 0.8.45: no sound, MIDI hangs): log (work/issue68) = Virus USB side stuck, error 31 on every transfer after a device loss at 18:32 (as E179/E504), WinUSB binding intact; reply -7462728169 posted (power cycle, full vtibroker.log + usbinfo if again), waits on reporter. Idea for us: the broker logs every failed write while the device is gone (348x error 433), which pushed the start of the failure out of the 1000-line log tail - log once per outage. Before: 2026-12-06 19:45 (Windows bare metal): bootstrap done; #65 MIDI-in test: knob test impossible on a Desktop (knobs on EP 0x86 c2, E619), pipe test with scripts/tirevive-portfeed.ps1 PASS (helper -> Windows MIDI -> Live/Monitor); #65 comment POSTED (-7462635690, asks keyed-Virus testers). Before: 2026-12-06 evening: issue check with the user: #67 (Polar, Cubase 15, Win11, all pass) answered -7462016993 + closed; #65 user bare-metal rc10 test: no hang (E617 fix holds on real hardware, Live + TI2), ports seen from the 2nd Live start, 0 MIDI messages (MIDI-in test by the user NEXT, then post #65 draft); #64 reply (no sudo = rules unchanged; close at 0.8.46) posted -7462062132. Before: 2026-12-06 afternoon: v0.8.46-rc10 OUT (tag on 9d3aba29, CI 47645404206 green, 8 assets); posted #64 -7456923066, #66 -7456923257, #65 -7456923460; installed on Linux (install.sh, broker f86ad298, free-midi-in unit starts without failing) and win11 VM (old 0.8.46 removed, MSI /quiet exit 0, VST3 7ae2d592, VM off); Mac not reachable over SSH (not pushed). Before: 2026-12-06 noon: issue round (log): #65 hang on our Windows (E617) -> helper keeps the ports until sign-out (VM test PASS with 4a10eff1 after a PIPE_BUSY fix, CI 47644486808; Live + Virus not yet), warning corrected in #65 body + issuecomment-7456489938; #64 auto exit 0 without a Virus; #66 CC HiDPI fixed (E618, cchidpi). Before: 2026-12-06 morning: v0.8.46-rc9 OUT (ecdc1b8a, CI 47617572258 green, 10 jobs, 8 assets, Linux tarball has rule 71 + unit + -free-midi-in-auto; the AU probe fix compiled there), replies posted #64 -7453021767, #37 -7453021958; after rc9: install.sh no longer turns a switched-off free-midi-in on again when the rule exists (rc9 still does). Before: #37 rc6 log read (E616: auval VTIr passes, AU probe never delivered, fixed); #64 option free-midi-in built (broker close keeps the Virus from snd-usb-audio, user unit + optional udev rule on interface 4, install.sh asks before the sudo), own TI2: session end, re-add trigger and the way back OK (E615); reporter confirmed rc7 command on TI1; not in an RC yet, reply to #64 not posted. Before: 2026-12-05 evening: #64 cause found (E614, Linux kernel links the Virus), -free-midi-in in rc7 (own TI2: command + recovery OK), reply posted; #65 opened, option midi-preview (Microsoft's preview API, VM: ports appear, teardown hangs without the #1047 fix) in rc8, test steps posted; win11 VM: Tools Preview 15 installed (snapshot pre-midi-preview15 = before), off. Latest pre-release v0.8.46-rc8 (bc209bb5). Before: 2026-12-04: gui_duplicate_editors skips without a Virus (cause: none reachable). Before: rc5 on our Mac: Logic 11 notify works (value texts asked during automation), Live #63 path clean. Before: v0.8.46-rc5 out (dc21d940, CI 47370247575 green; user go 'new RC for the Linux user', Logic 11 test of the notify fix still open), #62 reply with rc5 posted. Before: #62 cause found + tile fix (gui_hidpi_tiles), #63 new (Mac audio holes, analysed). Before: #37 probe says notify needed, #61 + #62 new (replies posted, notify fix in CI). Before: #37 'unit on' files read, Control Center Quit crash fixed. Before: v0.8.46-rc4 out, #37 asked for the probe log. Before: E613 + value text probe for #37 (Logic 10.6.3). Before: 2026-12-04: #37 rc3 answered (auval crashes at close on Catalina, crash report asked), Mac pkg name with the version. Before: 2026-12-03: #51 FIXED by 0.8.45 (edy013: Virus answers in the second session, RAM D 128/128, drops 0), reply -7385489780, closed with the user. Before: 2026-12-03: #37 validation failure not reproduced on our Mac (auval passes); panel-value fix not built on macOS yet. Before: 2026-12-02: audit 10/15/20 run in the win11 VM (E612). Before: 2026-11-28: 0.8.45 released (merge 871438d9, tag v0.8.45, user go after the round checklist 10/10); next round on round-0.8.46. Details of the code review (66/67), the audit (20/20) and the test round in log/2026-11.md (2026-11-28 entries).

## Where things stand

- **0.8.45** tagged 2026-11-28 on the merge 871438d9 (release CI 46140888754 all green, Latest,
  8 assets; site rebuilt by hand, site.yml 46141515479, live page shows 0.8.45). rc3 (f63a7dd8) was tested: Linux hil.sh x3 + L1-L3 LC4, win11 hil-win + W1 W2 WC4,
  Mac hil-mac + M1 M2 MC4, all pass (MC5 sleep dropped by the user). Round 0.8.46 on branch round-0.8.46 (from main, VERSION 0.8.46).
- Open from 0.8.45: (1) win11 VM hil-win H1 once with the first 3 notes nearly silent after the cold start right after
  the VM boot (sent on time; not on Linux/Mac, not repeated): rerun hil-win after a fresh VM boot. (2) ASIO buffer
  cannot be set in Ableton Live (Live uses the driver panel; ours is text only): a buffer choice in controlPanel.
- Our TI2 Desktop: 2026-12-06 evening on this PC booted into Windows (bare metal, rc10 MSI, #65 test E619); before on Linux (back from the win11 VM 2026-12-02 after E612, broker socket active, lsusb sees it; units on %t = /run/user since rc3); it was on the Mac 16:40-~18:00 for the #41 Logic test and was FROZEN on arrival there (power cycle; cause open). User flashed ROM Z on it in early November (E500). From a VM: VM=win11 scripts/vm.sh detach, then systemctl --user start tirevive-broker.socket.
- E591 fixes A-E DONE (E592, user 2026-11-24 'implement all'): efcbd2e (A-C), df67e27 (D broker), E commit (re-send cables once, then display warning). 946 tests; TI2 hil.sh ALL PASS + --idle-first clean with the new plug-in AND new broker (installed in ~/.local/lib/tirevive, backup vtibroker.bak-rc8). Not run: a Virus that really stops answering, D on macOS. rc9 (user 2026-11-25 go): release text + What's New for E591/E592 added, tag v0.8.44-rc9; CI 45626198935 green (11 jobs, pre-release 8 assets); posted #51 -7166973072, #48 -7166973580, #37 -7166974106 (2026-11-25). Linux: rc9 by install.sh (plug-in 11c8f137, broker 756b6fe9). win11: MSI /quiet exit 0 (VST3 fd22e21a), VM shut down. Mac: pkg 95e67abe + INSTALL-COMMAND.txt + "Install test build.command" in ~/Downloads/TI-Revive-0.8.44-rc9, user installs. Waits: edy013 (#51 RAM D fill), encoderaudio (#48 rc9; hub must stay, answered 11-25 why reopening helps + hub-port tip; open: check whether a session reopen also restarts the broker MIDI IN read), packman83 (#37 rc9 Logic).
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
- **Windows bare metal (2026-12-06):** bootstrap from the zip DONE (round-0.8.46, derpsn, work/, settings.local.json, memory, git hooks; Python 3.13 on the user PATH + python3.exe hard link; the Linux checkout has none of the Windows-side commits until it pulls). rc10 installed, Live 12, Microsoft's preview MIDI Tools, option midi-preview ON; the ports helper keeps the ports until sign-out. #65 here: hang fix holds, ports pass test messages (scripts/tirevive-portfeed.ps1, only with no broker running), knobs never reach the ports in a plug-in session (E619). NEXT: wait for keyed-Virus testers on #65; small leftover: src/broker/vticore.h VTI_EP_MI03_IN comment still says 'hardware CCs' (true only outside a session, fix with the next broker change).

## Open issues (checked with the user 2026-12-05; check GitHub only together with the user)

| Issue | Topic | Waits on | Last from us |
|---|---|---|---|
| #64 | Linux (Ubuntu, TI1, #62 reporter): MIDI In silent while the PC is on. CAUSE (E614): snd-usb-audio links at every probe. Reporter 12-05: rc7 `-free-midi-in` WORKS (E615). Option free-midi-in built 2026-12-06 (E615, own TI2 OK; real cable plug + cold boot not tried) Reporter 12-06: rc9 all three checks WORK; install showed a failed unit with the Virus off -> fixed after rc9 (auto exit 0) | reporter: rc10 install without the error (Virus off) | 2026-12-06 |
| #63 | macOS 15.8.3, Live 12, rc4: audio holes on the first start, fine after a Live restart; not reproduced on our Mac with rc5 | reporter: 4 questions (audio device, re-add, CC, 0.8.45) | 2026-12-04 |
| #61 | Windows 11, Cubase 16, RME FF400: recording shifted exactly one bar, arp sync off | reporter: 4 questions + logs (no rush) | 2026-12-05 |
| #37 | Catalina libusb pkg, Logic 10.6.3. CI test build 080f6763 (2026-12-07): IsHighResolution E621 CONFIRMED (every value reachable); header still frozen (Logic sets 135/s, reads back, gets our notice 50/s, never asks text); start distortion = byte slip x3 (E624), faster slip retries built (1 s for the first 3; not run on a Mac). Research 2026-12-07 (4 agents): sender listener only skips the wrapper's own listener (comment fixed 028cb95e), Logic still notified; no other AU wrapper echoes host-set values; Logic 10.7 release notes fix track header automation display -> likely Logic 10.6.3. If other AUs also freeze: consider dropping the echo (Latch/Touch risk). Asked: another AU's header in his Logic (-7472762570) | reporter: other AU test | 2026-12-07 |
| #65 | ours (user 2026-12-05): Windows MIDI ports tracking; option midi-preview (Control Center Options, off) lets the helper load Microsoft's preview Tools copy of the API (midi2source.h, settingsline.h); MSI installs the helper on 25H2+ without the System32 check. CI 47558305485 green; VM: ports created with the option (2 WinMM inputs), but on this Windows (no #1047 fix yet) the teardown hangs, a port stays, the next start hangs until a reboot (design-midi-ports.md) DECIDED (user 2026-12-05): ships with a warning (option hint, README/site, #65 body updated); TAGGED v0.8.46-rc8 on bc209bb5, CI 47562036720 GREEN (10 jobs; MSI condition checked: build >= 26200 AND NOT legacy, no System32 check); test comment POSTED (issuecomment-7444456932) 12-06 our test: DAW hang after the close (E617) -> helper keeps the ports per Windows session; VM test PASS (E617, 4a10eff1) | NEXT us: output ports (E620, user decided 12-06; check what the original forwards, rule 2 for host SysEx); testers with keys | 2026-12-06 |
| #69 | NEW 12-06: macOS 26.6.2, Logic 11.2.2, TI Desktop, 0.8.45: first RAM sync ~1 h; with Logic output on a USB interface "Starting up" crawls (4 bars in 30 min), fine on Mac output | reporter: interface, rate/buffer, hub, logs (-7464827084) | 2026-12-06 |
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
- **WINDOWS BARE METAL, NEXT (user 2026-12-07: boots this PC into Windows to test the #65 MIDI outputs; Claude Code
  on Windows: do this with the user).** Rule 2: notes only, at cable speed; no SysEx, nothing stored. Steps:
  1. Virus USB moved from the Mac to this PC, Virus on. Settings > Apps > TI Revive > Uninstall (rc10, same version),
     install TI-Revive-0.8.46.msi of v0.8.46-rc11 (releases page), then RESTART Windows (ports stay until sign-out;
     after it the new helper is started fresh by the new broker = the untested "first broker" path). Control Center >
     Options: midi-preview still on.
  2. Live 12 WITHOUT the TI Revive plug-in in the set (E623: the Virus ignores the ports while the plug-in is linked):
     Preferences > Link/Tempo/MIDI must list outputs "TI Revive Synth" and "TI Revive MIDI".
  3. Observer so the broker opens the Virus: "C:\Program Files\TI Revive\tirevive-cc.exe" watch --seconds 120. Live MIDI
     track, MIDI To "TI Revive Synth" ch 1, play notes: the Virus must play them (part 1 sound).
  4. Optional: "TI Revive MIDI" out only if something hangs on the Virus' MIDI Out socket (never tested).
  5. Broker log C:\Windows\Temp\vtibroker.log (else %TEMP%): look for '"TI Revive Synth": first message from a program
     to the Virus' and at exit '... N from programs to the Virus'. Write pass/fail per step + log lines as evidence
     E627 (E625 = VM, E626 = Mac), copy the log to work/ (git-ignored), commit + push round-0.8.46, update HANDOFF.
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
   Logic nudge, E581, keep-rest, #51 handover, E591/E592 (rc9); add anything later before the final tag. 0.8.46 RCs still
   carry the 0.8.45 text: the 0.8.46 text must name #64 free-midi-in (+ auto exit 0), #65 preview ports kept until
   sign-out, #66 CC HiDPI, besides the earlier 0.8.46 items in log/2026-12.md. Local build shows a stale hash in its version line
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
