// Build a real-world suffix DFA (suffix automaton over a dictionary) with
// topling-ark's CreateSuffixDFA, then dump it to the neutral table.
#include <terark/fsa/automata.hpp>
#include <terark/fsa/suffix_dfa.hpp>

#include <cstdio>
#include <cstring>
#include <memory>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>
#include <algorithm>

#include "dfa_table.hpp"
using namespace terark;

int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s WORDS OUT.bin [--max-words N]\n", argv[0]); return 1; }
    const char* list = argv[1];
    const char* out = argv[2];
    uint64_t max_words = 0;
    for (int i = 3; i + 1 < argc; ++i)
        if (!strcmp(argv[i], "--max-words")) max_words = strtoull(argv[i+1], 0, 10);

    Automata<State32> dfa;
    FILE* f = fopen(list, "r");
    if (!f) { perror(list); return 1; }
    char* line = nullptr; size_t cap = 0; ssize_t n; uint64_t nw = 0;
    std::string key;
    while ((n = getline(&line, &cap, f)) >= 0) {
        while (n > 0 && (line[n-1] == '\n' || line[n-1] == '\r')) --n;
        key.clear();
        for (ssize_t i = 0; i < n; ++i) {
            unsigned char c = line[i];
            if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
            if (c >= 'a' && c <= 'z') key.push_back((char)c);
            else { key.clear(); break; }
        }
        if (key.empty()) continue;
        dfa.add_word(key);
        if (max_words && ++nw >= max_words) break;
    }
    free(line); fclose(f);
    CreateSuffixDFA(dfa);

    // reachable from 0, co-reachable to accept
    size_t N = dfa.total_states();
    std::vector<size_t> order; std::unordered_map<size_t,uint32_t> id;
    std::queue<size_t> q;
    std::vector<std::pair<uint32_t,uint32_t>> edges;
    auto visit = [&](size_t s) {
        auto r = id.emplace(s, (uint32_t)id.size());
        if (r.second) { order.push_back(s); q.push(s); }
        return r.first->second;
    };
    visit(0);
    while (!q.empty()) {
        size_t s = q.front(); q.pop();
        dfa.for_each_move(s, [&](size_t t, auchar_t ch) {
            uint32_t v = visit(t);
            edges.emplace_back(id[s], v);
        });
    }
    size_t NA = order.size();
    std::vector<uint32_t> cnt(NA+1, 0), adj;
    for (auto& e : edges) ++cnt[e.second+1];
    for (size_t i = 0; i < NA; ++i) cnt[i+1] += cnt[i];
    adj.resize(cnt[NA]);
    { std::vector<uint32_t> pos(cnt.begin(), cnt.end()-1);
      for (auto& e : edges) adj[pos[e.second]++] = e.first; }
    std::vector<uint8_t> keep(NA, 0); std::vector<uint32_t> stk;
    for (uint32_t u = 0; u < NA; ++u) if (dfa.is_term(order[u])) { keep[u]=1; stk.push_back(u); }
    while (!stk.empty()) { uint32_t v = stk.back(); stk.pop_back();
        for (uint32_t i = cnt[v]; i < cnt[v+1]; ++i) if (!keep[adj[i]]) { keep[adj[i]]=1; stk.push_back(adj[i]); } }

    std::vector<uint32_t> newid(NA, 0xFFFFFFFFu); uint32_t n2 = 0;
    for (uint32_t u = 0; u < NA; ++u) if (keep[u]) newid[u] = n2++;
    bool used[256] = {false};
    for (uint32_t u = 0; u < NA; ++u) if (keep[u])
        dfa.for_each_move(order[u], [&](size_t t, auchar_t ch) {
            if (keep[id[t]]) used[(size_t)ch & 255] = true; });
    uint32_t labmap[256]; memset(labmap, 0xFF, sizeof labmap);
    uint32_t k = 0; for (uint32_t c = 0; c < 256; ++c) if (used[c]) labmap[c] = k++;
    DfaTable t; t.n = n2; t.k = k; t.accept.assign(n2, 0);
    t.trans.assign((size_t)n2 * k, kNoTrans);
    size_t nedges = 0, terms = 0;
    for (uint32_t u = 0; u < NA; ++u) if (keep[u]) {
        uint32_t nu = newid[u];
        if (dfa.is_term(order[u])) { t.accept[nu] = 1; ++terms; }
        dfa.for_each_move(order[u], [&](size_t v0, auchar_t ch) {
            uint32_t v = id[v0];
            if (!keep[v]) return;
            t.trans[(size_t)nu * k + labmap[(size_t)ch & 255]] = newid[v];
            ++nedges;
        });
    }
    dfa_save(out, t);
    printf("%s words=%llu states=%u (automata %zu) labels=%u edges=%zu terms=%zu\n",
           list, (unsigned long long)nw, n2, N, k, nedges, terms);
    return 0;
}
