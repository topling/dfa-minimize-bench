#!/bin/bash
cd "$(dirname "$0")/.." || exit 1
# Size + matching measurements on already-generated DFA tables.
#
# For each scenario (same spec as run.sh: name:mode:states:alpha:copies:seed)
# this generates a matching corpus and runs every implementation with
# --compress (native serialisation / compact representation sizes) and
# --match (whole-word matching over the corpus).
#
# Output lines: SIZE impl=... repr=... and MATCH impl=... repr=...
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p data logs
LOG=${LOG:-logs/raw-size-match.log}
: > "$LOG"

IMPLS=${IMPLS:-"ark openfst hyperscan libfsm"}
CORPUS_WORDS=${CORPUS_WORDS:-20000}

run_one() { # impl table binary...
    local impl=$1 bin=$2 table=$3
    shift 3
    echo "=== scenario=$(basename "$table" .bin) impl=$impl" | tee -a "$LOG"
    set +e
    LD_PRELOAD=./build/libmemtrack.so "$bin" "$table" "$@" 2>&1 | tee -a "$LOG"
    local rc=${PIPESTATUS[0]}
    set -e
    [ "$rc" = 0 ] || echo "impl=$impl rc=$rc" | tee -a "$LOG"
}

for spec in "$@"; do
    IFS=: read -r name mode states alpha copies seed <<<"$spec"
    table=data/$name.bin
    corpus=data/$name.words
    if [ ! -f "$table" ]; then
        args=(--mode "$mode" --states "$states" --alpha "$alpha" --seed "$seed" --out "$table")
        case "$mode" in
            blowup|dagcopy) args+=(--copies "$copies") ;;
        esac
        case "$mode" in
            dag) args+=(--degree "${DAG_DEGREE:-3}") ;;
            dagcopy) args+=(--degree "$alpha") ;;
        esac
        ./build/bin/gen_dfa "${args[@]}" | tee -a "$LOG"
    fi
    if [ ! -f "$corpus" ]; then
        ./build/bin/gen_words --table "$table" --out "$corpus" \
            --words "$CORPUS_WORDS" --seed 5 | tee -a "$LOG"
    fi
    for impl in $IMPLS; do
        case "$impl" in
            openfst)  run_one openfst ./build/bin/run_openfst "$table" --compress --match "$corpus" ;;
            ark)      if [ "$mode" = dag ] || [ "$mode" = dagcopy ]; then
                          run_one ark ./build/bin/bench_ark "$table" --alg adfa --compress --match "$corpus"
                      else
                          run_one ark ./build/bin/bench_ark "$table" --compress --match "$corpus"
                      fi ;;
            hyperscan) run_one hyperscan ./build/bin/bench_hyperscan "$table" --match "$corpus" ;;
            libfsm)   run_one libfsm ./build/bin/bench_libfsm "$table" --compress --match "$corpus" ;;
        esac
    done
done
echo "done"
