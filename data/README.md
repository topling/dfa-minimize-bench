# Benchmark inputs

The neutral DFA tables (`*.bin`) and their corpora (`*.words`) are the exact
files used by the harnesses.  A table is `n` states, `k` symbols, the accept
bitmap and the `n*k` transition table; a corpus is 20,000 keys.

## Committed here (each file < 100 MB)

| file | source | size |
|---|---|---:|
| `real-dict.bin` / `.words` | Debian `wamerican-large` dictionary trie | 33 MB |
| `real-domains.bin` / `.words` | Public Suffix List rule DFA | 44 MB |
| `public_suffix_list.dat` | publicsuffix.org | 338 KB |
| `american-english-large.txt` | Debian `wamerican-large` word list | 1.6 MB |

## Reproduced locally (not committed)

GitHub rejects files over 100 MB, so the larger article inputs are kept out of
the repository.  Rebuild them with:

```bash
./scripts/reproduce-inputs.sh
```

| file | source | size |
|---|---|---:|
| `real-zh-correct.bin` | `query-correction.txt` | 224 MB |
| `real-identifiers.bin` | ToplingDB sources | 465 MB |
| `real-wiki-2m.bin` | English Wikipedia titles (2M sample) | 4.4 GB |
| `real-samples.bin` | `samples.bigdfa` (built from `samples.regex`) | 127 MB |

`real-samples.bin` is just above the per-file limit; it is generated from
`topling-core/tools/regex/samples.bigdfa` with `real2table-core`.
7d2835d57ccb62d9fe212e2e44fbc68f244e52ee9be60971dfd9c8b0c407c1a7  data/real-dict.bin
8b244cbec539b591c856b250f3614f95fd8ecebd6fe9c07626069274a32a2be0  data/real-domains.bin
e2ec22b08f0ea2104c850e8d52be113ec3729621696356b7436e96ca67ec6837  data/public_suffix_list.dat
7722e490a1575058326569c778fcb8e93b3cf866452c0f54bfd1c22817ad5a90  data/american-english-large.txt

## Raw text sources

| file | source |
|---|---|
| `american-english-large.txt` / `american-english-huge.txt` | Debian word lists |
| `samples.regex` | the 30 regular expressions compiled into `samples.bigdfa` |
| `public_suffix_list.dat` / `real-domains.txt` | publicsuffix.org rules |
| `zh-correct.txt` / `zh-words.txt` | Chinese correction / word lists |
| `real-identifiers.txt` | identifiers extracted from ToplingDB sources |
| `real-paths.txt` | path strings |
| `real-wiki.txt` / `real-wiki-2m.txt` | English Wikipedia title samples |

Only the 2M-title sample (`real-wiki-2m.txt`) is used; the full
`enwiki-titles.gz` dump is not an input and is not committed.

The `.bin` tables are encoded from these text sources with `real2table` /
`real2table-core`; `.words` corpora come from `gen_words`.
