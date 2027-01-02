/* Lo de Android que el juego pide para arrancar (NDK): tuberias, ALooper, AConfiguration, AAssetManager (lee de
   sdmc:/switch/payback3/assets), sensores (no hay), ANativeWindow (la pantalla de la Switch) y OpenSL (aun no).
   Vulkan todavia no: el juego debe pararse en la primera funcion vk* y el log dira cual. */
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <switch.h>
#include "log.h"

#define ASSETS "sdmc:/switch/payback3/assets/"

/* ======================= tuberias (pipe) ======================= */
/* newlib de la Switch no tiene pipe(); la glue de GameActivity la usa para mandar comandos al hilo del juego. */
#define PIPE_BASE 0x4000
#define NPIPES 16
#define PIPE_SZ 4096
typedef struct { int used, closed_w; u8 buf[PIPE_SZ]; size_t rd, n; } Pipe;
static Pipe g_pipes[NPIPES];
static Mutex g_pipe_mtx;
static CondVar g_pipe_cv;   /* se despierta con cada escritura: ALooper_pollOnce espera aqui */

static Pipe *pipe_of(int fd, int *is_w) {
    int k = fd - PIPE_BASE;
    if (k < 0 || k >= 2 * NPIPES) return NULL;
    *is_w = k & 1;
    return g_pipes[k >> 1].used ? &g_pipes[k >> 1] : NULL;
}
int compat_pipe(int fds[2]) {
    mutexLock(&g_pipe_mtx);
    for (int i = 0; i < NPIPES; i++) if (!g_pipes[i].used) {
        memset(&g_pipes[i], 0, sizeof g_pipes[i]); g_pipes[i].used = 1;
        fds[0] = PIPE_BASE + 2 * i; fds[1] = PIPE_BASE + 2 * i + 1;
        mutexUnlock(&g_pipe_mtx); return 0;
    }
    mutexUnlock(&g_pipe_mtx); errno = EMFILE; return -1;
}
static int pipe_readable(int fd) {
    int w; Pipe *p = pipe_of(fd, &w);
    return p && !w && p->n > 0;
}
long compat_read(int fd, void *buf, size_t n) {
    int w; Pipe *p = pipe_of(fd, &w);
    if (!p) { extern long lector_read(int, void *, size_t); return lector_read(fd, buf, n); }
    mutexLock(&g_pipe_mtx);
    while (p->n == 0 && !p->closed_w) condvarWait(&g_pipe_cv, &g_pipe_mtx);
    size_t k = 0;
    while (k < n && p->n) { ((u8 *)buf)[k++] = p->buf[p->rd]; p->rd = (p->rd + 1) % PIPE_SZ; p->n--; }
    mutexUnlock(&g_pipe_mtx);
    return (long)k;
}
long compat_write(int fd, const void *buf, size_t n) {
    int w; Pipe *p = pipe_of(fd, &w);
    if (!p) return write(fd, buf, n);
    mutexLock(&g_pipe_mtx);
    size_t k = 0;
    while (k < n && p->n < PIPE_SZ) { p->buf[(p->rd + p->n) % PIPE_SZ] = ((const u8 *)buf)[k++]; p->n++; }
    condvarWakeAll(&g_pipe_cv);
    mutexUnlock(&g_pipe_mtx);
    return (long)k;
}
int compat_close(int fd) {
    int w; Pipe *p = pipe_of(fd, &w);
    if (!p) { extern int lector_close(int); extern void compat_fd_cerrado(int); compat_fd_cerrado(fd); return lector_close(fd); }
    mutexLock(&g_pipe_mtx);
    if (w) p->closed_w = 1;
    condvarWakeAll(&g_pipe_cv);
    mutexUnlock(&g_pipe_mtx);
    return 0;
}

/* ======================= ALooper ======================= */
typedef int (*ALooperCb)(int fd, int events, void *data);
typedef struct { int fd, ident, events; ALooperCb cb; void *data; } LFd;
typedef struct { LFd fds[16]; int n; } Looper;
static __thread Looper *t_looper;
void *compat_ALooper_prepare(int opts) { (void)opts; if (!t_looper) t_looper = calloc(1, sizeof(Looper)); return t_looper; }
void *compat_ALooper_forThread(void) { return t_looper; }
void compat_ALooper_acquire(void *l) { (void)l; }
void compat_ALooper_release(void *l) { (void)l; }
int compat_ALooper_addFd(Looper *l, int fd, int ident, int events, ALooperCb cb, void *data) {
    if (!l) return -1;
    mutexLock(&g_pipe_mtx);
    int i;
    for (i = 0; i < l->n; i++) if (l->fds[i].fd == fd) break;
    if (i == l->n) { if (l->n >= 16) { mutexUnlock(&g_pipe_mtx); return -1; } l->n++; }
    l->fds[i] = (LFd){ fd, ident, events, cb, data };
    mutexUnlock(&g_pipe_mtx);
    plog("ALooper_addFd fd=%d ident=%d", fd, ident);
    return 1;
}
int compat_ALooper_removeFd(Looper *l, int fd) {
    if (!l) return 0;
    mutexLock(&g_pipe_mtx);
    for (int i = 0; i < l->n; i++) if (l->fds[i].fd == fd) { l->fds[i] = l->fds[--l->n]; mutexUnlock(&g_pipe_mtx); return 1; }
    mutexUnlock(&g_pipe_mtx);
    return 0;
}
/* Devuelve el ident de un fd con datos (o llama a su callback); si no hay nada, espera hasta timeout (ms; <0 = siempre). */
int compat_ALooper_pollOnce(int timeout, int *out_fd, int *out_ev, void **out_data) {
    Looper *l = t_looper;
    u64 end = timeout < 0 ? UINT64_MAX : armTicksToNs(armGetSystemTick()) + (u64)timeout * 1000000ull;
    mutexLock(&g_pipe_mtx);
    for (;;) {
        for (int i = 0; l && i < l->n; i++) if (pipe_readable(l->fds[i].fd)) {
            LFd f = l->fds[i];
            mutexUnlock(&g_pipe_mtx);
            if (f.cb) { f.cb(f.fd, 1, f.data); return -2; }       /* ALOOPER_POLL_CALLBACK */
            if (out_fd) *out_fd = f.fd;
            if (out_ev) *out_ev = 1;
            if (out_data) *out_data = f.data;
            return f.ident;
        }
        u64 now = armTicksToNs(armGetSystemTick());
        if (now >= end) { mutexUnlock(&g_pipe_mtx); return -3; }  /* ALOOPER_POLL_TIMEOUT */
        condvarWaitTimeout(&g_pipe_cv, &g_pipe_mtx, end == UINT64_MAX ? 100000000ull : (end - now < 100000000ull ? end - now : 100000000ull));
    }
}

/* ======================= AConfiguration ======================= */
typedef struct { int dummy; } AConfig;
void *compat_AConfiguration_new(void) { return calloc(1, sizeof(AConfig)); }
void compat_AConfiguration_delete(void *c) { free(c); }
void compat_AConfiguration_fromAssetManager(void *c, void *am) { (void)c; (void)am; }
void compat_AConfiguration_getLanguage(void *c, char *out) { (void)c; out[0] = 'e'; out[1] = 's'; }
void compat_AConfiguration_getCountry(void *c, char *out) { (void)c; out[0] = 'M'; out[1] = 'X'; }
int compat_AConfiguration_getMcc(void *c) { (void)c; return 334; }
int compat_AConfiguration_getMnc(void *c) { (void)c; return 20; }
int compat_AConfiguration_getOrientation(void *c) { (void)c; return 2; }      /* horizontal */
int compat_AConfiguration_getTouchscreen(void *c) { (void)c; return 3; }      /* dedo */
int compat_AConfiguration_getDensity(void *c) { (void)c; return 240; }
int compat_AConfiguration_getKeyboard(void *c) { (void)c; return 1; }
int compat_AConfiguration_getNavigation(void *c) { (void)c; return 1; }
int compat_AConfiguration_getKeysHidden(void *c) { (void)c; return 2; }
int compat_AConfiguration_getNavHidden(void *c) { (void)c; return 2; }
int compat_AConfiguration_getSdkVersion(void *c) { (void)c; return 33; }
int compat_AConfiguration_getScreenSize(void *c) { (void)c; return 3; }       /* grande */
int compat_AConfiguration_getScreenLong(void *c) { (void)c; return 2; }
int compat_AConfiguration_getUiModeType(void *c) { (void)c; return 1; }
int compat_AConfiguration_getUiModeNight(void *c) { (void)c; return 1; }

/* ======================= AAssetManager (archivos de assets/ en la SD) ======================= */
typedef struct { FILE *f; long size; char name[256]; } AAsset_;
static int g_am_tag;
void *compat_AAssetManager_fromJava(void *env, void *obj) { (void)env; (void)obj; return &g_am_tag; }
void *compat_AAssetManager_open(void *am, const char *name, int mode) {
    (void)am; (void)mode;
    char p[512]; snprintf(p, sizeof p, ASSETS "%s", name);
    FILE *f = fopen(p, "rb");
    /* el juego prueba muchos archivos opcionales (p. ej. los ...NoClip_vert.spv de Shaders_SPIRV, que no vienen en el APK) */
    if (!f) { extern void compat_note_missing(const char *, const char *, const char *); compat_note_missing("asset", name, NULL); return NULL; }
    /* buffer grande: sin esto newlib lee la SD en pedazos de ~1 KB (una llamada al servicio de archivos por pedazo) y
       la carga del juego (cientos de MB en assets) se va casi toda en esperar a la SD */
    setvbuf(f, NULL, _IOFBF, 256 * 1024);
    AAsset_ *a = calloc(1, sizeof *a);
    a->f = f; fseek(f, 0, SEEK_END); a->size = ftell(f); fseek(f, 0, SEEK_SET);
    snprintf(a->name, sizeof a->name, "%s", name);
    static int n;
    extern volatile unsigned g_stat_assets; extern volatile unsigned long long g_stat_bytes; extern char g_stat_last[96];
    g_stat_assets++; g_stat_bytes += (unsigned long long)a->size; snprintf(g_stat_last, sizeof g_stat_last, "%s", name);
    if (n++ < 40) plog("asset: %s (%ld bytes)", name, a->size);
    return a;
}
void compat_AAsset_close(AAsset_ *a) { if (a) { fclose(a->f); free(a); } }
int compat_AAsset_read(AAsset_ *a, void *buf, size_t n) { return a ? (int)fread(buf, 1, n, a->f) : -1; }
long compat_AAsset_seek64(AAsset_ *a, long off, int whence) {
    if (!a || fseek(a->f, off, whence)) return -1;
    return ftell(a->f);
}
int compat_AAsset_openFileDescriptor64(AAsset_ *a, long *start, long *len) {
    if (!a) return -1;
    char p[512]; snprintf(p, sizeof p, ASSETS "%s", a->name);
    int fd = open(p, O_RDONLY);
    if (fd < 0) return -1;
    *start = 0; *len = a->size;
    return fd;
}

/* ======================= sensores: no hay ======================= */
static int g_sensor_tag;
void *compat_ASensorManager_getInstanceForPackage(const char *p) { (void)p; return &g_sensor_tag; }
void *compat_ASensorManager_getDefaultSensor(void *m, int type) { (void)m; (void)type; return NULL; }
void *compat_ASensorManager_createEventQueue(void *m, void *l, int id, void *cb, void *d) { (void)m; (void)l; (void)id; (void)cb; (void)d; return &g_sensor_tag; }
int compat_ASensorEventQueue_enableSensor(void *q, void *s) { (void)q; (void)s; return -1; }
int compat_ASensorEventQueue_disableSensor(void *q, void *s) { (void)q; (void)s; return 0; }
int compat_ASensorEventQueue_setEventRate(void *q, void *s, int us) { (void)q; (void)s; (void)us; return 0; }
long compat_ASensorEventQueue_getEvents(void *q, void *ev, size_t n) { (void)q; (void)ev; (void)n; return 0; }

/* ======================= ventana ======================= */
static int g_window_tag;
void *android_window(void) { return &g_window_tag; }
void *compat_ANativeWindow_fromSurface(void *env, void *s) { (void)env; (void)s; return &g_window_tag; }
void compat_ANativeWindow_acquire(void *w) { (void)w; }
void compat_ANativeWindow_release(void *w) { (void)w; }
int compat_ANativeWindow_getWidth(void *w) { (void)w; return 1280; }
int compat_ANativeWindow_getHeight(void *w) { (void)w; return 720; }

/* OpenSL ES: ver sl.c */
