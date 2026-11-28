# DFA minimisation: nine implementations on one neutral table

Compares the DFA minimisation performance and memory footprint of nine
implementations:

* **libfsm** — `fsm_minimise()` from <https://github.com/katef/libfsm>
  (the comment in `src/libfsm/minimise.c` says it is Moore's algorithm with
  performance tweaks: equivalence-class partitioning over the label set);
* **topling-ark** — from <https://github.com/topling/topling-ark>:
  `Automata<State32>::graph_dfa_minimize()` (Hopcroft partition refinement,
  `Hopcroft<state_id_t>` + inverse edges) for cyclic DFAs, and
  `Automata<State32>::adfa_minimize()` (topological DAG/suffix-sharing
  minimisation, hashing each state's children) for acyclic DFAs;
* **Hyperscan** — `ue2::minimize_hopcroft(raw_dfa&, const Grey&)` from
  <https://github.com/intel/hyperscan> (`src/nfa/dfa_min.cpp`): Hopcroft with
  per-symbol predecessor lists and a `partitioned_set`;
* **OpenFST** — `fst::Minimize()` from <https://www.openfst.org>
  (`AcceptorMinimize`: Hopcroft's cyclic minimiser, or Revuz's O(e) algorithm
  for acyclic FSTs);
* **Apache Lucene** — `MinimizationOperations.minimize()` and
  `ByteRunAutomaton` (Java);
* **dk.brics.automaton** — `Automaton.minimize()` with `MINIMIZE_HOPCROFT`
  (Java);
* **foma** — `fsm_minimize()` (Apache-2.0);
* **MATA** — Valmari–Lehtinen `minimize_hopcroft()` (MIT);
* **AutomataLib** — `HopcroftMinimizer.minimizePartialDFA()` (Java).

A 32-bit variant of Hyperscan (`dstate_id_t` widened from `u16` to `u32`) is
kept as an experiment in `patches/hyperscan-32bit.patch`; it is not a tenth
production implementation.

All implementations read **the same DFA table file**, so the automata under
test are bit-identical; only the algorithm and its data structures differ.
Every implementation is run through the entry point that matches the
automaton's shape: topling `graph_dfa_minimize` vs `adfa_minimize` for
cyclic vs acyclic; OpenFST's `fst::Minimize()` picks its Hopcroft
(`CyclicMinimizer`) or Revuz (`AcyclicMinimizer`) path automatically from the
FST's `kAcyclic` property; Hyperscan and libfsm have a single entry point each,
which is used for both shapes.

A caveat that shapes the scenarios: Hyperscan's `raw_dfa` uses 16-bit state
ids (`dstate_id_t` in `src/nfa/rdfa.h`, `DEAD_STATE = 0`), so it cannot accept
more than 65,535 live states.  Hyperscan is therefore compared at 25k–60k
states, while the others also run at 1M–2M states.

## Test automata

`gen_dfa` writes a neutral binary table (`src/dfa_table.hpp`): a complete DFA with
`n` states (`0` is the initial state), alphabet `k`, transition table `n*k`
uint32 targets and an accept bitmap.

Every generated automaton is verified to be **fully reachable from state 0
and fully co-reachable** (every state can still reach an accepting state);
`random`/`blowup` are also complete, `dag`/`dagcopy` are partial (missing
edges are stored as the `kNoTrans` sentinel and translated per library).
Therefore the trim step inside libfsm's `fsm_minimise()` (and OpenFST's
`Connect()`) cannot remove anything, and all implementations minimise exactly
the same state set.

Four families (parameters in `run.sh`):

| mode | construction | what it stresses |
|---|---|---|
| `random` | uniformly random complete DFA, ~30% accepting | large random DFAs are almost minimal, so the algorithms must *prove* minimality: many tiny partitions, no merging to exploit |
| `blowup` | random base DFA of `n/c` states, then every base state replaced by `c` copies; copy `i` moves to copy `(i+1) mod c` of the target | the `c` copies of a state are equivalent (acceptance only depends on the base state, the copy index is just path length mod `c`), so the input has `n` states but only `n/c` classes: the algorithm must find and merge huge equivalent blocks. Minimal size = minimal size of the base. |
| `dag` | random layered DAG, edges only from layer `l` to `l+1` on a random `degree`-subset of labels; every last-layer state accepts | acyclic and partial (a complete DFA must be cyclic): the acyclic algorithms must handle missing edges; little merging, so the work is proving states distinguishable |
| `dagcopy` | layered DAG over "types", each type instantiated `c` times; `(l,t,c)` moves on a label to `(l+1, child_type, (c+shift) mod c)` | acyclic **and** merge-heavy: all `c` copies of a type are equivalent, so the minimal automaton is the minimal type automaton (~`1/c` of the input). Stresses the DAG-specific algorithms. |

The blowup DFA is *not* a product of a tiny automaton: the base is a random
DFA of `n/c` states, so the merge structure is genuine.

## Measurement

* `wall_ms` / `cpu_ms`: `clock_gettime(CLOCK_MONOTONIC)` and
  `CLOCK_PROCESS_CPUTIME_ID` around the single minimisation call. Building the
  automaton from the table is **excluded** (both sides get the same table).
* Heap: `libmemtrack.so` is `LD_PRELOAD`ed; it interposes
  `malloc/calloc/realloc/free/memalign/posix_memalign/...`, accounts
  `malloc_usable_size()` bytes and records the peak since `tm_peak_reset()`,
  which the benchmark calls right before the minimisation call.
  `peak_extra_bytes = peak_heap_bytes - heap_before_bytes` is the additional
  heap the algorithm needed on top of the already-built input automaton.
* `rss_peak_extra_kb` is `ru_maxrss` growth across the call (page granularity;
  it can under-report when freed construction memory is reused).
* The tracker was measured to add <1% to libfsm's runtime, so the same
  (tracked) run provides both time and memory numbers.

Build notes: libfsm is compiled from source with `clang -O3 -DNDEBUG`
(`lexer.c`/`parser.c` are not needed and are skipped), using
`patched/minimise.c` instead of the upstream file — a copy with two added
`memset`s that fix an uninitialized-stack read which makes `fsm_minimise()`
fail to merge states on partial DFAs (see
[docs/results.md](docs/results.md#libfsm-partial-dfa-correctness-issue-fixed-locally-for-the-benchmark)).
`PATCH_LIBFSM=0 ./build.sh` builds the unpatched upstream file; topling-ark is used as
the prebuilt release archives of the local checkout
(`build/Linux-x86_64-clang-23.0-bmi2-1/lib_static/*-r.a`, LLVM-23 LTO, `-O3 -DNDEBUG`),
linked with `-flto -fuse-ld=lld`. `HopcroftUseHash()` defaults to `false`
(`HOPCROFT_USE_HASH=1` selects the hash-based initial partition, which the
upstream comment already says is slower).  Hyperscan is linked against the
existing `build/lib/libhs.a` of the local checkout (CMake Release, g++ 13).
OpenFST is taken from Ubuntu's `libfst22` 1.7.9 packages: `build.sh` downloads
the `.deb` files with `apt-get download` (no root) and unpacks them into
`build/openfst`.

## Minimised-DFA size and matching

`./scripts/measure.sh <scenario specs>` re-runs each implementation on a table with
`--compress --match corpus`:

* **size**: each library's native minimised form — topling graph Automata and
  LOUDS via `save_mmap` (disk) and `mem_size()`; topling `VirtualMachineDFA`
  (memory only, no serialiser); OpenFST `VectorFst` in-memory structure (deep-copy heap delta; the `ConstFst` binary is also reported on disk);
  libfsm's in-memory `struct fsm` and its DFA bytecode VM (heap delta, no
  serialiser); Hyperscan's `raw_dfa` (heap delta).
* **matching**: whole-word acceptance over a 20k-word corpus from
  `gen_words` (same corpus for every implementation; the accepted count is a
  cross-check).  Native traversal for topling (graph/LOUDS/VM), libfsm
  (`fsm_vm_match_buffer`; `fsm_exec` is also reported but re-validates the
  whole DFA per call) and Hyperscan (raw table walk); OpenFST has no matcher
  runtime, so a dense transition table is materialised from the minimised FST
  (the embedding pattern).

Two topling-specific details: LOUDS can represent cyclic DFAs in principle, but the
current `build_from` requires the DAG flag (and its `find_first_leaf()` has no
visited set), so LOUDS is built for acyclic inputs only; and
`VirtualMachineDFA` derives its term bits from terark's match-id convention,
so the VM is built from a 512-sigma copy whose accepting states get a
`FULL_MATCH_DELIM` transition into a shared id-1 chain (no DFA state is
changed).  See [docs/results.md](docs/results.md) for the numbers.

## Build and run

`bench_ark --da` also builds topling's `DoubleArrayTrie` from the input trie
(acyclic dictionaries only) and reports its build time, 8-byte-per-state size
and matching speed.  For scales where a dense neutral table is no longer
representable (the full 38.5M-line `/data/wikipedia-title-seq.txt`),
`bench_titles` reads one key per line, builds `Automata<State32>` and
`DoubleArrayTrie` directly, and times whole-key lookup on a sample.

### Additional competitors (docs/extra-competitors-evidence.md)

Three more libraries (in addition to the six above) were built and measured
ad hoc against the same neutral tables: foma (Apache-2.0, `fsm_minimize`), MATA (MIT, Valmari–Lehtinen
`minimize_hopcroft`) and AutomataLib (Java, `HopcroftMinimizer`). Their harnesses
and full results are in `src/bench_foma.cpp`, `src/bench_mata.cpp`,
`src/AutomataLibBench.java` and `docs/extra-competitors-evidence.md`; they are not wired
into `build.sh` because they need external source/jars.

`docs/interactive.html` is a standalone page (no server, no dependencies) that
shows the real-data tables and toggles every metric between absolute values
and multiples of topling; open it directly in a browser.

Two popular Java automaton libraries are measured with `src/bench_java.java`:

* **Apache Lucene** — `MinimizationOperations.minimize()` (Hopcroft; it
  determinizes and totalizes first) and `ByteRunAutomaton` (constructed with
  `isBinary=true`, because our alphabet is bytes, not Unicode codepoints);
* **dk.brics.automaton** — `Automaton.minimize()` with
  `MINIMIZE_HOPCROFT`.

The harness reads the same table and corpus files.  Jars live in `lib/`
(`lucene-core-9.11.1.jar`, `automaton-1.11-8.jar`); `run_java.sh` appends its
lines to the same per-scenario logs.  Timings are best-of-N after two warmup
minimisations; construction is outside the timed region.

Real-world inputs are measured separately: dictionary tries built from real word
lists, RuleDB compiled rule DFAs, Chinese word/correction lists, a
regular-expression DFA, and complete Aho-Corasick DFAs.  See
[docs/results-real.md](docs/results-real.md) for the inputs, all four gates and the
reproduction commands.

Results measured on this machine are in [docs/results.md](docs/results.md); raw run logs
are in `logs/`.

```bash
./build.sh            # libfsm, memtrack, all benchmarks, gen_dfa
./scripts/run.sh              # 6 cyclic + 4 acyclic scenarios, per-shape algorithms
./scripts/measure.sh random-60k-a4:random:60000:4:1:41 ...   # sizes + matching
./scripts/summarize.py        # markdown comparison table
```

Custom scenario: `./scripts/run.sh name:mode:states:alpha:copies:seed`, e.g.

```bash
./scripts/run.sh random-4m-a4:random:4000000:4:1:11
./scripts/run.sh blowup-2m-a8-c8:blowup:2000000:8:8:31
IMPLS="topling openfst" LOG=logs/mine.log ./scripts/run.sh my:blowup:1000000:6:4:7
./scripts/run.sh mydag:dagcopy:2000000:8:8:7     # acyclic: topling-adfa/openfst/hyperscan/libfsm
```

Single runs:

```bash
./build/bin/gen_dfa --mode random --states 1000000 --alpha 4 --seed 11 --out data/r1m_a4.bin
./build/bin/bench_ark       data/r1m_a4.bin             # Hopcroft (cyclic)
./build/bin/bench_ark       data/dag-60k-a4.bin --alg adfa  # adfa_minimize (acyclic)
./build/bin/bench_libfsm    data/r1m_a4.bin
./build/bin/bench_hyperscan data/r1m_a4.bin   # exits 2: >65535 states unsupported
./build/bin/run_openfst     data/r1m_a4.bin   # sets LD_LIBRARY_PATH for libfst.so.22
LD_PRELOAD=./build/libmemtrack.so ./build/bin/bench_ark data/r1m_a4.bin
```

## Caveats

* The comparison is library-entry-point to library-entry-point:
  `fsm_minimise()` also does the trim and the consolidation pass,
  `graph_dfa_minimize()` also does the collapse pass that rebuilds the minimal
  `Automata`, and OpenFST's `Minimize()` first `Connect()`s the FST.  The
  corpora are trim-invariant, so the trimming is a no-op, but rebuilding the
  output automaton is part of each measurement.
* Hyperscan's `ue2::minimize_hopcroft()` rejects automata with more than
  65,535 live states because `raw_dfa::dstate_id_t` is `uint16_t`; the harness
  exits with status 2 and `run.sh` logs the scenario as skipped.  Hyperscan's
  `states_out` is our minimal state count + 1 (its mandatory `DEAD_STATE`).
  It has no partial-DFA representation either: missing edges are routed to
  that dead sink, which turns a DAG into a cyclic automaton.
* topling's `adfa_minimize()` requires an acyclic automaton (it runs a
  topological sort); `bench_ark --alg adfa` checks acyclicity up front and
  exits with status 2 otherwise.  libfsm's `fsm_minimise()` needs the local
  patch above to be correct on partial DFAs; upstream's result on the
  acyclic corpora is not minimal (it merged nearly nothing).
* libfsm's algorithm iterates over *all* labels of the DFA inside each
  equivalence class, so its work grows with the alphabet size; Hopcroft's
  inverse-edge splitting does not have that term in the same way. The
  scenarios therefore vary both `n` and `alpha`.
* Sizes are chosen to be large enough to separate the implementations:
  at 5k states libfsm is already ~16× slower than topling, at 1M states ~800×
  (see [docs/results.md](docs/results.md)).
