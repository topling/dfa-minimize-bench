// topling-ark DFA minimisation + representation-size + matching benchmark.
//
// Reads the same neutral DFA table as the other benchmarks and builds an
// Automata<State32> with identical states/transitions.  Two algorithms:
//
//   --alg hopcroft (default)  graph_dfa_minimize(): Hopcroft, for cyclic DFAs
//   --alg adfa                adfa_minimize():      DAG/suffix-sharing
//   --alg trie                trie_dfa_minimize():  Hopcroft over the trie's own
//                                                   reverse edges (input must be a trie)
//                             minimisation; requires an acyclic automaton
//
// Optional, after minimisation:
//   --compress  build VirtualMachineDFA (VM bytecode) from the result, and
//               LoudsDFA_SE (LOUDS) when the result is acyclic (the upstream
//               builder requires the DAG flag; the LOUDS encoding itself also
//               supports back edges); print SIZE
//               lines for the graph Automata, VM and LOUDS.
//   --match C   run the matching corpus through the graph Automata (and the
//               compressed forms) and print MATCH lines.
#include <terark/fsa/automata.hpp>
#include <terark/fsa/louds_dfa.hpp>
#include <terark/fsa/mre_delim.hpp>
#include <terark/fsa/nest_louds_trie.hpp>
#include <terark/fsa/virtual_machine_dfa.hpp>
#include <terark/fsa/virtual_machine_dfa_builder.hpp>
#include <terark/fsa/dense_dfa.hpp>
#include <terark/fsa/double_array_trie.hpp>
#include <terark/fsa/remove_path_zip_check.hpp>

#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "bench_common.hpp"
#include "dfa_table.hpp"

using namespace terark;

static bool is_acyclic(const DfaTable& t) {
    std::vector<uint32_t> indeg(t.n, 0);
    for (uint32_t s = 0; s < t.n; ++s)
        for (uint32_t c = 0; c < t.k; ++c) {
            uint32_t x = t.trans[(size_t)s * t.k + c];
            if (x != kNoTrans) ++indeg[x];
        }
    std::vector<uint32_t> q;
    q.reserve(t.n);
    for (uint32_t s = 0; s < t.n; ++s)
        if (indeg[s] == 0) q.push_back(s);
    size_t seen = 0;
    while (!q.empty()) {
        uint32_t s = q.back();
        q.pop_back();
        ++seen;
        for (uint32_t c = 0; c < t.k; ++c) {
            uint32_t x = t.trans[(size_t)s * t.k + c];
            if (x != kNoTrans && --indeg[x] == 0) q.push_back(x);
        }
    }
    return seen == t.n;
}

static long long mmap_file_size(const BaseDFA& dfa, const char* tag) {
    char path[256];
    snprintf(path, sizeof path, "/tmp/dfa-size-%d-%s.bin", (int)getpid(), tag);
    dfa.save_mmap(fstring(path));
    struct stat st;
    long long sz = stat(path, &st) == 0 ? (long long)st.st_size : -1;
    unlink(path);
    return sz;
}

static size_t mem_size_of(const BaseDFA& dfa) { return dfa.mem_size(); }

template<class DFA>
static uint64_t match_corpus(const DFA& d, const Corpus& c, size_t start = 0) {
    uint64_t acc = 0;
    for (uint32_t i = 0; i < c.count; ++i) {
        size_t st = start;
        bool ok = true;
        for (uint32_t p = c.off[i]; p < c.off[i + 1]; ++p) {
            st = d.state_move(st, c.data[p]);
            if (st == (size_t)DFA::nil_state) { ok = false; break; }
        }
        if (ok && d.is_term(st)) ++acc;
    }
    return acc;
}

// Whole-key acceptance through DFA::accept(), which checks is_pzip (and the
// zpath tail) on every state; wrapping with RemovePathZipCheck removes it.
template<class DFA>
static uint64_t match_corpus_accept(const DFA& d, const Corpus& c) {
    uint64_t acc = 0;
    for (uint32_t w = 0; w < c.count; ++w) {
        fstring key((const char*)&c.data[c.off[w]], c.off[w + 1] - c.off[w]);
        if (d.accept(key)) ++acc;
    }
    return acc;
}

template<class DFA>
static double time_match_accept(const DFA& d, const Corpus& c, uint64_t* accepted) {
    double last = 0;
    for (int r = 0; r < 16; ++r) {
        double t0 = now_s(CLOCK_MONOTONIC);
        *accepted = match_corpus_accept(d, c);
        last = (now_s(CLOCK_MONOTONIC) - t0) * 1000.0;
        if (last > 100.0) break;
    }
    return last;
}

// run the corpus enough times to get a stable wall time; returns ms per pass
template<class DFA>
static double time_match(const DFA& d, const Corpus& c, uint64_t* accepted, size_t start = 0) {
    double last = 0;
    for (int r = 0; r < 16; ++r) {
        double t0 = now_s(CLOCK_MONOTONIC);
        *accepted = match_corpus(d, c, start);
        last = (now_s(CLOCK_MONOTONIC) - t0) * 1000.0;
        if (last > 100.0) break;  // enough work
    }
    return last;
}

// VirtualMachineDFA derives accepting states from match-id chains (its term
// bit means "has match ids"), so build it from a 512-sigma copy of the
// minimised automaton where every accepting state gets a transition on
// FULL_MATCH_DELIM into a shared chain encoding the id 1.
static void build_vm(const Automata<State32>& min, VirtualMachineDFA& vm) {
    Automata<State32_512> a;
    for (size_t s = 1; s < min.total_states(); ++s) a.new_state();
    for (size_t s = 0; s < min.total_states(); ++s)
        min.for_each_move(s, [&](size_t t, auchar_t ch) { a.add_move(s, t, ch); });
    size_t m0 = a.new_state(), m1 = a.new_state(), m2 = a.new_state(),
           m3 = a.new_state(), tm = a.new_state();
    a.add_move(m0, m1, 0x01);  // int32(1), little endian
    a.add_move(m1, m2, 0x00);
    a.add_move(m2, m3, 0x00);
    a.add_move(m3, tm, 0x00);
    a.set_term_bit(tm);
    for (size_t s = 0; s < min.total_states(); ++s)
        if (min.is_term(s)) a.add_move(s, m0, FULL_MATCH_DELIM);
    vm.build_from(a);
}

int main(int argc, char** argv) {
    const char* path = nullptr;
    const char* corpus_path = nullptr;
    int repeat = 1;
    int alg = 0;  // 0=hopcroft, 1=adfa, 2=trie, 3=datrie
    bool compress = false, dense = false, da = false;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--repeat") && i + 1 < argc) repeat = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--alg") && i + 1 < argc) {
            const char* a = argv[++i];
            alg = !strcmp(a, "adfa") ? 1 : (!strcmp(a, "trie") ? 2 : (!strcmp(a, "datrie") ? 3 : 0));
        }
        else if (!strcmp(argv[i], "--match") && i + 1 < argc) corpus_path = argv[++i];
        else if (!strcmp(argv[i], "--compress")) compress = true;
        else if (!strcmp(argv[i], "--dense")) dense = true;
        else if (!strcmp(argv[i], "--da")) da = true;
        else path = argv[i];
    }
    if (!path) {
        fprintf(stderr, "usage: %s TABLE [--alg hopcroft|adfa|trie|datrie] [--compress] [--dense] [--da] [--match CORPUS]\n", argv[0]);
        return 1;
    }

    DfaTable t = dfa_load(path);
    if ((alg == 1 || alg == 2 || alg == 3) && !is_acyclic(t)) {
        fprintf(stderr, "ark: --alg adfa requires an acyclic automaton\n");
        return 2;
    }
    const bool dag = is_acyclic(t);
    size_t edge_count = 0;
    for (size_t i = 0; i < t.trans.size(); ++i)
        if (t.trans[i] != kNoTrans) ++edge_count;
    const bool trie = (edge_count + 1 == (size_t)t.n);
    if ((alg == 2 || alg == 3) && !trie) {
        fprintf(stderr, "ark: --alg %s requires a trie (edges=%zu, states=%u)\n",
                alg == 2 ? "trie" : "datrie", edge_count, t.n);
        return 2;
    }
    const char* scen = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
    std::string scen_name(scen);
    if (scen_name.size() > 4 && scen_name.substr(scen_name.size() - 4) == ".bin")
        scen_name.resize(scen_name.size() - 4);

    // build Automata<State32> (untimed)
    Automata<State32> dfa;
    for (uint32_t s = 1; s < t.n; ++s) dfa.new_state();
    if ((uint32_t)dfa.total_states() != t.n) {
        fprintf(stderr, "ark: state count mismatch: %zu != %u\n", dfa.total_states(), t.n);
        return 1;
    }
    for (uint32_t s = 0; s < t.n; ++s) {
        const uint32_t* dst = &t.trans[(size_t)s * t.k];
        for (uint32_t c = 0; c < t.k; ++c)
            if (dst[c] != kNoTrans) dfa.add_move(s, dst[c], (uint8_t)c);
    }
    for (uint32_t s = 0; s < t.n; ++s)
        if (t.accept[s]) dfa.set_term_bit(s);

    HeapTracker ht;
    printf("# impl=%s tracker=%s states_in=%u alpha=%u dag=%d hopcroft_use_hash=%d\n",
           alg == 1 ? "ark-adfa" : (alg == 2 ? "ark-trie" : (alg == 3 ? "ark-datrie" : "ark")), ht.available() ? "on" : "off", t.n, t.k, (int)dag,
           (int)HopcroftUseHash());

    DoubleArrayTrie<DA_State8B> da_trie;
    bool have_da = (da || alg == 3) && dag;
    if (have_da) {
        valvec<uint32_t> x2y, y2x;
        double t0 = now_s(CLOCK_MONOTONIC);
        da_trie.build_from(dfa, x2y, y2x, "BFS");
        double dt = (now_s(CLOCK_MONOTONIC) - t0) * 1000.0;
        printf("impl=ark scenario=da_build states_in=%u wall_ms=%.3f states_out=%zu\n",
               t.n, dt, (size_t)da_trie.total_states());
        if (compress)
            print_size("ark", "da", scen_name.c_str(), da_trie.total_states(),
                       (long long)da_trie.mem_size(), -1);
    }

    Automata<State32> minimized;
    for (int run = 0; run < repeat; ++run) {
        minimized.erase_all();
        size_t heap_before = heap_now_bytes();
        long rss_before = peak_rss_kb();
        Measured m(ht, heap_before, rss_before);
        if (alg == 1) dfa.adfa_minimize(minimized);
        else if (alg == 2) dfa.trie_dfa_minimize(minimized);
        else if (alg == 3) da_trie.trie_dfa_minimize(minimized);
        else dfa.graph_dfa_minimize(minimized);
        m.stop();
        char extra[64];
        snprintf(extra, sizeof extra, "run=%d ", run);
        m.print(alg == 1 ? "ark-adfa" : (alg == 2 ? "ark-trie" : (alg == 3 ? "ark-datrie" : "ark")),
                alg == 1 ? "adfa_minimize" : (alg == 2 ? "trie_dfa_minimize" : (alg == 3 ? "da_trie_minimize" : "graph_dfa_minimize")),
                t.n, extra, (int)minimized.total_states());
    }

    LoudsDFA_SE louds;
    bool have_louds = false;
    VirtualMachineDFA vm;
    bool have_vm = compress || corpus_path;
    if (have_vm) build_vm(minimized, vm);
    if ((compress || corpus_path) && dag) {
        minimized.set_is_dag(true);
        NestLoudsTrieConfig conf;
        conf.nestLevel = 0;  // no zpath states here; avoid the nested str pool
        louds.build_from(minimized, conf);
        have_louds = true;
    }
    if (compress) {
        // VirtualMachineDFA has no mmap serialisation; memory size only.
        print_size("ark", "vm", scen_name.c_str(), vm.total_states(),
                   (long long)vm.mem_size(), -1);
        if (have_louds)
            print_size("ark", "louds", scen_name.c_str(), louds.total_states(),
                       (long long)louds.mem_size(), mmap_file_size(louds, "louds"));
    }

    DenseDFA<uint32_t, 256> dense_dfa;
    bool have_dense = dense;
    if (have_dense) {
        std::vector<uint32_t> mp(minimized.total_states());
        mp[0] = 0;  // DenseDFA's constructor already created the initial state
        for (size_t s = 1; s < minimized.total_states(); ++s)
            mp[s] = (uint32_t)dense_dfa.new_state();
        for (size_t s = 0; s < minimized.total_states(); ++s) {
            if (minimized.is_term(s)) dense_dfa.set_term_bit(mp[s]);
            minimized.for_each_move(s, [&](size_t t0, auchar_t ch) {
                dense_dfa.add_move_checked(mp[s], mp[t0], ch);
            });
        }
        if (compress)
            print_size("ark", "dense", scen_name.c_str(), dense_dfa.total_states(),
                       (long long)dense_dfa.mem_size(), -1);
    }

    if (compress) {
        print_size("ark", "automata", scen_name.c_str(), minimized.total_states(),
                   (long long)mem_size_of(minimized), mmap_file_size(minimized, "automata"));
    }

    if (corpus_path) {
        Corpus c = load_corpus(corpus_path);
        RemovePathZipCheck<Automata<State32> > wrapped;
        wrapped.copy_from(0, minimized, 0);
        uint64_t acc = 0;
        double ms = time_match_accept(wrapped, c, &acc);
        print_match("ark", alg == 1 ? "automata-adfa" : (alg == 2 ? "automata-trie" : "automata"),
                    scen_name.c_str(), c, ms, acc);
        ms = time_match(vm, c, &acc, vm.get_root(0));
        print_match("ark", "vm", scen_name.c_str(), c, ms, acc);
        if (have_louds) {
            ms = time_match(louds, c, &acc);
            print_match("ark", "louds", scen_name.c_str(), c, ms, acc);
        }
        if (have_dense) {
            ms = time_match(dense_dfa, c, &acc);
            print_match("ark", "dense", scen_name.c_str(), c, ms, acc);
        }
        if (have_da) {
            ms = time_match_accept(da_trie, c, &acc);
            print_match("ark", "da", scen_name.c_str(), c, ms, acc);
        }
    }
    return 0;
}
