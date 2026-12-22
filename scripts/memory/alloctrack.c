/*
    SPDX-FileCopyrightText: 2026 AppGrid Contributors
    SPDX-License-Identifier: GPL-2.0-or-later

    Preloaded by measure.sh (PRELOAD=alloctrack.so): remembers for each live
    malloc block the return addresses of its callers, walking frame pointers,
    in a table of its own outside the malloc heap, so that the heap is laid out
    as without it (heaptrack keeps its own data in the heap, and doubled it).
    The walk reads the callers back through alloctrack_frames(). A caller built
    without frame pointers ends the chain there.
*/
#define _GNU_SOURCE
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
extern void *__libc_malloc(size_t);
extern void __libc_free(void *);
extern void *__libc_calloc(size_t, size_t);
extern void *__libc_realloc(void *, size_t);
extern void *__libc_memalign(size_t, size_t);
#define FRAMES 8
#define SLOTS (1u << 24)
typedef struct {
    uintptr_t ptr;
    uintptr_t f[FRAMES];
} Slot;
static Slot *table;
static atomic_flag lock = ATOMIC_FLAG_INIT;
static __thread int inside;
static void take(void)
{
    while (atomic_flag_test_and_set_explicit(&lock, memory_order_acquire))
        ;
}
static void give(void)
{
    atomic_flag_clear_explicit(&lock, memory_order_release);
}
static int ready(void)
{
    if (table) {
        return 1;
    }
    void *m = mmap(0, sizeof(Slot) * (size_t)SLOTS, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (m == MAP_FAILED) {
        return 0;
    }
    table = m;
    return 1;
}
static inline uint32_t h(uintptr_t p)
{
    return (uint32_t)((p >> 4) * 0x9E3779B97F4A7C15ull >> 40) & (SLOTS - 1);
}
__attribute__((noinline)) static void remember(void *p)
{
    if (!p || inside || !ready()) {
        return;
    }
    uintptr_t f[FRAMES] = {0};
    uintptr_t *fp = __builtin_frame_address(0);
    for (int i = 0; i < FRAMES + 1 && fp; ++i) {
        uintptr_t ret = fp[1];
        uintptr_t *next = (uintptr_t *)fp[0];
        if (i > 0) {
            f[i - 1] = ret; // frame 0 is this hook's caller (malloc itself)
        }
        if (next <= fp || (uintptr_t)next - (uintptr_t)fp > (1u << 20) || ((uintptr_t)next & 7)) {
            break;
        }
        fp = next;
    }
    take();
    uint32_t i = h((uintptr_t)p);
    while (table[i].ptr && table[i].ptr != (uintptr_t)p) {
        i = (i + 1) & (SLOTS - 1);
    }
    table[i].ptr = (uintptr_t)p;
    memcpy(table[i].f, f, sizeof f);
    give();
}
static void forget(void *p)
{
    if (!p || !table) {
        return;
    }
    take();
    uint32_t i = h((uintptr_t)p);
    while (table[i].ptr && table[i].ptr != (uintptr_t)p) {
        i = (i + 1) & (SLOTS - 1);
    }
    if (table[i].ptr) { // backward shift: no tombstones
        uint32_t j = i;
        for (;;) {
            j = (j + 1) & (SLOTS - 1);
            if (!table[j].ptr) {
                break;
            }
            uint32_t k = h(table[j].ptr);
            if ((j > i && (k <= i || k > j)) || (j < i && (k <= i && k > j))) {
                table[i] = table[j];
                i = j;
            }
        }
        table[i].ptr = 0;
    }
    give();
}
int alloctrack_frames(void *p, uintptr_t *out)
{
    if (!table) {
        return 0;
    }
    take();
    uint32_t i = h((uintptr_t)p);
    int n = 0;
    while (table[i].ptr && table[i].ptr != (uintptr_t)p) {
        i = (i + 1) & (SLOTS - 1);
    }
    if (table[i].ptr) {
        memcpy(out, table[i].f, sizeof table[i].f);
        n = FRAMES;
    }
    give();
    return n;
}
// Every live block to @p fd: its address, size and callers, as binary
// records of 10 words. No malloc while the table is held.
extern size_t malloc_usable_size(void *);
int alloctrack_dump(int fd)
{
    if (!table) {
        return 0;
    }
    int written = 0;
    uintptr_t record[FRAMES + 2];
    take();
    for (uint32_t i = 0; i < SLOTS; ++i) {
        if (!table[i].ptr) {
            continue;
        }
        record[0] = table[i].ptr;
        record[1] = malloc_usable_size((void *)table[i].ptr);
        memcpy(record + 2, table[i].f, sizeof table[i].f);
        if (write(fd, record, sizeof record) == (ssize_t)sizeof record) {
            ++written;
        }
    }
    give();
    return written;
}

void *malloc(size_t n)
{
    void *p = __libc_malloc(n);
    remember(p);
    return p;
}
void *calloc(size_t a, size_t b)
{
    void *p = __libc_calloc(a, b);
    remember(p);
    return p;
}
void free(void *p)
{
    forget(p);
    __libc_free(p);
}
void *realloc(void *o, size_t n)
{
    if (o) {
        forget(o);
    }
    void *p = __libc_realloc(o, n);
    if (p) {
        remember(p);
    } else if (o && n) {
        remember(o);
    }
    return p;
}
void *memalign(size_t a, size_t n)
{
    void *p = __libc_memalign(a, n);
    remember(p);
    return p;
}
void *aligned_alloc(size_t a, size_t n)
{
    return memalign(a, n);
}
int posix_memalign(void **r, size_t a, size_t n)
{
    void *p = __libc_memalign(a, n);
    if (!p) {
        return 12;
    }
    remember(p);
    *r = p;
    return 0;
}
void *valloc(size_t n)
{
    return memalign(4096, n);
}
