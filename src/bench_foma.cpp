// foma (Apache-2.0) harness: reads the neutral DFA table and calls
// fsm_minimize(). Build:
//   g++ -O3 -std=gnu++17 -I$FOMA_SRC -I. bench_foma.cpp $FOMA_SRC/libfoma.a -lz
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <ctime>
extern "C" {
#include "fomalib.h"
}
#include "dfa_table.hpp"
#include "bench_common.hpp"

static double now_s(){ struct timespec ts; clock_gettime(CLOCK_MONOTONIC,&ts); return ts.tv_sec+ts.tv_nsec*1e-9; }

int main(int argc,char**argv){
    if(argc<2){fprintf(stderr,"usage: %s table\n",argv[0]);return 1;}
    DfaTable t=dfa_load(argv[1]);
    fsm_construct_handle* h=fsm_construct_init((char*)"dfa");
    fsm_construct_set_initial(h,1);
    std::vector<int> sym(t.k);
    for(uint32_t c=0;c<t.k;c++){char s[16];snprintf(s,sizeof s,"%u",c);sym[c]=fsm_construct_add_symbol(h,s);}
    for(uint32_t s=0;s<t.n;s++){
        if(t.accept[s]) fsm_construct_set_final(h,s+1);
        for(uint32_t c=0;c<t.k;c++){
            uint32_t d=t.trans[(size_t)s*t.k+c];
            if(d!=kNoTrans) fsm_construct_add_arc_nums(h,s+1,d+1,sym[c],sym[c]);
        }
    }
    struct fsm* f=fsm_construct_done(h);
    HeapTracker ht; size_t hb=heap_now_bytes();
    Measured ms(ht,hb,peak_rss_kb());
    struct fsm* m=fsm_minimize(f);
    ms.stop();
    ms.print("foma","fsm_minimize",t.n,"",m->statecount);
    { size_t s0=heap_now_bytes(); struct fsm* cp=fsm_copy(m); size_t s1=heap_now_bytes(); printf("SIZE impl=foma repr=fsm states=%d mem_bytes=%zu\n", m->statecount, s1-s0); fsm_destroy(cp); }
    if (argc > 2) {
        size_t ns = (size_t)m->statecount, k = t.k;
        std::vector<int32_t> tbl(ns*k, -1); std::vector<uint8_t> fin(ns, 0);
        int start = -1;
        for (struct fsm_state* st = m->states; st->state_no != -1; ++st)
            if (st->start_state) { start = st->state_no; break; }
        if (start < 0) start = 0;
        FILE* tf = tmpfile();
        net_print_att(m, tf); rewind(tf);
        char line[512];
        while (fgets(line, sizeof line, tf)) {
            int a,b; char in[64], out[64]; int nf = sscanf(line, "%d %d %63s %63s", &a,&b,in,out);
            if (nf == 1) { if (a >= 0 && (size_t)a < ns) fin[a] = 1; continue; }
            if (nf < 4) continue;
            if (a < 0 || b < 0 || (size_t)a >= ns || (size_t)b >= ns) continue;
            char* end = nullptr; long c = strtol(in, &end, 10);
            if (end == in || c < 0 || (size_t)c >= k) continue;
            tbl[(size_t)a*k + c] = b;
        }
        fclose(tf);
        Corpus c = load_corpus(argv[2]);
        uint64_t acc = 0; double best = 1e30;
        for (int r = 0; r < 16; ++r) {
            uint64_t a2 = 0; double t0 = now_s();
            for (uint32_t i = 0; i < c.count; ++i) {
                int s = start; bool ok = true;
                for (uint32_t p = c.off[i]; p < c.off[i+1]; ++p) {
                    int nx = tbl[(size_t)s*k + c.data[p]];
                    if (nx < 0) { ok = false; break; } s = nx;
                }
                if (ok && fin[s]) ++a2;
            }
            double dt = now_s() - t0;
            if (dt < best) { best = dt; acc = a2; }
            if (best > 0.1) break;
        }
        print_match("foma","fsm",argv[1],c,best*1000.0,acc);
    }
    return 0;
}
