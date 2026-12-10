#!/bin/sh
# Launch Simplex, use it (or let it idle), and print its peak memory when it exits.
# Usage: scripts/memcheck.sh [seconds]   with seconds, the app is stopped after that long.
# PSS is the number the budget is about. RSS also counts shared libraries in full
# (Mesa and LLVM alone are about 50 MB) that other programs have loaded anyway.
bin="$(dirname "$0")/../build/simplex-player"
# Only one Simplex runs at a time: a second launch just shows the first and exits.
if pgrep -x simplex >/dev/null; then
    echo "Simplex is already running. Quit it first." >&2
    exit 1
fi
"$bin" &
pid=$!
[ -n "$1" ] && (sleep "$1"; kill "$pid" 2>/dev/null) &
pss=0
rss=0
while [ -r "/proc/$pid/smaps_rollup" ]; do
    p=$(awk '/^Pss:/ {print $2}' "/proc/$pid/smaps_rollup" 2>/dev/null)
    r=$(awk '/^VmHWM:/ {print $2}' "/proc/$pid/status" 2>/dev/null)
    [ -n "$p" ] && [ "$p" -gt "$pss" ] && pss=$p
    [ -n "$r" ] && rss=$r
    sleep 1
done
echo "peak PSS: $((pss / 1024)) MB, peak RSS: $((rss / 1024)) MB"
