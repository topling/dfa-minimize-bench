// Convert a real serialized DFA (terark BaseDFA format) into the neutral table.
//
// The DFA is trimmed first (reachable from the root and co-reachable to an
// accept state), matching what the minimisers see after their own trims; edges
// to trimmed states become missing transitions.  Labels actually used are
// remapped to 0..k-1 (the libraries have different native alphabets: ark 256,
// Hyperscan 257, libfsm 256), so the emitted automaton is an isomorphic copy
// over a compact alphabet.
#include <terark/fsa/fsa.hpp>
#include <terark/fsa/dfa_mmap_header.hpp>
#include <terark/fsa/nfa.hpp>
#include <terark/bitmap.hpp>
#include <terark/fsa/virtual_machine_dfa.hpp>
#include <terark/util/autofree.hpp>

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
    if (argc < 3) { fprintf(stderr, "usage: %s IN.dfa OUT.bin [--max-states N]\n", argv[0]); return 1; }
    const char* in = argv[1];
    const char* out = argv[2];
    uint64_t max_states = 0;
    for (int i = 3; i + 1 < argc; ++i)
        if (!strcmp(argv[i], "--max-states")) max_states = strtoull(argv[i+1], 0, 10);

    std::unique_ptr<BaseDFA> d(BaseDFA::load_from(fstring(in)));
    if (!d) { fprintf(stderr, "%s: load failed\n", in); return 1; }
    const size_t nil = d->v_nil_state();
    std::vector<size_t> roots;
    if (auto vm = dynamic_cast<const VirtualMachineDFA*>(&*d)) {
        for (size_t i = vm->m_dfa_cluster_num; i < vm->num_roots(); ++i)
            roots.push_back(vm->get_root(i));
    } else if (d->v_state_move(0, 258) != nil) {
        size_t r = 0;
        while (nil != (r = d->v_state_move(r, 258))) roots.push_back(r);
    } else {
        roots.push_back(0);
    }
    if (roots.size() != 1) {
        fprintf(stderr, "%s: %zu roots, unsupported\n", in, roots.size()); return 2;
    }
    const size_t root = roots[0];
    const size_t sigma = d->get_sigma();
    AutoFree<CharTarget<size_t> > mv(sigma);

    // forward reachable
    std::unordered_map<size_t, uint32_t> id;
    std::vector<size_t> order;
    std::queue<size_t> q;
    auto visit = [&](size_t s) {
        auto r = id.emplace(s, (uint32_t)id.size());
        if (r.second) { order.push_back(s); q.push(s); }
        return r.first->second;
    };
    visit(root);
    while (!q.empty()) {
        size_t s = q.front(); q.pop();
        size_t c = d->get_all_move(s, mv);
        for (size_t i = 0; i < c; ++i) visit(mv[i].target);
    }
    const size_t n_all = order.size();

    // co-reachable: reverse BFS from accepting states
    std::vector<uint32_t> cnt(n_all + 1, 0);
    std::vector<std::pair<uint32_t,uint32_t>> edges; // (from,to)
    for (uint32_t u = 0; u < n_all; ++u) {
        size_t c = d->get_all_move(order[u], mv);
        for (size_t i = 0; i < c; ++i) {
            edges.emplace_back(u, id[mv[i].target]);
            ++cnt[id[mv[i].target] + 1];
        }
    }
    for (uint32_t i = 0; i < n_all; ++i) cnt[i+1] += cnt[i];
    std::vector<uint32_t> pos(cnt.begin(), cnt.end() - 1), adj(cnt[n_all]);
    for (auto& e : edges) adj[pos[e.second]++] = e.first;
    std::vector<uint8_t> keep(n_all, 0);
    std::vector<uint32_t> stk;
    for (uint32_t u = 0; u < n_all; ++u)
        if (d->v_is_term(order[u])) { keep[u] = 1; stk.push_back(u); }
    while (!stk.empty()) {
        uint32_t v = stk.back(); stk.pop_back();
        for (uint32_t i = cnt[v]; i < cnt[v+1]; ++i) {
            uint32_t u = adj[i];
            if (!keep[u]) { keep[u] = 1; stk.push_back(u); }
        }
    }

    // compact ids + used labels
    std::vector<uint32_t> newid(n_all, 0xFFFFFFFFu);
    uint32_t n = 0;
    for (uint32_t u = 0; u < n_all; ++u) if (keep[u]) newid[u] = n++;
    bool used_ch[512] = {false};
    for (uint32_t u = 0; u < n_all; ++u) if (keep[u]) {
        size_t c = d->get_all_move(order[u], mv);
        for (size_t i = 0; i < c; ++i)
            if (keep[id[mv[i].target]]) used_ch[(size_t)mv[i].ch & 511] = true;
    }
    std::vector<uint32_t> labmap(512, 0xFFFFFFFFu);
    uint32_t k = 0;
    for (uint32_t c = 0; c < 512; ++c) if (used_ch[c]) labmap[c] = k++;
    if (k > 256) { fprintf(stderr, "%s: %u labels > 256, unsupported by ark/libfsm\n", in, k); return 3; }
    if (max_states && n > max_states) { fprintf(stderr, "%s: %u states > limit %llu\n", in, n, (unsigned long long)max_states); return 4; }

    DfaTable t;
    t.n = n; t.k = k;
    t.accept.assign(n, 0);
    t.trans.assign((size_t)n * k, kNoTrans);
    size_t nedges = 0, terms = 0;
    for (uint32_t u = 0; u < n_all; ++u) if (keep[u]) {
        uint32_t nu = newid[u];
        if (d->v_is_term(order[u])) { t.accept[nu] = 1; ++terms; }
        size_t c = d->get_all_move(order[u], mv);
        for (size_t i = 0; i < c; ++i) {
            uint32_t v = id[mv[i].target];
            if (!keep[v]) continue;           // dead edge becomes missing
            t.trans[(size_t)nu * k + labmap[(size_t)mv[i].ch & 511]] = newid[v];
            ++nedges;
        }
    }
    dfa_save(out, t);
    printf("%s states=%u (reachable %zu) labels=%u edges=%zu terms=%zu sigma=%zu dag=%d\n",
           in, n, n_all, k, nedges, terms, sigma, (int)d->is_dag());
    return 0;
}
