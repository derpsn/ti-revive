#!/bin/sh
# gui_test.sh - end-to-end checks of the plug-in's editor and the Control Center app in a virtual X display (Linux,
# registered with ctest). Skipped (exit 77) without xvfb-run; duplicate also without a reachable Virus.
#   gui_test.sh duplicate NATIVEHOST PLUGIN.vst3   two editors at once, the first instance removed (E183)
#   gui_test.sh ccclose CONTROLCENTER XCLOSE       window size, then the close button (E185)
#   gui_test.sh reopen NATIVEHOST PLUGIN.vst3      a reopened editor reuses the instance's pictures (E638), tiles (#62)
#   gui_test.sh pages NATIVEHOST PLUGIN.vst3 GUI_PAGES.PY   Modern skin resized, every page tab clicked
#   gui_test.sh wayland NATIVEHOST PLUGIN.vst3     the editor offers Wayland only with the option and a Wayland host
#   gui_test.sh skin NATIVEHOST PLUGIN.vst3 GUI_PAGES.PY    the skin switched live in the Options window and back
#   gui_test.sh keys NATIVEHOST PLUGIN.vst3        keys the editor does not use reach the host (space = play/stop, E673)
#   gui_test.sh grip NATIVEHOST PLUGIN.vst3 GUI_PAGES.PY    the resize grip asks the host for the size, both skins (#37)
#   gui_test.sh wheel NATIVEHOST PLUGIN.vst3       the mouse wheel turns the knob under it, one host gesture per turn (#86)
set -u
command -v xvfb-run >/dev/null 2>&1 || { echo "xvfb-run not installed: skipped"; exit 77; }
mode=$1
shift
out=$(mktemp)
fail() { cat "$out"; echo "FAIL: $*"; exit 1; }
isolated() { grep -q "cannot connect to the TI Revive broker" "$out" || fail "the test reached a broker (it must not touch the Virus)"; }
# an empty runtime folder for the tests that need no Virus: no broker socket there, so the plug-in cannot reach the
# real Virus (or take it from the user's DAW) while ctest runs; a broker started by hand on /tmp is still found
norun=$(mktemp -d)
trap 'rm -f "$out"; rm -rf "$norun"' EXIT

case $mode in
duplicate)
    # REAPER crashed at a duplicated track: the second editor freed the first one's run loop adapter, and the host
    # called a freed handler. The duplicate must also take over the Virus when the original goes.
    plugin=$(cd "$2" && pwd) # the VST3 loader names the library after the bundle folder: no "/../.."
    # 7 s after the removal: a waiting instance tries to take over every 2 s, and the first one's teardown takes
    # longer on a busy machine - with 3 s the try fell after the end right after a build (4 of ~20 runs)
    timeout 90 xvfb-run -a "$1" "$plugin" --editor --editor2 --duplicate 3 --seconds 10 >"$out" 2>&1
    rc=$?
    if [ $rc -ne 0 ] && grep -q "no display or no editor" "$out" && grep -q "cannot read .*Access Music" "$out"; then
        cat "$out"
        echo "no Access files (the editor needs them, e.g. CI): skipped"
        exit 77
    fi
    [ $rc -eq 0 ] || fail "nativehost exited with $rc"
    # the takeover is only logged once a Virus answers: without one (off, not plugged in, no broker) it cannot pass
    if ! grep -q "device connected" "$out"; then
        cat "$out"
        echo "no Virus reachable (the takeover needs one): skipped"
        exit 77
    fi
    # since #45 (several Viruses) the duplicate tries Virus 2 first and logs "this instance uses Virus 1" at the takeover
    grep -q -e "this one takes over the Virus" -e "this instance uses Virus 1" "$out" || fail "the duplicate did not take over"
    # the editor's open and close are in the log (E287: REAPER crashes only with the editor open)
    [ "$(grep -c "editor opened" "$out")" -ge 2 ] || fail "the two editors' opening is not logged"
    grep -q "editor closed" "$out" || fail "the first editor's close is not logged"
    ;;
wayland)
    # #73 (E652): Bitwig 6.2 took a yes to Wayland and got no window. The editor may say yes only when the option is
    # on; the host's IWaylandHost may come with the plug frame, set only after the question (the SDK's EditorHost),
    # so before it the option alone decides (nativehost asks before setFrame)
    plugin=$(cd "$2" && pwd)
    # the answer in $got; without Access files the test is skipped from here, the main shell (an exit inside
    # $(...) only left the subshell, and the skip came out as a failure)
    answer() { # $1 = VTI_NATIVE_WAYLAND, $2 = extra nativehost flag
        XDG_RUNTIME_DIR="$norun" VTI_NATIVE_WAYLAND=$1 VTI_NO_SETUP_TIPS=1 timeout 60 xvfb-run -a "$nativehost" "$plugin" --editor --seconds 1 \
            $2 >"$out" 2>&1
        if grep -q "no display or no editor" "$out" && grep -q "cannot read .*Access Music" "$out"; then
            cat "$out"
            echo "no Access files (the editor needs them, e.g. CI): skipped"
            exit 77
        fi
        isolated
        got=$(sed -n 's/^editor platform types: X11 1 Wayland \([01]\)$/\1/p' "$out")
    }
    nativehost=$1
    answer 0 --wayland-host
    [ "$got" = 0 ] || fail "option off: the editor must refuse Wayland even when the host offers it"
    answer 1 ""
    [ "$got" = 1 ] || fail "option on, no frame yet: the option decides (the SDK's EditorHost)"
    answer 1 --wayland-host
    [ "$got" = 1 ] || fail "option on and a Wayland host: the editor must offer Wayland"
    ;;
reopen)
    # #37: every editor open decoded all pictures again and enlarged them for the display (~50 ms per open at 200 %);
    # the original keeps its pictures per plug-in instance and makes no enlarged copies (E638). At 200 % with the
    # tile limit lowered to 500 px (the 864 px strip of the "not connected" page must come as tiles, #62), the
    # reopened editor (a DAW's FX window closed and opened) must neither decode nor tile any picture a second time
    plugin=$(cd "$2" && pwd)
    # the original look whatever the user chose (the Modern skin decodes no pictures)
    XDG_RUNTIME_DIR="$norun" VTI_SKIN_MODERN=0 VTI_NATIVE_ZOOM=2 VTI_NATIVE_TILE=500 VTI_NATIVE_DEBUG=1 VTI_NATIVE_DRAWTIME=1 timeout 60 xvfb-run -a "$1" \
        "$plugin" --editor --reopen 4 --seconds 7 >"$out" 2>&1
    rc=$?
    if [ $rc -ne 0 ] && grep -q "no display or no editor" "$out" && grep -q "cannot read .*Access Music" "$out"; then
        cat "$out"
        echo "no Access files (the editor needs them, e.g. CI): skipped"
        exit 77
    fi
    [ $rc -eq 0 ] || fail "nativehost exited with $rc"
    isolated
    [ "$(grep -c "editor opened" "$out")" -ge 2 ] || fail "the editor was not reopened"
    # #73: Bitwig 6.2 with Wayland took our yes to Wayland (the SDK's default) and got no window: X11 only
    grep -q "editor platform types: X11 1 Wayland 0" "$out" || fail "the editor must take X11 and refuse Wayland (#73)"
    first=$(awk '/editor opened/ { n++ } n == 1' "$out")
    again=$(awk '/editor opened/ { n++ } n >= 2' "$out")
    echo "$first" | grep -q "editor: decoded" || fail "no picture decoded at the first open"
    grep -q "split into [0-9]* tiles$" "$out" || fail "the picture over the tile limit did not come as tiles"
    echo "$again" | grep -q "editor draw .* ms" || fail "the reopened editor did not draw"
    # the first window's idle preload may still be running at the reopen (a loaded machine): new names are fine there
    twice=$(sed -n 's/^editor: decoded //p' "$out" | sort | uniq -d)
    [ -z "$twice" ] || fail "pictures decoded again: $twice"
    ! grep "image enlarged" "$out" || fail "pictures were enlarged (the system scales them, E638)"
    ;;
pages)
    # The Modern skin's live drawing after a window resize: every page tab must still switch the page. A slider at
    # value 0 drew an arc of radius 0, which put VSTGUI's cairo surface into its error state: nothing was drawn
    # until the next resize (the editor "hung" on the Osc page, user 2026-11-29). $3 = gui_pages.py
    plugin=$(cd "$2" && pwd)
    xvfb-run -a -s "-screen 0 1900x1100x24" sh -c '
        XDG_RUNTIME_DIR="$5" VTI_NATIVE_ZOOM=1 VTI_NATIVE_FAKE_PRESENT=1 VTI_SKIN_MODERN=1 VTI_NO_SETUP_TIPS=1 \
            "$1" "$2" --editor --resize 1360 769 --seconds 24 >"$4" 2>&1 &
        sleep 9
        python3 -I "$3" 1.4995 >>"$4.py" 2>&1
        rc=$?
        wait
        cat "$4.py" >>"$4"; rm -f "$4.py"
        exit $rc' sh "$1" "$plugin" "$3" "$out" "$norun"
    rc=$?
    if grep -q "no display or no editor" "$out" && grep -q "cannot read .*Access Music" "$out"; then
        cat "$out"
        echo "no Access files (the editor needs them, e.g. CI): skipped"
        exit 77
    fi
    [ $rc -eq 77 ] && { cat "$out"; exit 77; }
    isolated
    [ $rc -eq 0 ] || fail "a page tab did not switch the page after a resize"
    ;;
grip)
    # #37: Logic never resizes an AU view from its own window corner, so the editor's grip asks the host itself
    # (resizeView, what the AU wrapper's frame passes to Logic). A drag from 100 % to about 150 %: the last size asked
    # must be near 1361 x 770 in both skins. $3 = gui_pages.py
    plugin=$(cd "$2" && pwd)
    for modern in 0 1; do
        xvfb-run -a -s "-screen 0 1900x1100x24" sh -c '
            XDG_RUNTIME_DIR="$5" VTI_NATIVE_ZOOM=1 VTI_NATIVE_FAKE_PRESENT=1 VTI_SKIN_MODERN=$6 VTI_NO_SETUP_TIPS=1 \
                "$1" "$2" --editor --seconds 14 >"$4" 2>&1 &
            sleep 8
            python3 -I "$3" grip >>"$4.py" 2>&1
            rc=$?
            wait
            cat "$4.py" >>"$4"; rm -f "$4.py"
            exit $rc' sh "$1" "$plugin" "$3" "$out" "$norun" "$modern"
        rc=$?
        if grep -q "no display or no editor" "$out" && grep -q "cannot read .*Access Music" "$out"; then
            cat "$out"
            echo "no Access files (the editor needs them, e.g. CI): skipped"
            exit 77
        fi
        [ $rc -eq 77 ] && { cat "$out"; exit 77; }
        isolated
        [ $rc -eq 0 ] || fail "the grip drag did not run (skin modern=$modern)"
        last=$(grep -o "^resizeView [0-9]*x[0-9]*" "$out" | tail -1 | cut -d' ' -f2)
        w=${last%x*}
        [ -n "$w" ] && [ "$w" -ge 1340 ] && [ "$w" -le 1380 ] || fail "skin modern=$modern: last size asked '$last', not ~1361 wide"
        echo "skin modern=$modern: grip drag asked for $last"
    done
    ;;
keys)
    # REAPER on Linux: the space bar did not start or stop the playback once the editor had the keyboard (after a click,
    # or with the mouse over it). nativehost prints the keys that reach its own window. --type ends with Return.
    # First: a space after a click on an empty spot must arrive. Then, in the Browser's search field, the typed
    # space must NOT (it would start the playback while one types a name). VTI_HOST_LAX: VSTGUI's text field stops its
    # cursor's blink timer inside the key handler, which nativehost's strict check aborts on (known, not this test).
    plugin=$(cd "$2" && pwd)
    VTI_HOST_LAX=1 XDG_RUNTIME_DIR="$norun" VTI_NATIVE_ZOOM=1 VTI_NATIVE_FAKE_PRESENT=1 VTI_SKIN_MODERN=0 VTI_NO_SETUP_TIPS=1 \
        timeout 60 xvfb-run -a -s "-screen 0 1900x1100x24" "$1" "$plugin" --editor --click 500,300@4 --type " @5" \
        --click 306,24@6 --click 845,61@7 --type "$(printf 'a b\177')@8" --seconds 10 >"$out" 2>&1
    rc=$?
    if grep -q "no display or no editor" "$out" && grep -q "cannot read .*Access Music" "$out"; then
        cat "$out"
        echo "no Access files (the editor needs them, e.g. CI): skipped"
        exit 77
    fi
    [ $rc -eq 0 ] || fail "nativehost exited with $rc"
    isolated
    grep -q 'typed "a b' "$out" || fail "nothing was typed into the search field"
    [ "$(grep -c "^host key space$" "$out")" -eq 1 ] || fail "the host must get the space after the click, and only that one"
    ! grep -q "^host key [ab]$" "$out" || fail "the host got letters typed into the search field"
    # Delete at the end of the text changes nothing there, but a DAW may delete the selected track
    ! grep -q "^host key Delete$" "$out" || fail "the host got the Delete key typed into the search field"
    # with Num Lock on, REAPER hands the space down to the editor itself (a sent event) and wants it back, or nothing
    # plays; a host that hands every key down again must not get it in an endless loop: exactly once
    XDG_RUNTIME_DIR="$norun" VTI_NATIVE_ZOOM=1 VTI_NATIVE_FAKE_PRESENT=1 VTI_SKIN_MODERN=0 VTI_NO_SETUP_TIPS=1 \
        timeout 60 xvfb-run -a -s "-screen 0 1900x1100x24" "$1" "$plugin" --editor --keys-down --seconds 5 >"$out" 2>&1 ||
        fail "nativehost --keys-down failed"
    grep -q "^space handed down" "$out" || fail "no key was handed down"
    n=$(grep -c "^host key space$" "$out")
    [ "$n" -eq 1 ] || fail "a key the host handed down came back $n times, not once"
    ;;
wheel)
    # #86: each notch over a knob is one step. All notches of one turn are one host gesture (a gesture per notch made
    # a knob jump in Touch mode); it ends when the wheel rests or goes to another control. Filter page, Modern look:
    # the cutoff ring, at once the resonance knob beside it, then the cutoff again after a pause. The last move only
    # makes VSTGUI read a notch still waiting in its X queue. The trace (stderr) gets its own file
    # inside xvfb-run: older ones (CI, Ubuntu 22.04) send both to stdout, and the skip below missed its line (rc8).
    plugin=$(cd "$2" && pwd)
    XDG_RUNTIME_DIR="$norun" VTI_NATIVE_DEBUG=1 VTI_NATIVE_STDERR=1 VTI_NATIVE_ZOOM=1 VTI_NATIVE_FAKE_PRESENT=1 \
        VTI_SKIN_MODERN=1 VTI_NO_SETUP_TIPS=1 timeout 60 xvfb-run -a -s "-screen 0 1900x1100x24" \
        sh -c 'err=$1; shift; exec "$@" 2>"$err"' sh "$out" "$1" "$plugin" --editor \
        --click 438,24@4 --wheel 285,160,-5@4.5 --wheel 428,115,3@4.6 --move 428,116@4.9 --wheel 285,160,2@5.8 \
        --move 285,161@6.1 --seconds 7 >"$norun/host"
    rc=$?
    if grep -q "cannot read .*Access Music" "$out"; then
        cat "$out"
        echo "no Access files (the editor needs them, e.g. CI): skipped"
        exit 77
    fi
    cat "$norun/host" >>"$out"
    [ $rc -eq 0 ] || fail "nativehost exited with $rc"
    isolated
    # (Filter 1's resonance moves Filter 2's along: two parameters, two gestures)
    got=$(grep -o -e "^gesture begin" -e "^gesture end" -e "^ui_set Filter 1/[A-Z][a-z]* part 0 = [0-9]*" "$out" |
        sed 's/^gesture //; s/^ui_set Filter 1.//; s/ part 0 = /:/' | tr '\n' ' ')
    want="begin Cutoff:126 Cutoff:125 Cutoff:124 Cutoff:123 Cutoff:122 end begin Resonance:1 begin Resonance:2 Resonance:3 end end \
begin Cutoff:123 Cutoff:124 end "
    [ "$got" = "$want" ] || fail "wheel: got '$got', wanted '$want'"
    ;;
skin)
    # The Options window's Skin row replaces the editor's view from inside its own timers (retire / rebuild_view in
    # viruseditor.cpp): the pattern that crashed REAPER with a freed timer handler (round 0.8.22). Original ->
    # Modern -> Original by clicks, the new view must draw each time and nativehost must end with 0.
    # Its own home, so the user's settings file stays as it is (the cache is linked in: without it the editor
    # stays on its start page), and an empty runtime dir: no broker, no Virus touched. $3 = gui_pages.py
    plugin=$(cd "$2" && pwd)
    cache=$HOME/.local/share/virus-ti-native/cache
    acc=${VTI_ACCESS_DIR:-$(cat "${XDG_CONFIG_HOME:-$HOME/.config}/tirevive/access-dir" 2>/dev/null)}
    [ -n "$acc" ] || acc="$HOME/.wine/drive_c/Program Files/Access Music/Virus TI/Common"
    if [ ! -d "$cache" ] || [ ! -d "$acc" ]; then
        echo "no Access files or no plug-in cache (the editor needs them, e.g. CI): skipped"
        exit 77
    fi
    home=$(mktemp -d)
    trap 'rm -rf "$home" "$norun"; rm -f "$out"' EXIT
    mkdir -p "$home/.local/share/virus-ti-native" "$home/run"
    ln -s "$cache" "$home/.local/share/virus-ti-native/cache"
    timeout 110 xvfb-run -a -s "-screen 0 1900x1100x24" sh -c '
        unset VTI_SKIN_MODERN
        HOME="$5" XDG_RUNTIME_DIR="$5/run" VTI_ACCESS_DIR="$6" VTI_NATIVE_ZOOM=1 VTI_NATIVE_FAKE_PRESENT=1 \
            VTI_NO_SETUP_TIPS=1 "$1" "$2" --editor --seconds 16 >"$4" 2>&1 &
        sleep 6
        python3 -I "$3" skin >"$4.py" 2>&1
        rc=$?
        wait $!
        host=$?
        cat "$4.py" >>"$4"; rm -f "$4.py"
        echo "nativehost exit $host" >>"$4"
        [ $rc -ne 0 ] && exit $rc
        [ $host -eq 0 ] || exit 3
        # A loaded instance whose window opens after another instance changed the skin shows the saved skin, not
        # the one it loaded with (it kept the old look until the project was reopened): the setting is written
        # as that other instance would, then the editor is closed and opened again (--reopen)
        HOME="$5" XDG_RUNTIME_DIR="$5/run" VTI_ACCESS_DIR="$6" VTI_NATIVE_ZOOM=1 VTI_NATIVE_FAKE_PRESENT=1 \
            VTI_NO_SETUP_TIPS=1 "$1" "$2" --editor --reopen 6 --seconds 12 >>"$4" 2>&1 &
        sleep 4
        python3 -I "$3" look original >>"$4" 2>&1 || exit 4
        echo "skin-modern=on" >"$5/.local/share/virus-ti-native/settings"
        sleep 5
        python3 -I "$3" look modern >>"$4" 2>&1
        rc=$?
        wait $! || exit 3
        [ $rc -eq 0 ] || exit 5' sh "$1" "$plugin" "$3" "$out" "$home" "$acc"
    rc=$?
    [ $rc -eq 77 ] && { cat "$out"; exit 77; }
    [ $rc -eq 3 ] && fail "nativehost did not end cleanly after the skin switches"
    [ $rc -eq 4 ] && fail "the second run did not start in the original look"
    [ $rc -eq 5 ] && fail "a reopened editor did not take the skin saved meanwhile"
    [ $rc -eq 0 ] || fail "the skin did not switch in the Options window"
    ;;
ccclose | cchidpi)
    # the app crashed on closing (its timer outlived VSTGUI's platform layer), and its window kept the size it was
    # created with instead of the start page's
    # cchidpi: a 200 % desktop (GDK_SCALE=2): GTK doubles the window, and the page must be drawn over all of it, not
    # at 1x in its top-left quarter (#66)
    # its own session bus: GTK runs one instance per session, and a second start (the test while the user's Control
    # Center is open) only hands over to that one and exits (2026-11-15)
    # the empty runtime folder: the app asks every broker for its state, and a connection starts the socket's broker
    scale=1
    [ "$mode" = cchidpi ] && scale=2
    bus=""
    command -v dbus-run-session >/dev/null 2>&1 && bus="dbus-run-session --"
    XDG_RUNTIME_DIR="$norun" GDK_SCALE=$scale $bus timeout 90 xvfb-run -a -s "-screen 0 3000x2000x24" sh -c '
        "$1" >"$3" 2>&1 &
        app=$!
        sleep 4
        "$2" "TI Revive Control Center" --size >>"$3" 2>&1
        "$2" "TI Revive Control Center" >>"$3" 2>&1
        wait $app
        echo "app exit $?" >>"$3"' gui_test "$1" "$2" "$out"
    grep -q "^app exit 0$" "$out" || fail "the Control Center did not exit cleanly"
    want=$(sed -n 's/^TI Revive Control Center: window \([0-9]*x[0-9]*\)$/\1/p' "$out" | head -1)
    got=$(sed -n 's/^window [0-9a-f]* \([0-9]*x[0-9]*\)$/\1/p' "$out" | head -1)
    frame=$(sed -n 's/^TI Revive Control Center: frame \([0-9]*x[0-9]*\)$/\1/p' "$out" | head -1)
    [ -n "$want" ] || fail "the app did not report its window size"
    want=$(echo "$want" | awk -F x -v s=$scale '{ print $1 * s "x" $2 * s }') # GTK sizes the window in its scale
    [ "$want" = "$got" ] || fail "window $got, the page wants $want"
    [ "$frame" = "$got" ] || fail "the page is drawn at $frame in a window of $got"
    ;;
*)
    echo "usage: gui_test.sh duplicate|hidpi NATIVEHOST PLUGIN | ccclose|cchidpi CONTROLCENTER XCLOSE"
    exit 2
    ;;
esac
cat "$out"
echo "ok"
