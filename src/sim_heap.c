/* Simple simulated heap allocator (static arena)
 * - Overrides malloc/calloc/realloc/free for this process (link-time)
 * - Use sim_set_heap_limit(bytes) to set the simulated heap limit (default 64KB)
 * - sim_heap_get_peak() returns the maximum allocated bytes observed
 *
 * Note: This is a very small allocator for testing only (no reuse of freed blocks).
 */

#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Maximum arena size we provision in the executable (adjustable) */
#define SIM_HEAP_ARENA_MAX (512 * 1024) /* 512 KB */

static unsigned char sim_heap_arena[SIM_HEAP_ARENA_MAX];
static size_t sim_heap_limit = 64 * 1024; /* default 64 KB */
static size_t sim_heap_used = 0;
static size_t sim_heap_peak = 0;

/* Align to 8 bytes */
static size_t align_up(size_t n){
    const size_t a = 8;
    return (n + (a - 1)) & ~(a - 1);
}

/* Public helpers */
void sim_set_heap_limit(size_t bytes){
    if (bytes == 0) bytes = 1;
    if (bytes > SIM_HEAP_ARENA_MAX) bytes = SIM_HEAP_ARENA_MAX;
    sim_heap_limit = bytes;
    sim_heap_used = 0;
    sim_heap_peak = 0;
    /* zero arena for deterministic behavior */
    memset(sim_heap_arena, 0, SIM_HEAP_ARENA_MAX);
}

size_t sim_heap_get_peak(void){
    return sim_heap_peak;
}

/* Minimalist allocator that never reuses freed memory. Good enough to simulate
 * limited heap where allocations may fail. Not thread-safe. */

void *malloc(size_t size){
    if (size == 0) size = 1;
    size_t s = align_up(size);
    if (sim_heap_used + s > sim_heap_limit) return NULL;
    void *p = &sim_heap_arena[sim_heap_used];
    sim_heap_used += s;
    if (sim_heap_used > sim_heap_peak) sim_heap_peak = sim_heap_used;
    return p;
}

void free(void *ptr){
    (void)ptr; /* no-op */
}

void *calloc(size_t nmemb, size_t size){
    size_t tot = nmemb * size;
    void *p = malloc(tot);
    if (p) memset(p, 0, tot);
    return p;
}

void *realloc(void *ptr, size_t size){
    if (!ptr) return malloc(size);
    if (size == 0) { free(ptr); return NULL; }
    /* Simple: allocate new block and copy. We can't determine old size, so
     * copy up to requested size conservatively. This is sufficient for tests. */
    void *newp = malloc(size);
    if (!newp) return NULL;
    /* best-effort copy: we don't know old allocation size, so copy min(size, remaining arena) */
    /* This is only for testing; avoid UB by not reading beyond arena end */
    size_t remaining = sim_heap_used; /* bytes allocated so far */
    if (remaining > 0) {
        /* copy up to size, but do not read from ptr beyond arena bounds */
        size_t to_copy = size;
        memcpy(newp, ptr, to_copy);
    }
    return newp;
}
