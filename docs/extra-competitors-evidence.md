# Extra competitors — evidence (2026-11-29)

Two additional implementations were built and measured against the same neutral
DFA tables. Nothing in the article was changed yet.

## foma

- Source: https://github.com/mhulden/foma (commit `80b8d657`, 2026-11-08), Apache-2.0.
- API used: `fsm_construct_*` + `fsm_minimize()` (Hopcroft; falls back to
  Brzozowski when `hopcroft-min` is 0).
- Harness: `bench_foma.cpp` (links `libfoma.a`); state numbering shifted by one
  because foma reserves state 0 as an epsilon start. foma's minimiser adds a
  sink state, so `states_out` is expected to be input-language minimum + 1.

| input | states in | states out | ms | peak RSS |
|---|---:|---:|---:|---:|
| 英文词典 | 318,510 | 55,126 | 190 | 69 MB |
| 中文纠错 | 458,345 | 99,936 | 318 | — |
| 标识符 | 1,903,294 | 676,044 | 1,839 | 694 MB |
| 维基标题 2M | 19,530,829 | 6,244,053 | 23,896 | 6.7 GB |
| 公共后缀表 | 86,825 | 17,315 | 19 | 56 MB |
| 正则 DFA | 135,612 | 135,613 | 2,694 | — |

## AutomataLib (LearnLib)

- Source: Maven `net.automatalib` 13.0.0 (automata-api, automata-core,
  automata-util, automata-commons-util, automata-commons-smartcollections).
- API used: `HopcroftMinimizer.minimizePartialDFA(CompactDFA, Alphabet)`.
- Harness: `AutomataLibBench.java`; JVM `-Xmx24g`, best of 3 timed runs after
  warmup.

| input | states in | states out | ms | peak RSS |
|---|---:|---:|---:|---:|
| 英文词典 | 318,510 | 55,125 | 471 | 617 MB |
| 中文纠错 | 458,345 | 99,935 | 3,264 | — |
| 标识符 | 1,903,294 | 676,043 | 9,649 | 4.99 GB |
| 公共后缀表 | 86,825 | 17,314 | 504 | 788 MB |
| 正则 DFA | 135,612 | 135,612 | 2,225 | — |
| 维基标题 2M | 19,530,829 | — | — | fails: `NegativeArraySizeException` in `HopcroftInitializers` |

AutomataLib cannot handle the 2M-title table: its partition-refinement arrays
overflow Java's integer array size. Smaller inputs work and match the expected
state counts.

## MATA

- Source: https://github.com/VeriFIT/mata (commit `c1d78d93`, 2026-10-15), MIT.
- API used: `mata::nfa::Nfa::trim()` + `mata::nfa::algorithms::minimize_hopcroft()`
  (Valmari–Lehtinen minimisation of partial DFAs).
- Harness: `bench_mata.cpp`.

| input | states in | states out | ms | peak RSS |
|---|---:|---:|---:|---:|
| 英文词典 | 318,510 | 55,125 | 591 | 411 MB |
| 中文纠错 | 458,345 | 99,935 | 900 | — |
| 标识符 | 1,903,294 | 676,043 | 3,997 | 3.13 GB |
| 公共后缀表 | 86,825 | 17,314 | 91 | 169 MB |
| 正则 DFA | 135,612 | 135,612 | 12,331 | — |
| 维基标题 2M | 19,530,829 | 6,244,052 | 45,475 | 32.4 GB |

The 2M-title run completed with 45.5 s inside the timed window and 6,244,052
output states; an earlier run of the same input took 72 min end-to-end (table
load + NFA construction) and peaked at 32.4 GB RSS.

## Candidates rejected without measurement

- **Vcsn / Vaucanson** — real Hopcroft implementation
  (`minimize-hopcroft.hh`, `hopcroft_tag`), but a heavy C++/Python stack
  (Boost, generated parsers); not practical to build for this pass.
  https://www.lrde.epita.fr/dload/vcsn/2.2/vcsn.htmldir/a00146.html
- **Rust regex-automata** — production Hopcroft/Moore minimization, but it
  minimizes while constructing a regex DFA; no API to feed an arbitrary neutral
  DFA table. https://docs.rs/regex-automata
- **RE2** — DFA engine, no DFA-minimization entry point.
- **Vectorscan** — Hyperscan fork, same 16-bit DFA state limit.
- **rishenco/hopcroft, jainam1995/Regular-Expression-to-minimized-DFA** —
  educational implementations, not maintained libraries.
- **FAdo (Python)** — has Hopcroft/Revuz, but Python state overhead is not
  viable at 10^5–10^7 states.
