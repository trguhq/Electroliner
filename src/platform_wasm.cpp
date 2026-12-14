// Freestanding wasm32: memory routines and a small first-fit allocator.
// Trigonometry is imported from the host (see web/electroliner.js).
#include "base.h"
extern "C" {
extern u8 __heap_base;

void* memcpy(void* d, const void* s, usize n) noexcept {
    u8* a = (u8*)d; const u8* b = (const u8*)s;
    while (n--) *a++ = *b++;
    return d;
}
void* memset(void* d, int c, usize n) noexcept {
    u8* a = (u8*)d;
    while (n--) *a++ = (u8)c;
    return d;
}

struct Hdr { u32 size, pad; };                       // size includes this header
static Hdr* freeList;                                // sorted by address
static usize heapEnd;
static Hdr*& nextOf(Hdr* h) { return *(Hdr**)(h + 1); }

void el_free(void* p) {
    if (!p) return;
    Hdr* h = (Hdr*)p - 1;
    Hdr* prev = nullptr; Hdr* cur = freeList;
    while (cur && cur < h) { prev = cur; cur = nextOf(cur); }
    nextOf(h) = cur;
    if (prev) nextOf(prev) = h; else freeList = h;
    if (cur && (u8*)h + h->size == (u8*)cur) { h->size += cur->size; nextOf(h) = nextOf(cur); }
    if (prev && (u8*)prev + prev->size == (u8*)h) { prev->size += h->size; nextOf(prev) = nextOf(h); }
}

static void grow(usize need) {
    if (!heapEnd) heapEnd = ((usize)&__heap_base + 15) & ~(usize)15;
    usize memEnd = __builtin_wasm_memory_size(0) * 65536;
    if (memEnd - heapEnd < need) {
        usize pages = (need - (memEnd - heapEnd) + 65535) / 65536 + 32;
        if (__builtin_wasm_memory_grow(0, pages) == (usize)-1) __builtin_trap();
        memEnd += pages * 65536;
    }
    Hdr* h = (Hdr*)heapEnd;
    h->size = (u32)(memEnd - heapEnd);
    heapEnd = memEnd;
    el_free(h + 1);
}

void* el_alloc(usize n) {
    usize need = ((n + 7) & ~(usize)7) + sizeof(Hdr);
    if (need < 16) need = 16;
    for (;;) {
        Hdr** pp = &freeList;
        for (Hdr* h = freeList; h; pp = &nextOf(h), h = nextOf(h)) {
            if (h->size < need) continue;
            if (h->size - need >= 32) {
                Hdr* r = (Hdr*)((u8*)h + need);
                r->size = h->size - (u32)need;
                nextOf(r) = nextOf(h);
                *pp = r;
                h->size = (u32)need;
            } else *pp = nextOf(h);
            return h + 1;
        }
        grow(need);
    }
}
}
