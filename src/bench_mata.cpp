// MATA (MIT) harness: builds an NFA from the neutral table, trims it, then
// calls algorithms::minimize_hopcroft(). Build:
//   g++ -O3 -std=c++20 -I$MATA/include -I$MATA/3rdparty/simlib/include -I. \
//       bench_mata.cpp $MATA/build/src/libmata.a -lpthread
#include <cstdio>
#include <cstring>
#include <vector>
#include <ctime>
#include "mata/nfa/nfa.hh"
#include "mata/nfa/algorithms.hh"
#include "dfa_table.hpp"
#include "bench_common.hpp"
using namespace mata::nfa;
static double now_s(){ struct timespec ts; clock_gettime(CLOCK_MONOTONIC,&ts); return ts.tv_sec+ts.tv_nsec*1e-9; }
int main(int argc,char**argv){
    if(argc<2){fprintf(stderr,"usage: %s table\n",argv[0]);return 1;}
    DfaTable t=dfa_load(argv[1]);
    Nfa a(t.n);
    a.initial.insert(0);
    for(uint32_t s=0;s<t.n;s++){
        if(t.accept[s]) a.final.insert(s);
        for(uint32_t c=0;c<t.k;c++){uint32_t d=t.trans[(size_t)s*t.k+c]; if(d!=kNoTrans) a.delta.add(s,c,d);}
    }
    HeapTracker ht; size_t hb=heap_now_bytes();
    Measured ms(ht,hb,peak_rss_kb());
    a.trim();
    Nfa m=algorithms::minimize_hopcroft(a);
    ms.stop();
    ms.print("mata","minimize_hopcroft",t.n,"",(int)m.num_of_states());
    { size_t s0=heap_now_bytes(); mata::nfa::Nfa cp=m; size_t s1=heap_now_bytes(); printf("SIZE impl=mata repr=nfa states=%zu mem_bytes=%zu\n", cp.num_of_states(), s1-s0); }
    if (argc > 2) {
        Corpus c = load_corpus(argv[2]);
        uint64_t acc = 0; double best = 1e30;
        for (int r = 0; r < 16; ++r) {
            uint64_t a2 = 0; double t0 = now_s();
            for (uint32_t i = 0; i < c.count; ++i) {
                mata::Word w(c.data.begin()+c.off[i], c.data.begin()+c.off[i+1]);
                auto st = m.read_word_det(w);
                if (st && m.final.contains(*st)) ++a2;
            }
            double dt = now_s() - t0;
            if (dt < best) { best = dt; acc = a2; }
            if (best > 0.1) break;
        }
        print_match("mata","compactdfa",argv[1],c,best*1000.0,acc);
    }
    return 0;
}
