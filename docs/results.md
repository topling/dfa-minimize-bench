<!-- Archive: synthetic/AC families, kept for reference; the article quotes real-data sections only. -->

# Results — DFA minimisation across four libraries, split by automaton shape

Environment: WSL2, x86-64, 64 cores (all runs single-threaded), release builds.
Time is the minimisation call only (building the automaton is excluded); all
implementations read the same DFA table file.  Heap is the peak incremental
heap above the already-built input automaton, measured by the `LD_PRELOAD`
tracker.

## Which algorithm each side runs, per shape

| impl | cyclic DFA (complete) | acyclic DFA (partial) |
|---|---|---|
| topling-ark | `graph_dfa_minimize()` — Hopcroft, waiting set + smaller-half split | `adfa_minimize()` — DAG/suffix-sharing minimisation (topological, hash on children) |
| OpenFST | `fst::Minimize()` → `AcceptorMinimize` → `CyclicMinimizer` (Hopcroft) | `fst::Minimize()` → `AcyclicMinimizer` (Revuz, O(e)), chosen automatically from the `kAcyclic` property |
| Hyperscan | `ue2::minimize_hopcroft()` — Hopcroft, per-symbol predecessor lists | same call (no acyclic specialisation; it cannot represent partial DFAs) |
| libfsm | `fsm_minimise()` — Moore partition refinement over the label set | same call |

The acyclic inputs are partial by construction (a complete DFA with at least
one label is necessarily cyclic), and every implementation's own entry point is
used as-is.  Ark's generic Hopcroft is also run on the acyclic inputs as a
comparison row (`topling`), since it is correct there too; `topling-adfa` is its
specialised algorithm for that shape.

Builds: libfsm from source (clang 23, `-O3 -DNDEBUG`, **plus the local
partial-DFA fix described at the end**); topling-ark prebuilt clang-23 LTO
release archives; Hyperscan local CMake Release `libhs.a` (g++ 13);
OpenFST Ubuntu 24.04 `libfst22` 1.7.9 (g++ 13).

## Cyclic DFAs, 1M–2M states

| scenario | in → out | topling (Hopcroft) | OpenFST (Hopcroft) | Hyperscan | libfsm (Moore) |
|---|---:|---:|---:|---:|---:|
| random α=4 | 1,000,000 → 1,000,000 | **1.65 s / 66 MiB** | 8.55 s / 236 MiB | n/a | 1357 s / 200 MiB |
| blowup ×4 α=4 | 1,000,000 → 250,000 | **0.76 s / 58 MiB** | 6.91 s / 261 MiB | n/a | 321 s / 57 MiB |
| blowup ×8 α=8 | 2,000,000 → 250,000 | **3.28 s / 184 MiB** | 21.95 s / 858 MiB | n/a | 1285 s / 239 MiB |

Hyperscan cannot run at these sizes (`raw_dfa::dstate_id_t` is `uint16_t`, so
≤ 65,535 live states).  At 60k the four-way cyclic results are:

| scenario | in → out | topling | OpenFST | Hyperscan | libfsm |
|---|---:|---:|---:|---:|---:|
| random α=4 | 60,000 → 60,000 | **26.5 ms** | 258.7 (9.8×) | 347.4 (13.1×) | 3183.6 (120×) |
| blowup ×4 α=4 | 60,000 → 15,000 | **19.9 ms** | 257.0 (12.9×) | 158.2 (7.9×) | 651.0 (32.7×) |
| blowup ×4 α=8 | 60,000 → 15,000 | **35.0 ms** | 436.7 (12.5×) | 281.6 (8.0×) | 2076.2 (59.3×) |

Scaling of complete random DFAs (α=4): libfsm grows ~4.1× per doubling of the
state count (quadratic), the three Hopcroft implementations ~2.2–2.8×.  Heap
per state: topling ~69 B, OpenFST ~247 B, libfsm ~210 B, Hyperscan ~270 B (at 60k).

## Acyclic DFAs, 60k – 2M states

`dag` is a random layered partial DFA (59,048 states, few merges: → 59,045);
`dagcopy` is a layered DAG of "types" with 8 provably equivalent copies per
type (58,513 → 7,306 at 60k; 992,401 → 124,044 at 1M; 1,909,905 → 238,728 at
2M).  All implementations return identical state counts (Hyperscan +1 for its
mandatory dead state), and libfsm was checked against its own
`fsm_minimise_test_oracle`.

| scenario | in → out | topling-adfa | topling (Hopcroft) | OpenFST (Revuz) | Hyperscan | libfsm (Moore) |
|---|---:|---:|---:|---:|---:|---:|
| dag-60k α=4 | 59,048 → 59,045 | **11.9 ms / 1.9 MiB** | 19.5 ms / 3.2 MiB | 148.9 ms / 1.8 MiB | 345.0 ms / 24.3 MiB | 2435.9 ms / 11.9 MiB |
| dagcopy-60k α=8 ×8 | 58,513 → 7,306 | **8.1 ms / 1.1 MiB** | 28.0 ms / 5.6 MiB | 196.7 ms / 8.0 MiB | 164.1 ms / 23.1 MiB | 1349.5 ms / 7.3 MiB |
| dagcopy-1M α=8 ×8 | 992,401 → 124,044 | **0.28 s / 18 MiB** | 0.66 s / 94 MiB | 4.31 s / 139 MiB | n/a | 328 s / 119 MiB |
| dagcopy-2M α=8 ×8 | 1,909,905 → 238,728 | **1.13 s / 36 MiB** | 1.98 s / 176 MiB | 11.29 s / 261 MiB | n/a | 1114 s / 234 MiB |

Observations:

* The acyclic specialisation pays off for topling: `adfa_minimize` is **1.6–3.4×
  faster** and uses **4–5× less peak heap** than its own Hopcroft
  (`graph_dfa_minimize`) on the same DAGs.  The gap grows with the merge
  factor: one hash-based bottom-up pass over children replaces a full
  partition refinement plus an output rebuild.
* OpenFST also switches to Revuz automatically (the run logs
  `input_acyclic=1`); it is 10–25× slower than topling-adfa and 7× heavier in
  heap, because it works on a general `VectorFst` with per-state maps.
* Hyperscan has no acyclic path: it materialises missing edges as its dead
  sink (making the automaton cyclic again) and runs Hopcroft, ~20× slower
  than topling-adfa and ~20× heavier in heap.
* libfsm's Moore refinement is 166–1169× slower than topling-adfa on these
  automata, and its cost grows quadratically.

## libfsm partial-DFA correctness issue (fixed locally for the benchmark)

On the first `dagcopy` run, `fsm_minimise()` merged almost nothing (58,513 →
58,477) while topling, OpenFST and Hyperscan all returned 7,306.  libfsm's own
reference implementation, `fsm_minimise_test_oracle()` (Hopcroft & Ullman
table-filling), returns 7,306 as well, so the shipped algorithm was wrong on
this input.

Root cause: in `src/libfsm/minimise.c`, `try_partition()` looks up each state's
destination on the label being tested.  When a state has **no edge** for that
label, the function takes the "dead state" branch but leaves the output array
`first_dst_label_set` / `cur_label_set` **uninitialized**, and then
`label_sets_match()` compares those stack-garbage arrays.  On a complete DFA
every state has every edge, so the branch is never taken and the bug is
invisible; on a partial DFA (all acyclic DFAs, by definition) it suppresses
valid merges.  The result is compiler/stack dependent: the same tiny input
(3 states, two equivalent accepting leaves) gives 3→3 with clang and 3→2 under
gcc+ASan.

For the benchmark, `patched/minimise.c` is a copy of the upstream file with
exactly two added `memset(..., 0x00, ...)` calls on those dead-state branches
(`PATCH_LIBFSM=0` builds the unpatched upstream file).  With the patch,
`fsm_minimise()` agrees with the oracle and with the other three
implementations on every generated acyclic automaton; the complete-DFA
(cyclic) results are unaffected.

The unpatched numbers are not meaningful for the acyclic family, so the tables
above use the patched build; the `libfsm` timing is therefore the cost of
libfsm's algorithm, not of its upstream bug.

## Reproduce

```bash
./build.sh                 # libfsm (patched minimise.c), topling, hyperscan, openfst, memtrack
./run.sh                   # 6 cyclic + 4 acyclic scenarios, correct mechanism per mode
./sweep.sh 4 11 25000 50000 100000 200000 400000
./summarize.py logs/raw.log
```

`run.sh` accepts `name:mode:states:alpha:copies:seed` scenario specs; the mode
selects the implementations (`dag`/`dagcopy` → `topling-adfa openfst hyperscan
libfsm`, otherwise `topling openfst hyperscan libfsm`).  `IMPLS=...` overrides.
Raw per-run lines are in `logs/raw.log`; the generated table is
`logs/table.md`.

## Minimised DFA size

Measured after each library's own minimisation, in that library's native form.
"disk" is the library's own serialised artifact; "mem" is retained heap when
the library has no serialiser.  Ark's VM instruction count and LOUDS node
count are not DFA state counts (the VM state count includes its match-id
chain; LOUDS nodes include cross-edge copies), so bytes/state is only shown
for the graph representations.

Ark's LOUDS representation also handles cyclic DFAs (a cross edge points back to
an already-visited node); the current `build_from` requires the DAG flag and
uses `find_first_leaf()` (no visited set, so a complete DFA loops), which is why
the LOUDS numbers here are acyclic-only. The VM works for both shapes.  Ark's VM needs terark's match-id convention (its term bit means
"has match ids"), so it is built from a 512-sigma copy of the minimised
automaton in which every accepting state gets a `FULL_MATCH_DELIM` transition
into a shared chain encoding id 1; this changes no DFA state, only adds the
5-state id chain.

| scenario (states out) | representation | size | notes |
|---|---:|---:|---|
| random 1M (1,000,000) | topling automata | 28.0 MB disk / 28 B/state | native graph DFA |
| | topling vm | 21.2 MB mem (5.30M instr, 4 B each) | bytecode |
| | openfst vectorfst | 76.0 MB disk | `VectorFst::Write` |
| | openfst constfst | 84.0 MB disk | `ConstFst::Write` |
| | libfsm fsm | 233.2 MB mem (233 B/state) | in-memory (no serialiser) |
| | libfsm vm | 22.6 MB mem (22.6 B/state) | DFA bytecode VM |
| blowup×4 1M (250,000) | topling automata | 7.0 MB (28 B/state) | |
| | topling vm | 5.3 MB (1.32M instr) | |
| | openfst vectorfst / constfst | 19.0 / 21.0 MB | |
| | libfsm fsm / vm | 58.3 / 5.63 MB (233 / 22.5 B/state) | |
| blowup×8 2M (250,000, α=8) | topling automata | 11.0 MB (44 B/state) | |
| | topling vm | 9.3 MB (2.33M instr) | |
| | openfst vectorfst / constfst | 35.0 / 37.0 MB | |
| | libfsm fsm / vm | 98.3 / 11.56 MB (393 / 46.3 B/state) | |
| dagcopy 1M (124,044) | topling automata | 5.46 MB (44 B/state) | acyclic |
| | topling **louds** | 3.77 MB mem / 3.77 MB disk (992k nodes) | LOUDS-compressed |
| | topling vm | 4.61 MB (1.15M instr) | |
| | openfst vectorfst / constfst | 17.4 / 18.4 MB | |
| | libfsm fsm / vm | 48.8 / 5.74 MB (393 / 46.3 B/state) | |
| dagcopy 2M (238,728) | topling automata | 10.5 MB (44 B/state) | |
| | topling **louds** | 7.46 MB mem / disk (1.91M nodes) | |
| | topling vm | 8.87 MB (2.22M instr) | |
| | openfst vectorfst / constfst | 33.4 / 35.3 MB | |
| | libfsm fsm / vm | 94.1 / 11.24 MB (394 / 47.1 B/state) | |

The four implementations at 60k (all can run at this size):

| scenario | topling automata | topling vm | topling louds | openfst vec/const | hyperscan raw_dfa | libfsm fsm | libfsm vm |
|---|---:|---:|---:|---:|---:|---:|---:|
| random 60k (60,000) | 1.68 MB | 1.27 MB | – (cyclic) | 4.56 / 5.04 MB | 7.68 MB | 14.05 MB | 1.34 MB |
| blowup 60k (15,000) | 420 KB | 318 KB | – | 1.14 / 1.26 MB | 1.92 MB | 3.51 MB | 321 KB |
| dag 60k (59,045) | 1.42 MB | 1.01 MB | 551 KB | 3.54 / 4.02 MB | 7.56 MB | 13.85 MB | 986 KB |
| dagcopy 60k (7,306) | 321 KB | 267 KB | 196 KB | 1.02 / 1.08 MB | 940 KB | 2.89 MB | 314 KB |

Takeaways: the compressed topling forms are the smallest by a wide margin (LOUDS
3.1–3.9 B per node on DAGs, VM 4 B per instruction); OpenFST's FST binaries
are 2.5–3.2× larger than topling's graph form (3.5–3.8× larger than topling's VM); libfsm's in-memory DFA is ~234 B/state
(8× topling), its own VM is comparable to topling's (16–43 B/state); Hyperscan's raw
DFA is large in memory (128 B/state) because every state owns a
`std::vector` per symbol.

## Matching performance

Whole-word acceptance over a 20k-word corpus generated from the same DFA
(~15 bytes/word, ~65% accepted).  Every implementation agrees on the accepted
count (`accepted=` in the logs).  Numbers are ns per key; MB/s in parentheses.

| scenario | topling automata | topling vm | topling louds | openfst table¹ | hyperscan | libfsm vm | libfsm `fsm_exec`² |
|---|---:|---:|---:|---:|---:|---:|---:|
| random 60k | 493 (30) | 358 (42) | – | **123 (122)** | 363 (41) | 420 (36) | 18,710,575 |
| blowup 60k | 345 (43) | 291 (52) | – | **59 (255)** | 226 (66) | 353 (42) | 3,932,303 |
| dag 60k | 383 (39) | 198 (76) | 684 (22) | **87 (171)** | 281 (53) | 347 (43) | 14,352,362 |
| dagcopy 60k | 304 (48) | 251 (58) | 698 (21) | **52 (278)** | 189 (77) | 442 (33) | 3,657,902 |

Large automata (Hyperscan is limited to 65,535 states; libfsm is present but
only viable through its DFA VM — `fsm_exec` would need O(states) per key):

| scenario | topling automata | topling vm | topling louds | openfst table | libfsm vm |
|---|---:|---:|---:|---:|---:|
| random 1M | 1697 (8.9) | 966 (15.6) | – | **266 (56.5)** | 837 (18.0) |
| blowup 1M | 641 (23.5) | 429 (35.1) | – | **124 (121)** | 829 (18.2) |
| blowup 2M α=8 | 906 (16.6) | 570 (26.4) | – | **164 (92)** | 1169 (12.9) |
| dagcopy 1M | 557 (27.0) | 418 (36.1) | 1167 (12.9) | **119 (127)** | 747 (20.2) |
| dagcopy 2M | 589 (22.9) | 407 (33.1) | 1231 (10.9) | **126 (107)** | 1021 (13.2) |

libfsm's `fsm_exec` on the same automata measures 4.3e8 ns/key (random 1M),
1.1e8 (blowup 1M), 1.8e8 (blowup 2M), 8.9e7 (dagcopy 1M) and 1.8e8 ns/key
(dagcopy 2M) on 50-word slices — the per-invocation `fsm_all(fsm, fsm_isdfa)`
validation dominates completely.

¹ OpenFST has no general-purpose matcher runtime; the table row is a dense
`states × labels` transition table materialised from the minimised FST — what
an engine embedding OpenFST would use.  Ark/hyperscan/libfsm rows are each
library's own traversal code.
² `fsm_exec()` calls `fsm_all(fsm, fsm_isdfa)` on **every** invocation, i.e.
it re-validates the whole DFA per key, so its cost is O(states) per key
(measured on a 2,000-word slice); libfsm's intended fast path is its DFA VM,
which is the `libfsm vm` column.

Takeaways: the dense table wins on raw speed but costs the most space
(OpenFST is 3.5–6.5× larger than topling's VM/LOUDS).  Ark's VM is the fastest
*compressed* representation (2.4–2.8× faster than LOUDS, 1.3–2× faster than
its own graph DFA).  LOUDS trades 2–4× size for 2–3× slower matching than the
graph form.  libfsm's VM matches topling's VM within ~1.1–2.1× and is the smaller
of the two on acyclic inputs, while its graph interpreter is two orders of
magnitude slower because of the per-call validation.  libfsm's in-memory fsm
is the largest representation of all (233–394 B/state).

Raw lines: `logs/raw-size-match-60k.log`, `logs/raw-size-match-large.log`
(produced by `./measure.sh <scenario specs>`).
