// Generate a large, complete, deterministic DFA for DFA-minimisation benchmarks.
//
// Every generated automaton is verified to be complete, fully reachable from
// state 0 and fully co-reachable (every state can still reach an accepting
// state).  That way libfsm's fsm_trim() inside fsm_minimise() cannot shrink the
// input, and both libraries minimise exactly the same set of states.
//
// Modes:
//   random  - uniformly random complete DFA.  Large random DFAs are close to
//             already minimal, so minimisation has to *prove* minimality.  This
//             is the "many states, many tiny partitions" stress case.
//   blowup  - start from a random base DFA of n/c states, then replace every
//             base state by c copies.  Copy i of a state moves to copy (i+1)%c
//             of the target, so all c copies of a base state are equivalent;
//             the minimal automaton has the same size as the minimal base.
//             The input has n states but only n/c classes: the algorithms must
//             find and merge huge equivalent blocks.
//
// Usage:
//   gen_dfa --mode random|blowup --states N --alpha K [--copies C] [--seed S]
//           [--accept-permille P] --out FILE
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

#include "dfa_table.hpp"

static void usage(const char* argv0) {
    fprintf(stderr,
        "usage: %s --mode random|blowup|dag|dagcopy|words --states N --alpha K [--copies C]\n"
        "          [--degree D] [--seed S] [--accept-permille P] --out FILE\n"
        "       %s --mode words --input LIST [--max-words N] [--alphabet lower|bytes] --out FILE\n", argv0, argv0);
    exit(1);
}

static bool all_reachable(uint32_t n, uint32_t k, const std::vector<uint32_t>& trans,
                          std::vector<uint8_t>& reach) {
    reach.assign(n, 0);
    reach[0] = 1;
    std::vector<uint32_t> stack;
    stack.push_back(0);
    uint32_t seen = 1;
    while (!stack.empty()) {
        uint32_t s = stack.back();
        stack.pop_back();
        for (uint32_t c = 0; c < k; ++c) {
            uint32_t t = trans[(size_t)s * k + c];
            if (t == kNoTrans) continue;  // partial automaton (DAG mode)
            if (!reach[t]) { reach[t] = 1; ++seen; stack.push_back(t); }
        }
    }
    return seen == n;
}

static bool all_coreachable(uint32_t n, uint32_t k, const std::vector<uint32_t>& trans,
                            const std::vector<uint8_t>& accept, std::vector<uint8_t>& creach) {
    // build reverse CSR
    std::vector<uint32_t> cnt(n + 1, 0);
    for (uint32_t s = 0; s < n; ++s)
        for (uint32_t c = 0; c < k; ++c) {
            uint32_t t = trans[(size_t)s * k + c];
            if (t != kNoTrans) ++cnt[t + 1];
        }
    for (uint32_t i = 0; i < n; ++i) cnt[i + 1] += cnt[i];
    std::vector<uint32_t> adj(cnt[n]);
    std::vector<uint32_t> pos(cnt.begin(), cnt.end() - 1);
    for (uint32_t s = 0; s < n; ++s)
        for (uint32_t c = 0; c < k; ++c) {
            uint32_t t = trans[(size_t)s * k + c];
            if (t != kNoTrans) adj[pos[t]++] = s;
        }

    creach.assign(n, 0);
    std::vector<uint32_t> stack;
    uint32_t seen = 0;
    for (uint32_t s = 0; s < n; ++s)
        if (accept[s]) { creach[s] = 1; stack.push_back(s); ++seen; }
    while (!stack.empty()) {
        uint32_t s = stack.back();
        stack.pop_back();
        for (uint32_t i = cnt[s]; i < cnt[s + 1]; ++i) {
            uint32_t p = adj[i];
            if (!creach[p]) { creach[p] = 1; stack.push_back(p); ++seen; }
        }
    }
    return seen == n;
}

// Random base DFA, repaired until complete/reachable/co-reachable.
// force_self_loop keeps a self-loop on state 0 with label 0 (blowup mode needs
// it so that every copy of every state becomes reachable).
static void make_base(uint32_t m, uint32_t k, uint32_t seed, uint32_t accept_permille,
                      bool force_self_loop, std::vector<uint8_t>& accept,
                      std::vector<uint32_t>& trans) {
    std::mt19937_64 rng(((uint64_t)seed << 32) ^ 0x9E3779B97F4A7C15ull);
    accept.assign(m, 0);
    trans.resize((size_t)m * k);
    for (auto& x : trans) x = (uint32_t)(rng() % m);
    uint32_t nacc = 0;
    for (uint32_t s = 0; s < m; ++s) {
        accept[s] = (rng() % 1000) < accept_permille;
        nacc += accept[s];
    }
    if (nacc == 0) { accept[0] = 1; nacc = 1; }
    if (nacc == m) { accept[(uint32_t)(rng() % m)] = 0; }
    if (force_self_loop) trans[0] = 0;

    std::vector<uint8_t> reach, creach;
    for (int iter = 0; iter < 200; ++iter) {
        bool reach_ok = all_reachable(m, k, trans, reach);
        bool coreach_ok = all_coreachable(m, k, trans, accept, creach);
        if (reach_ok && coreach_ok) return;
        if (!reach_ok) {
            for (uint32_t u = 0; u < m; ++u) {
                if (reach[u]) continue;
                // attach u to a random reachable state
                uint32_t v = 0;
                do { v = (uint32_t)(rng() % m); } while (!reach[v]);
                uint32_t lo = force_self_loop && v == 0 ? 1 : 0;
                trans[(size_t)v * k + lo + (uint32_t)(rng() % (k - lo))] = u;
            }
        } else {
            for (uint32_t u = 0; u < m; ++u) {
                if (creach[u]) continue;
                uint32_t v;
                do { v = (uint32_t)(rng() % m); } while (!creach[v]);
                trans[(size_t)u * k + (uint32_t)(rng() % k)] = v;
            }
        }
        if (force_self_loop) trans[0] = 0;
    }
    fprintf(stderr, "gen_dfa: base repair did not converge\n");
    exit(1);
}

// Layered acyclic automaton: layer sizes grow ×d, plateau, then shrink ×1/d,
// so the graph is deep, every layer is fully reachable, and the shrinking part
// gives many states identical suffixes (lots of mergeable classes).  Edges only
// go from layer l to layer l+1 on a random subset of `degree` labels, so the
// DFA is partial; all last-layer states accept, which makes every state
// co-reachable.
static std::vector<uint32_t> pyramid_layer_sizes(uint64_t n, uint32_t d) {
    std::vector<uint32_t> sizes(1, 1);
    uint64_t w = 1;
    while (w * d <= n / 4) { w *= d; sizes.push_back((uint32_t)w); }
    uint64_t grow_sum = 0;
    for (uint32_t s : sizes) grow_sum += s;
    uint64_t decay_sum = grow_sum - w;  // mirror of the growth part, minus peak
    uint64_t budget = n > grow_sum + decay_sum ? n - grow_sum - decay_sum : 0;
    uint64_t p = budget / w;
    if (p < 1) p = 1;
    for (uint64_t i = 0; i < p; ++i) sizes.push_back((uint32_t)w);
    for (uint64_t s = w / d; s >= 1; s /= d) {
        sizes.push_back((uint32_t)s);
        if (s == 1) break;
    }
    return sizes;
}

static void make_dag(uint64_t n_req, uint32_t k, uint32_t seed, uint32_t accept_permille,
                     uint32_t degree, DfaTable& t) {
    std::vector<uint32_t> sizes = pyramid_layer_sizes(n_req, degree);
    const size_t L = sizes.size();
    std::vector<uint64_t> start(L + 1, 0);
    for (size_t l = 0; l < L; ++l) start[l + 1] = start[l] + sizes[l];
    uint64_t n = start[L];
    if (n > 0xFFFFFFFFull) { fprintf(stderr, "gen_dfa: too many states\n"); exit(1); }

    std::mt19937_64 rng(((uint64_t)seed << 32) ^ 0xD1B54A32D192ED03ull);
    t.n = (uint32_t)n;
    t.k = k;
    t.accept.assign(n, 0);
    t.trans.assign((size_t)n * k, kNoTrans);

    for (size_t l = 0; l + 1 < L; ++l) {
        const uint32_t s = sizes[l], tt = sizes[l + 1];
        const uint32_t d = degree;
        if ((uint64_t)tt > (uint64_t)d * s) {  // cannot happen for the pyramid
            fprintf(stderr, "gen_dfa: dag layer cannot be covered\n");
            exit(1);
        }
        // per-parent edge slots, flat: slot p*d + i
        std::vector<uint32_t> tgt((size_t)s * d, kNoTrans);
        std::vector<uint8_t> lab((size_t)s * d, 0);

        auto take_label = [&](uint32_t p) -> uint32_t {
            for (;;) {
                uint32_t c = (uint32_t)(rng() % k);
                bool dup = false;
                for (uint32_t i = 0; i < d; ++i)
                    if (tgt[(size_t)p * d + i] != kNoTrans && lab[(size_t)p * d + i] == c) dup = true;
                if (!dup) return c;
            }
        };
        auto free_slot = [&](uint32_t p) -> int {
            for (uint32_t i = 0; i < d; ++i)
                if (tgt[(size_t)p * d + i] == kNoTrans) return (int)i;
            return -1;
        };
        // 1. cover every child of layer l+1 so all states stay reachable
        for (uint32_t child = 0; child < tt; ++child) {
            uint32_t p = child % s;
            int slot = free_slot(p);
            if (slot < 0) { fprintf(stderr, "gen_dfa: dag degree too small\n"); exit(1); }
            lab[(size_t)p * d + slot] = (uint8_t)take_label(p);
            tgt[(size_t)p * d + slot] = child;
        }
        // 2. fill the remaining slots with random labelled edges
        for (uint32_t p = 0; p < s; ++p)
            for (uint32_t i = 0; i < d; ++i) {
                size_t e = (size_t)p * d + i;
                if (tgt[e] != kNoTrans) continue;
                lab[e] = (uint8_t)take_label(p);
                tgt[e] = (uint32_t)(rng() % tt);
            }
        // 3. emit
        for (uint32_t p = 0; p < s; ++p)
            for (uint32_t i = 0; i < d; ++i) {
                size_t e = (size_t)p * d + i;
                t.trans[(size_t)(start[l] + p) * k + lab[e]] = (uint32_t)(start[l + 1] + tgt[e]);
            }
    }

    // accept: the whole last layer, plus a random subset of inner layers
    for (size_t l = 0; l < L; ++l)
        for (uint64_t p = start[l]; p < start[l + 1]; ++p)
            if (l + 1 == L || (rng() % 1000) < accept_permille) t.accept[p] = 1;
}

// Acyclic automaton with many provably equivalent states: a layered DAG over
// "types", where every type is instantiated `copies` times.  State (l,t,c)
// moves on a label to (l+1, child_type(t,label), (c+shift(t,label)) mod copies),
// so all copies of a type are equivalent (acceptance is per type, and the copy
// index only shifts).  The root has one copy and its labels carry shifts
// 0..copies-1 into the single layer-1 type, which makes every copy reachable;
// from layer 1 on, all copies of every type are reachable by induction.  The
// number of types follows the grow/plateau/shrink pyramid, so the shrinking
// part also gives mergeable types.  Minimal size = minimal size of the type
// automaton, i.e. roughly 1/copies of the input.
static void make_dagcopy(uint64_t n_req, uint32_t k, uint32_t seed, uint32_t accept_permille,
                         uint32_t degree, uint32_t copies, DfaTable& t) {
    const uint32_t d = degree;   // labels used per type, d <= k
    if (copies < 1 || copies > d) {
        fprintf(stderr, "dagcopy needs 1 <= --copies <= --degree\n");
        exit(1);
    }
    uint64_t type_target = n_req / copies;
    if (type_target < 4) type_target = 4;
    std::vector<uint32_t> T = pyramid_layer_sizes(type_target, d);
    T.insert(T.begin(), 1);  // extra layer so the root can fan out its copies
    const size_t L = T.size();
    std::vector<uint64_t> ts(L + 1, 0), ss(L + 1, 0);
    for (size_t l = 0; l < L; ++l) {
        ts[l + 1] = ts[l] + T[l];
        const uint64_t cl = (l == 0) ? 1 : copies;  // the root has one copy
        ss[l + 1] = ss[l] + (uint64_t)T[l] * cl;
    }
    uint64_t n = ss[L];
    if (n > 0xFFFFFFFFull) { fprintf(stderr, "gen_dfa: too many states\n"); exit(1); }

    std::mt19937_64 rng(((uint64_t)seed << 32) ^ 0xC2B2AE3D27D4EB4Full);
    t.n = (uint32_t)n;
    t.k = k;
    t.accept.assign(n, 0);
    t.trans.assign((size_t)n * k, kNoTrans);

    // per-type accept bit
    std::vector<uint8_t> tacc(ts[L], 0);
    for (size_t l = 0; l < L; ++l)
        for (uint64_t p = ts[l]; p < ts[l + 1]; ++p)
            if (l + 1 == L || (rng() % 1000) < accept_permille) tacc[p] = 1;
    for (size_t l = 0; l < L; ++l) {
        const uint64_t cl = (l == 0) ? 1 : copies;
        for (uint64_t p = ts[l]; p < ts[l + 1]; ++p)
            for (uint64_t c = 0; c < cl; ++c)
                t.accept[ss[l] + (p - ts[l]) * cl + c] = tacc[p];
    }

    for (size_t l = 0; l + 1 < L; ++l) {
        const uint32_t s = T[l], tt = T[l + 1];
        std::vector<uint32_t> lab((size_t)s * d, kNoTrans);   // label of each slot
        std::vector<uint32_t> child((size_t)s * d, kNoTrans); // child type
        auto free_slot = [&](uint32_t p) -> int {
            for (uint32_t i = 0; i < d; ++i)
                if (child[(size_t)p * d + i] == kNoTrans) return (int)i;
            return -1;
        };
        auto pick_label = [&](uint32_t p, uint32_t slot) -> uint32_t {
            for (;;) {
                uint32_t c = (uint32_t)(rng() % k);
                bool dup = false;
                for (uint32_t i = 0; i < d; ++i)
                    if (i != slot && lab[(size_t)p * d + i] != kNoTrans &&
                        lab[(size_t)p * d + i] == c)
                        dup = true;
                if (!dup) return c;
            }
        };
        if (l == 0) {
            // root: one type, one copy; d labels into layer-1 type 0, shifts 0..d-1
            for (uint32_t i = 0; i < d; ++i) {
                lab[i] = pick_label(0, i);
                child[i] = 0;
            }
        } else {
            if ((uint64_t)tt > (uint64_t)d * s) { fprintf(stderr, "gen_dfa: dagcopy layer too wide\n"); exit(1); }
            // cover every child type
            for (uint32_t v = 0; v < tt; ++v) {
                uint32_t p = v % s;
                int slot = free_slot(p);
                if (slot < 0) { fprintf(stderr, "gen_dfa: dagcopy degree too small\n"); exit(1); }
                uint32_t li = pick_label(p, (uint32_t)slot);
                lab[(size_t)p * d + slot] = li;
                child[(size_t)p * d + slot] = v;
            }
            // fill remaining slots with random labels and child types
            for (uint32_t p = 0; p < s; ++p)
                for (uint32_t i = 0; i < d; ++i) {
                    size_t e = (size_t)p * d + i;
                    if (child[e] != kNoTrans) continue;
                    lab[e] = pick_label(p, i);
                    child[e] = (uint32_t)(rng() % tt);
                }
        }
        // emit all copies
        for (uint32_t p = 0; p < s; ++p)
            for (uint32_t i = 0; i < d; ++i) {
                size_t e = (size_t)p * d + i;
                uint32_t shift = copies == 1 ? 0 : (uint32_t)(rng() % copies);
                if (l == 0) shift = i % copies;  // make every copy reachable
                const uint64_t cl = (l == 0) ? 1 : copies;
                for (uint32_t c = 0; c < cl; ++c) {
                    uint32_t dstc = copies == 1 ? 0 : (c + shift) % copies;
                    uint64_t src = ss[l] + (uint64_t)p * cl + c;
                    uint64_t dst = ss[l + 1] + (uint64_t)child[e] * copies + dstc;
                    t.trans[(size_t)src * k + lab[e]] = (uint32_t)dst;
                }
            }
    }
}

// Real-world family: a trie built from a word list (dictionary).  The trie is
// an acyclic, partial DFA with heavy suffix sharing after minimisation, which
// is the shape real dictionaries and token indexes have.  The input alphabet is
// either the bytes that actually occur (remapped to 0..k-1) or lowercased a-z.
static void make_words(const char* input, uint64_t max_words, bool lower,
                       DfaTable& t) {
    FILE* f = fopen(input, "r");
    if (!f) { perror(input); exit(1); }
    std::vector<std::string> keys;
    char* line = nullptr;
    size_t cap = 0;
    ssize_t n;
    while ((n = getline(&line, &cap, f)) >= 0) {
        while (n > 0 && (line[n - 1] == '\n' || line[n - 1] == '\r')) --n;
        if (n == 0) continue;
        std::string s;
        bool ok = true;
        for (ssize_t i = 0; i < n && ok; ++i) {
            unsigned char c = (unsigned char)line[i];
            if (lower) {
                if (c >= 'A' && c <= 'Z') c = (unsigned char)(c - 'A' + 'a');
                if (c >= 'a' && c <= 'z') s.push_back((char)c); else ok = false;
            } else {
                s.push_back((char)c);
            }
        }
        if (!ok || s.empty()) continue;
        keys.push_back(std::move(s));
        if (max_words && keys.size() >= max_words) break;
    }
    free(line);
    fclose(f);
    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    if (keys.empty()) { fprintf(stderr, "gen_dfa: no usable words\n"); exit(1); }

    uint8_t remap[256];
    memset(remap, 0xFF, sizeof remap);
    uint32_t k = 0;
    if (lower) {
        k = 26;
        for (uint32_t c = 0; c < 26; ++c) remap['a' + c] = (uint8_t)c;
    } else {
        bool used[256] = {false};
        for (const auto& w : keys)
            for (unsigned char c : w) used[c] = true;
        for (uint32_t c = 0; c < 256; ++c)
            if (used[c]) remap[c] = (uint8_t)k++;
    }
    if (k == 0) { fprintf(stderr, "gen_dfa: empty alphabet\n"); exit(1); }

    std::vector<int32_t> trans(k, -1);      // dense during build, -1 = absent
    std::vector<uint8_t> accept(1, 0);      // node 0 = root
    std::vector<int32_t> path;              // path[d] = node at depth d
    path.push_back(0);
    std::string prev;
    for (const auto& key : keys) {
        size_t lcp = 0;
        while (lcp < prev.size() && lcp < key.size() && prev[lcp] == key[lcp]) ++lcp;
        path.resize(lcp + 1);
        for (size_t d = lcp; d < key.size(); ++d) {
            uint32_t c = remap[(unsigned char)key[d]];
            int32_t parent = path.back();
            int32_t child = trans[(size_t)parent * k + c];
            if (child < 0) {
                child = (int32_t)accept.size();
                accept.push_back(0);
                trans.resize(trans.size() + k, -1);
                trans[(size_t)parent * k + c] = child;
            }
            path.push_back(child);
        }
        accept[path.back()] = 1;
        prev = key;
    }

    t.n = (uint32_t)accept.size();
    t.k = k;
    t.accept = std::move(accept);
    t.trans.resize((size_t)t.n * k);
    for (size_t i = 0; i < t.trans.size(); ++i)
        t.trans[i] = trans[i] < 0 ? kNoTrans : (uint32_t)trans[i];
    printf("words=%zu alpha=%u\n", keys.size(), k);
}

int main(int argc, char** argv) {
    std::string mode, out, input, alphabet = "lower";
    uint64_t states = 0, max_words = 0;
    uint32_t alpha = 0, copies = 4, seed = 1, permille = 300, degree = 0;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&]() -> const char* {
            if (i + 1 >= argc) usage(argv[0]);
            return argv[++i];
        };
        if (a == "--mode") mode = next();
        else if (a == "--states") states = strtoull(next(), nullptr, 10);
        else if (a == "--alpha") alpha = (uint32_t)strtoul(next(), nullptr, 10);
        else if (a == "--copies") copies = (uint32_t)strtoul(next(), nullptr, 10);
        else if (a == "--seed") seed = (uint32_t)strtoul(next(), nullptr, 10);
        else if (a == "--accept-permille") permille = (uint32_t)strtoul(next(), nullptr, 10);
        else if (a == "--degree") degree = (uint32_t)strtoul(next(), nullptr, 10);
        else if (a == "--input") input = next();
        else if (a == "--max-words") max_words = strtoull(next(), nullptr, 10);
        else if (a == "--alphabet") alphabet = next();
        else if (a == "--out") out = next();
        else usage(argv[0]);
    }
    if (mode.empty() || out.empty()) usage(argv[0]);
    if (mode != "words" && (states == 0 || alpha == 0)) usage(argv[0]);
    if (states > 0xFFFFFFFFull) { fprintf(stderr, "too many states\n"); return 1; }

    DfaTable t;
    if (mode == "random") {
        if (alpha < 1) usage(argv[0]);
        make_base((uint32_t)states, alpha, seed, permille, false, t.accept, t.trans);
        t.n = (uint32_t)states;
        t.k = alpha;
    } else if (mode == "blowup") {
        if (copies < 2 || alpha < 2) { fprintf(stderr, "blowup needs --copies>=2, --alpha>=2\n"); return 1; }
        if (states % copies) { fprintf(stderr, "--states must be a multiple of --copies\n"); return 1; }
        uint32_t m = (uint32_t)(states / copies);
        std::vector<uint8_t> bacc;
        std::vector<uint32_t> btrans;
        make_base(m, alpha, seed, permille, true, bacc, btrans);
        t.n = (uint32_t)states;
        t.k = alpha;
        t.accept.resize(t.n);
        t.trans.resize((size_t)t.n * alpha);
        for (uint32_t s = 0; s < t.n; ++s) {
            uint32_t u = s / copies, i = s % copies;
            t.accept[s] = bacc[u];
            uint32_t* dst = &t.trans[(size_t)s * alpha];
            for (uint32_t c = 0; c < alpha; ++c)
                dst[c] = btrans[(size_t)u * alpha + c] * copies + (i + 1) % copies;
        }
    } else if (mode == "dag") {
        if (alpha < 2) usage(argv[0]);
        uint32_t d = degree ? degree : alpha;
        if (d < 2 || d > alpha) { fprintf(stderr, "dag needs 2 <= --degree <= --alpha\n"); return 1; }
        make_dag(states, alpha, seed, permille, d, t);
    } else if (mode == "words") {
        if (input.empty()) usage(argv[0]);
        make_words(input.c_str(), max_words, alphabet != "bytes", t);
    } else if (mode == "dagcopy") {
        if (alpha < 2) usage(argv[0]);
        uint32_t d = degree ? degree : alpha;
        uint32_t c = copies;  // default copies = 4
        if (d < 2 || d > alpha || c < 1 || c > d) {
            fprintf(stderr, "dagcopy needs 2 <= --degree <= --alpha and 1 <= --copies <= --degree\n");
            return 1;
        }
        make_dagcopy(states, alpha, seed, permille, d, c, t);
    } else {
        usage(argv[0]);
    }

    // final verification of the *output* automaton
    {
        std::vector<uint8_t> reach, creach;
        if (!all_reachable(t.n, t.k, t.trans, reach)) {
            fprintf(stderr, "gen_dfa: output is not fully reachable\n");
            return 1;
        }
        if (!all_coreachable(t.n, t.k, t.trans, t.accept, creach)) {
            fprintf(stderr, "gen_dfa: output is not fully co-reachable\n");
            return 1;
        }
    }

    dfa_save(out.c_str(), t);
    uint64_t nacc = 0, nedges = 0;
    for (auto a : t.accept) nacc += a;
    for (auto x : t.trans) nedges += x != kNoTrans;
    printf("mode=%s states=%u alpha=%u accept=%llu edges=%llu\n",
           mode.c_str(), t.n, t.k, (unsigned long long)nacc, (unsigned long long)nedges);
    return 0;
}
