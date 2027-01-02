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
