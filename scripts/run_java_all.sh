#!/bin/bash
cd "$(dirname "$0")/.." || exit 1
./scripts/run_java.sh real-domains    data/real-domains.bin    data/real-domains.words    lucene 8g 2
./run_java.sh real-dict       data/real-dict.bin       data/real-dict.words       lucene 8g 2
./run_java.sh real-zh-words   data/real-zh-words.bin   data/real-zh-words.words   lucene 8g 2
./run_java.sh real-paths      data/real-paths.bin      data/real-paths.words      lucene 12g 1
./run_java.sh real-dict-huge  data/real-dict-huge.bin  data/real-dict-huge.words  lucene 12g 1
./run_java.sh real-zh-correct data/real-zh-correct.bin data/real-zh-correct.words lucene 16g 1
./run_java.sh real-identifiers data/real-identifiers.bin data/real-identifiers.words lucene 20g 1
./run_java.sh real-domains    data/real-domains.bin    data/real-domains.words    brics 8g 1
./run_java.sh real-zh-words   data/real-zh-words.bin   data/real-zh-words.words   brics 12g 1
echo ALL-JAVA-DONE
