#!/bin/bash
cd "$(dirname "$0")/.." || exit 1
# Run the Java harness on a real table and append the benchmark lines to its log.
set -u
name=$1; table=$2; words=$3; impl=$4; mem=${5:-10g}; runs=${6:-3}
log=logs/real-$name.log
echo "=== scenario=$name impl=$impl" >> "$log"
timeout 1800 java -Xmx$mem -cp build/java:lib/lucene-core-9.11.1.jar:lib/automaton-1.11-8.jar \
    bench_java "$impl" "$table" "$words" "$runs" >> "$log" 2>&1
rc=$?
[ $rc -ne 0 ] && echo "impl=$impl rc=$rc" >> "$log"
