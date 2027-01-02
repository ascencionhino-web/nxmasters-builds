/* mmap/munmap/madvise sobre el heap. En la Switch la memoria se ocupa completa al pedirla (no hay paginas perezosas), asi
   que hay que devolverla de verdad: munmap lleva la cuenta por bloque y lo libera cuando ya no queda nada en uso. */
#include <malloc.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#ifdef __SWITCH__
#include <switch.h>
#define LK() mutexLock(&g_m)
#define UL() mutexUnlock(&g_m)
#else
#include <pthread.h>
typedef pthread_mutex_t Mutex;
#define LK() pthread_mutex_lock(&g_m)
#define UL() pthread_mutex_unlock(&g_m)
#endif
#define NBLK 8192
static Mutex g_m;
static struct { uintptr_t b; size_t n, vivo; } g_b[NBLK];
static int g_nb;
size_t g_map_live;            /* bytes en uso por mmap */
static int find(uintptr_t a) { for (int i = g_nb - 1; i >= 0; i--) if (a - g_b[i].b < g_b[i].n) return i; return -1; }

/* bloque nuevo en ceros; alineado a 64 KB si es grande (VirtualAlloc lo pide asi: con esto no tiene que recortar) */
void *mapa_nuevo(size_t n) {
    void *p = memalign(n >= 0x10000 ? 0x10000 : 0x1000, n);
    if (!p) return NULL;
    memset(p, 0, n);
    LK();
    if (g_nb < NBLK) { g_b[g_nb].b = (uintptr_t)p; g_b[g_nb].n = g_b[g_nb].vivo = n; g_nb++; g_map_live += n; }
    UL();
    return p;
}
/* 1 = [a, a+n) esta completo dentro de un bloque nuestro */
int mapa_dentro(const void *a, size_t n) {
    LK(); int i = find((uintptr_t)a), r = i >= 0 && n <= g_b[i].n - ((uintptr_t)a - g_b[i].b); UL();
    return r;
}
int mapa_soltar(void *a, size_t n) {
    uintptr_t p = (uintptr_t)a; n = (n + 0xfff) & ~(size_t)0xfff;
    void *lib = NULL;
    LK();
    int i = find(p);
    if (i >= 0) {
        size_t queda = g_b[i].n - (p - g_b[i].b); if (n > queda) n = queda;
        if (n > g_b[i].vivo) n = g_b[i].vivo;
        g_b[i].vivo -= n; g_map_live -= n;
        if (!g_b[i].vivo) { lib = (void *)g_b[i].b; g_b[i] = g_b[--g_nb]; }
    }
    UL();
    free(lib);
    return 0;
}

/* ---------- memoria del recolector de C# (Boehm), en una zona propia y seguida ----------
   El recolector marca como prohibidas las paginas a las que apunta cualquier dato que parezca una direccion entre su
   bloque mas bajo y el mas alto. Si sus bloques salen del mismo heap que malloc, los punteros normales del juego caen en
   medio: casi todo queda prohibido y GC_alloc_large pide 8 MB tras 8 MB sin poder usarlos (1 GB en 5 s). Se toman
   paginas del heap y se mapean una tras otra en direcciones apartadas solo para el. */
#ifdef __SWITCH__
#include "log.h"
#define GC_SPAN 0x40000000ull     /* 1 GB de direcciones; la memoria se pone de 8 en 8 MB */
#define GC_TROZO (8u << 20)
#define GC_TOPE (384u << 20)      /* si C# se descontrola, que falle C# y no todo el proceso */
int g_gc_tope;
static uintptr_t g_gb; static size_t g_gmap, g_gused; static int g_gst; static Mutex g_gm;
size_t g_gc_mem;
static int gc_crecer(size_t falta) {
    size_t n = (falta + GC_TROZO - 1) & ~(size_t)(GC_TROZO - 1);
    if (g_gmap + n > GC_TOPE) { static int k; if (k++ < 3) plog("gc: tope de %u MB (en Switchroot usa 36 MB): C# recibe OutOfMemory", (unsigned)(GC_TOPE >> 20)); g_gc_tope = 1; return 0; }
    void *src = memalign(0x1000, n);
    if (!src) { plog("gc: sin memoria para %zu MB", n >> 20); return 0; }
    memset(src, 0, n);
    Handle p = envGetOwnProcessHandle(); u64 dst = g_gb + g_gmap;
    Result rc = svcMapProcessCodeMemory(p, dst, (u64)(uintptr_t)src, n);
    if (R_FAILED(rc)) { plog("gc: MapProcessCodeMemory 0x%x", rc); free(src); return 0; }
    rc = svcSetProcessMemoryPermission(p, dst, n, Perm_Rw);
    if (R_FAILED(rc)) { plog("gc: permiso 0x%x", rc); svcUnmapProcessCodeMemory(p, dst, (u64)(uintptr_t)src, n); free(src); return 0; }
    g_gmap += n; g_gc_mem = g_gmap;
    return 1;
}
void *gc_nuevo(size_t n) {
    void *r = NULL;
    mutexLock(&g_gm);
    if (!g_gst) {
        g_gst = -1;
        virtmemLock();
        void *a = virtmemFindCodeMemory(GC_SPAN, 0x1000);
        for (int i = 0; i < 64 && a && (uintptr_t)a < 0x200000000ull; i++) a = virtmemFindCodeMemory(GC_SPAN, 0x1000);
        if (a && (uintptr_t)a >= 0x200000000ull) { virtmemAddReservation(a, GC_SPAN); g_gb = (uintptr_t)a; g_gst = 1; }
        virtmemUnlock();
        plog("gc: zona propia %s en 0x%llx", g_gst > 0 ? "lista" : "NO disponible", (unsigned long long)g_gb);
    }
    if (g_gst > 0 && (g_gused + n <= g_gmap || gc_crecer(g_gused + n - g_gmap))) { r = (void *)(g_gb + g_gused); g_gused += n; }
    mutexUnlock(&g_gm);
    return r;
}
int gc_dentro(const void *a, size_t n) { return g_gb && (uintptr_t)a - g_gb < g_gmap && n <= g_gmap - ((uintptr_t)a - g_gb); }
#endif
