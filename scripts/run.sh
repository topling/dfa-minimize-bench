#!/bin/bash
cd "$(dirname "$0")/.." || exit 1
# Generate the DFA corpora and run every minimiser on each scenario.
#
# Each scenario is  name:mode:states:alpha:copies:seed
#   mode = random | blowup | dag | dagcopy
#   copies: blowup copy count, dagcopy copy count (ignored by random/dag)
#
# Implementations, chosen per automaton shape so every side uses its own
# algorithm for that shape:
#   cyclic (random/blowup): ark = graph_dfa_minimize (Hopcroft)
#                           openfst = fst::Minimize -> CyclicMinimizer (Hopcroft)
#                           hyperscan = minimize_hopcroft
#                           libfsm = fsm_minimise (Moore)
#   acyclic (dag/dagcopy):  ark-adfa = adfa_minimize (DAG/suffix minimisation)
#                           openfst = fst::Minimize -> AcyclicMinimizer (Revuz)
#                           hyperscan = minimize_hopcroft
#                           libfsm = fsm_minimise (Moore)
#
# Hyperscan's raw_dfa has 16-bit state ids, so bench_hyperscan refuses tables
# with >65534 states (exit 2) and the scenario is logged as skipped.
#
# All binaries run under the same LD_PRELOAD heap tracker, so wall time and
# peak heap are measured the same way.  Raw lines land in $LOG; run
# ./summarize.py afterwards for the comparison table.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p data logs
LOG=${LOG:-logs/raw.log}
: > "$LOG"

IMPLS=${IMPLS:-}
SCENARIOS=(
    "random-1m-a4:random:1000000:4:1:11"
    "blowup-1m-a4-c4:blowup:1000000:4:4:21"
    "blowup-2m-a8-c8:blowup:2000000:8:8:31"
    "random-60k-a4:random:60000:4:1:41"
    "blowup-60k-a4-c4:blowup:60000:4:4:51"
    "blowup-60k-a8-c4:blowup:60000:8:4:61"
    "dag-60k-a4:dag:60000:4:1:71"
    "dagcopy-60k-a8-c8:dagcopy:60000:8:8:81"
    "dagcopy-1m-a8-c8:dagcopy:1000000:8:8:91"
    "dagcopy-2m-a8-c8:dagcopy:2000000:8:8:101"
)
if [ $# -gt 0 ]; then SCENARIOS=("$@"); fi

run_one() { # impl table binary...
    local impl=$1 bin=$2 table=$3
    shift 3
    echo "=== scenario=$(basename "$table" .bin) impl=$impl" | tee -a "$LOG"
    set +e
    LD_PRELOAD=./build/libmemtrack.so "$bin" "$table" "$@" 2>&1 | tee -a "$LOG"
    local rc=${PIPESTATUS[0]}
    set -e
    if [ "$rc" = 2 ]; then
        echo "impl=$impl skipped=unsupported-table" | tee -a "$LOG"
    elif [ "$rc" != 0 ]; then
        echo "impl=$impl failed=rc$rc" | tee -a "$LOG"
    fi
}

for spec in "${SCENARIOS[@]}"; do
    IFS=: read -r name mode states alpha copies seed <<<"$spec"
    bin=data/$name.bin
    if [ ! -f "$bin" ]; then
        args=(--mode "$mode" --states "$states" --alpha "$alpha" --seed "$seed" --out "$bin")
        case "$mode" in
            blowup|dagcopy) args+=(--copies "$copies") ;;
        esac
        case "$mode" in
            dag) args+=(--degree "${DAG_DEGREE:-3}") ;;
            dagcopy) args+=(--degree "$alpha") ;;
        esac
        ./build/bin/gen_dfa "${args[@]}" | tee -a "$LOG"
    fi
    impls=$IMPLS
    if [ -z "$impls" ]; then
        case "$mode" in
            dag|dagcopy) impls="ark-adfa openfst hyperscan libfsm" ;;
            *)           impls="ark openfst hyperscan libfsm" ;;
        esac
    fi
    for impl in $impls; do
        case "$impl" in
            openfst)  run_one openfst ./build/bin/run_openfst "$bin" ;;
            ark-adfa) run_one ark-adfa ./build/bin/bench_ark "$bin" --alg adfa ;;
            *)        run_one "$impl" "./build/bin/bench_$impl" "$bin" ;;
        esac
    done
done
echo "done; run ./summarize.py"
