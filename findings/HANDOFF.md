# HANDOFF - current state

_The current state only, rewritten on every update (not appended): round, machines, who waits on whom, open tasks,
NEXT. At most 150 lines; the Stop hook (`.claude/hooks/handoff-check.sh`) refuses a longer file. What happened and
how goes into the dated log [`log/2026-12.md`](log/2026-12.md) (newest first); older logs are in [`log/`](log/).
Device/protocol knowledge goes into [`evidence.md`](evidence.md). Update this file in the same commit as the work._

Last update: 2026-12-08 (Linux): rc16 out and installed (Linux, win11 VM, Mac); Mac Logic 12.4 OK (clumps, names, editor reopen fast); #37 rc16 reply posted; CI speed backlog (item 6). NEXT: Windows bare-metal tests of rc16 (START HERE below).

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
- **rc15 (2026-12-08):** tag v0.8.46-rc15 on ee2c1ccb = rc14 + editor pictures per instance/no Lanczos (E638) + AU: no echo, empty unitName, clumps 'Part NN' + ClumpName (E639; first macOS compile here). CI 48047002119 ALL GREEN after rerun of mac-ventura (upload ENOTFOUND), pre-release 8 assets. INSTALLED: Linux (install.sh, hash ee2c1ccb), win11 VM setup.exe /quiet exit 0 (VST3 11:14Z), VM off. Mac: pkg 47bc9182 in ~/Downloads/TI-Revive-0.8.46-rc15-mac with the install command. Mac Logic 12.4 (user): clumps 'Part 01..16' OK, names '[1] x' whole in menu/lanes, automation plays editor open+closed; header shortens to '[] Filter2 Off...' (Logic). Fix after rc15: Aftertouch/Pitchbend per channel into their part's clump (were 32 bare entries). rc16 tagged on fb8ec2d5 (= rc15 + that clump fix), CI 48053220650 10/10 green, 8 assets; INSTALLED Linux (fb8ec2d5), win11 VM (exit 0, VST3 11:52Z, VM off), Mac pkg 3410e5e1 in ~/Downloads/TI-Revive-0.8.46-rc16-mac; Mac Logic 12.4 (user, 13:00): '1 TI Revive' = only Part 01..16, no bare Aftertouch/Pitchbend, names whole - OK; editor reopens fast (user) - OK. #37 rc16 reply POSTED (-7516326059): asks slot-switch lag + original AU header in 10.6.3; waits on packman83. NEXT: Logic look at the clumps, editor reopen speed on the Mac; #37 reply (with the user).
- **rc14 (2026-12-08):** tag v0.8.46-rc14 = rc13 + #70 fix (E634, TI2 listening test PASS) + #63 macOS settle_clock (E635, first compile in this CI). Release text updated. CI 48003715194 ALL GREEN, pre-release 8 assets; posted #70 (-7508667944) + #63 (-7508668373). Mac: rc14 pkg 8a3a7c7e in ~/Downloads/TI-Revive-0.8.46-rc14-mac with the install command (user installs), Virus ON THE MAC now (2026-12-08). Windows bare-metal rc14 (user 2026-12-08): setup over a running helper completed; Restart Manager offered to close our MIDI helper (user corrected: not midisrv), user chose reboot later; ports before reboot NOT tested, reboot pending. VM (E633 update): rc14 over rc12 = the OLD product's uninstall step still force-kills the helper -> midisrv wedged until restart (only RC testers rc8-rc12; 0.8.45 has no helper). ACCEPTED (user 2026-12-08): release-text line in build.yml (Windows ports item), no installer change. Posted: #72 (-7508529945, README now lists Bitwig as reported), #37 correction (-7508530318: no clump build). #37 next: our Mac has Logic Pro Creator Studio 12.4 on macOS 27.2.1 and TI Revive rc5: install rc14 there, automation ramp on Filter 1 Cutoff, does the header follow (probe lines in diag.log); 10.6.3 cannot run there (Catalina = Intel only). Header test DONE (E637): Logic 12.4 follows on the playing and the selected track only, other multi-timbral tracks stay old, same with Apple's DLSMusicDevice = Logic's behaviour; 12.4 asks the text ~85/s, 10.6.3 never. Virus still on the Mac. #37 asked packman83 which track's header he watches (playing/selected, -7508944823). His answer 2026-12-08 07:42 UTC (-7509874395, log work/issue37-1208, rc11): single track, selected or not no difference; DLSMusicDevice headers DO follow in his 10.6.3; Logic gets our notices but asks the text ~never (7 once) -> reply POSTED (-7512845448: does the original Access AU's header follow in 10.6.3?); waits on packman83. Also: editor's first full draw 220-320 ms at every open = his 3x lag on slot switches (task for the round).
- **START HERE (Windows session, 2026-12-08): rc16 tests on bare metal.** Pull round-0.8.46 first. The TI2 is on the Mac now: plug it into this PC (USB) before the tests. Install rc16 TI-Revive-0.8.46-setup.exe (release v0.8.46-rc16) over what is there (rc14; since rc13 the setup does not kill the MIDI helper; if Restart Manager asks, choose reboot later and note it). Then: (1) the rc14 open item: after sign-in/reboot, are "TI Revive Synth" and "TI Revive MIDI" ports there and working both ways (E633); (2) editor reopen (E638): in Live 12 open/close the plug-in window ~5x, each open is followed in the plug-in log by "stats: draws ... draw time X ms (longest Y ms)" - write down Y per open (before: rc11 on a Mac 220-320 ms; Linux rc15 ~10 ms), also with Windows display scaling 150 % or 200 % if possible, and look for blurry/broken pictures; (3) one short play test (notes + a knob) to see nothing else changed. Record results in log 2026-12.md + E638/E633, update this line, push; the Linux side pulls.
- **#70 rc12 fails for the reporter (E634) -> FIX for rc14 (2026-12-08, user: 'make the fix'):** no broker without a TI Revive program (DAW listens on the kernel's raw 'Virus TI Synth'), and panel moves in a plug-in session come on EP 0x86 cable 2 (E619), not translated. Now: ctrlcc.h reads both paths (cable 2 panel parameters only), ctrl-cc keeps the broker (no idle exit), sign-in helpers start a broker when ctrl-cc is on. Tests: vtitests 1224, porthelper-test.py ALL PASS; TI2 Linux listening test PASS 2026-12-08 (no program open + REAPER plug-in session, pages A/B/C, editor follows; E634); not run: sign-in start with the real broker, Multi, macOS, Windows (midiports-win built by CI only). Reply to #70 waits for rc14 (draft workaround: tirevive-cc watch).
- **2026-12-08 issue check (with the user):** posted #65 (Pete/Microsoft: the exact 1047 case + MidiSrv force-kill hang, -7507790742), #69 (simple steps: direct USB, power cycle, logs; -7507791113; log work/issue69-1207: Access driver gone, then claim interface 3 LIBUSB_ERROR_OTHER), #37 (rc11 log: Logic gets notices + reads values, never asks for the text; next try: no parameter clumps; -7507791484). #63 DONE in code (E635): macOS settle_clock = other rate and back with our IOProc running after each stream start (Gregor's cure); not built (Mac only, CI) or run. #37 clump idea DROPPED (E636: the original AU sets HasClump too); our #37 reply promised a grouping test build: correct that in the next #37 reply; cause still open. To do: reply #63, #70 (with rc14), #72 (Bitwig/openSUSE pass; README line 33 still asks for Bitwig).
- **#65 outputs DONE on all 3 OS** (E623, E625, E626, E627 bare-metal Live). Open: "TI Revive MIDI" out (DIN device), keyed testers.
- **#61 (m67bauer-collab, test report):** TI2, Cubase 16 Pro, Win11, RME Fireface 400 (hears the Virus through the RME inputs, buffer 256): 'sync and timing bad' vs the original = the RECORDING lands 1 bar shifted, the Virus' own arp only sometimes in sync (2026-12-05). Too large for latency; guess (untested): song position/count-in, or the original's host table E364 (0x1801c5f20: per DAW/version flags TimeInfo/Event latency compensation; shifts F2/clock by 3072 frames where the DAW does not, Cubase >= 4500 listed) that TI Revive does not copy (transport.h same for every DAW); 3072 frames = ~70 ms, so it could explain the arp, not a whole bar. Next after his answer: REA the Cubase row + the unnamed flag. Asked 2026-12-05 (issuecomment-7435448916): what is recorded, always 1 bar / other tempos / arp+synced FX off, count-in, drift or fixed, logs. Waits: reporter.
- **#63 (new, sbostock76):** TI2 Desktop, M4 Pro, macOS 15.8.3, Live 12.4.16, rc4: defects on the first plug-in open after Live start, clean after a restart (like #53). work/issue63: plug-in stats identical bad/good (drops 0, filled 0, margin 256); bad.wav has exact-zero holes of 23-66 frames every 485/529/529 frames for 0.71 s, then 512-periodic defects (good.wav none) = the data Core Audio hands our IOProc. Bad session followed a fresh broker start (Control Center Nerd mode opened the device, flash read). Our Mac (macOS 27.2.1, TI2, installed 0.8.46 test 42906e7c, nativehost --notes 20 s via a Terminal .command): fresh broker start and warm broker both clean (no mid-note holes, no 512 rhythm) = NOT reproduced; rc5 + Live 12 (48 kHz, block 128) after a fresh broker start opened by Control Center Nerd mode (broker log 17:20:30, flash read 17:20:57) = the reporter's path: drops 0, filled 0, marker found, user heard no crackle = NOT reproduced. Reply POSTED (-7417414521, rc5 + 4 questions). Waits on sbostock76.
- Side project (user 2026-11-27): the Modern skin on branch `skin-modern` (pushed); state in findings/skin-modern.md there. DECIDED 2026-12-08: comes into the NEXT round (0.8.47) as an alpha (off by default); before that the Mac check on our Mac.
- **Editor first draw (#37 lag, user 2026-12-08: do it this round):** every editor open costs 220-320 ms (packman83 rc11 log). MEASURED (Xvfb, zoom 2, No-Virus page): every open 58-63 ms, of it ~50 ms the Lanczos enlargement (upscale.h, sharpen) redone per open; zoom 1: 7 ms; VTI_NATIVE_NO_HIDPI=1 (platform scaling, no enlargement) at zoom 2: 9-11 ms. E638 (REA): the original keeps one KBitmapManager per plug-in instance for its whole life and makes no scaled copies. User: do both, all OSs. BUILT (not pushed as a build yet): pictures per instance (VirusPlugin::skin_pictures), Lanczos/upscale.h and Canvas::frames removed; test gui_editor_reopen red->green, ctest 12/12; Linux zoom 2 reopen 110.7 -> 9.5 ms, peak 307 -> 201 MB (E638 update). Next: Windows/macOS only via the next rc (CI); skin-modern branch may use frames()/upscale - check at its merge (0.8.47).
- **#37 Logic 10.6.3 header text (E639, 4 agents 2026-12-08):** original AU sends an updateDisplay broadcast (ParameterInfo/ValueStrings notices per parameter), ours never; Logic 10.7 notes fixed header automation display. Echo of host-set values REMOVED (user; pendingids.h gone; AU not compiled here, next CI). REA: Virus Control sends NOTHING during playback (updateDisplay only after state load / automation menu), so no notice change to make. Param info vs original (E639 correction): range/unit/flags already equal; unitName now empty string (AU not compiled here). Names 1:1 DONE (user): REA showed the original AU shows '[1] x' in clump 'Part 01' = our title, so only the clump + ClumpName added (auname.h + test; AU compiles first in rc15 CI; look in Logic 12.4 on our Mac). Cause open; waits on packman83 (original's header in 10.6.3?, -7512845448).
- **Settings in one file (user 2026-12-01, round-0.8.46):** `<plug-in folder>/settings`, one key=value line each
  (native/src/cc/settings.{h,cpp}); the old flag and state files are taken in at the first read and removed;
  mac-usb-audio.on etc. stay files; Linux ctest green. Merging skin-modern: read setting("skin-modern").
0b. **Code review fixes (2026-11-25) done:** 69 review items, 62 fixed, 7 skipped with reason (work/review-todo-
   2026-11-25.md); commits f609a75, beb1df0 (E593), 92af40a, debc889, 0654c5e; vtitests 963 + brokertests 4 + vlatests 3
   pass on Linux. Windows pipe B4-B6/D17 RUN 2026-12-02 in the win11 VM with nativehost normal + elevated (E611; not with a
   real DAW, not a foreign pipe owner); ASIO stop-from-callback (D3); macOS broker/keyport (B8). Left:
   directmon.h `which` param (needs plug-in caller), plug-in still waits 3 s on Broker::audio (late replies now dropped),
   store_patch refusing an unsynced RAM bank ("Not saved") is kept, decided by the user 2026-11-26.
0c. 0.8.44 release, #37 pre-roll decision (E605) and the editor render rework (E607/E608): log/2026-11.md and log/2026-12.md.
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
6. **Backlog: CI speed (user 2026-12-08: later).** Release runs ~9-10 min, the Intel Mac jobs (mac-ventura,
   mac-libusb, build ~6.5 min each) are the slowest path. Ideas by gain: (1) build their x86_64 on macos-15 (Apple
   Silicon, as the mac job's universal build already does; Intel images are being retired), test with one
   workflow_dispatch run; (2) ccache that helps tag runs: fill it on main like cache.yml's apt (tags read only own +
   main caches; today's Linux ccache starts empty on every tag), Mac would need Ninja instead of Xcode; (3) ctest -j on
   Linux/Windows. Details log 2026-12-08.
7. Open from round 0.8.42: the 53 ms stall on the sim's Virus 2 (sim wants a rerun with VTISIM_WARMUP=1); two real
   Viruses, and two on Windows/macOS, untested (Mac Core Audio pick by USB serial unverified); Live on macOS may host
   waiting instances in another process ("another program's plug-in" lines, not checked); W2's largest ASIO buffer not
   in the log; Windows MIDI ports wait for Windows' own MIDI Services API: NOT in Windows yet (2026-12-05: win11 VM 26300.9974 26H2 has midisrv but no System32 Windows.Devices.Midi2.dll, no pending update; microsoft/MIDI In-box Preview 15 of 12-04 "locks the API for shipping", no date/KB; its Tools installer puts the DLL only next to its apps, snapshot pre-midi-preview15 = before that install). #50 follow-up: fix
   core_audio_pick from the next log (E563: second start fails; AudioDeviceStart on two Virus devices in one process).
