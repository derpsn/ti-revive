# tirevive-portfeed.ps1 - test the Windows MIDI ports "TI Revive Synth" and "TI Revive MIDI" without a Virus that has
# keys (#65). Plays a few notes and a CC 40 into both ports through the ports helper's pipe, exactly the way a later
# broker's helper hands the Virus' messages over (src/midiports-win, src/broker/midifeed.h: frame = 0xA0 | port,
# length, MIDI bytes; port 1 "TI Revive Synth", 0 "TI Revive MIDI"). Sends nothing to the Virus.
#
# Needs: the ports already there (they stay until Windows signs out once a TI Revive session created them) and no
# TI Revive broker running (close the DAW and the Control Center, wait 40 s): the helper serves its pipe only between
# brokers. Then open a DAW WITHOUT TI Revive (or the Windows MIDI Monitor) on the ports and run:
#   powershell -ExecutionPolicy Bypass -File tirevive-portfeed.ps1
# Each port should show 4 notes and 4 CC 40; %TEMP%\tirevive-midiports.log counts "24 messages sent".
param([int]$Notes = 8, [int]$GapMs = 500)
$name = "tirevive-midiports-$((Get-Process -Id $PID).SessionId)"
$pipe = New-Object System.IO.Pipes.NamedPipeClientStream('.', $name, [System.IO.Pipes.PipeDirection]::Out)
try {
    $pipe.Connect(10000)
} catch {
    Write-Host "No ports helper to talk to ($name): are the ports there, and is no TI Revive broker running?"
    exit 1
}
function Send([int]$port, [int]$st, [int]$d1, [int]$d2) {
    [byte[]]$f = @((0xA0 + $port), 3, $st, $d1, $d2)
    $pipe.Write($f, 0, $f.Length)
    $pipe.Flush()
}
for ($i = 0; $i -lt $Notes; $i++) {
    $port = if ($i % 2) { 0 } else { 1 } # Synth and MIDI by turns
    $note = 60 + ($i % 4) * 4             # C3 E3 G#3 C4 in Live's naming
    Send $port 0x90 $note 100
    Start-Sleep -Milliseconds ([int]($GapMs / 2))
    Send $port 0x80 $note 0
    Send $port 0xB0 40 (($i * 16) % 128) # CC 40, Filter 1 Cutoff on the Virus
    Start-Sleep -Milliseconds ([int]($GapMs / 2))
    Write-Host "note $note + CC 40 -> $(if ($port) { 'TI Revive Synth' } else { 'TI Revive MIDI' })"
}
$pipe.Dispose()
Write-Host "done: $(3 * $Notes) messages handed to the ports helper"
