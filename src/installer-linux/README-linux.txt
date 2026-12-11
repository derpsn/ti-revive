TI Revive @VERSION@ for Linux
=========================

Brings the Access Virus TI to Linux, without the old Access drivers: the plug-in "TI Revive" (a native
Linux VST3, no Wine, no yabridge) works like the original Virus Control and takes its look from your own Access
installer, and the TI Revive broker (a small native Linux program) talks to the Virus over USB - MIDI, patch sync and
the Virus' USB audio.

You need
- an Access Virus TI on USB (tested: TI2 Desktop; Virus TI Snow: one user report, with problems, not tested by us)
- a Linux DAW that hosts VST3 plug-ins (REAPER, Bitwig Studio, Ardour, ...), x86_64, Ubuntu 22.04 / Debian 12 or newer
- your own copy of the Access installer "Virus TI Software Suite 5.1.7.00 64-bit.msi" (not included): the plug-in
  reads the Virus skin, the parameter descriptions and the ROM banks from it. To unpack it, install msitools
  ("sudo apt install msitools"; Wine unpacks only the 32-bit files, which TI Revive cannot use). The Access software itself is NOT installed.
- For stable real-time audio, let your user use real-time priority (Ubuntu: sudo usermod -aG pipewire $USER, then
  log out and in again).

Install
1. Unpack this folder and open a terminal in it.
2. ./install.sh "/path/to/Virus TI Software Suite 5.1.7.00 64-bit.msi"
   (it asks for your password once to allow USB access to the Virus; the Access files go to
   ~/.local/share/tirevive/access, the factory patch libraries to ~/Documents/Access Music/Virus TI/Patches, or the localized documents folder, e.g. ~/Dokumente)
3. In your DAW, rescan plug-ins and load the VST3 "TI Revive" (vendor TI Revive).
   The first start reads the Virus' RAM banks, which takes about 9 minutes; like with the original, notes you play
   meanwhile are not played. Later starts check the banks (a few seconds) and read only the patches that changed.

Coming from TI Revive 0.7
- install.sh removes the classic plug-in "Virus TI (TI Revive)" (Wine + yabridge). Projects saved with it open with
  "TI Revive" (same plug-in ID); the Access files are taken from your Wine prefix.

Good to know
- Any sample rate works (the Virus follows 44.1 or 48 kHz; other rates are converted). JACK through PipeWire works well
  ("pw-jack reaper"); avoid PulseAudio as the DAW's audio system.
- The plug-in reports its latency to the DAW, so recorded and played notes line up with the grid.
- Notes and knobs work but no audio over USB (log: "usbaudio: alternate setting 1 failed", kernel log:
  "Not enough bandwidth"): connect the Virus directly to the computer, not through a USB hub.
- REAPER: stay in REAPER while a render runs. If another program has the focus when the render window closes,
  REAPER 7.82 can crash or freeze. This is a bug in REAPER itself (it happens with ReaSynth too, without TI Revive).
- While TI Revive uses the Virus, Linux cannot use it as a normal sound card; it is handed back automatically when
  the plug-in is closed (about 30 seconds later).
- A keyboard on the Virus' MIDI In stays silent while the computer is on: Linux links the Virus as soon as it sees
  it (issue #64). install.sh asks whether TI Revive should unlink it at plug-in, at login and after every session
  (one more udev rule, sudo; switch: Control Center > Options, "Keys and MIDI In play the Virus"). The Virus is then
  no Linux sound card or ALSA MIDI port until TI Revive uses it again. By hand: ~/.local/lib/tirevive/tirevive-broker
  -free-midi-in (with the DAW closed).
- MIDI ports "TI Revive Synth" (the Virus, its keys and knobs) and "TI Revive MIDI" (its MIDI In and Out sockets)
  in the ALSA sequencer, in both directions; options "MIDI ports from sign-in" (play the Virus from other programs
  without the plug-in) and "Panel as MIDI controller" (its knobs as CCs for other synths). How to use them:
  https://github.com/derpsn/ti-revive#ways-to-use-the-virus
- One DAW at a time uses the Virus; the plug-in in a second one shows "Virus unavailable". The Control Center works
  next to the DAW.
- Backup and restore of the Virus' RAM banks (restore writes only RAM, never the flash): "TI Revive Control Center" in the
  application menu (needs gtkmm 3: Ubuntu 24.04+ libgtkmm-3.0-1t64, older libgtkmm-3.0-1v5, Fedora gtkmm3.0,
  Arch/CachyOS gtkmm3; without it the window closes at once), or "tirevive-cc backup" in a terminal (also
  "info", "list", "export"; both in ~/.local/bin). Firmware/OS updates are not supported.
- The Control Center shows its plain look instead of the Access look: install.sh of 0.8.31 and older could miss
  "Virus Control Center.exe" in the Access .msi (issue #15). Run ./install.sh "/path/to/...64-bit.msi" again; it adds
  the missing file and changes nothing else.
- Uninstall: ./uninstall.sh (your patch libraries in ~/Documents stay)

Logs: broker "journalctl --user -u tirevive-broker"; plug-in: ~/.local/share/virus-ti-native/diag.log (on by
default since 0.8.41), or Control Center > Nerd mode > Save logs.
TI Revive is not affiliated with Access Music or Kemper. MIT license, https://github.com/derpsn/ti-revive
