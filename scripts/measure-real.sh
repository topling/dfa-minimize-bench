#!/bin/bash
# Measure one real-world DFA on every implementation that can take it.
# usage: measure-real.sh NAME TABLE WORDS ALG(hopcroft|adfa)
cd "$(dirname "$0")/.." || exit 1
set -euo pipefail
cd "$(dirname "$0")"
name=$1; table=$2; words=$3; alg=$4
LOG=${LOG:-logs/real-$name.log}
: > "$LOG"
run() { # impl bin args...
    local impl=$1; shift
    echo "=== scenario=$name impl=$impl" >> "$LOG"
    set +e
    if [ -n "${TIMEOUT_SEC:-}" ]; then
        timeout "$TIMEOUT_SEC" env LD_PRELOAD=./build/libmemtrack.so "$@" >> "$LOG" 2>&1
    else
        LD_PRELOAD=./build/libmemtrack.so "$@" >> "$LOG" 2>&1
    fi
    local rc=$?
    set -e
    [ $rc -eq 0 ] || echo "impl=$impl rc=$rc" >> "$LOG"
}
ark_extra=()
[ -n "${DENSE:-}" ] && ark_extra+=(--dense)
run ark ./build/bin/bench_ark "$table" --alg "$alg" --compress --match "$words" "${ark_extra[@]}"
run openfst ./build/bin/run_openfst "$table" --compress --match "$words"
run libfsm ./build/bin/bench_libfsm "$table" --compress --match "$words"
run hyperscan ./build/bin/bench_hyperscan "$table" --match "$words"
