// Generate a matching corpus for a DFA table: a mix of accepted words and
// words that walk off the automaton.  Every benchmark implementation reads the
// same corpus and must agree on the accepted count (the languages are equal
// after minimisation, so this is also a cross-check).
//
// File format: "DFAWORD1", uint32 count, then per word uint16 len + bytes.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "dfa_table.hpp"

int main(int argc, char** argv) {
    const char* table = nullptr;
    const char* out = nullptr;
    uint64_t nwords = 200000;
    uint32_t seed = 1, minlen = 6, maxlen = 24;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--table") table = next();
        else if (a == "--out") out = next();
        else if (a == "--words") nwords = strtoull(next(), nullptr, 10);
        else if (a == "--seed") seed = (uint32_t)strtoul(next(), nullptr, 10);
        else if (a == "--minlen") minlen = (uint32_t)strtoul(next(), nullptr, 10);
        else if (a == "--maxlen") maxlen = (uint32_t)strtoul(next(), nullptr, 10);
        else { fprintf(stderr, "usage: %s --table T --out WORDS [--words N]\n", argv[0]); return 1; }
    }
    if (!table || !out) { fprintf(stderr, "usage: %s --table T --out WORDS\n", argv[0]); return 1; }

    DfaTable t = dfa_load(table);
    std::mt19937_64 rng(((uint64_t)seed << 32) ^ 0x2545F4914F6CDD1Dull);

    auto walk = [&](std::vector<uint8_t>& w, uint32_t len) -> uint32_t {
        w.clear();
        uint32_t st = 0;
        for (uint32_t j = 0; j < len; ++j) {
            // pick a random label that has an outgoing edge
            uint32_t c, tries = 0;
            do {
                c = (uint32_t)(rng() % t.k);
                if (++tries > 4 * t.k) return st;  // dead end (DAG leaf)
            } while (t.trans[(size_t)st * t.k + c] == kNoTrans);
            w.push_back((uint8_t)c);
            st = t.trans[(size_t)st * t.k + c];
        }
        return st;
    };

    FILE* f = fopen(out, "wb");
    if (!f) { perror(out); return 1; }
    fwrite("DFAWORD1", 1, 8, f);
    uint32_t cnt = (uint32_t)nwords;
    fwrite(&cnt, 4, 1, f);

    std::vector<uint8_t> w;
    uint64_t total_bytes = 0, accepted = 0;
    for (uint64_t i = 0; i < nwords; ++i) {
        uint32_t len = minlen + (uint32_t)(rng() % (maxlen - minlen + 1));
        uint32_t st = walk(w, len);
        if ((i & 1) == 0 && !t.accept[st]) {
            // half of the corpus should be accepted: retry, then extend
            for (int k = 0; k < 64 && !t.accept[st]; ++k) {
                st = walk(w, len);
            }
            while (!t.accept[st] && w.size() < (size_t)4 * maxlen) {
                uint32_t c = 0;
                bool found = false;
                for (uint32_t tries = 0; tries < 4 * t.k; ++tries) {
                    c = (uint32_t)(rng() % t.k);
                    if (t.trans[(size_t)st * t.k + c] != kNoTrans) { found = true; break; }
                }
                if (!found) break;
                w.push_back((uint8_t)c);
                st = t.trans[(size_t)st * t.k + c];
            }
        }
        uint16_t l = (uint16_t)w.size();
        fwrite(&l, 2, 1, f);
        fwrite(w.data(), 1, l, f);
        total_bytes += l;
        if (l && t.accept[st]) ++accepted;
    }
    fclose(f);
    printf("corpus words=%llu bytes=%llu accepted=%llu\n",
           (unsigned long long)nwords, (unsigned long long)total_bytes,
           (unsigned long long)accepted);
    return 0;
}
