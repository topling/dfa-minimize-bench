#!/bin/bash
# Scaling sweep: random DFAs, fixed alphabet, growing state count.
# Usage: ./sweep.sh [alpha] [seed] sizes...
cd "$(dirname "$0")/.." || exit 1
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p data logs
ALPHA=${1:-4}
SEED=${2:-11}
shift 2 || true
SIZES=("$@")
if [ ${#SIZES[@]} -eq 0 ]; then SIZES=(25000 50000 100000 200000 400000); fi
: > logs/sweep.log
for n in "${SIZES[@]}"; do
    bin=data/sweep_r${n}_a${ALPHA}.bin
    [ -f "$bin" ] || ./build/bin/gen_dfa --mode random --states "$n" --alpha "$ALPHA" \
        --seed "$SEED" --out "$bin" | tee -a logs/sweep.log
    for impl in ark libfsm; do
        LD_PRELOAD=./build/libmemtrack.so ./build/bin/bench_$impl "$bin" | tee -a logs/sweep.log
    done
done
