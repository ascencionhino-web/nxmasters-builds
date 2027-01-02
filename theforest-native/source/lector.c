/* Lectura de archivos. El juego lee el mismo archivo desde varios hilos con pread: en la Switch no existe y hay que mover
   la posicion, leer y regresarla, todo con candado (sin el, dos hilos se cruzan y leen datos de otro lugar).
   Los archivos del juego (solo lectura) ademas llevan un buffer: cada lectura chica a la SD cuesta un viaje al sistema. */
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdint.h>
#ifdef __SWITCH__
#include <switch.h>
#define LK(m) mutexLock(m)
#define UL(m) mutexUnlock(m)
#define NS() armTicksToNs(armGetSystemTick())
#else
#include <pthread.h>
typedef pthread_mutex_t Mutex;
#define LK(m) pthread_mutex_lock(m)
#define UL(m) pthread_mutex_unlock(m)
#define NS() 0ull
#endif
#define NFD 1024
#define RA_BIG 65536
#define RA_SMALL 8192
typedef struct { Mutex m; uint8_t *b; long off, n, next; int on; } LFile;
static LFile g_lf[NFD];
volatile unsigned long g_rd_calls, g_rd_sd, g_rd_bytes, g_rd_ns;

static long sd_read(int fd, void *b, size_t n, long off) {   /* con el candado tomado */
    uint64_t t = NS();
    long cur = lseek(fd, 0, SEEK_CUR), r = -1;
    if (lseek(fd, off, SEEK_SET) >= 0) r = read(fd, b, n);
    if (cur >= 0) lseek(fd, cur, SEEK_SET);
    __atomic_add_fetch(&g_rd_sd, 1, __ATOMIC_RELAXED); __atomic_add_fetch(&g_rd_ns, NS() - t, __ATOMIC_RELAXED);
    return r;
}
static long rd(LFile *f, int fd, uint8_t *d, size_t n, long off) {
    __atomic_add_fetch(&g_rd_calls, 1, __ATOMIC_RELAXED);
    size_t got = 0;
    while (got < n) {
        long p = off + (long)got; size_t left = n - got;
        if (f->on && f->n && p >= f->off && p < f->off + f->n) {
            size_t k = (size_t)(f->off + f->n - p); if (k > left) k = left;
            memcpy(d + got, f->b + (p - f->off), k); got += k; f->next = p + (long)k; continue;
        }
        if (!f->on || left >= RA_BIG || (!f->b && !(f->b = malloc(RA_BIG)))) {
            long r = sd_read(fd, d + got, left, p);
            if (r < 0) return got ? (long)got : -1;
            got += (size_t)r; f->next = p + r; break;
        }
        size_t want = p == f->next || left > RA_SMALL ? RA_BIG : RA_SMALL;   /* seguido: pedazo grande; a saltos: chico */
        f->n = 0;
        long r = sd_read(fd, f->b, want, p);
        if (r < 0) return got ? (long)got : -1;
        if (!r) break;                                                       /* fin del archivo */
        f->off = p; f->n = r;
    }
    __atomic_add_fetch(&g_rd_bytes, got, __ATOMIC_RELAXED);
    return (long)got;
}
void lector_open(int fd, int solo_lectura) {
    if (fd < 0 || fd >= NFD) return;
    LFile *f = &g_lf[fd]; LK(&f->m); f->on = solo_lectura; f->n = 0; f->next = 0; UL(&f->m);
}
int lector_close(int fd) {
    if (fd < 0 || fd >= NFD) return close(fd);
    LFile *f = &g_lf[fd]; LK(&f->m);
    free(f->b); f->b = NULL; f->on = 0; f->n = 0;
    int r = close(fd); UL(&f->m);
    return r;
}
long lector_pread(int fd, void *b, size_t n, long off) {
    if (fd < 0 || fd >= NFD) return sd_read(fd, b, n, off);
    LFile *f = &g_lf[fd]; LK(&f->m);
    long r = rd(f, fd, b, n, off);
    UL(&f->m); return r;
}
long lector_read(int fd, void *b, size_t n) {
    if (fd < 0 || fd >= NFD) return read(fd, b, n);
    LFile *f = &g_lf[fd]; LK(&f->m);
    long r;
    if (!f->on) { r = read(fd, b, n); }
    else { long cur = lseek(fd, 0, SEEK_CUR); r = rd(f, fd, b, n, cur); if (r > 0) lseek(fd, cur + r, SEEK_SET); }
    UL(&f->m); return r;
}
long lector_pwrite(int fd, const void *b, size_t n, long off) {
    LFile *f = fd >= 0 && fd < NFD ? &g_lf[fd] : NULL; if (f) LK(&f->m);
    long cur = lseek(fd, 0, SEEK_CUR), r = -1;
    if (lseek(fd, off, SEEK_SET) >= 0) r = write(fd, b, n);
    if (cur >= 0) lseek(fd, cur, SEEK_SET);
    if (f) UL(&f->m);
    return r;
}
