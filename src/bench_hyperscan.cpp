// Hyperscan DFA minimisation benchmark (ue2::minimize_hopcroft).
//
// Stock Hyperscan's raw DFA uses 16-bit state ids (65,535-state ceiling).
// This harness is built against the local 32-bit test variant:
// hyperscan/src/nfa/rdfa.h has dstate_id_t widened from u16 to u32, so large
// automata can be fed to ue2::minimize_hopcroft.  Our state s becomes Hyperscan
// state s+1; Hyperscan state 0 is DEAD_STATE.  The extra dead state is unreachable in the input and ends up
// in a class of its own, so states_out = minimal states of our DFA + 1.
//
// --match C  walks the minimised raw_dfa over the corpus (the table walk an
//            engine does; Hyperscan proper then compiles it to McClellan).
//            Matching and SIZE use the raw_dfa itself: states * (alpha + 1)
//            transitions of sizeof(dstate_id_t) bytes (u32 in the 32-bit test
//            build, u16 in stock Hyperscan), not the compiled program.
// SIZE line: retained heap of the raw_dfa (no binary serialisation at this
//            stage), measured by destroying it after the run.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "grey.h"
#include "nfa/dfa_min.h"
#include "nfa/rdfa.h"

#include "bench_common.hpp"
#include "dfa_table.hpp"

using namespace ue2;

int main(int argc, char** argv) {
    const char* path = nullptr;
    const char* corpus_path = nullptr;
    int repeat = 1;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--repeat") && i + 1 < argc) repeat = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--match") && i + 1 < argc) corpus_path = argv[++i];
        else path = argv[i];
    }
    if (!path) {
        fprintf(stderr, "usage: %s TABLE [--match CORPUS] [--repeat N]\n", argv[0]);
        return 1;
    }

    DfaTable t = dfa_load(path);
#ifdef HS_32BIT_DFA
    // 32-bit test variant: no 65,535-state ceiling.
    if (t.n == UINT32_MAX - 1) {
        fprintf(stderr, "hyperscan32: state count overflows the +1 dead state\n");
        return 2;
    }
#else
    if (t.n + 1 > 65536) {
        fprintf(stderr, "hyperscan: raw_dfa is limited to 65535 live states, got %u\n", t.n);
        return 2;
    }
#endif
    if (t.k + 1 > 257) {
        fprintf(stderr, "hyperscan: alphabet too large: %u\n", t.k);
        return 2;
    }
    std::string scen(path);
    size_t slash = scen.find_last_of('/');
    if (slash != std::string::npos) scen = scen.substr(slash + 1);
    if (scen.size() > 4 && scen.substr(scen.size() - 4) == ".bin") scen.resize(scen.size() - 4);

    auto build = [&]() -> raw_dfa* {
        raw_dfa* r = new raw_dfa(NFA_OUTFIX_RAW);
        r->alpha_size = (u16)(t.k + 1);  // symbol class 0 is the special/remap class
        r->states.reserve(t.n + 1);
        for (size_t i = 0; i < (size_t)t.n + 1; ++i)
            r->states.emplace_back(r->alpha_size);
        for (uint32_t s = 0; s < t.n; ++s) {
            dstate& ds = r->states[s + 1];
            for (uint32_t c = 0; c < t.k; ++c) {
                uint32_t dst = t.trans[(size_t)s * t.k + c];
                // no transition in a partial DFA == Hyperscan's dead sink
                ds.next[c + 1] = dst == kNoTrans ? DEAD_STATE : (dstate_id_t)(dst + 1);
            }
            if (t.accept[s]) ds.reports.insert((ReportID)1);
        }
        r->start_anchored = r->start_floating = 1;
        for (uint32_t b = 0; b < 257; ++b) r->alpha_remap[b] = (u16)b;
        return r;
    };

    Grey grey;  // defaults have minimizeDFA = true
    HeapTracker ht;
    printf("# impl=hyperscan tracker=%s states_in=%u alpha=%u states_incl_dead=%u\n",
           ht.available() ? "on" : "off", t.n, t.k, t.n + 1);

    for (int run = 0; run < repeat; ++run) {
        raw_dfa* r = build();  // untimed
        size_t heap_before = heap_now_bytes();
        long rss_before = peak_rss_kb();
        Measured m(ht, heap_before, rss_before);
        minimize_hopcroft(*r, grey);
        m.stop();
        char extra[64];
        snprintf(extra, sizeof extra, "run=%d ", run);
        m.print("hyperscan", "minimize_hopcroft", t.n, extra, (int)r->states.size());

        if (corpus_path) {
            Corpus c = load_corpus(corpus_path);
            const uint16_t* next0 = nullptr;
            (void)next0;
            uint64_t acc = 0;
            double ms = 0;
            const dstate_id_t start = r->start_anchored;
            for (int rep = 0; rep < 16; ++rep) {
                uint64_t a2 = 0;
                double t0 = now_s(CLOCK_MONOTONIC);
                for (uint32_t i = 0; i < c.count; ++i) {
                    dstate_id_t st = start;
                    bool ok = true;
                    for (uint32_t p = c.off[i]; p < c.off[i + 1]; ++p) {
                        st = r->states[st].next[(uint32_t)c.data[p] + 1];
                        if (st == DEAD_STATE) { ok = false; break; }
                    }
                    if (ok && !r->states[st].reports.empty()) ++a2;
                }
                acc = a2;
                ms = (now_s(CLOCK_MONOTONIC) - t0) * 1000.0;
                if (ms > 100.0) break;
            }
            print_match("hyperscan", "raw_dfa", scen.c_str(), c, ms, acc);
        }

        size_t h0 = heap_now_bytes();
        delete r;
        size_t h1 = heap_now_bytes();
        print_size("hyperscan", "raw_dfa", scen.c_str(), t.n, (long long)(h0 - h1), -1);
    }
    return 0;
}
