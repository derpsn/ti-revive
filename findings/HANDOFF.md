# HANDOFF - current state

_The current state only, rewritten on every update (not appended): round, machines, who waits on whom, open tasks,
NEXT. At most 150 lines; the Stop hook (`.claude/hooks/handoff-check.sh`) refuses a longer file. What happened and
how goes into the dated log [`log/2026-12.md`](log/2026-12.md) (newest first); older logs are in [`log/`](log/).
Device/protocol knowledge goes into [`evidence.md`](evidence.md). Update this file in the same commit as the work._

Last update: 2026-12-07 (Linux): #70 controller v1 built + TI2 listening test OK (E632; param names OK by the maintainer); B/C off performance CCs (B 101 -> CC 2 exception, selects not sent), PDF chart in the ? menu done; site text at the next rebuild.

## Where things stand

- **0.8.45** tagged 2026-11-28 on the merge 871438d9 (release CI 46140888754 all green, Latest,
  8 assets; site rebuilt by hand, site.yml 46141515479, live page shows 0.8.45). rc3 (f63a7dd8) was tested: Linux hil.sh x3 + L1-L3 LC4, win11 hil-win + W1 W2 WC4,
  Mac hil-mac + M1 M2 MC4, all pass (MC5 sleep dropped by the user). Round 0.8.46 on branch round-0.8.46 (from main, VERSION 0.8.46).
- Open from 0.8.45: (1) win11 VM hil-win H1 once with the first 3 notes nearly silent after the cold start right after
  the VM boot (sent on time; not on Linux/Mac, not repeated): rerun hil-win after a fresh VM boot. (2) ASIO buffer
  cannot be set in Ableton Live (Live uses the driver panel; ours is text only): a buffer choice in controlPanel.
- Our TI2 Desktop: 2026-12-07 on this PC booted into Windows (bare metal, rc11 MSI installed, E627; Linux side has rc11 from install.sh, pull first: Windows-side commits 56e51232 + 3845c904); before on Linux (back from the win11 VM 2026-12-02 after E612, broker socket active, lsusb sees it; units on %t = /run/user since rc3); it was on the Mac 16:40-~18:00 for the #41 Logic test and was FROZEN on arrival there (power cycle; cause open). User flashed ROM Z on it in early November (E500). From a VM: VM=win11 scripts/vm.sh detach, then systemctl --user start tirevive-broker.socket.
- E591 fixes A-E DONE (E592, user 2026-11-24 'implement all'): efcbd2e (A-C), df67e27 (D broker), E commit (re-send cables once, then display warning). 946 tests; TI2 hil.sh ALL PASS + --idle-first clean with the new plug-in AND new broker (installed in ~/.local/lib/tirevive, backup vtibroker.bak-rc8). Not run: a Virus that really stops answering, D on macOS. rc9 (user 2026-11-25 go): release text + What's New for E591/E592 added, tag v0.8.44-rc9; CI 45626198935 green (11 jobs, pre-release 8 assets); posted #51 -7166973072, #48 -7166973580, #37 -7166974106 (2026-11-25). Linux: rc9 by install.sh (plug-in 11c8f137, broker 756b6fe9). win11: MSI /quiet exit 0 (VST3 fd22e21a), VM shut down. Mac: pkg 95e67abe + INSTALL-COMMAND.txt + "Install test build.command" in ~/Downloads/TI-Revive-0.8.44-rc9, user installs. Waits: edy013 (#51 RAM D fill), encoderaudio (#48 rc9; hub must stay, answered 11-25 why reopening helps + hub-port tip; open: check whether a session reopen also restarts the broker MIDI IN read), packman83 (#37 rc9 Logic).
- Linux: ~/.vst3 = dev build 10e55b71 (9a87ec5: rc8 + E592 fixes; broker c5441638 installed), for the user's REAPER test 2026-11-24; REAPER 7.86 portable, 7.83 backup in ~/.local/opt/dl/reaper/backup-7.83-20261124); rc7 code 52fa05f5 in work/plugin-backup-rc7-52fa05f5; 40329e7a in work/plugin-backup-rc6b-40329e7a, rc6 code in work/plugin-backup-rc6-85bf0974. Backups: work/plugin-backup-ce68817b (rc3 code),
  work/rc2-plugin-backup, My Patches.mid in work/lib-test. ALSA test: Sound Core3D off in PipeWire with
  pactl set-card-profile alsa_card.pci-0000_07_00.0 off, back with output:analog-stereo+input:iec958-stereo.
- win11 VM: 0.8.46-rc12 setup.exe installed 12-07; review 4+5 PASS, 12: taskkill /F of the helper wedges midisrv until reboot (E633); user: don't kill it -> TIRevive.wxs fixed, edited-MSI test OK (helper kept, service fine), real setup.exe path needs the next rc; VM shut down (use Stop-Computer: virsh shutdown is ignored). Audit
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
| #65 | ours (user 2026-12-05): Windows MIDI ports tracking; option midi-preview (Control Center Options, off) lets the helper load Microsoft's preview Tools copy of the API (midi2source.h, settingsline.h); MSI installs the helper on 25H2+ without the System32 check. CI 47558305485 green; VM: ports created with the option (2 WinMM inputs), but on this Windows (no #1047 fix yet) the teardown hangs, a port stays, the next start hangs until a reboot (design-midi-ports.md) DECIDED (user 2026-12-05): ships with a warning (option hint, README/site, #65 body updated); TAGGED v0.8.46-rc8 on bc209bb5, CI 47562036720 GREEN (10 jobs; MSI condition checked: build >= 26200 AND NOT legacy, no System32 check); test comment POSTED (issuecomment-7444456932) 12-06 our test: DAW hang after the close (E617) -> helper keeps the ports per Windows session; VM test PASS (E617, 4a10eff1) rc11 outputs PASS on all 3 OS (E623, E625-E627) | Funkmastabuzz: rc11 outputs; testers with keys | 2026-12-07 |
| #69 | macOS 26.6.2, Logic 11.2.2, TI Desktop, 0.8.45, UCA202 48k/1024, USB-C dongle: start crawls | log 12-07: old Access driver installed (E134): broker "not found or no access" 52 min, then audio "start failed (35)" 80 min, then ready in 1 s; also USB drops earlier days. Reply posted 12-07 (Set up Access ... .command), waits for reporter |
| #68/#71 | #68 (Win, TI KB, Access+AURA installed): USB side stuck 12-06, power cycle advised; reporter asks where the files are -> reply2 drafted. #71 (jwalkermed): update notice/auto-update, rc option -> reply1 drafted (opt-in check exists; rc option + changelog possible; no auto-install) | both posted 12-07; #71 rc option + New in built for rc12; wait for reporters |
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
- **#65 PORTS WITHOUT THE PLUG-IN (user 2026-12-07: option 3; default no sign-in process, port helper at sign-in only
  as option "midi-signin"; rename to tirevive-broker for what users see).** DONE in code on round-0.8.46: 00ac6834
  rename; f4a48ff4 port messages keep the broker (idleexit.h); e3df949b Windows helper holds notes (portwait.h) and
  starts the broker; d12d1b8b option midi-signin (Windows: HKLM Run "tirevive-midiports.exe -signin"); 93d859c2 Linux +
  macOS: `tirevive-broker -ports-signin` (porthelper.h; Linux user unit tirevive-midi-ports.service, macOS LaunchAgent
  io.github.derpsn.tirevive.midiports), broker uses its ports via tirevive-ports-<uid>.sock. Tested: vtitests, ctest
  12/12, scripts/porthelper-test.py 9/9 (Linux, fake broker, no Virus). Linux on the own TI2 PASS by the logs
  (2026-12-07 13:23-13:27, user go; log): default mode broker stays while notes come, exits 30 s after; option on:
  helper ports, note starts broker via systemd, held note handed on, exit + restart; all notes HEARD (user). a408bd13 (link-mode message log) installed, not run on the Virus. This PC: new broker installed in
  ~/.local/lib/tirevive (rc11 kept as vtibroker.bak-0.8.46-rc11), option off, helper stopped. NOT built: midiports,
  MSI, macOS. Windows VM PASS by the logs (E628, CI 47820453322 green incl. the helper + macOS builds; steps 2-4:
  notes keep the broker, a note starts it, midi-signin from sign-in); asked the user whether they heard them. VM off,
  macOS PASS too, all notes heard on all three (E628; Mac sign-in via kickstart only).
- **START HERE (2026-12-08):** rc13 tag v0.8.46-rc13 on 84f33216 (MSI no longer kills the MIDI helper, finding 12/E633). CI did not start: 47899993924 (tag push) + 47900471135 (dispatch on the tag) = startup_failure during GitHub's incident 'Disruption with GitHub Actions' (19:29 UTC 12-07); tag re-pushed once. Next: if githubstatus is clear, `gh workflow run build.yml --ref v0.8.46-rc13 -f version=0.8.46` (or re-push the tag), watch to green; then the user tests on Windows BARE METAL: plug-in once (helper runs), rc13 setup.exe over rc12, ports keep working without restart, no 30 s+ hang beyond Restart Manager's try; then Mac build/test (findings 10, 14, 16, 23, INSTALL-COMMAND). #70 + #71 done in rc12 (reply posted 12-07, wait for reporter); details of 12-07 evening in log/2026-12.md. Review: 22/23 done + tested where possible; 4, 5 VM PASS (E633).
- **#65 outputs DONE on all 3 OS** (E623, E625, E626, E627 bare-metal Live). Open: "TI Revive MIDI" out (DIN device), keyed testers.
- **#61 (m67bauer-collab, test report):** TI2, Cubase 16 Pro, Win11, RME Fireface 400 (hears the Virus through the RME inputs, buffer 256): 'sync and timing bad' vs the original = the RECORDING lands 1 bar shifted, the Virus' own arp only sometimes in sync (2026-12-05). Too large for latency; guess (untested): song position/count-in, or the original's host table E364 (0x1801c5f20: per DAW/version flags TimeInfo/Event latency compensation; shifts F2/clock by 3072 frames where the DAW does not, Cubase >= 4500 listed) that TI Revive does not copy (transport.h same for every DAW); 3072 frames = ~70 ms, so it could explain the arp, not a whole bar. Next after his answer: REA the Cubase row + the unnamed flag. Asked 2026-12-05 (issuecomment-7435448916): what is recorded, always 1 bar / other tempos / arp+synced FX off, count-in, drift or fixed, logs. Waits: reporter.
- **#63 (new, sbostock76):** TI2 Desktop, M4 Pro, macOS 15.8.3, Live 12.4.16, rc4: defects on the first plug-in open after Live start, clean after a restart (like #53). work/issue63: plug-in stats identical bad/good (drops 0, filled 0, margin 256); bad.wav has exact-zero holes of 23-66 frames every 485/529/529 frames for 0.71 s, then 512-periodic defects (good.wav none) = the data Core Audio hands our IOProc. Bad session followed a fresh broker start (Control Center Nerd mode opened the device, flash read). Our Mac (macOS 27.2.1, TI2, installed 0.8.46 test 42906e7c, nativehost --notes 20 s via a Terminal .command): fresh broker start and warm broker both clean (no mid-note holes, no 512 rhythm) = NOT reproduced; rc5 + Live 12 (48 kHz, block 128) after a fresh broker start opened by Control Center Nerd mode (broker log 17:20:30, flash read 17:20:57) = the reporter's path: drops 0, filled 0, marker found, user heard no crackle = NOT reproduced. Reply POSTED (-7417414521, rc5 + 4 questions). Waits on sbostock76.
- Side project (user 2026-11-27): the Modern skin on branch `skin-modern` (pushed); state in findings/skin-modern.md there.
- **Settings in one file (user 2026-12-01, round-0.8.46):** `<plug-in folder>/settings`, one key=value line each
  (native/src/cc/settings.{h,cpp}); the old flag and state files are taken in at the first read and removed;
  mac-usb-audio.on etc. stay files; Linux ctest green. Merging skin-modern: read setting("skin-modern").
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
