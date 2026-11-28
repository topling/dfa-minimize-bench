// LD_PRELOAD heap tracker: counts bytes currently allocated through the
// standard allocation entry points, and the peak since the last tm_peak_reset().
//
// Sizes are taken from malloc_usable_size(), so a pointer allocated through one
// entry point and freed through another still accounts consistently.  Calls
// made by libc internals through __libc_* aliases bypass this tracking; that
// only causes a small, identical drift for both benchmarked libraries.
#define _GNU_SOURCE
#include <malloc.h>
#include <stddef.h>
#include <stdint.h>

extern void* __libc_malloc(size_t);
extern void* __libc_calloc(size_t, size_t);
extern void* __libc_realloc(void*, size_t);
extern void __libc_free(void*);
extern void* __libc_memalign(size_t, size_t);

static volatile int64_t g_cur = 0;
static volatile int64_t g_peak = 0;
static volatile uint64_t g_nalloc = 0;

static inline void acct(int64_t d) {
    int64_t c = __atomic_add_fetch(&g_cur, d, __ATOMIC_RELAXED);
    int64_t p = __atomic_load_n(&g_peak, __ATOMIC_RELAXED);
    while (c > p && !__atomic_compare_exchange_n(&g_peak, &p, c, 0,
                                                 __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
    }
}

void tm_peak_reset(void) {
    __atomic_store_n(&g_peak, __atomic_load_n(&g_cur, __ATOMIC_RELAXED), __ATOMIC_RELAXED);
}
size_t tm_peak_bytes(void) { return (size_t)__atomic_load_n(&g_peak, __ATOMIC_RELAXED); }
size_t tm_cur_bytes(void) { return (size_t)__atomic_load_n(&g_cur, __ATOMIC_RELAXED); }
uint64_t tm_nalloc(void) { return __atomic_load_n(&g_nalloc, __ATOMIC_RELAXED); }

static inline void track_new(void* p) {
    if (p) {
        __atomic_add_fetch(&g_nalloc, 1, __ATOMIC_RELAXED);
        acct((int64_t)malloc_usable_size(p));
    }
}

void* malloc(size_t n) { void* p = __libc_malloc(n); track_new(p); return p; }
void* calloc(size_t n, size_t s) { void* p = __libc_calloc(n, s); track_new(p); return p; }
void* memalign(size_t a, size_t n) { void* p = __libc_memalign(a, n); track_new(p); return p; }
void* aligned_alloc(size_t a, size_t n) { return memalign(a, n); }
void* valloc(size_t n) { return memalign(4096, n); }

int posix_memalign(void** out, size_t a, size_t n) {
    void* p = __libc_memalign(a, n);
    if (!p) return 12 /* ENOMEM */;
    track_new(p);
    *out = p;
    return 0;
}

void* realloc(void* old, size_t n) {
    int64_t oldsz = old ? (int64_t)malloc_usable_size(old) : 0;
    void* p = __libc_realloc(old, n);
    if (!p) return NULL;  // old block still valid
    acct((int64_t)malloc_usable_size(p) - oldsz);
    if (!old) __atomic_add_fetch(&g_nalloc, 1, __ATOMIC_RELAXED);
    return p;
}

void free(void* p) {
    if (p) acct(-(int64_t)malloc_usable_size(p));
    __libc_free(p);
}
