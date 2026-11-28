// OpenFST DFA minimisation benchmark (fst::Minimize).
//
// OpenFST's Minimize() dispatches unweighted acceptors to
// internal::AcceptorMinimize(): Connect() + Hopcroft's cyclic minimizer
// (or Revuz's acyclic algorithm for DAGs).  The DFA is built as a
// VectorFst<StdArc>; labels are shifted by one because 0 is epsilon in StdArc.
//
// --compress prints SIZE lines for the native VectorFst binary and for the
//            compact ConstFst binary.
// --match C  matches the corpus with a flat transition table built from the
//            minimised FST (what an FST-based runtime would do).
#include <fst/arc.h>
#include <fst/const-fst.h>
#include <fst/minimize.h>
#include <fst/vector-fst.h>

#include <malloc.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "bench_common.hpp"
#include "dfa_table.hpp"

using namespace fst;

static long long file_size(const char* path) {
    struct stat st;
    return stat(path, &st) == 0 ? (long long)st.st_size : -1;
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

    auto build = [&]() -> VectorFst<StdArc>* {
        auto* f = new VectorFst<StdArc>();
        for (uint32_t s = 0; s < t.n; ++s) f->AddState();
        f->SetStart(0);
        for (uint32_t s = 0; s < t.n; ++s) {
            const uint32_t* dst = &t.trans[(size_t)s * t.k];
            for (uint32_t c = 0; c < t.k; ++c) {
                if (dst[c] == kNoTrans) continue;  // partial automaton (DAG mode)
                f->AddArc(s, StdArc((int)c + 1, (int)c + 1, TropicalWeight::One(), dst[c]));
            }
            if (t.accept[s]) f->SetFinal(s, TropicalWeight::One());
        }
        return f;
    };

    {
        VectorFst<StdArc>* f = build();
        bool acyclic = f->Properties(kAcyclic, true) & kAcyclic;
        printf("# impl=openfst tracker=%s states_in=%u alpha=%u input_acyclic=%d\n",
               HeapTracker().available() ? "on" : "off", t.n, t.k, (int)acyclic);
        delete f;
    }

    HeapTracker ht;
    for (int run = 0; run < repeat; ++run) {
        VectorFst<StdArc>* f = build();  // untimed
        size_t heap_before = heap_now_bytes();
        long rss_before = peak_rss_kb();
        Measured m(ht, heap_before, rss_before);
        fst::Minimize(f);
        m.stop();
        char extra[64];
        snprintf(extra, sizeof extra, "run=%d ", run);
        m.print("openfst", "fst::Minimize", t.n, extra, (int)f->NumStates());

        if (compress) {
            char vpath[256], cpath[256];
            snprintf(vpath, sizeof vpath, "/tmp/dfa-size-%d-vector.fst", (int)getpid());
            snprintf(cpath, sizeof cpath, "/tmp/dfa-size-%d-const.fst", (int)getpid());
            f->Write(vpath);
            // Deep-copy the minimised FST and measure the heap delta: this is
            // the in-memory structure a runtime would hold (copy ctor is COW,
            // Copy() is deep).
            size_t m0 = mallinfo2().uordblks;
            VectorFst<StdArc>* memf = new VectorFst<StdArc>(static_cast<const Fst<StdArc>&>(*f));
            size_t m1 = mallinfo2().uordblks;
            long long vec_mem = (long long)m1 - (long long)m0;
            delete memf;
            size_t c0 = mallinfo2().uordblks;
            ConstFst<StdArc> cf(*f);
            size_t c1 = mallinfo2().uordblks;
            long long const_mem = (long long)c1 - (long long)c0;
            cf.Write(cpath);
            print_size("openfst", "vectorfst", scen.c_str(), f->NumStates(),
                       vec_mem, file_size(vpath));
            print_size("openfst", "constfst", scen.c_str(), cf.NumStates(),
                       const_mem, file_size(cpath));
            unlink(vpath);
            unlink(cpath);
        }

        if (corpus_path) {
            Corpus c = load_corpus(corpus_path);
            // flat transition table from the minimised FST
            const int32_t n = (int32_t)f->NumStates();
            const int32_t k = (int32_t)t.k;
            std::vector<int32_t> tbl((size_t)n * k, -1);
            std::vector<uint8_t> final((size_t)n, 0);
            for (int32_t s = 0; s < n; ++s) {
                if (f->Final(s) != TropicalWeight::Zero()) final[s] = 1;
                for (ArcIterator<VectorFst<StdArc>> a(*f, s); !a.Done(); a.Next()) {
                    const StdArc& arc = a.Value();
                    tbl[(size_t)s * k + (arc.ilabel - 1)] = arc.nextstate;
                }
            }
            uint64_t acc = 0;
            double ms = 0;
            for (int r = 0; r < 16; ++r) {
                uint64_t a2 = 0;
                double t0 = now_s(CLOCK_MONOTONIC);
                for (uint32_t i = 0; i < c.count; ++i) {
                    int32_t st = 0;
                    bool ok = true;
                    for (uint32_t p = c.off[i]; p < c.off[i + 1]; ++p) {
                        int32_t nx = tbl[(size_t)st * k + c.data[p]];
                        if (nx < 0) { ok = false; break; }
                        st = nx;
                    }
                    if (ok && final[st]) ++a2;
                }
                acc = a2;
                ms = (now_s(CLOCK_MONOTONIC) - t0) * 1000.0;
                if (ms > 100.0) break;
            }
            print_match("openfst", "table", scen.c_str(), c, ms, acc);
        }
        delete f;
    }
    return 0;
}
