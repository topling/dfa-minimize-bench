// Shared, neutral DFA table format. Both benchmarks (libfsm / topling-ark)
// read the exact same file, so the automata under test are bit-identical.
#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

struct DfaTable {
    uint32_t n = 0;               // number of states, state 0 is the initial state
    uint32_t k = 0;               // alphabet size, labels are 0 .. k-1
    std::vector<uint8_t> accept;  // size n
    std::vector<uint32_t> trans;  // size n*k; kNoTrans means "no outgoing edge"
};

// Acyclic (DAG) automata are necessarily partial: a complete DFA with at least
// one label has a cycle (a sink state would need an outgoing edge).  Missing
// transitions are stored as this sentinel and translated per library:
// libfsm/ark/openfst simply omit the edge; Hyperscan's raw_dfa has no partial
// representation, so the harness maps it to its DEAD_STATE sink.
static const uint32_t kNoTrans = 0xFFFFFFFFu;

static const char kDfaMagic[8] = {'D', 'F', 'A', 'T', 'B', 'L', '1', '\0'};

inline void dfa_save(const char* path, const DfaTable& t) {
    FILE* f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    uint32_t hdr[4] = {0, 0, 0, 0};
    if (fwrite(kDfaMagic, 1, 8, f) != 8 ||
        fwrite(&t.n, 4, 1, f) != 1 ||
        fwrite(&t.k, 4, 1, f) != 1 ||
        fwrite(hdr, 4, 1, f) != 1) { perror("write"); exit(1); }
    std::vector<uint8_t> rec(4 + 4 * (size_t)t.k);
    for (uint32_t s = 0; s < t.n; ++s) {
        uint32_t acc = t.accept[s];
        memcpy(rec.data(), &acc, 4);
        memcpy(rec.data() + 4, &t.trans[(size_t)s * t.k], 4 * (size_t)t.k);
        if (fwrite(rec.data(), 1, rec.size(), f) != rec.size()) { perror("write"); exit(1); }
    }
    fclose(f);
}

inline DfaTable dfa_load(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    char magic[8];
    uint32_t hdr[1] = {0};
    DfaTable t;
    if (fread(magic, 1, 8, f) != 8 || memcmp(magic, kDfaMagic, 8) ||
        fread(&t.n, 4, 1, f) != 1 || fread(&t.k, 4, 1, f) != 1 ||
        fread(hdr, 4, 1, f) != 1) {
        fprintf(stderr, "%s: bad DFA table header\n", path); exit(1);
    }
    t.accept.resize(t.n);
    t.trans.resize((size_t)t.n * t.k);
    std::vector<uint8_t> rec(4 + 4 * (size_t)t.k);
    for (uint32_t s = 0; s < t.n; ++s) {
        if (fread(rec.data(), 1, rec.size(), f) != rec.size()) {
            fprintf(stderr, "%s: truncated at state %u\n", path, s); exit(1);
        }
        uint32_t acc;
        memcpy(&acc, rec.data(), 4);
        t.accept[s] = acc != 0;
        memcpy(&t.trans[(size_t)s * t.k], rec.data() + 4, 4 * (size_t)t.k);
    }
    fclose(f);
    return t;
}
