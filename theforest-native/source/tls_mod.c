/* Antes habia un solo juego de variables g_tls_*: al cargar DXVK, so_begin las pisaba con los datos de DXVK. Los hilos
   creados despues recibian un bloque del tamano del TLS de DXVK, mas chico que el de libmain (0x4cc8), y el codigo de
   libmain leia fuera de el (far = tp + 0x2120, sobre memoria ya prestada a otra pila: data abort). Ademas las dos
   librerias usaban el mismo sitio (tp + 0x100) y se pisaban las variables. */
#include <stdlib.h>
#include <string.h>
#include "tls_mod.h"
#ifdef __SWITCH__
#include <switch.h>
static Mutex g_mtx;
#define LOCK() mutexLock(&g_mtx)
#define UNLOCK() mutexUnlock(&g_mtx)
#else
#include <pthread.h>
static pthread_mutex_t g_mtx = PTHREAD_MUTEX_INITIALIZER;
#define LOCK() pthread_mutex_lock(&g_mtx)
#define UNLOCK() pthread_mutex_unlock(&g_mtx)
#endif

#define MAXMOD 8
static struct { size_t boff, filesz; const void *tdata; } g_mod[MAXMOD];
static int g_nmod;
static size_t g_next = 256;              /* las primeras 256 son las ranuras de bionic */
typedef struct Blk { struct Blk *next; uint8_t *tp; } Blk;
static Blk *g_blk;

size_t tls_mod_reserve(size_t memsz, size_t align) {
    if (align < 16) align = 16;
    if (align > 128 || (align & (align - 1))) return 0;      /* tp esta alineado a 128 */
    LOCK();
    size_t off = (g_next + align - 1) & ~(align - 1);
    if (memsz > TLS_AREA || off + memsz > TLS_AREA) off = 0; else g_next = off + memsz;
    UNLOCK();
    return off;
}

int tls_mod_ready(size_t boff, const void *tdata, size_t filesz) {
    int r = -1;
    LOCK();
    if (g_nmod < MAXMOD) {
        g_mod[g_nmod].boff = boff; g_mod[g_nmod].tdata = tdata; g_mod[g_nmod].filesz = filesz;
        g_nmod++; r = 0;
        if (filesz) for (Blk *b = g_blk; b; b = b->next) memcpy(b->tp + boff, tdata, filesz);
    }
    UNLOCK();
    return r;
}

int tls_mod_count(void) { return g_nmod; }

uint8_t *tls_block_new(uint64_t tid, uint64_t guard) {
    Blk *b = malloc(sizeof *b);
    uint8_t *raw = calloc(1, 128 + 127 + TLS_AREA);
    if (!b || !raw) { free(b); free(raw); return NULL; }
    b->tp = (uint8_t *)(((uintptr_t)raw + 128 + 127) & ~(uintptr_t)127);
    uint64_t *t = (uint64_t *)b->tp;
    t[1] = tid; t[2] = TLS_MAGIC; t[5] = guard;
    LOCK();
    for (int i = 0; i < g_nmod; i++) if (g_mod[i].filesz) memcpy(b->tp + g_mod[i].boff, g_mod[i].tdata, g_mod[i].filesz);
    b->next = g_blk; g_blk = b;
    UNLOCK();
    return b->tp;
}
