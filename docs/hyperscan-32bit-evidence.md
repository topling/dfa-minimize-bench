# Hyperscan 32-bit state-id test (2026-11-29)

Stock Hyperscan's raw DFA uses `u16 dstate_id_t`, so `ue2::minimize_hopcroft()`
cannot take an automaton above 65,535 live states. A local 32-bit variant was
built to test whether that limit is only a type choice.

Patches under `/data/osc/hyperscan`:

- `src/nfa/rdfa.h`: `typedef u32 dstate_id_t;` (was `u16`); `symbol_t` stays `u16`.
- `src/nfa/mcclellancompile.cpp`, `src/nfa/mcsheng_compile.cpp`: state counters
  and `sherman_limit` widened to `dstate_id_t`.
- `src/nfa/rdfa_merge.cpp`, `src/nfagraph/ng_haig.cpp`: `StateSet` element type
  changed from `u16` to `dstate_id_t`.

Built in `hyperscan/build32`; original 16-bit build untouched. Harness:
`bench_hyperscan.cpp` (built as `build/bin/bench_hyperscan32`) with the 65,535
check replaced by an overflow check.

| input | minimize ms | states out | raw_dfa bytes |
|---|---:|---:|---:|
| 英文词典 | 3,208 | 55,126 | 12,352,832 |
| 中文纠错 | 17,285 | 99,936 | 62,363,728 |
| 标识符 | 420,031 | 676,044 | 248,785,664 |
| 正则 DFA | 35,627 | 135,613 | 147,549,856 |
| 公共后缀表 | 2,248 | 17,315 | 11,082,912 |

Peak extra heap (minimisation): 307.4 MB / 1.79 GB / 3.94 GB / 1.01 GB / 361.6 MB
respectively. Matching memory is `states * (alpha+1) * sizeof(dstate_id_t)`,
i.e. twice the stock 16-bit array.

Conclusion: widening the type makes Hyperscan "work" on these inputs but turns
it into an unusably slow implementation at 10^5–10^6 states; the 16-bit ceiling
is part of its representation design, not a configuration knob.
