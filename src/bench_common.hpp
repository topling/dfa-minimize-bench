// Shared measurement helpers for the DFA-minimisation benchmark.
//
// Wall/CPU time comes from clock_gettime; heap usage comes from an optional
// LD_PRELOAD tracker (libmemtrack.so) if present, otherwise from mallinfo2
// current usage plus the process high-water mark (ru_maxrss).
#pragma once

#include <dlfcn.h>
#include <malloc.h>
#include <sys/resource.h>
#include <time.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

// ---- matching corpus (produced by gen_words) -------------------------------
struct Corpus {
    uint32_t count = 0;
    std::vector<uint32_t> off;   // count + 1 offsets into data
    std::vector<uint8_t> data;

    uint64_t total_bytes() const { return data.size(); }
};

static inline Corpus load_corpus(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) { perror(path); exit(1); }
    char magic[8];
    Corpus c;
    if (fread(magic, 1, 8, f) != 8 || memcmp(magic, "DFAWORD1", 8) ||
        fread(&c.count, 4, 1, f) != 1) {
        fprintf(stderr, "%s: bad corpus file\n", path); exit(1);
    }
    c.off.reserve(c.count + 1);
    c.off.push_back(0);
    for (uint32_t i = 0; i < c.count; ++i) {
        uint16_t len;
        if (fread(&len, 2, 1, f) != 1) { fprintf(stderr, "%s: truncated\n", path); exit(1); }
        size_t pos = c.data.size();
        c.data.resize(pos + len);
        if (len && fread(c.data.data() + pos, 1, len, f) != len) {
            fprintf(stderr, "%s: truncated\n", path); exit(1);
        }
        c.off.push_back((uint32_t)c.data.size());
    }
    fclose(f);
    return c;
}

static inline uint32_t corpus_hash(const Corpus& c) {
    uint64_t h = c.count * 1000003ull + c.data.size();
    for (size_t i = 0; i < c.data.size(); i += 97) h = h * 131 + c.data[i];
    return (uint32_t)h;
}

// One line per (implementation, representation).  "accepted" is a checksum:
// all implementations must agree on it for the same corpus.
static inline void print_match(const char* impl, const char* repr, const char* scenario,
                               const Corpus& c, double wall_ms, uint64_t accepted) {
    double ns_key = wall_ms * 1e6 / (double)c.count;
    double mb_s = (double)c.total_bytes() / 1e6 / (wall_ms * 1e-3);
    printf("MATCH impl=%s repr=%s scenario=%s keys=%u bytes=%llu wall_ms=%.3f "
           "ns_per_key=%.2f mb_per_s=%.1f accepted=%llu corpus_hash=%08x\n",
           impl, repr, scenario, c.count, (unsigned long long)c.total_bytes(),
           wall_ms, ns_key, mb_s, (unsigned long long)accepted, corpus_hash(c));
}

static inline void print_size(const char* impl, const char* repr, const char* scenario,
                              uint64_t states, long long mem_bytes, long long disk_bytes) {
    printf("SIZE impl=%s repr=%s scenario=%s states=%llu mem_bytes=%lld disk_bytes=%lld "
           "mem_per_state=%.2f\n",
           impl, repr, scenario, (unsigned long long)states, mem_bytes, disk_bytes,
           states ? (double)mem_bytes / (double)states : 0.0);
}

struct Timer {
    double wall_ms = 0, cpu_ms = 0;
};

static inline double now_s(clockid_t clk) {
    struct timespec ts;
    clock_gettime(clk, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static inline long peak_rss_kb() {
    struct rusage ru;
    getrusage(RUSAGE_SELF, &ru);
    return ru.ru_maxrss;  // KiB on Linux
}

static inline size_t heap_now_bytes() {
    struct mallinfo2 mi = mallinfo2();
    return (size_t)mi.uordblks + (size_t)mi.hblkhd;
}

// Optional precise peak heap tracker, provided by libmemtrack.so via LD_PRELOAD.
struct HeapTracker {
    void (*reset)(void) = nullptr;
    size_t (*peak)(void) = nullptr;
    size_t (*cur)(void) = nullptr;

    HeapTracker() {
        reset = (void (*)(void))dlsym(RTLD_DEFAULT, "tm_peak_reset");
        peak = (size_t (*)(void))dlsym(RTLD_DEFAULT, "tm_peak_bytes");
        cur = (size_t (*)(void))dlsym(RTLD_DEFAULT, "tm_cur_bytes");
    }
    bool available() const { return reset && peak; }
};

class Measured {
public:
    Measured(HeapTracker& ht, size_t heap_before, long rss_before)
        : ht_(ht), heap_before_(heap_before), rss_before_(rss_before) {
        if (ht_.available()) ht_.reset();
        t0w = now_s(CLOCK_MONOTONIC);
        t0c = now_s(CLOCK_PROCESS_CPUTIME_ID);
    }
    void stop() {
        t1w = now_s(CLOCK_MONOTONIC);
        t1c = now_s(CLOCK_PROCESS_CPUTIME_ID);
        timer_.wall_ms = (t1w - t0w) * 1000.0;
        timer_.cpu_ms = (t1c - t0c) * 1000.0;
        heap_after_ = heap_now_bytes();
        if (ht_.available()) {
            peak_heap_ = ht_.peak();
            cur_heap_ = ht_.cur();
        }
        rss_after_kb_ = peak_rss_kb();
    }
    // one CSV-ish line, plus readable summary via describe()
    void print(const char* impl, const char* scenario, unsigned states_in,
               const char* extra_fields /* may be "" */, int minimized_states) const {
        long rss_delta = rss_after_kb_ - rss_before_;
        if (rss_delta < 0) rss_delta = 0;
        long long peak_heap = peak_heap_ >= 0 ? (long long)peak_heap_ : -1;
        long long peak_extra = peak_heap >= 0 ? (long long)(peak_heap_ - (long long)heap_before_) : -1;
        printf(
            "impl=%s scenario=%s states_in=%u %sstates_out=%d "
            "wall_ms=%.3f cpu_ms=%.3f "
            "heap_before_bytes=%zu heap_after_bytes=%zu peak_heap_bytes=%lld "
            "peak_extra_bytes=%lld rss_peak_extra_kb=%ld\n",
            impl, scenario, states_in, extra_fields, minimized_states,
            timer_.wall_ms, timer_.cpu_ms,
            heap_before_, heap_after_,
            peak_heap, peak_extra, rss_delta);
    }

    const Timer& timer() const { return timer_; }
    long long peak_extra_bytes() const {
        return peak_heap_ >= 0 ? (long long)peak_heap_ - (long long)heap_before_ : -1;
    }

private:
    HeapTracker& ht_;
    size_t heap_before_;
    long rss_before_;
    double t0w = 0, t0c = 0, t1w = 0, t1c = 0;
    Timer timer_;
    size_t heap_after_ = 0;
    size_t peak_heap_ = (size_t)-1;
    size_t cur_heap_ = (size_t)-1;
    long rss_after_kb_ = 0;
};
