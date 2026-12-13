#!/usr/bin/env bash
# skin-watch.sh - poor man's hot reload for the Modern skin: when a layout/skin file is saved, rebuild and reopen
# the plug-in window in nativehost. No Virus is touched: fake device, and an empty runtime dir keeps the broker out
# of reach. Usage: scripts/skin-watch.sh [0|1]   (1 = Modern skin, default; 0 = original look)
set -u
REPO="$(cd "$(dirname "$0")/.." && pwd)"
SKIN="${1:-1}"
BUILD="$REPO/build-native"
HOST="$BUILD/bin/Release/nativehost"
PLUGIN="$BUILD/VST3/Release/TI Revive.vst3"
FILES=("$REPO/native/src/editor/modernlayout.cpp" "$REPO/native/src/editor/modernskin.inc")
NORUN="$(mktemp -d)"
pid=""

stamp() { stat -c %Y "${FILES[@]}" | tr '\n' ' '; }
stop() { [ -n "$pid" ] && kill "$pid" 2>/dev/null && wait "$pid" 2>/dev/null; pid=""; }
start() {
    XDG_RUNTIME_DIR="$NORUN" VTI_NATIVE_FAKE_PRESENT=1 VTI_SKIN_MODERN="$SKIN" \
        "$HOST" "$PLUGIN" --editor --pos 1000 150 --seconds 7200 >/dev/null 2>&1 &
    pid=$!
}
trap 'stop; rmdir "$NORUN"; exit 0' INT TERM

echo "Watching modernlayout.cpp + modernskin.inc - save to rebuild, Ctrl+C to stop."
last=""
while true; do
    now="$(stamp)"
    if [ "$now" != "$last" ]; then
        last="$now"
        echo "[$(date +%T)] building..."
        if out="$(cmake --build "$BUILD" -j4 2>&1)"; then
            stop; start
            echo "[$(date +%T)] reopened"
        else
            echo "$out" | grep -E 'error' | head -20
            echo "[$(date +%T)] build FAILED - the window keeps the last good build"
        fi
    fi
    sleep 1
done
