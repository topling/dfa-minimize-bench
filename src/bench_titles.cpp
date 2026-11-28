// Large-scale Wikipedia title benchmark for ark's trie representations.
// Reads one key per line, builds Automata<State32> (trie), then DoubleArrayTrie,
// and times whole-key lookup on a sample.  No neutral table: at 38M titles a
// dense table is not representable.
#include <terark/fsa/automata.hpp>
#include <terark/fsa/double_array_trie.hpp>
#include <terark/util/linebuf.hpp>

#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include <algorithm>
#include <ctime>
#include <sys/resource.h>

using namespace terark;

static double now_s() {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
}
static long peak_rss_kb() {
    struct rusage ru; getrusage(RUSAGE_SELF, &ru);
    return ru.ru_maxrss;
}

int main(int argc, char** argv) {
    const char* path = nullptr;
    uint64_t max_titles = 0;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--max-titles") && i + 1 < argc) max_titles = strtoull(argv[++i], 0, 10);
        else path = argv[i];
    }
    if (!path) { fprintf(stderr, "usage: %s FILE [--max-titles N]\n", argv[0]); return 1; }

    FILE* f = fopen(path, "r");
    if (!f) { perror(path); return 1; }
    LineBuf line;
    std::vector<std::string> keys;
    keys.reserve(max_titles ? std::min<uint64_t>(max_titles, 40000000) : 40000000);
    while (line.getline(f) >= 0) {
        line.chomp();
        if (line.n == 0) continue;
        keys.emplace_back(line.p, line.n);
        if (max_titles && keys.size() >= max_titles) break;
    }
    fclose(f);
    fprintf(stderr, "titles=%zu\n", keys.size());

    Automata<State32> au;
    double t0 = now_s();
    for (const auto& k : keys) au.add_word(fstring(k));
    double t_build = now_s() - t0;
    fprintf(stderr, "automata_states=%zu build_ms=%.1f rss_mb=%.1f\n",
            (size_t)au.total_states(), t_build * 1000, peak_rss_kb() / 1024.0);

    DoubleArrayTrie<DA_State8B> da;
    valvec<uint32_t> x2y, y2x;
    double t1 = now_s();
    da.build_from(au, x2y, y2x, "BFS");
    double t_da = now_s() - t1;
    fprintf(stderr, "da_states=%zu da_ms=%.1f da_mb=%.2f rss_mb=%.1f\n",
            (size_t)da.total_states(), t_da * 1000, da.mem_size() / 1048576.0,
            peak_rss_kb() / 1024.0);

    // sample for matching
    size_t step = std::max<size_t>(1, keys.size() / 100000);
    size_t nkeys = 0, acc = 0;
    double best = 1e30;
    for (int r = 0; r < 5; ++r) {
        double s = now_s(); size_t a2 = 0, n2 = 0;
        for (size_t i = 0; i < keys.size(); i += step) {
            const std::string& k = keys[i];
            ++n2;
            if (da.accept(fstring(k.data(), k.size()))) ++a2;
        }
        double dt = now_s() - s;
        if (dt < best) { best = dt; nkeys = n2; acc = a2; }
    }
    printf("TITLES file=%s titles=%zu automata_states=%zu automata_build_ms=%.1f "
           "da_states=%zu da_build_ms=%.1f da_mem_bytes=%zu da_ns_per_key=%.2f "
           "keys=%zu accepted=%zu rss_peak_mb=%.1f\n",
           path, keys.size(), (size_t)au.total_states(), t_build * 1000,
           (size_t)da.total_states(), t_da * 1000, (size_t)da.mem_size(),
           best * 1e9 / (double)nkeys, nkeys, acc, peak_rss_kb() / 1024.0);
    return 0;
}
