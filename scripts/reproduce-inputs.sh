#!/bin/bash
# Rebuild the article's neutral tables and 20k-word corpora from committed sources.
set -euo pipefail
cd "$(dirname "$0")/.." || exit 1
./build.sh

# dictionary / Chinese / identifiers / wiki sample -> neutral tables
./build/bin/gen_dfa --mode words --input data/american-english-large.txt --out data/real-dict.bin
./build/bin/gen_dfa --mode words --alphabet bytes --input data/zh-correct.txt --out data/real-zh-correct.bin
./build/bin/gen_dfa --mode words --alphabet bytes --input data/real-identifiers.txt --out data/real-identifiers.bin
./build/bin/gen_dfa --mode words --alphabet bytes --input data/real-wiki-2m.txt --out data/real-wiki-2m.bin

# public suffix rules -> trie DFA
./build/bin/build_suffix data/real-domains.txt data/real-domains.bin

# regex DFA: compile samples.regex with topling-core, then encode the neutral table
TOPLING_CORE=${TOPLING_CORE:-/data/osc/topling-core}
if [ -x "$TOPLING_CORE/tools/regex/regex_build" ]; then
  (cd "$TOPLING_CORE/tools/regex" && ./regex_build -O samples.bigdfa samples.regex)
  ./build/bin/real2table-core "$TOPLING_CORE/tools/regex/samples.bigdfa" data/real-samples.bin
else
  echo "skip real-samples.bin: build $TOPLING_CORE/tools/regex/regex_build first" >&2
fi

# one corpus per table
for t in data/real-{dict,zh-correct,identifiers,wiki-2m,domains,samples}.bin; do
  [ -f "$t" ] && ./build/bin/gen_words --table "$t" --out "${t%.bin}.words" --words 20000 --seed 5
done
