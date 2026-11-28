// libfsm (https://github.com/katef/libfsm) DFA minimisation benchmark.
//
// Reads the neutral DFA table, builds the same automaton the other benchmarks
// build, then times fsm_minimise() and records its heap usage.
//
// --match C  matches the corpus with fsm_exec() (the graph interpreter; note
//            it validates the whole DFA on every call) and with libfsm's DFA
//            bytecode VM (fsm_vm_compile + fsm_vm_match_buffer).
// --compress prints the VM bytecode size (fsm_vm_write).
// SIZE lines: retained heap of the minimised struct fsm and of the VM.
#include <unistd.h>

extern "C" {
#include <fsm/fsm.h>
#include <fsm/vm.h>
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "bench_common.hpp"
#include "dfa_table.hpp"

static struct fsm* build_fsm(const DfaTable& t) {
    struct fsm* f = fsm_new_statealloc(NULL, t.n);
    if (!f) { perror("fsm_new"); exit(1); }
    if (!fsm_addstate_bulk(f, t.n)) { perror("fsm_addstate_bulk"); exit(1); }
    fsm_setstart(f, 0);
    for (uint32_t s = 0; s < t.n; ++s) {
        const uint32_t* dst = &t.trans[(size_t)s * t.k];
        for (uint32_t c = 0; c < t.k; ++c) {
            if (dst[c] == kNoTrans) continue;  // partial automaton (DAG mode)
            if (!fsm_addedge_literal(f, s, dst[c], (char)c)) {
                perror("fsm_addedge_literal");
                exit(1);
            }
        }
        if (t.accept[s]) fsm_setend(f, s, 1);
    }
    return f;
}

struct CorpusReader { const uint8_t* p; const uint8_t* end; };

static int corpus_getc(void* opaque) {
    CorpusReader* r = (CorpusReader*)opaque;
    return r->p < r->end ? *r->p++ : EOF;
}

int main(int argc, char** argv) {
    const char* path = nullptr;
    const char* corpus_path = nullptr;
    int repeat = 1;
    bool compress = false;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--repeat") && i + 1 < argc) repeat = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--match") && i + 1 < argc) corpus_path = argv[++i];
        else if (!strcmp(argv[i], "--compress")) compress = true;
        else path = argv[i];
    }
    if (!path) {
        fprintf(stderr, "usage: %s TABLE [--compress] [--match CORPUS] [--repeat N]\n", argv[0]);
        return 1;
    }

    DfaTable t = dfa_load(path);
    std::string scen(path);
    size_t slash = scen.find_last_of('/');
    if (slash != std::string::npos) scen = scen.substr(slash + 1);
    if (scen.size() > 4 && scen.substr(scen.size() - 4) == ".bin") scen.resize(scen.size() - 4);

    HeapTracker ht;
    printf("# impl=libfsm tracker=%s states_in=%u alpha=%u\n",
           ht.available() ? "on" : "off", t.n, t.k);

    for (int run = 0; run < repeat; ++run) {
        struct fsm* f = build_fsm(t);  // untimed
        size_t heap_before = heap_now_bytes();
        long rss_before = peak_rss_kb();
        Measured m(ht, heap_before, rss_before);
        int r = fsm_minimise(f);
        m.stop();
        if (!r) { fprintf(stderr, "fsm_minimise failed\n"); return 1; }
        char extra[64];
        snprintf(extra, sizeof extra, "run=%d ", run);
        m.print("libfsm", "fsm_minimise", t.n, extra, (int)fsm_countstates(f));

        struct fsm_dfavm* vm = nullptr;
        if (compress || corpus_path) vm = fsm_vm_compile(f);
        if (compress) {
            if (vm) {
                // fsm_vm_write() is declared but not implemented in this
                // checkout, so only the VM's in-memory size is measured.
                size_t h0 = heap_now_bytes();
                struct fsm_dfavm* tmp = fsm_vm_compile(f);
                size_t h1 = heap_now_bytes();
                fsm_vm_free(tmp);
                print_size("libfsm", "vm", scen.c_str(), (uint64_t)fsm_countstates(f),
                           (long long)(h1 - h0), -1);
            } else {
                fprintf(stderr, "libfsm: fsm_vm_compile failed\n");
            }
        }

        if (corpus_path) {
            Corpus c = load_corpus(corpus_path);
            // fsm_exec() re-validates the whole DFA on every call
            // (fsm_all(fsm, fsm_isdfa)), so time it on a slice only.
            // The slice is tiny for very large automata (cost is O(states)
            // per key); override with FSM_EXEC_KEYS.
            uint32_t slice = 2000;
            if (const char* e = getenv("FSM_EXEC_KEYS")) slice = (uint32_t)atoi(e);
            const uint32_t exec_keys = c.count < slice ? c.count : slice;
            Corpus sub;
            sub.count = exec_keys;
            sub.off.assign(c.off.begin(), c.off.begin() + exec_keys + 1);
            sub.data.assign(c.data.begin(), c.data.begin() + c.off[exec_keys]);
            uint64_t acc = 0;
            double ms = 0;
            for (int rep = 0; rep < 4; ++rep) {
                uint64_t a2 = 0;
                double t0 = now_s(CLOCK_MONOTONIC);
                for (uint32_t i = 0; i < sub.count; ++i) {
                    CorpusReader rd{sub.data.data() + sub.off[i], sub.data.data() + sub.off[i + 1]};
                    fsm_state_t end;
                    if (fsm_exec(f, corpus_getc, &rd, &end, NULL) == 1) ++a2;
                }
                acc = a2;
                ms = (now_s(CLOCK_MONOTONIC) - t0) * 1000.0;
                if (ms > 100.0) break;
            }
            print_match("libfsm", "fsm_exec", scen.c_str(), sub, ms, acc);

            if (vm) {
                for (int rep = 0; rep < 16; ++rep) {
                    uint64_t a2 = 0;
                    double t0 = now_s(CLOCK_MONOTONIC);
                    for (uint32_t i = 0; i < c.count; ++i) {
                        if (fsm_vm_match_buffer(vm,
                                (const char*)c.data.data() + c.off[i],
                                c.off[i + 1] - c.off[i]) == 1) ++a2;
                    }
                    acc = a2;
                    ms = (now_s(CLOCK_MONOTONIC) - t0) * 1000.0;
                    if (ms > 100.0) break;
                }
                print_match("libfsm", "vm", scen.c_str(), c, ms, acc);
            }
        }
        if (vm) fsm_vm_free(vm);

        size_t h0 = heap_now_bytes();
        fsm_free(f);
        size_t h1 = heap_now_bytes();
        print_size("libfsm", "fsm", scen.c_str(), (uint64_t)fsm_countstates(f), (long long)(h0 - h1), -1);
    }
    return 0;
}
