#!/usr/bin/env bash
# Boot an Oric tape image in Oricutron under xvfb-run and capture screenshots.
# Usage: check_oricutron.sh <absolute-tap> <absolute-output-dir>
set -u

TAP=$1
OUTDIR=$2
ORICUTRON=/usr/local/bin/oricutron

mkdir -p "$OUTDIR"
rm -f "$OUTDIR"/screenshot*.bmp "$OUTDIR"/baseline.bmp "$OUTDIR"/early.bmp

cd "$OUTDIR" || exit 1

run_oric() {
    local log=$1
    shift
    "$ORICUTRON" -m atmos -w "$@" >"$log" 2>&1 &
    ORIC_PID=$!
}

stop_oric() {
    kill "$ORIC_PID" 2>/dev/null || true
    wait "$ORIC_PID" 2>/dev/null || true
}

shot() {
    DISPLAY=${DISPLAY:-:99} xdotool key --clearmodifiers Print >/dev/null 2>&1 || true
}

# --- Early boot baseline (no tape) ----------------------------------------
run_oric "$OUTDIR/baseline.log"
sleep 1
shot
sleep 1
stop_oric
if [ -f screenshot00.bmp ]; then
    mv screenshot00.bmp baseline.bmp
else
    echo "check: baseline screenshot was not produced" >&2
    exit 1
fi

# --- Game: load tape -------------------------------------------------------
run_oric "$OUTDIR/oricutron.log" -t "$TAP" --turbotape on
trap stop_oric EXIT

# Let Oricutron auto-CLOAD and load the tape.
sleep 2
shot
if [ -f screenshot00.bmp ]; then mv screenshot00.bmp early.bmp; fi

sleep 6
for _ in 1 2 3; do
    shot
    sleep 1
done

stop_oric
trap - EXIT

count=$(find "$OUTDIR" -maxdepth 1 -name 'screenshot*.bmp' | wc -l)
if [ "$count" -eq 0 ]; then
    echo "check: Oricutron did not produce a game screenshot" >&2
    sed -n '1,40p' "$OUTDIR"/oricutron.log >&2 || true
    exit 1
fi

echo "check: captured baseline + early + $count game screenshot(s)"
