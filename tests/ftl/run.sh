#!/bin/bash
# Runs the FTL simulator on the driver in work/ (after scripts/fetch-sources.sh). Usage: run.sh [seeds]
set -euo pipefail
cd "$(dirname "$0")"; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
python3 extract.py "$(echo ../../work/linux-*[0-9]/drivers/block/rk30_ftl.c)"
cc -O2 -g -w -fsanitize=address,undefined -I. -o "$T/sim" sim.c                                  # 300 blocks
cc -O2 -g -w -DPHYSBLK=1700 -DLOGBLK=1580 -I. -o "$T/sim-big" sim.c    # more than 1024 pairs
export ASAN_OPTIONS=detect_leaks=0
# the driver reports every simulated error: show the messages only if a test fails
run() { "$@" 2>"$T/err" || { tail -n 30 "$T/err" >&2; echo "FAILED: ${*##*/}" >&2; exit 1; }; }
for s in $(seq "${1:-1}"); do
	run "$T/sim" "$s" 20000
	run "$T/sim" "$s" 20000 $((500 + s * 37))
	run "$T/sim" "$s" 20000 $((300 + s * 37)) cut
	run "$T/sim-big" "$s" 20000 $((3000 + s * 37)) cut
done
echo PASS
