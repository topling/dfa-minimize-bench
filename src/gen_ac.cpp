// Build the complete Aho-Corasick DFA for ".*(P1|...|Pn)" from a real word
// list, directly, and emit the neutral table.  This is the physical DFA a
// multi-pattern matcher runs: one transition per (state, alphabet byte), fail
// links materialised, hence cyclic.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <queue>
#include <algorithm>
#include <unordered_map>
#include "dfa_table.hpp"

int main(int argc, char** argv) {
    const char* input = nullptr, *out = nullptr;
    bool lower = true;
    uint64_t max_words = 0;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--input") && i+1 < argc) input = argv[++i];
        else if (!strcmp(argv[i], "--out") && i+1 < argc) out = argv[++i];
        else if (!strcmp(argv[i], "--max-words") && i+1 < argc) max_words = strtoull(argv[++i], 0, 10);
        else if (!strcmp(argv[i], "--alphabet") && i+1 < argc) lower = strcmp(argv[++i], "bytes") != 0;
        else { fprintf(stderr, "usage: %s --input LIST --out FILE [--max-words N] [--alphabet lower|bytes]\n", argv[0]); return 1; }
    }
    if (!input || !out) { fprintf(stderr, "usage: %s --input LIST --out FILE\n", argv[0]); return 1; }

    std::vector<std::string> keys;
    FILE* f = fopen(input, "r");
    if (!f) { perror(input); return 1; }
    char* line = nullptr; size_t cap = 0; ssize_t n;
    while ((n = getline(&line, &cap, f)) >= 0) {
        while (n > 0 && (line[n-1]=='\n' || line[n-1]=='\r')) --n;
        std::string s; bool ok = true;
        for (ssize_t i = 0; i < n && ok; ++i) {
            unsigned char c = (unsigned char)line[i];
            if (lower) {
                if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
                if (c >= 'a' && c <= 'z') s.push_back((char)c); else ok = false;
            } else s.push_back((char)c);
        }
        if (!ok || s.empty()) continue;
        keys.push_back(std::move(s));
        if (max_words && keys.size() >= max_words) break;
    }
    free(line); fclose(f);
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    if (keys.empty()) { fprintf(stderr, "no words\n"); return 1; }

    uint8_t remap[256]; memset(remap, 0xFF, sizeof remap);
    uint32_t k = 0;
    if (lower) { k = 26; for (uint32_t c = 0; c < 26; ++c) remap['a'+c] = (uint8_t)c; }
    else {
        bool used[256] = {false};
        for (auto& w : keys) for (unsigned char c : w) used[c] = true;
        for (uint32_t c = 0; c < 256; ++c) if (used[c]) remap[c] = (uint8_t)k++;
    }

    // trie
    std::vector<int32_t> child;      // n * k, -1 = none
    std::vector<uint8_t> term;
    child.assign(k, -1); term.assign(1, 0);
    std::vector<int32_t> path; path.push_back(0);
    std::string prev;
    for (auto& key : keys) {
        size_t lcp = 0;
        while (lcp < prev.size() && lcp < key.size() && prev[lcp] == key[lcp]) ++lcp;
        path.resize(lcp + 1);
        for (size_t d = lcp; d < key.size(); ++d) {
            uint32_t c = remap[(unsigned char)key[d]];
            int32_t p = path.back();
            int32_t v = child[(size_t)p * k + c];
            if (v < 0) {
                v = (int32_t)term.size();
                term.push_back(0);
                child.resize(child.size() + k, -1);
                child[(size_t)p * k + c] = v;
            }
            path.push_back(v);
        }
        term[path.back()] = 1;
        prev = key;
    }
    const uint32_t nstates = (uint32_t)term.size();

    // failure links, BFS order
    std::vector<uint32_t> fail(nstates, 0), bfs; bfs.reserve(nstates);
    std::queue<uint32_t> q;
    for (uint32_t c = 0; c < k; ++c) {
        int32_t v = child[c];
        if (v >= 0) { fail[v] = 0; q.push((uint32_t)v); }
    }
    q.push(0);
    while (!q.empty()) {
        uint32_t u = q.front(); q.pop(); bfs.push_back(u);
        for (uint32_t c = 0; c < k; ++c) {
            int32_t v = child[(size_t)u * k + c];
            if (v < 0) continue;
            uint32_t f = fail[u];
            while (f != 0 && child[(size_t)f * k + c] < 0) f = fail[f];
            int32_t g = (f == 0) ? child[c] : child[(size_t)f * k + c];
            if (g >= 0 && g != v) fail[v] = (uint32_t)g; else fail[v] = 0;
            q.push((uint32_t)v);
        }
    }
    // propagate accepting along fail links (fail is always at a smaller BFS depth)
    for (uint32_t u : bfs) if (u) term[u] = term[u] || term[fail[u]];

    // complete transition table
    DfaTable t; t.n = nstates; t.k = k;
    t.accept = term;
    t.trans.assign((size_t)nstates * k, kNoTrans);
    size_t edges = 0;
    std::vector<uint32_t> stk; stk.push_back(0);
    std::vector<uint8_t> seen(nstates, 0); seen[0] = 1;
    while (!stk.empty()) {
        uint32_t u = stk.back(); stk.pop_back();
        for (uint32_t c = 0; c < k; ++c) {
            uint32_t v;
            int32_t ch = child[(size_t)u * k + c];
            if (ch >= 0) v = (uint32_t)ch;
            else if (u == 0) v = 0;
            else v = t.trans[(size_t)fail[u] * k + c] == kNoTrans ? 0
                     : t.trans[(size_t)fail[u] * k + c];
            t.trans[(size_t)u * k + c] = v;
            ++edges;
            if (!seen[v]) { seen[v] = 1; stk.push_back(v); }
        }
    }
    dfa_save(out, t);
    printf("ac-full words=%zu states=%u labels=%u edges=%zu accepts=%zu\n",
           keys.size(), nstates, k, edges,
           (size_t)std::count(term.begin(), term.end(), (uint8_t)1));
    return 0;
}
