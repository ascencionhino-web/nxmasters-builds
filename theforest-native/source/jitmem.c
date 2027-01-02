/* Ver jitmem.h. El kernel solo permite unos 10 objetos CodeMemory: se piden bloques grandes y se reparten por dentro. */
#include <switch.h>
#include <malloc.h>
#include <string.h>
#include "jitmem.h"
#include "log.h"
static Mutex g_mtx;
static int g_state;                 /* 0 sin probar, 1 listo, -1 no se puede */
static size_t g_mapped, g_used;     /* bytes de A con memoria / repartidos (en orden) */
static int g_nblk;

static int span_init(void) {
    if (!envIsSyscallHinted(0x4B) || !envIsSyscallHinted(0x4C)) { plog("jit: el menu homebrew no deja usar CodeMemory (0x4B/0x4C)"); return -1; }
    virtmemLock();
    void *a = NULL;
    for (int i = 0; i < 64; i++) {  /* lejos de las direcciones fijas del mod (0xe5e30000, 0x140000000..0x182110000) */
        a = virtmemFindCodeMemory(2 * JIT_SPAN, 0x1000);
        if (!a || (uintptr_t)a >= 0x200000000ull) break;
        a = NULL;
    }
    if (a) virtmemAddReservation(a, 2 * JIT_SPAN);
    virtmemUnlock();
    if (!a) { plog("jit: no hay 1 GB de direcciones libres"); return -1; }
    g_jit_base = (uintptr_t)a;
    plog("jit: ejecutar en %p, escribir en +0x%llx", a, (unsigned long long)JIT_SPAN);
    return 1;
}

static int grow(size_t need) {
    size_t blk = g_nblk < 2 ? 32u << 20 : 64u << 20;
    if (blk < need) blk = (need + 0xfffff) & ~(size_t)0xfffff;
    if (g_mapped + blk > JIT_SPAN) { plog("jit: se acabaron los 512 MB"); return 0; }
    void *src = memalign(0x1000, blk);
    if (!src) { plog("jit: sin memoria para %zu MB", blk >> 20); return 0; }
    memset(src, 0, blk);
    Handle h = INVALID_HANDLE;
    void *a = (void *)(g_jit_base + g_mapped), *b = (void *)(g_jit_base + g_mapped + JIT_SPAN);
    const char *que = "crear";
    Result rc = svcCreateCodeMemory(&h, src, blk);
    if (R_SUCCEEDED(rc)) {
        que = "mapa de escritura";
        rc = svcControlCodeMemory(h, CodeMapOperation_MapOwner, b, blk, Perm_Rw);
        if (R_SUCCEEDED(rc)) {
            que = "mapa ejecutable";
            rc = svcControlCodeMemory(h, CodeMapOperation_MapSlave, a, blk, Perm_Rx);
            if (R_FAILED(rc)) svcControlCodeMemory(h, CodeMapOperation_UnmapOwner, b, blk, 0);
        }
        if (R_FAILED(rc)) svcCloseHandle(h);
    }
    if (R_FAILED(rc)) { plog("jit: fallo al %s (%zu MB): 0x%x", que, blk >> 20, rc); free(src); return 0; }
    g_mapped += blk; g_nblk++;
    plog("jit: bloque %d de %zu MB listo (total %zu MB)", g_nblk, blk >> 20, g_mapped >> 20);
    return 1;
}

uintptr_t jit_mem_base(void) {
    mutexLock(&g_mtx);
    if (!g_state) g_state = span_init();
    uintptr_t b = g_state > 0 ? g_jit_base : 0;
    mutexUnlock(&g_mtx);
    return b;
}

void *jit_mem_alloc(size_t size) {
    size = (size + 0xfff) & ~(size_t)0xfff;
    if (!size || size > JIT_SPAN) return NULL;
    void *p = NULL;
    mutexLock(&g_mtx);
    if (!g_state) g_state = span_init();
    if (g_state > 0) {
        size_t libre = g_mapped - g_used;   /* los bloques quedan seguidos: un trozo puede cruzar de uno a otro */
        if (size <= libre || grow(size - libre)) { p = (void *)(g_jit_base + g_used); g_used += size; }
    }
    mutexUnlock(&g_mtx);
    return p;
}

void jit_mem_sync(void *a, size_t size) {
    armDCacheFlush(JIT_W(a), size);
    armICacheInvalidate(a, size);
}

/* imports del juego: si el destino es codigo, se escribe por la otra cara */
void *compat_memcpy(void *d, const void *s, size_t n) { memmove(JIT_W(d), s, n); return d; }   /* en Android memcpy aguanta zonas encimadas */
void *compat_memmove(void *d, const void *s, size_t n) { memmove(JIT_W(d), JIT_W(s), n); return d; }
void *compat_memset(void *d, int c, size_t n) { memset(JIT_W(d), c, n); return d; }
