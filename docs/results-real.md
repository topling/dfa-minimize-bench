<!-- Archive: the article quotes only the real-data sections; synthetic AC rows are kept for reference. -->

# Real-world DFAs: the same four gates on production shapes

The synthetic families in `results.md` test the algorithms, but they are not
what a product sees.  This file repeats the measurement on DFAs taken from
real data and real rule sets.  Every input is converted to the same neutral
table (`real2table` / `gen_dfa --mode words`), trimmed once (reachable and
co-reachable) and handed to every implementation byte for byte.

## Inputs

| name | source | states | labels | edges | shape |
|---|---|---:|---:|---:|---|
| dict | Debian `wamerican-large`, 130,503 distinct lowercased words → trie | 318,510 | 26 | 318,509 | acyclic |
| dict-huge | Debian `wamerican-huge`, 277,646 words → trie | 642,248 | 26 | 642,247 | acyclic |
| zh-words | topling-ark `nlp/data` Chinese words, 24,504 entries | 120,432 | 72 | 120,431 | acyclic |
| zh-correct | `query-correction.txt` right-hand side, 100,000 phrases | 458,345 | 127 | 458,344 | acyclic |
| ac-274k | RuleDB `word_rule_with_id` compiled DFA | 274,180 | 165 | 274,179 | acyclic |
| word-comb | RuleDB `word_combination` compiled DFA | 88,008 | 146 | 88,007 | acyclic |
| ac-41k | RuleDB `word_rule_with_id-cmp-es` | 40,768 | 138 | 40,767 | acyclic |
| ac-20k | RuleDB `near-many` | 20,551 | 70 | 20,550 | acyclic |
| qihoo360 | RuleDB `qihoo360` | 2,677 | 94 | 2,676 | acyclic |
| near-dist | RuleDB `near-dist-complex` | 4,785 | 71 | 4,784 | acyclic |
| regex | topling-core `tools/regex/samples.bigdfa` (regular-expression DFA) | 135,612 | 244 | 22,935,610 | cyclic |
| ac-en-full | complete Aho-Corasick DFA over the 130,503-word dictionary (`gen_ac`) | 318,510 | 26 | 8,281,260 | cyclic |
| ac-zh-full | complete AC DFA over the 24,504 Chinese words | 120,432 | 72 | 8,671,104 | cyclic |
| ac-small | complete AC DFA over 4,977 dictionary words | 14,122 | 26 | 367,172 | cyclic |
| identifiers | 300,000 distinct C/C++ identifiers from the ToplingDB tree → trie | 1,903,294 | 63 | 1,903,293 | acyclic |
| paths | 38,401 file paths under toplingdb / topling-ark → trie | 734,222 | 98 | 734,221 | acyclic |
| domains | public suffix list, 10,507 domain rules → trie | 86,825 | 130 | 86,824 | acyclic |
| wiki | 118,709 sampled English Wikipedia titles (lowercased ASCII) → trie | 1,753,559 | 59 | 1,753,558 | acyclic |
| wiki-2m | 2,000,000 sampled Wikipedia titles (every 19th line) → trie | 19,530,829 | 59 | 19,530,828 | acyclic |

Labels are the distinct byte values that actually occur, remapped to `0..k-1`
(topling and libfsm use a 256-state alphabet, Hyperscan 257; the Regex DFA has 320
symbols upstream, 244 of which occur).  Hyperscan additionally cannot hold
more than 65,535 live states, so it appears only below that line.

## Gate 2: minimisation time (ms).  Output state count is identical for topling,
OpenFST, libfsm and Hyperscan (Hyperscan +1 for its dead state).

| input | in → out | topling adfa | OpenFST | libfsm | Hyperscan |
|---|---:|---:|---:|---:|---:|
| dict | 318,510 → 55,125 | **35.6** | 858.3 | 3,852.9 | — |
| dict-huge | 642,248 → 94,956 | **120.0** | 1,733.5 | 10,362.7 | — |
| zh-words | 120,432 → 37,580 | **11.6** | 316.7 | 6,897.9 | — |
| zh-correct | 458,345 → 99,935 | **33.6** | 1,386.3 | 56,163.6 | — |
| ac-274k | 274,180 → 94,578 | **35.9** | 779.4 | 45,505.3 | — |
| word-comb | 88,008 → 37,012 | **7.8** | 249.8 | 6,217.7 | — |
| ac-41k | 40,768 → 19,822 | **4.9** | 138.9 | 1,320.8 | 984.8 |
| ac-20k | 20,551 → 7,102 | **1.5** | 39.2 | 303.3 | 351.6 |
| near-dist | 4,785 → 2,497 | **0.5** | 9.8 | 33.0 | 62.6 |
| qihoo360 | 2,677 → 1,453 | **0.3** | 4.9 | 15.9 | 41.5 |
| regex (cyclic) | 135,612 → 135,612 | **856.0** | 10,366.1 | 11,163.4 | — |
| ac-en-full (cyclic) | 318,510 → 79,959 | 52,330.6 | **6,867.5** | 41,593.3 | — |
| ac-zh-full (cyclic) | 120,432 → 47,523 | 25,516.2 | **5,474.6** | 19,430.6 | — |
| ac-small (cyclic) | 14,122 → 4,860 | 130.6 | 193.6 | 80.6 | **50.1** |
| identifiers | 1,903,294 → 676,043 | **204.3** | 9,746.1 | 418,259.7 | — |
| paths | 734,222 → 383,174 | **50.7** | 2,434.0 | 41,235.2 | — |
| domains | 86,825 → 17,314 | **4.9** | 170.9 | 1,194.1 | — |
| wiki | 1,753,559 → 841,885 | **253.3** | 11,453.1 | > 1,800,000 (timeout) | — |
| wiki-2m | 19,530,829 → 6,244,052 | **3,849.4** | 135,398.2 | — | — |

Peak extra heap during minimisation (MB), same tier as the time table:

| input | topling | OpenFST | libfsm |
|---|---:|---:|---:|
| dict | 7.3 | 13.4 | 15.0 |
| zh-correct | 9.1 | 18.9 | 19.9 |
| identifiers | 38.1 | 76.2 | 80.8 |
| domains | 1.9 | 3.8 | 3.8 |
| paths | 16.6 | 27.6 | 33.6 |
| regex (cyclic) | 187.7 | 643.3 | 90.1 |
| wiki-2m | 460.7 | 795.3 | — |

Memory × time product of the same runs (peak extra heap × wall time, MB·s):

| input | topling | OpenFST | libfsm |
|---|---:|---:|---:|
| dict | 0.26 | 11.50 | 57.92 |
| dict-huge | 1.76 | 48.35 | 313.37 |
| zh-words | 0.03 | 1.51 | 35.91 |
| zh-correct | 0.31 | 26.26 | 1,115.54 |
| paths | 0.84 | 67.28 | 1,385.09 |
| identifiers | 7.79 | 722.80 | 33,775.41 |
| domains | 0.01 | 0.65 | 4.42 |
| regex (cyclic) | 160.65 | 6,668.68 | 1,005.87 |
| wiki-2m | 1,773.0 | 107,689.0 | — |

The acyclic inputs are DAGs, so topling runs `adfa_minimize` (bottom-up suffix
merging).  The regex DFA is cyclic and already minimal; topling runs its Hopcroft
(`graph_dfa_minimize`), and all three implementations agree on 135,612.

## Gate 3: size after minimisation (bytes).  topling graph/VM/LOUDS, OpenFST
vector/const FST on disk, libfsm fsm (graph) and VM.

| input | topling graph | topling LOUDS | topling VM | OpenFST vec disk | OpenFST vec mem | OpenFST const | libfsm fsm | libfsm VM |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| dict | 932,104 | **315,330** | 738,668 | 2,618,430 | 6,930,240 | 3,059,429 | 9,714,288 | 725,696 |
| dict-huge | 1,674,040 | **596,595** | 1,336,572 | 4,684,002 | — | 5,443,649 | 17,798,864 | 1,334,656 |
| zh-words | 469,876 | **136,206** | 344,348 | 1,396,242 | — | 1,696,881 | 5,764,784 | 328,064 |
| zh-correct | 1,378,020 | **449,002** | 1,023,772 | 4,037,942 | 11,769,648 | 4,837,421 | 15,444,496 | 1,007,616 |
| ac-274k | 1,024,648 | **273,299** | 706,496 | 3,176,618 | — | 3,933,241 | 12,540,768 | 650,576 |
| word-comb | 394,720 | **101,819** | 259,700 | 1,227,714 | — | 1,523,809 | 5,194,768 | 243,296 |
| ac-41k | 200,484 | **49,037** | 123,640 | 634,394 | — | 792,969 | 2,643,552 | 114,944 |
| ac-20k | 94,684 | **27,092** | 68,840 | 274,634 | — | 331,449 | 1,024,560 | 59,632 |
| near-dist | 25,620 | **6,198** | 15,764 | 80,910 | — | 100,885 | 334,576 | 15,136 |
| qihoo360 | 14,516 | **3,506** | 8,776 | 46,302 | — | 57,925 | 182,960 | 8,480 |
| regex (cyclic) | 96,919,884 | — | **5,717,788** | 368,597,170 | 378,888,224 | 369,682,065 | 93,350,480 | 9,281,968 |
| ac-en-full (cyclic) | 9,275,244 | — | **3,082,700** | 34,222,518 | — | 34,862,189 | 34,401,456 | 4,327,024 |
| ac-zh-full (cyclic) | 14,827,176 | — | **3,371,004** | 55,316,838 | — | 55,697,021 | 48,925,536 | 5,226,304 |
| ac-small (cyclic) | 563,760 | — | 140,664 | 2,080,146 | — | 2,119,025 | 2,015,360 | 214,880 |
| identifiers | 6,979,096 | **1,891,475** | 4,521,236 | 22,314,454 | 74,194,304 | 27,722,797 | 90,988,464 | 4,409,072 |
| paths | 3,330,728 | **739,001** | 1,831,240 | 11,220,474 | — | 14,285,865 | — | — |
| domains | 204,244 | 57,004 | 138,340 | 628,730 | 1,965,808 | 767,241 | 2,667,968 | 134,688 |
| wiki | 7,584,664 | **1,838,086** | 4,525,708 | 25,464,798 | — | 32,199,877 | > 1,800,000 (timeout) | — |
| wiki-2m | 63,893,316 | **18,205,303** | 40,088,828 | 204,449,538 | 633,096,448 | 254,401,953 | — | — |

`OpenFST vec mem` is a deep-copy heap delta of the minimised `VectorFst` (six article inputs); the disk column is the serialized `.fst` file.

LOUDS is acyclic-only in this build (upstream builder requires the DAG flag);
the regex row has no LOUDS column.  LOUDS is quoted per LOUDS node
(122,305 nodes for `dict`), topling VM per 4-byte instruction.

## Gate 4: whole-word matching, ns/key (20,000-key corpus per input; medians, ±30%)

| input | topling graph | topling LOUDS | topling VM | OpenFST table | — | — | Hyperscan | libfsm VM |
|---|---:|---:|---:|---:|---:|---:|
| dict | 74.4 | 335.8 | 139.7 | **28.7** | — | — | — | 229.4 |
| dict-huge | 75.7 | 269.2 | 110.6 | **29.6** | — | — | — | 212.6 |
| zh-words | 90.4 | 365.5 | 136.3 | **54.4** | — | — | — | 332.7 |
| zh-correct | 56.5 | 288.3 | 107.8 | **25.4** | — | — | — | 196.8 |
| ac-274k | 85.6 | 195.8 | 99.7 | **55.1** | — | — | — | 258.3 |
| word-comb | 50.8 | 164.0 | 71.1 | **29.9** | — | — | — | 219.3 |
| ac-41k | 66.9 | 203.6 | 73.6 | **51.7** | — | — | 55.7 | 166.8 |
| ac-20k | 78.6 | 216.0 | 86.1 | **30.6** | — | — | 84.5 | 208.0 |
| near-dist | 86.8 | 309.4 | 113.1 | **35.5** | — | — | 112.0 | 164.1 |
| qihoo360 | 58.2 | 194.8 | 73.2 | **37.2** | — | — | 53.0 | 182.6 |
| regex (cyclic) | 377.5 | — | 203.7 | **89.2** | — | — | — | 385.6 |
| ac-en-full (cyclic) | 345.2 | — | 233.0 | 67.5 | — | — | — | 882.4 |
| ac-zh-full (cyclic) | 1117.1 | — | 470.2 | **185.9** | — | — | — | 1218.9 |
| ac-small (cyclic) | 205.2 | — | 130.5 | 32.1 | — | — | 42.9 | 281.1 |
| identifiers | 89.1 | 307.6 | 107.5 | **70.9** | — | — | — | 365.0 |
| paths | 94.0 | 563.6 | 140.8 | **87.6** | — | — | — | 222.2 |
| domains | 64.6 | 247.0 | 83.3 | **32.0** | — | — | — | 234.9 |
| wiki | 92.4 | 503.7 | 136.1 | 196.8 | — | — | — | timeout |
| wiki-2m | 120.1 | 536.6 | 138.9 | **96.7** | — | — | — | — |

libfsm's graph interpreter (`fsm_exec`) is 2.4 ms–186 s per key on these
inputs and is omitted; its DFA VM is the comparable entry point, as in
`results.md`.

For the dense/complete inputs topling also has a `DenseDFA` representation (the
form `samples.bigdfa` itself is stored in).  It is built from the minimised
graph, not used for minimisation:

| input | DenseDFA bytes | DenseDFA ns/key | topling VM ns/key |
|---|---:|---:|---:|
| ac-zh-full | 6,420,508 | 370.0 | 465.6 |
| ac-en-full | 8,070,544 | 341.3 | 283.0 |
| ac-small | 731,704 | 192.5 | 130.5 |
| regex | 48,798,384 | 150.1 | 203.7 |

On the Chinese AC and the regex DFA DenseDFA beats the VM (1.27–1.36×); on
the 26-label English AC it does not (341 vs 283 ns/key) — the per-state sparse
encoding costs an indirection where the VM's fixed 4-byte instructions stay
cheaper.  Which topling representation is best is therefore a property of the
shape, not a constant.  OpenFST's expanded table is
faster still (186–235 ns/key on the AC) at 8.6× the bytes.

## What the real data says

1. **Real trie-shaped DFAs have enormous suffix sharing.**  Dictionary and
   rule DFAs shrink to 15–49% of their input (mostly 15–35%): 642,248 →
   94,956, 458,345 → 99,935, 274,180 → 94,578.  Prefix-heavy dictionaries
   with little suffix sharing compress less: Wikipedia titles 48%, file paths
   52%.  This is the workload `adfa_minimize` is built for: one bottom-up pass
   over a DAG.
2. **The gap grows with sharing and with state count.**  On the same inputs
   topling is 14–48× faster than OpenFST and 53–2,050× faster than libfsm.  The
   ratio is not a constant: libfsm's Moore refinement re-walks the graph on
   every partition pass, so heavily shared DAGs punish it hardest
   (`zh-correct`: 56.2 s vs 33.6 ms; `identifiers`: 418.3 s vs 204 ms,
   and Wikipedia titles exceed the 30-minute cap).
3. **A compiled regex DFA is already minimal.**  `samples.bigdfa` (135,612
   states, 22.9M edges) comes out unchanged from all three; the work is
   proving minimality, and topling does it in 0.9 s against 10.4 s / 11.2 s.
4. **Representation dominates output size.**  LOUDS is 1.8–2.7 bytes per node
   on every acyclic input (315 KB for the 318k-state dictionary trie);
   OpenFST's vector FST is 29–48 bytes per state, libfsm's graph 117–187.
   On the dense regex DFA the same split is 5.7 MB (topling VM) vs 369 MB
   (OpenFST) vs 93 MB (libfsm graph).
5. **Hyperscan's ceiling is its representation.**  Under 65,535 live states it
   participates (`ac-41k`, `ac-20k`, `qihoo360`, `near-dist`), and there it is
   1.2–1.6× slower than OpenFST's table and within 1.3–1.8× of topling's VM; at
   the 10^5–10^6 states of real dictionaries and rule sets it cannot.
6. **On complete dense cyclic DFAs the ordering flips.**  The AC full DFAs
   have every transition present (8.28M edges over 26 labels for the English
   dictionary), so they exercise Hopcroft's cyclic path rather than
   `adfa_minimize`.  There OpenFST's `CyclicMinimizer` is faster than topling's
   `graph_dfa_minimize`: 5.5 s vs 25.5 s on the Chinese AC DFA, 6.9 s vs
   52.3 s on the English one.  Shape decides
   the algorithm, and on the cyclic/dense shape the constant factors of the
   Hopcroft implementation are what separate the two — topling's advantage is
   specifically the acyclic, suffix-sharing case.
   Minimisation itself runs on the graph (`Automata<State32>`); topling has no
   VM-level minimiser.  The VM is topling's deployable representation for this
   shape, and that is the fair size/matching comparison: 3.37 MB and
   470 ns/key (Chinese AC) against libfsm's VM 5.23 MB / 1218.9 ns/key and
   OpenFST's materialised table 55.3 MB / 185.9 ns/key.  The graph figures
   (14.8 MB, 1117 ns/key) are the intermediate, not the product.
7. **Point matching: dense table wins on speed, loses on bytes.**  OpenFST's
   expanded table is 25–55 ns/key on every real input, but costs 30–70× the
   bytes of LOUDS/VM.  topling's VM is the fastest compressed representation
   (71–140 ns/key), 1.4–3.3× faster than LOUDS, which pays rank/select per
   byte.

## Reproduce

```
./build.sh                     # builds real2table-core, gen_dfa, four benches
./build/bin/gen_dfa --mode words --input data/american-english-large.txt --out data/real-dict.bin
./build/bin/gen_dfa --mode words --input data/american-english-huge.txt  --out data/real-dict-huge.bin
./build/bin/gen_dfa --mode words --alphabet bytes --input data/zh-words.txt   --out data/real-zh-words.bin
./build/bin/gen_dfa --mode words --alphabet bytes --input data/zh-correct.txt --out data/real-zh-correct.bin
./build/bin/real2table-core <RuleDB content.ac.dfa> data/real-ac-274k.bin
./build/bin/real2table-core /data/osc/topling-core/tools/regex/samples.bigdfa data/real-samples.bin
./build/bin/gen_words --table <table> --out <table>.words --words 20000 --seed 5
./measure-real.sh <name> <table> <words> adfa|hopcroft
DENSE=1 ./measure-real.sh <name> <table> <words> hopcroft  # also build topling DenseDFA
./summarize-real.py
```

`real2table` (clang archive) covers DenseDFA and Automata inputs; `real2table-core`
(topling-core g++ archive) additionally loads VirtualMachineDFA inputs, whose
roots are `get_root(m_dfa_cluster_num..num_roots)`.  RuleDB rule-set DFAs with
more than one root are union automata and are skipped: they are not a single
initial-state DFA.  71 of the 133 `.dfa` files under
`doc-rule/tests/output` are multi-root; 62 are single-root and converted.

## Java libraries: Lucene and brics

Two popular JVM automaton libraries are measured with the same neutral tables:

* **Apache Lucene** 9.11.1 — `MinimizationOperations.minimize()` (Hopcroft;
  determinizes and totalizes first) and `ByteRunAutomaton` built with
  `isBinary=true` (our alphabet is bytes, not Unicode codepoints).
* **dk.brics.automaton** 1.11-8 — `Automaton.minimize()` with
  `MINIMIZE_HOPCROFT`.

`bench_java.java` reads `DFA table` and `DFAWORD1` corpus directly, runs two
warmup minimisations and then times the minimisation call only (construction is
outside the timed region), best of N.  Matching uses the minimised automaton
and the same corpus; the accepted count is the cross-check.

Results are appended to the per-scenario logs as `impl=lucene` / `impl=brics`.
Both libraries allocate per-state/per-symbol Java objects inside their
Hopcroft implementation, and Lucene's minimiser totalises the partial DFA
first, so sparse dictionary tries are their worst case; brics did not complete
the 318k-state dictionary within 600 s.

### Measured so far

| input | states in → out | Lucene ms | Lucene peak heap | Lucene repr | Lucene ns/key | Lucene MB·s | brics ms | brics peak heap | brics MB·s |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| domains | 86,825 → 17,314 | 6,008.6 | 2,181.5 MB | 0.46 MB | 103.6 | 13,107 | 30,779.6 | 1,563.1 MB | 48,110 |
| dict | 318,510 → 55,125 | 10,282.6 | 1,815.0 MB | 2.11 MB | 77.9 | 18,662 | > 600,000 (timeout) | — | — |
| dict-huge | 642,248 → 94,956 | 25,974.9 | 2,634.6 MB | 3.80 MB | 115.4 | 68,435 | — | — | — |
| zh-words | 120,432 → 37,580 | 8,015.0 | 1,705.7 MB | 1.05 MB | 159.5 | 13,672 | 39,762.2 | 1,497.4 MB | 59,533 |
| zh-correct | 458,345 → 99,935 | 160,533.5 | 7,394.8 MB | 3.18 MB | 93.4 | 1,187,100 | — | — | — |
| paths | 734,222 → 383,174 | 133,131.6 | 8,140.4 MB | 8.77 MB | 293.2 | 1,083,700 | — | — | — |
| identifiers | 1,903,294 → 676,043 | 181,863.1 | 12,637.3 MB | 16.35 MB | 311.7 | 2,298,200 | — | — | — |

The accepted counts match the C++ implementations (domains 17,589; dict 19,424;
zh-words 18,047), and the output state counts are identical.  The re-measured
runs add `peak_extra_bytes`, `mem_bytes` (Lucene `ramBytesUsed()`; brics
retained heap after GC) and `rss_peak_kb`.

## topling DA trie (fastest dictionary lookup)

The double-array trie is built from the input trie (`--da`), not from the
minimised DFA; it is the representation topling uses for fast whole-key lookup on
acyclic dictionaries.  Build time is a separate pass; `mem_bytes` is the
8-byte-per-state table.

| input | build ms | DA states | DA bytes | matching ns/key | accepted |
|---|---:|---:|---:|---:|---:|
| dict | 20.8 | 322,872 | 2,582,976 | 28.3 | 19,424 |
| dict-huge | 43.1 | 649,972 | 5,199,776 | 31.6 | 19,421 |
| zh-words | 7.4 | 122,900 | 983,200 | 46.3 | 18,047 |
| zh-correct | 38.0 | 460,155 | 3,681,240 | 38.0 | 18,185 |
| paths | 45.3 | 735,363 | 5,882,904 | 102.7 | 6,687 |
| identifiers | 165.7 | 1,914,856 | 15,318,848 | 50.6 | 18,046 |
| domains | 5.7 | 88,112 | 704,896 | 35.5 | 17,589 |
| wiki | 157.1 | 1,762,263 | 14,098,104 | 75.9 | 15,837 |
| wiki-2m | 3,090.6 | 19,621,753 | 156,974,024 | 102.5 | 16,556 |
| wiki-full | 137,380.1 | 207,027,122 | 1,656,216,976 | 2,763.6 | 100,022 (sample) |

On dictionaries and identifiers this is the fastest matching representation
measured (28–103 ns/key), ahead of topling's graph (85–119), OpenFST's table
(29–197) and libfsm's VM (197–365).  At the 15M-state Wikipedia trie OpenFST's
table edges it out (96.7 vs 102.5 ns/key).  It loses to
OpenFST's table on `zh-correct`, `paths` and `domains` (25.4 / 87.6 / 32.0),
where the dense table's two-index lookup wins.  The trie can only represent
acyclic dictionaries, has no suffix sharing, and costs 8 bytes per state.

## Full Wikipedia titles (38,508,221 keys)

At this scale the dense neutral table is not representable, so `bench_titles`
feeds the line-per-key file directly to topling's builders:

* `Automata<State32>` trie: 205,562,992 states, build 74.0 s;
* `DoubleArrayTrie`: 207,027,122 states, 1,656,216,976 bytes, build 123.3 s;
* whole-key lookup on a 100,022-key sample: 2,763.6 ns/key, all accepted;
* peak RSS 8.1 GB.

Hyperscan (65,535 states), libfsm (quadratic) and the JVM libraries cannot
reach this scale; OpenFST is already at 111 s / 5 GB for 14.96M states, so a
205M-state run was not attempted.  This is the representation/algorithm ceiling
the article talks about.

## trie_dfa_minimize: Hopcroft over the trie's reverse edges

A trie is itself a reverse DFA: every non-root state has exactly one parent
edge, so the predecessor set Hopcroft needs can be read from that edge instead
of building a full reverse adjacency.  `--alg trie` calls
`trie_dfa_minimize()`; the input must be a trie.

| input | trie ms | trie peak heap | DA-driven ms | DA peak heap | graph ms | graph peak heap | adfa ms | adfa peak heap |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| dict | 35.7 | 8.5 MB | 33.5 | 6.1 MB | 52.6 | 10.2 MB | 29.1 | 7.3 MB |
| identifiers | 309.8 | 47.5 MB | 380.6 | 32.5 MB | 409.0 | 60.9 MB | 204.3 | 38.1 MB |
| paths | 57.2 | 19.8 MB | 62.2 | 14.0 MB | — | — | 50.7 | 16.6 MB |
| zh-words | 25.7 | 3.1 MB | 8.2 | 2.2 MB | — | — | 11.6 | 2.4 MB |
| wiki-2m | — | — | — | — | — | — | 3,849.4 | 460.7 MB |

The reverse-DFA path is 1.1–1.5× faster and uses 16–24% less peak heap than
generic `graph_dfa_minimize`, but the bottom-up `adfa_minimize` is still
20%–2× faster: the parent edge removes one cost of the general algorithm, not
the specialised route.

`DoubleArrayTrie::trie_dfa_minimize(Au2&)` does not materialise the reverse
array at all: the Hopcroft refine callback reads `parent()` and
`state - parent.child0()` on demand.  The output pass also avoids DA's slow
`for_each_move`: it walks the reverse edges child -> parent once and writes
`group(parent) --ch--> group(child)` for every state, so every transition is
emitted in one O(n) pass (assertions use `TERARK_ASSERT_LT`).  Peak heap is
6.1 / 32.5 / 14.0 / 2.2 MB vs 8.5 / 47.5 / 19.8 / 3.1 MB for the
precomputed-`inv` Automata path (25-32% lower).  Time: 33.5 / 380.6 / 62.2 /
8.2 ms vs 35.7 / 309.8 / 57.2 / 25.7 ms — faster on the dictionary and on
`zh-words`, 9-23% slower on identifiers and paths; against `adfa_minimize`
(29.1 / 204.3 / 50.7 / 11.6 ms) it wins only on `zh-words`.  Same output state
counts (55,125 / 676,043 / 383,174 / 37,580).

## Extended competitors (2026-11-29)

Same neutral tables, same corpora. foma = Apache-2.0 `fsm_minimize`; MATA =
MIT `minimize_hopcroft`; AutomataLib = Maven 13.0.0 `HopcroftMinimizer`;
Hyperscan32 = local Hyperscan with `dstate_id_t` widened from `u16` to `u32`
(see `hyperscan-32bit-evidence.md`).

### Minimisation time (ms)

| input | foma | MATA | AutomataLib | Hyperscan32 |
|---|---:|---:|---:|---:|
| dict | 190 | 591 | 471 | 3,208 |
| zh-correct | 318 | 900 | 3,264 | 17,285 |
| identifiers | 1,839 | 3,997 | 9,649 | 420,031 |
| wiki-2m | 23,896 | 45,475 | — | — |
| domains | 19 | 91 | 504 | 2,248 |
| regex | 2,694 | 12,331 | 2,225 | 35,627 |

### Peak extra heap (MB)

| input | foma | MATA | AutomataLib | Hyperscan32 |
|---|---:|---:|---:|---:|
| dict | 55.1 | 56.2 | 97.5 | 307.4 |
| zh-correct | 79.5 | 80.9 | 546.5 | 1,790.0 |
| identifiers | 329.3 | 360.9 | 1,217.5 | 3,940.1 |
| wiki-2m | 3,378.9 | 3,603.2 | — | — |
| domains | 15.2 | 14.6 | 120.1 | 361.6 |
| regex | 550.9 | 3,290.6 | 412.6 | 1,008.8 |

### Memory structure size (bytes)

| input | foma | MATA | AutomataLib | Hyperscan32 |
|---|---:|---:|---:|---:|
| dict | 1,958,384 | 12,035,664 | 6,473,728 | 12,352,832 |
| zh-correct | 2,846,784 | 18,555,984 | 68,786,632 | 62,363,728 |
| identifiers | 14,205,920 | 102,263,952 | 186,002,832 | 248,785,664 |
| wiki-2m | 129,524,640 | 937,070,784 | — | — |
| domains | 429,216 | 2,878,432 | 18,383,072 | 11,082,912 |
| regex | 366,985,344 | 1,657,001,904 | 135,286,384 | 147,549,856 |

### Whole-word matching (ns/key)

| input | foma | MATA | AutomataLib | Hyperscan32 |
|---|---:|---:|---:|---:|
| dict | 21.0 | 355.2 | 132.1 | 49.0 |
| zh-correct | 25.0 | 303.0 | 143.4 | 56.4 |
| identifiers | 57.5 | 577.7 | 235.2 | 122.5 |
| wiki-2m | 101.8 | 1,023.7 | — | — |
| domains | 29.8 | 314.5 | 180.8 | 67.1 |
| regex | 80.4 | 1,372.4 | 393.3 | 118.0 |

foma and OpenFST matching figures use a materialised dense transition table
(`states * alphabet * 4` bytes), not the output structure above; the size table
is the minimised FSM/FST/NFA/CompactDFA memory.
