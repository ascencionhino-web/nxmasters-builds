/* Imports extra de The Forest (libmain.so) que no estan en newlib ni en compat.c. */
#include <switch.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>

void plog(const char *fmt, ...);

int  compat_android_get_device_api_level(void) { return 27; }           /* Android 8.1: evita el setup de namespaces del linker (API>=28, ld-android.so) que no soportamos */
int  compat___android_log_write(int prio, const char *tag, const char *msg) {
    (void)prio; plog("[android] %s: %s", tag ? tag : "?", msg ? msg : "");
    return 0;
}
int  compat___libc_current_sigrtmin(void) { return 34; }
int  compat___libc_current_sigrtmax(void) { return 64; }
int  compat_getpagesize(void) { return 0x1000; }

size_t compat_strlcpy(char *d, const char *s, size_t n) {
    size_t l = strlen(s);
    if (n) { size_t c = l < n - 1 ? l : n - 1; memcpy(d, s, c); d[c] = 0; }
    return l;
}

/* bionic: __vsnprintf_chk(str, size, flags, slen, fmt, ap) */
int compat___vsnprintf_chk(char *s, size_t n, int flag, size_t slen, const char *fmt, va_list ap) {
    (void)flag; (void)slen; return vsnprintf(s, n, fmt, ap);
}

int compat_sched_get_priority_max(int policy) { (void)policy; return 0x3f; }
int compat_sched_get_priority_min(int policy) { (void)policy; return 0; }

/* compat_pthread_exit: en compat.c (tiene que dar de baja al hilo) */

int compat_getrandom(void *buf, size_t n, unsigned flags) { (void)flags; randomGet(buf, n); return (int)n; }

struct tfx_iovec { void *base; size_t len; };
long compat_writev(int fd, const struct tfx_iovec *iov, int cnt) {
    long tot = 0;
    for (int i = 0; i < cnt; i++) {
        ssize_t w = write(fd, iov[i].base, iov[i].len);
        if (w < 0) return tot ? tot : -1;
        tot += w;
        if ((size_t)w < iov[i].len) break;
    }
    return tot;
}

struct tfx_ts { long sec; long nsec; };
int compat_clock_nanosleep(int clk, int flags, const struct tfx_ts *req, struct tfx_ts *rem) {
    (void)rem;
    if (!req) return 0;
    s64 ns = (s64)req->sec * 1000000000LL + req->nsec;
    if (flags & 1) {   /* TIMER_ABSTIME: "despierta a tal hora". El mezclador de sonido lo usa; tomado como duracion dormia minutos */
        struct tfx_ts now; extern int compat_clock_gettime(int, void *);
        compat_clock_gettime(clk, &now); ns -= (s64)now.sec * 1000000000LL + now.nsec;
    }
    if (ns > 0) svcSleepThread(ns);
    return 0;
}

time_t compat_timegm(struct tm *tm) { return mktime(tm); }   /* en la Switch newlib no hay zona horaria: mktime = UTC */

long lector_pread(int fd, void *b, size_t n, long off), lector_pwrite(int fd, const void *b, size_t n, long off);   /* lector.c */
ssize_t compat_pread(int fd, void *buf, size_t n, long off) { return lector_pread(fd, buf, n, off); }
ssize_t compat_pwrite(int fd, const void *buf, size_t n, long off) { return lector_pwrite(fd, buf, n, off); }

/* ---- extras para DXVK (locale/archivos) ---- */
void *compat_newlocale(int mask, const char *name, void *base) { (void)mask; (void)name; (void)base; return (void *)1; }
void *compat_uselocale(void *loc) { (void)loc; return (void *)1; }
int   compat___ctype_get_mb_cur_max(void) { return 1; }
int compat_open(const char *p, int fl, ...);   /* aplica fixpath (compat.c) */
int   compat_openat(int dirfd, const char *path, int flags, int mode) {
    (void)dirfd;   /* AT_FDCWD o ruta absoluta: compat_open traduce la ruta */
    return compat_open(path, flags, mode ? mode : 0666);
}
static void *g_dxvk_gipa;
void compat_dxvkAndroidSetInstanceProcAddr(void *pfn) { g_dxvk_gipa = pfn; }   /* el puente ya enruta Vulkan; solo lo guardamos */

/* readlink: en la Switch no hay /proc. DXVK lee /proc/self/exe para saber su ruta y usa el
   resultado como tamano de un std::string; si devolvemos -1 construye un texto gigante y truena.
   Le damos una ruta valida para esa; las demas no existen. */
ssize_t compat_readlink(const char *path, char *buf, size_t sz) {
    if (path && strstr(path, "/proc/self/exe")) {
        const char *p = "/switch/theforest-native/TheForest-NX-native.nro";
        size_t n = strlen(p); if (n > sz) n = sz;
        memcpy(buf, p, n);   /* readlink NO pone el \0 */
        return (ssize_t)n;
    }
    return -1;
}
