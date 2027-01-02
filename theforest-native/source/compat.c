/* Adaptadores entre la libc de Android (bionic) y la de la Switch (newlib). Solo lo que el juego importa de verdad
   (ver import_list.inc). Los tamanos/disposiciones de bionic arm64 estan copiados a mano; si algo falla, el log lo dira. */
#include <errno.h>
#include <stddef.h>
#include <sys/time.h>
#include <fcntl.h>
#include <dirent.h>
#include <malloc.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include <switch.h>
#include "log.h"
#include "guard.h"

#define ROOT "sdmc:/switch/theforest-native/fs"
#define GAMEROOT "sdmc:/switch/theforest-native"   /* aqui van las carpetas game/ y user/ del juego */

/* ---------- rutas: el juego pide /sdcard/Android/data/ch.plum.theforest/files/{game,user}/... ----------
   Eso lo mandamos a sdmc:/switch/theforest-native/{game,user}/... (carpetas cortas en la SD). El resto
   de rutas absolutas (/tmp, /dev, ...) van a .../fs para no ensuciar. */
void plog(const char *fmt, ...);
extern uint64_t g_game_base;
#include "jitmem.h"
/* Carpeta actual al estilo de Linux. Con la de newlib ("sdmc:/") C# toma todas las rutas por relativas: el padre de una
   carpeta nunca llega a "/" y Directory.CreateDirectory se llama a si misma hasta acabarse la memoria. */
static char g_cwd[400] = "/";
/* quita "//", "/." y "/carpeta/.." a partir del primer '/' (la SD no los entiende) */
static void limpiar(char *s) {
    char *r = strchr(s, '/'); if (!r) return;
    char *w = r; const char *p = r;
    while (*p) {
        while (*p == '/') p++;
        size_t n = strcspn(p, "/");
        if (!n) break;
        if (n == 1 && p[0] == '.') { p += n; continue; }
        if (n == 2 && p[0] == '.' && p[1] == '.') { while (w > r && *--w != '/') {} p += n; continue; }
        *w++ = '/'; memmove(w, p, n); w += n; p += n;
    }
    if (w == r) *w++ = '/';
    *w = 0;
}
/* La SD no deja crear algunos nombres (ruso, chino...): el juego desempaca ahi sus idiomas y uno que fallaba los tiraba todos.
   Si el nombre tiene letras raras y no existe tal cual, se usa con %XX; compat_readdir lo devuelve como era. */
static void raros(char *s, size_t n) {
    const char *c = s; while (*c && !(*c & 0x80)) c++;
    struct stat st; if (!*c || !stat(s, &st)) return;
    char v[512]; size_t k = 0;
    for (c = s; *c; c++) { if (k + 4 > sizeof v) return; if (*c & 0x80) k += (size_t)snprintf(v + k, 4, "%%%02X", (unsigned char)*c); else v[k++] = *c; }
    if (k >= n) return;
    memcpy(s, v, k); s[k] = 0;
}
static void raros_leer(char *s) {
    char *w = s; unsigned x;
    for (; *s; s++) if (*s == '%' && ((s[1] >= '8' && s[1] <= '9') || (s[1] >= 'A' && s[1] <= 'F')) && s[2] && sscanf(s + 1, "%2x", &x) == 1) { *w++ = (char)x; s += 2; } else *w++ = *s;
    *w = 0;
}
static const char *fixpath(const char *p, char *out, size_t n) {
    if (!p) return p;
    if (!strncmp(p, "sdmc:", 5) || !strncmp(p, "romfs:", 6)) return p;
    const char *r = out, *q = p;
    /* C# le pega la carpeta actual a las rutas de Windows: ".../files/game/C:/Game/lang/version.txt" */
    for (const char *k = p; (k = strchr(k, ':')); k++)
        if (k - p >= 2 && (k[-1] | 32) == 'c' && (k[-2] == '/' || k[-2] == '\\') && (k[1] == '/' || k[1] == '\\')) q = p = k - 1;   /* la ultima: a veces viene dos veces */
    const char *m = strstr(p, "theforest/files");     /* .../ch.plum.theforest/files/<resto> */
    while (*q == '/') q++;
    if (m) snprintf(out, n, GAMEROOT "%s", m + (sizeof "theforest/files" - 1));
    else if ((q[0] | 32) == 'c' && q[1] == ':' && (!q[2] || q[2] == '/' || q[2] == '\\')) {   /* ruta de Windows que llego sin traducir */
        char v[400] = "/"; size_t k = strlen(q + 2); if (k >= sizeof v) k = sizeof v - 1;
        if (k) { memcpy(v, q + 2, k); v[k] = 0; }
        for (char *c = v; *c; c++) if (*c == '\\') *c = '/';
        limpiar(v);
        if (!strncasecmp(v, "/game", 5) && (!v[5] || v[5] == '/')) snprintf(out, n, GAMEROOT "/game%s", v + 5);
        else snprintf(out, n, GAMEROOT "/user/C%s", v[1] ? v : "");
    }
    else if (p[0] == '/') snprintf(out, n, ROOT "%s", p);
    else snprintf(out, n, ROOT "%s/%s", g_cwd[1] ? g_cwd : "", p);
    if (strstr(out, "/.") || strstr(out, "//")) limpiar(out);
    raros(out, n);
    static int nlog; if (nlog < 6 && strstr(p, "TheForest")) { nlog++; plog("fixpath: '%s' -> '%s'", p, r); }   /* cada linea es una escritura en la SD */
    return r;
}
#define FIX(p) char _fp[512]; p = fixpath(p, _fp, sizeof _fp)

char *compat_getcwd(char *b, size_t n) {
    size_t k = strlen(g_cwd) + 1;
    if (!b) return strdup(g_cwd);
    if (n < k) { errno = 34; return NULL; }   /* ERANGE */
    memcpy(b, g_cwd, k); return b;
}
int compat_chdir(const char *p) {
    if (!p) return -1;
    char v[800]; snprintf(v, sizeof v, "%s%s%s", p[0] == '/' ? "" : g_cwd, p[0] == '/' ? "" : "/", p);
    limpiar(v);
    if (v[1]) { FIX(p); struct stat s; if (stat(p, &s)) return -1; }
    if (strlen(v) >= sizeof g_cwd) return -1;
    strcpy(g_cwd, v); return 0;
}
int compat_mkdir(const char *p, unsigned m) { const char *o = p; FIX(p); int r = mkdir(p, m); static int n; if (n++ < 30) plog("carpeta '%s' -> '%s': %s", o, p, r ? strerror(errno) : "creada"); return r; }
int compat_rmdir(const char *p) { FIX(p); return rmdir(p); }
int compat_chmod(const char *p, unsigned m) { (void)m; FIX(p); struct stat s; return stat(p, &s); }

/* ---------- stdout / stderr / __sF: todo va al log ---------- */
char compat_sf_buf[4096];
void *compat_stdout_var = compat_sf_buf + 1024;
void *compat_stderr_var = compat_sf_buf + 2048;
unsigned long compat_stack_guard = 0x2b992ddfa2326947ul;
/* stdout/stderr del juego no son FILE de verdad: su texto se junta por lineas y va al log con plog. (Antes se escribia con
   el FILE del log mientras plog usaba el descriptor: se encimaban y salia basura a la mitad del archivo.) */
static int es_std(const void *f) { return (const char *)f >= compat_sf_buf && (const char *)f < compat_sf_buf + sizeof compat_sf_buf; }
static void std_out(const char *s, size_t n) {
    static Mutex m; static char l[1000]; static size_t k;
    mutexLock(&m);
    for (size_t i = 0; i < n; i++) {
        if (s[i] != '\n' && k < sizeof l - 1) l[k++] = s[i];
        if (s[i] == '\n' || k == sizeof l - 1) { l[k] = 0; if (k) plog("%s", l); k = 0; }
    }
    mutexUnlock(&m);
}
static int std_vf(const char *fmt, va_list ap) { char b[2048]; int n = vsnprintf(b, sizeof b, fmt, ap); if (n > 0) std_out(b, (size_t)n < sizeof b ? (size_t)n : sizeof b - 1); return n; }
int compat_vprintf(const char *fmt, va_list ap) { return std_vf(fmt, ap); }
int compat_printf(const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = std_vf(fmt, ap); va_end(ap); return r; }
int compat_puts(const char *s) { std_out(s, strlen(s)); std_out("\n", 1); return 0; }
int compat_putchar(int c) { char x = (char)c; std_out(&x, 1); return c; }
int compat_fputs(const char *s, void *f) { if (es_std(f)) { std_out(s, strlen(s)); return 0; } return fputs(s, f); }

/* ---------- malloc como en Android ----------
   Desde Android 11 la memoria nueva viene en ceros y el programa se acostumbra; la de newlib trae lo que hubiera antes:
   fallos que salen a veces. */
uint64_t g_hle[4096], g_hle_back, g_hle_back2;   /* hle.s */
/* medidor: quien tiene los pedazos de 64 KB o mas, y cuanto de eso sigue en ceros (en Android eso no ocupa memoria) */
#define MED_N 16384
static struct { uint8_t *p; size_t n; uint64_t lr; int sig; } g_med[MED_N + 1]; static int g_medh[4096], g_medlibre, g_medsig = 1; static Mutex g_medm;
static unsigned medh(const void *p) { return (unsigned)(((uint64_t)(uintptr_t)p >> 4) * 0x9E3779B97F4A7C15ull >> 52); }
static void med_pon(void *p, size_t n, void *lr) {
    if (!p || n < 65536) return;
    mutexLock(&g_medm);
    int i = g_medlibre; if (i) g_medlibre = g_med[i].sig; else if (g_medsig <= MED_N) i = g_medsig++;
    if (i) { unsigned h = medh(p); g_med[i].p = p; g_med[i].n = n; g_med[i].lr = (uint64_t)(uintptr_t)lr; g_med[i].sig = g_medh[h]; g_medh[h] = i; }
    mutexUnlock(&g_medm);
}
static void med_quita(void *p) {   /* antes de soltar el pedazo */
    if (!p || malloc_usable_size(p) < 65536) return;
    mutexLock(&g_medm);
    for (int *q = &g_medh[medh(p)]; *q; q = &g_med[*q].sig) if (g_med[*q].p == p) { int i = *q; *q = g_med[i].sig; g_med[i].p = NULL; g_med[i].sig = g_medlibre; g_medlibre = i; break; }
    mutexUnlock(&g_medm);
}
void compat_mem_report(void) {
    struct { uint64_t lr; size_t n, cero; int c; } q[24]; int nq = 0; size_t tot = 0, cero = 0; memset(q, 0, sizeof q);
    u64 t0 = armGetSystemTick();
    for (int i = 1; i <= MED_N; i++) {
        mutexLock(&g_medm);      /* con el candado: si otro hilo lo suelta a medias, esa memoria puede volverse la pila de un hilo */
        if (i >= g_medsig) { mutexUnlock(&g_medm); break; }
        uint8_t *p = g_med[i].p; size_t n = g_med[i].n, z = 0; uint64_t lr = g_med[i].lr;
        if (p) for (uint8_t *a = (uint8_t *)(((uintptr_t)p + 4095) & ~4095ull); a + 4096 <= p + n; a += 4096) {
            const uint64_t *w = (const uint64_t *)a; int k = 0; while (k < 512 && !(w[k] | w[k + 1] | w[k + 2] | w[k + 3])) k += 4;
            if (k == 512) z += 4096;
        }
        mutexUnlock(&g_medm);
        if (!p) continue;
        tot += n; cero += z; int j = 0; while (j < nq && q[j].lr != lr) j++;
        if (j == nq) { if (nq == 24) continue; q[nq++].lr = lr; }
        q[j].n += n; q[j].cero += z; q[j].c++;
    }
    struct mallinfo mi = mallinfo();
    plog("memoria: en pedazos grandes %u MB (en ceros %u MB), libre entre pedazos %u MB, tope pedido %u MB, medir tardo %u ms", (unsigned)(tot >> 20), (unsigned)(cero >> 20), (unsigned)((size_t)mi.fordblks >> 20), (unsigned)((size_t)mi.arena >> 20), (unsigned)(armTicksToNs(armGetSystemTick() - t0) / 1000000));
    for (int v = 0; v < 10; v++) {
        int m = -1; for (int j = 0; j < nq; j++) if (q[j].n && (m < 0 || q[j].n > q[m].n)) m = j;
        if (m < 0) break;
        extern uint64_t g_game_base; plog("   mod+%llx: %u MB en %d pedazos, en ceros %u MB", (unsigned long long)(q[m].lr - g_game_base), (unsigned)(q[m].n >> 20), q[m].c, (unsigned)(q[m].cero >> 20)); q[m].n = 0;
    }
}
static void *ceros(size_t n) { void *p = malloc(n); if (p) memset(p, 0, n); return p; }
void *compat_malloc(size_t n) { void *p = ceros(n); med_pon(p, n, __builtin_return_address(0)); return p; }
void *compat_calloc(size_t a, size_t b) { void *p = calloc(a, b); med_pon(p, a * b, __builtin_return_address(0)); return p; }
void compat_free(void *p) { med_quita(p); free(p); }
void *compat_realloc(void *p, size_t n) {
    if (!p) { p = ceros(n); med_pon(p, n, __builtin_return_address(0)); return p; }
    size_t v = malloc_usable_size(p); med_quita(p); void *q = realloc(p, n);
    if (q) med_pon(q, n, __builtin_return_address(0)); else if (n) med_pon(p, v, __builtin_return_address(0));
    if (q && n > v) memset((char *)q + v, 0, n - v);
    return q;
}
/* archivos que el juego intenta abrir y no existen: cada nombre distinto una vez (hasta 64). Antes solo se veian los
   primeros 8 assets, y eran todos el mismo .spv opcional: si el juego espera un archivo que falta, no se veia. */
void compat_note_missing(const char *what, const char *name, const char *mode) {
    static char seen[64][96]; static int n; static Mutex mtx;
    mutexLock(&mtx);
    for (int i = 0; i < n; i++) if (!strncmp(seen[i], name, 95)) { mutexUnlock(&mtx); return; }
    int full = n >= 64;
    if (!full) snprintf(seen[n++], 96, "%s", name);
    mutexUnlock(&mtx);
    if (!full) plog("%s NO existe: %s%s%s", what, name, mode ? " modo " : "", mode ? mode : "");
}
/* ---------- cache de escritura de los guardados (0.30) ----------
   El log de 0.29 mostro que, ya en el menu, el hilo principal del juego estaba 8 de 8 veces dentro de fwrite/fclose
   (funcion +0x37d8e0, guarda "Payback.ini" de ~41 KB) o de remove (+0x11543c). En Android eso cae en la memoria del
   sistema y no cuesta nada; en la Switch cada vez son ~40 escrituras a la SD + cerrar + borrar: el juego iba a 3 cuadros
   por segundo. Ahora los archivos que el juego abre para escribir ("w") se guardan en la memoria; si el contenido es
   igual al anterior no se hace nada, y si cambio, un hilo aparte lo escribe a la SD como mucho cada 2 s (de una vez).
   Leer, stat, open, remove, unlink y rename ven siempre la ultima version (la de la memoria). */
typedef struct { char path[256]; uint8_t *data; size_t size; int exists, dirty; u64 gen, wrote_gen, last_ns; } WEnt;
#define WMAX 48
static WEnt g_w[WMAX]; static int g_wn; static Mutex g_wmtx; static Thread g_wthr; static int g_wthr_on;
static volatile unsigned g_w_opens, g_w_same, g_w_sd, g_w_rm;
/* las entradas nunca se mueven (otro hilo puede tener un puntero mientras escribe a la SD): una entrada olvidada
   queda con la ruta vacia y se reusa */
static WEnt *w_find(const char *p) { if (!p[0]) return NULL; for (int i = 0; i < g_wn; i++) if (!strcmp(g_w[i].path, p)) return &g_w[i]; return NULL; }
static WEnt *w_add(const char *p) {
    WEnt *e = w_find(p); if (e) return e;
    if (strlen(p) >= sizeof g_w[0].path) return NULL;
    for (int i = 0; i < g_wn; i++) if (!g_w[i].path[0]) { e = &g_w[i]; break; }
    if (!e) { if (g_wn >= WMAX) return NULL; e = &g_w[g_wn++]; }
    memset(e, 0, sizeof *e); strcpy(e->path, p); return e;
}
/* crear las carpetas que faltan antes de un archivo (0.31: el juego guarda en fs/data/ y esa carpeta no existia:
   "no se pudo escribir .../fs/data/Backup.sav" cada vez; en Android la carpeta de datos ya existe) */
static void mkdir_parents(const char *path) {
    char b[512]; size_t n = strlen(path); if (n >= sizeof b) return;
    memcpy(b, path, n + 1);
    char *start = strstr(b, ":/"); start = start ? start + 2 : b;
    for (char *p = start; *p; p++) if (*p == '/') { *p = 0;
        if (mkdir(b, 0777) != 0 && errno != EEXIST) { static int n; if (n++ < 5) plog("guardado: no se pudo crear la carpeta %s (errno %d: %s)", b, errno, strerror(errno)); }
        *p = '/'; }
}
static void w_write_sd(const char *path, const uint8_t *d, size_t n, int exists) {
    if (!exists) { remove(path); return; }
    FILE *f = fopen(path, "wb");
    if (!f) { mkdir_parents(path); f = fopen(path, "wb"); }
    if (!f) { static int n; if (n++ < 5) plog("guardado: no se pudo escribir %s (errno %d: %s)", path, errno, strerror(errno)); return; }
    setvbuf(f, NULL, _IOFBF, 256 * 1024);
    if (n) fwrite(d, 1, n, f);
    fclose(f);
}
/* escribir una entrada ya (con g_wmtx tomado; lo suelta mientras escribe) */
static void w_flush_locked(WEnt *e) {
    if (!e->dirty) return;
    u64 g = e->gen; int ex = e->exists; size_t n = e->size;
    uint8_t *c = n ? malloc(n) : NULL; if (n && !c) return;
    if (n) memcpy(c, e->data, n);
    char path[256]; strcpy(path, e->path);
    mutexUnlock(&g_wmtx);
    w_write_sd(path, c, n, ex);
    free(c);
    mutexLock(&g_wmtx);
    g_w_sd++;
    e->wrote_gen = g; e->last_ns = armTicksToNs(armGetSystemTick());
    if (e->gen == g && !strcmp(e->path, path)) e->dirty = 0;
}
static void w_flush_path(const char *p) { mutexLock(&g_wmtx); WEnt *e = w_find(p); if (e) w_flush_locked(e); mutexUnlock(&g_wmtx); }
/* el archivo se va a cambiar por fuera de la cache: escribir lo pendiente y olvidarlo */
static void w_forget(const char *p) {
    mutexLock(&g_wmtx);
    WEnt *e = w_find(p);
    if (e) { w_flush_locked(e); if (!strcmp(e->path, p) && !e->dirty) { free(e->data); memset(e, 0, sizeof *e); } }
    mutexUnlock(&g_wmtx);
}
void compat_wcache_flush_all(void) {
    mutexLock(&g_wmtx);
    for (int i = 0; i < g_wn; i++) w_flush_locked(&g_w[i]);
    mutexUnlock(&g_wmtx);
}
static void w_thread(void *a) {
    (void)a;
    for (;;) {
        svcSleepThread(250000000ll);
        u64 now = armTicksToNs(armGetSystemTick());
        mutexLock(&g_wmtx);
        for (int i = 0; i < g_wn; i++) if (g_w[i].dirty && now - g_w[i].last_ns >= 2000000000ull) w_flush_locked(&g_w[i]);
        mutexUnlock(&g_wmtx);
    }
}
static void w_start(void) {
    if (g_wthr_on) return;
    g_wthr_on = 1;
    if (R_SUCCEEDED(threadCreate(&g_wthr, w_thread, NULL, NULL, 0x10000, 0x2c, -2))) threadStart(&g_wthr);
    else g_wthr_on = 0;
}
void compat_wcache_report(void) {
    static unsigned lo, ls, ld, lr;
    unsigned o = g_w_opens, s = g_w_same, d = g_w_sd, r = g_w_rm;
    if (o != lo || d != ld || r != lr)
        plog("guardado: el juego escribio %u veces (%u iguales, no tocan la SD), %u borrados; a la SD: %u", o - lo, s - ls, r - lr, d - ld);
    lo = o; ls = s; ld = d; lr = r;
}
/* FILE de escritura en memoria (funopen) */
typedef struct { char path[256]; uint8_t *b; size_t n, cap, pos; } WMem;
static int wm_write(void *c, const char *buf, int len) {
    WMem *m = c; size_t need = m->pos + (size_t)len;
    if (need > m->cap) { size_t nc = m->cap ? m->cap : 65536; while (nc < need) nc *= 2;
        uint8_t *nb = realloc(m->b, nc); if (!nb) return -1; m->b = nb; m->cap = nc; }
    memcpy(m->b + m->pos, buf, len); m->pos += len; if (m->pos > m->n) m->n = m->pos;
    return len;
}
static long wm_seek(void *c, long off, int wh) {
    WMem *m = c; long np = wh == SEEK_SET ? off : wh == SEEK_CUR ? (long)m->pos + off : (long)m->n + off;
    if (np < 0) return -1; m->pos = (size_t)np; return np;
}
static int wm_close(void *c) {
    WMem *m = c;
    mutexLock(&g_wmtx);
    g_w_opens++;
    WEnt *e = w_add(m->path);
    if (!e) { mutexUnlock(&g_wmtx); w_write_sd(m->path, m->b, m->n, 1); free(m->b); free(m); return 0; }
    if (e->exists && e->size == m->n && (m->n == 0 || !memcmp(e->data, m->b, m->n))) { g_w_same++; free(m->b); }
    else { free(e->data); e->data = m->b; e->size = m->n; e->exists = 1; e->dirty = 1; e->gen++; }
    mutexUnlock(&g_wmtx);
    free(m);
    w_start();
    return 0;
}
/* FILE de lectura en memoria */
typedef struct { uint8_t *b; size_t n, pos; } RMem;
static int rm_read(void *c, char *buf, int len) {
    RMem *m = c; size_t k = m->pos < m->n ? m->n - m->pos : 0; if (k > (size_t)len) k = len;
    memcpy(buf, m->b + m->pos, k); m->pos += k; return (int)k;
}
static long rm_seek(void *c, long off, int wh) {
    RMem *m = c; long np = wh == SEEK_SET ? off : wh == SEEK_CUR ? (long)m->pos + off : (long)m->n + off;
    if (np < 0) return -1; m->pos = (size_t)np; return np;
}
static int rm_close(void *c) { RMem *m = c; free(m->b); free(m); return 0; }
typedef FILE *(*FunopenFn)(const void *, void *, void *, void *, void *);
#define FUNOPEN ((FunopenFn)(void (*)(void))funopen)
#ifndef __NEWLIB__
FILE *funopen(const void *, int (*)(void *, char *, int), int (*)(void *, const char *, int), long (*)(void *, long, int), int (*)(void *));
#endif
static int is_save_path(const char *p) { return !strncmp(p, ROOT "/", sizeof(ROOT)); }

static FILE *g_modlog;
void *compat_fopen(const char *p, const char *m) {
    FIX(p);
    if (m && is_save_path(p)) {
        int plus = strchr(m, '+') != NULL;
        if (m[0] == 'w' && !plus) {
            WMem *w = calloc(1, sizeof *w);
            if (w && strlen(p) < sizeof w->path) {
                strcpy(w->path, p);
                FILE *f = FUNOPEN(w, NULL, (void *)wm_write, (void *)wm_seek, (void *)wm_close);
                if (f) return f;
            }
            free(w);
        } else if (m[0] == 'r' && !plus) {
            mutexLock(&g_wmtx);
            WEnt *e = w_find(p);
            if (e) {
                if (!e->exists) { mutexUnlock(&g_wmtx); errno = ENOENT; return NULL; }
                RMem *r = calloc(1, sizeof *r);
                if (r) { r->n = e->size; r->b = malloc(r->n ? r->n : 1);
                         if (r->b) { if (r->n) memcpy(r->b, e->data, r->n); mutexUnlock(&g_wmtx);
                                     FILE *f = FUNOPEN(r, (void *)rm_read, NULL, (void *)rm_seek, (void *)rm_close);
                                     if (f) return f; free(r->b); free(r); goto real; }
                         free(r); }
            }
            mutexUnlock(&g_wmtx);
            /* 0.35: leer el archivo entero a memoria y cerrar la SD enseguida. Si el juego deja un FILE de lectura
               abierto (no cierra), la SD queda bloqueada y escribir el mismo archivo da "errno 5: I/O error"
               (Backup.sav en las 0.33/0.34). Asi ningun archivo de guardado queda abierto en la SD. */
            FILE *rf = fopen(p, "rb");
            if (!rf) { compat_note_missing("archivo", p, m); return NULL; }
            RMem *r = calloc(1, sizeof *r);
            if (r && fseek(rf, 0, SEEK_END) == 0) {
                long sz = ftell(rf);
                if (sz >= 0 && sz <= 4 * 1024 * 1024 && fseek(rf, 0, SEEK_SET) == 0) {
                    r->n = (size_t)sz; r->b = malloc(r->n ? r->n : 1);
                    if (r->b && fread(r->b, 1, r->n, rf) == r->n) {
                        fclose(rf);
                        FILE *f = FUNOPEN(r, (void *)rm_read, NULL, (void *)rm_seek, (void *)rm_close);
                        if (f) return f;
                        free(r->b); free(r); return fopen(p, m);
                    }
                    free(r->b);
                }
            }
            free(r);
            fseek(rf, 0, SEEK_SET); setvbuf(rf, NULL, _IOFBF, 64 * 1024);
            return rf;
        } else w_forget(p);              /* "a", "r+", "w+": que la SD tenga la ultima version y se cambia alli */
    }
real:;
    if (m && m[0] != 'r' && is_save_path(p)) mkdir_parents(p);
    FILE *f = fopen(p, m);
    if (f && m && m[0] == 'r') setvbuf(f, NULL, _IOFBF, 64 * 1024);   /* leer la SD en pedazos grandes */
    if (!f) compat_note_missing("archivo", p, m);
    if (f && m && m[0] != 'r' && strstr(p, "runtime.log")) g_modlog = f;
    return f;
}
size_t compat_fwrite(const void *b, size_t s, size_t n, void *f) { if (es_std(f)) { std_out(b, s * n); return n; } return fwrite(b, s, n, f); }
int compat_fflush(void *f) {
    if (f && f == (void *)g_modlog) {   /* el mod vacia su runtime.log en cada linea (unos 60 ms en la SD): una vez por segundo basta */
        static u64 last; u64 now = armTicksToNs(armGetSystemTick());
        if (now - last < 1000000000ull) return 0;
        last = now;
    }
    return es_std(f) ? 0 : fflush(f);
}
int compat_fputc(int c, void *f) { return es_std(f) ? compat_putchar(c) : fputc(c, f); }
int compat_ferror(void *f) { return es_std(f) ? 0 : ferror((FILE *)f); }
int compat_vfprintf(void *f, const char *fmt, va_list ap) { return es_std(f) ? std_vf(fmt, ap) : vfprintf(f, fmt, ap); }
int compat_fprintf(void *f, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = compat_vfprintf(f, fmt, ap); va_end(ap); return r; }
/* borrar: si el archivo esta en la cache, se marca borrado (el hilo lo borra de la SD). Si no, se borra de verdad y se
   recuerda que ya no existe, para que el siguiente borrado del mismo archivo no vuelva a tocar la SD. */
static int w_remove(const char *p) {
    if (!is_save_path(p)) return remove(p);
    mutexLock(&g_wmtx);
    g_w_rm++;
    WEnt *e = w_find(p);
    if (e) {
        int had = e->exists;
        if (had) { free(e->data); e->data = NULL; e->size = 0; e->exists = 0; e->dirty = 1; e->gen++; }
        mutexUnlock(&g_wmtx);
        if (had) { w_start(); return 0; }
        errno = ENOENT; return -1;
    }
    mutexUnlock(&g_wmtx);
    int r = remove(p);
    mutexLock(&g_wmtx);
    e = w_add(p);
    if (e && !e->dirty) { e->exists = 0; e->size = 0; }
    mutexUnlock(&g_wmtx);
    return r;
}
int compat_remove(const char *p) { FIX(p); return w_remove(p); }
int compat_unlink(const char *p) { FIX(p); return w_remove(p); }
int compat_rename(const char *a, const char *b) {
    char x[512]; a = fixpath(a, x, sizeof x); FIX(b);
    w_forget(a); w_forget(b);
    mkdir_parents(b);
    if (!rename(a, b)) return 0;
    /* En Linux rename pisa el archivo que ya exista; en la Switch falla. El mod guarda asi los ajustes (registry.dat.tmp ->
       registry.dat) y el juego sus partidas: nunca se actualizaban. Se aparta el viejo y se borra cuando el nuevo ya esta. */
    int er = errno; struct stat sa, sb;
    if (stat(a, &sa) || stat(b, &sb) || S_ISDIR(sb.st_mode) || S_ISDIR(sa.st_mode)) { errno = er; return -1; }
    char v[600]; snprintf(v, sizeof v, "%s.viejo", b); remove(v);
    if (rename(b, v)) { static int k; if (k++ < 8) plog("renombrar: no se pudo apartar %s: %s", b, strerror(errno)); return -1; }
    if (rename(a, b)) { er = errno; rename(v, b); errno = er; return -1; }
    remove(v);
    return 0;
}

/* ---------- funopen (BSD): el juego abre sus assets asi (AAsset + funciones de leer/mover/cerrar) ---------- */
#ifndef __NEWLIB__
FILE *funopen(const void *, int (*)(void *, char *, int), int (*)(void *, const char *, int), long (*)(void *, long, int), int (*)(void *));
#endif
FILE *compat_funopen(const void *c, void *rd, void *wr, void *sk, void *cl) {
    /* se llama por un puntero generico: todos los argumentos son punteros (mismo ABI), y asi no importa cual tipo
       exacto declare newlib para las funciones de leer/mover (int o size_t, long o long long son 64 bits igual) */
    FILE *(*fo)(const void *, void *, void *, void *, void *) = (FILE *(*)(const void *, void *, void *, void *, void *))(void (*)(void))funopen;
    FILE *f = fo(c, rd, wr, sk, cl);
    static int n; if (!f || n++ < 3) plog("funopen -> %p", (void *)f);
    return f;
}

/* ---------- open: banderas de Linux/bionic -> newlib ---------- */
/* codigo traducido que guarda el mod: sin fsync la SD no apunta el tamano nuevo y al salir con HOME se pierde todo */
static int g_jitc_fd = -1;
void compat_fd_cerrado(int fd) { if (fd == g_jitc_fd) g_jitc_fd = -1; }
void compat_jitcache_tick(void) {
    static long ant; static int fdant = -1, n; struct stat s;
    if (g_jitc_fd < 0 || fstat(g_jitc_fd, &s)) return;
    if (fdant == g_jitc_fd && s.st_size == ant) return;
    fsync(g_jitc_fd); ant = (long)s.st_size; fdant = g_jitc_fd;
    if (n++ < 12) plog("jit: cache de codigo en la SD: %ld KB", ant >> 10);
}
int compat_open(const char *p, int fl, ...) {
    FIX(p);
    if (is_save_path(p)) { if (fl & 0x243) w_forget(p); else w_flush_path(p); if (fl & 0x40) mkdir_parents(p); }
    int nf = fl & 3;
    if (fl & 0x40) nf |= O_CREAT;
    if (fl & 0x80) nf |= O_EXCL;
    if (fl & 0x200) nf |= O_TRUNC;
    if (fl & 0x400) nf |= O_APPEND;
    int fd = open(p, nf, 0644);
    if (fd < 0) compat_note_missing("archivo (open)", p, (fl & 3) ? "escritura" : "lectura");
    if (fd >= 0 && (fl & 3) && strstr(p, "/jit_cache/")) { g_jitc_fd = fd; plog("jit: cache de codigo abierta para escribir (fl=0x%x)", fl); }
    { extern void lector_open(int, int); lector_open(fd, (fl & 3) == 0 && strstr(p, "/game/") != NULL); }
    return fd;
}
long lector_pread(int fd, void *b, size_t n, long off);
long compat_pread64(int fd, void *buf, size_t n, long off) { return lector_pread(fd, buf, n, off); }

/* struct stat de bionic arm64 (128 bytes): el tamano va en el offset 48 */
static void fill_bionic_stat(void *out, const struct stat *s) {
    uint8_t *o = out; memset(o, 0, 128);
    uint32_t mode = (uint32_t)(S_ISDIR(s->st_mode) ? 040755 : 0100644);
    uint32_t one = 1; int32_t bs = 4096;
    int64_t size = s->st_size, blocks = (s->st_size + 511) / 512, t = (int64_t)s->st_mtime;
    memcpy(o + 16, &mode, 4); memcpy(o + 20, &one, 4);
    memcpy(o + 48, &size, 8); memcpy(o + 56, &bs, 4); memcpy(o + 64, &blocks, 8);
    memcpy(o + 72, &t, 8); memcpy(o + 88, &t, 8); memcpy(o + 104, &t, 8);
}
int compat_stat(const char *p, void *out) {
    FIX(p);
    if (is_save_path(p)) w_flush_path(p);
    struct stat s;
    if (stat(p, &s)) return -1;
    fill_bionic_stat(out, &s);
    return 0;
}
/* fstat TAMBIEN debe llenar el formato bionic; si no, el juego lee el tamano del .exe en el offset
   equivocado -> cree que mide basura -> 'not a PE32+ image'. */
int compat_fstat(int fd, void *out) {
    struct stat s;
    if (fstat(fd, &s)) return -1;
    fill_bionic_stat(out, &s);
    return 0;
}

/* dirent de bionic: ino u64, off i64, reclen u16, type u8, name[256] */
/* access/lstat tambien tienen que traducir la ruta (/sdcard/... -> SD); si no, el juego cree que
   TheForest.exe no existe aunque este. Se resuelven por stat, que ya traduce y funciona en la SD. */
int compat_access(const char *p, int mode) { (void)mode; FIX(p); struct stat s; return stat(p, &s) ? -1 : 0; }
int compat_lstat(const char *p, void *out) { return compat_stat(p, out); }

static __thread char t_dir[512]; static __thread DIR *t_dird;
void *compat_opendir(const char *p) { FIX(p); compat_wcache_flush_all(); DIR *d = opendir(p); t_dird = d; snprintf(t_dir, sizeof t_dir, "%s", p); return d; }
static __thread uint8_t t_dent[280];
void *compat_readdir(void *d) {
    struct dirent *e;
    for (;;) {
        if (!(e = readdir((DIR *)d))) return NULL;
        const char *c = e->d_name; while (*c && !(*c & 0x80)) c++;
        if (!*c || d != t_dird) break;
        char v[800]; struct stat st; snprintf(v, sizeof v, "%s/%s", t_dir, e->d_name);
        if (!stat(v, &st)) break;   /* se lista pero no se puede abrir: se salta (su copia con %XX si sale) */
    }
    memset(t_dent, 0, sizeof t_dent);
    uint16_t rl = sizeof t_dent;
    t_dent[18] = (e->d_type == DT_DIR) ? 4 : 8;
    memcpy(t_dent + 16, &rl, 2);
    strncpy((char *)t_dent + 19, e->d_name, 255);
    raros_leer((char *)t_dent + 19);
    return t_dent;
}

#include "loader.h"
extern SoImage g_so;
/* ---------- memoria ---------- */
int compat_posix_memalign(void **out, size_t al, size_t n) { void *p = memalign(al, n); if (!p) return ENOMEM; memset(p, 0, n); *out = p; med_pon(p, n, __builtin_return_address(0)); return 0; }
static void mmap_readinto(void *dst, size_t len, int fd, long off) {
    if (fd < 0) return;
    size_t done = 0;
    while (done < len) { long r = lector_pread(fd, (char *)dst + done, len - done, off + (long)done); if (r <= 0) break; done += (size_t)r; }
    if (done < len) memset((char *)dst + done, 0, len - done);
}
/* Tramos mapeados como memoria de codigo (el PE en 0x140000000 y demas). compat_mprotect
   solo cambia permisos dentro de estos; fuera, finge exito como en Android. */
#define MAXCODE 16
static struct { uintptr_t base; size_t size; } g_code[MAXCODE];
static int g_ncode = 0;
static int in_code_region(uintptr_t a, size_t n) {
    for (int i = 0; i < g_ncode; i++)
        if (a >= g_code[i].base && a + n <= g_code[i].base + g_code[i].size) return 1;
    return 0;
}

static void dump_regions_once(void) {
    static int done = 0; if (done) return; done = 1;
    struct { const char *nm; int id; } R[] = {
        {"Alias", 2}, {"Heap", 4}, {"Aslr", 12}, {"Stack", 14},
    };
    for (unsigned i = 0; i < sizeof(R)/sizeof(R[0]); i++) {
        u64 base = 0, size = 0;
        svcGetInfo(&base, R[i].id,     CUR_PROCESS_HANDLE, 0);
        svcGetInfo(&size, R[i].id + 1, CUR_PROCESS_HANDLE, 0);
        plog("region %-5s base=0x%llx size=0x%llx fin=0x%llx", R[i].nm,
             (unsigned long long)base, (unsigned long long)size,
             (unsigned long long)(base + size));
    }
}
void *mapa_nuevo(size_t n); int mapa_dentro(const void *a, size_t n), mapa_soltar(void *a, size_t n); extern size_t g_map_live, g_gc_mem;   /* mapa.c */
void *gc_nuevo(size_t n); int gc_dentro(const void *a, size_t n);
int compat_munmap(void *a, size_t n) { return mapa_soltar(a, n); }
/* MADV_DONTNEED: quien lo pide espera leer ceros despues (VirtualFree MEM_DECOMMIT) */
int compat_madvise(void *a, size_t n, int adv) { if (adv == 4 && mapa_dentro(a, n)) memset(a, 0, n); return 0; }
static int en_heap(uintptr_t a) {
    static u64 b, s; if (!s) { svcGetInfo(&b, InfoType_HeapRegionAddress, CUR_PROCESS_HANDLE, 0); svcGetInfo(&s, InfoType_HeapRegionSize, CUR_PROCESS_HANDLE, 0); }
    return a - b < s;
}
extern int g_gc_tope;
/* (aqui habia un medidor que pedia a Mono el nombre de los metodos con el candado del GC tomado: si otro hilo tenia el
   candado de Mono y esperaba al GC, los dos se quedaban trabados para siempre al cargar el mundo. No llamar a Mono desde aqui.) */
void *compat_mmap(void *a, size_t len, int prot, int fl, int fd, long off) {
    size_t al = (len + 0xfff) & ~(size_t)0xfff;
    if (prot & 4) { static int nx; if (nx < 24) { nx++; plog("mmap EJECUTABLE: pista 0x%llx len 0x%zx prot=%d flags=0x%x fd=%d (llama +0x%llx)",
        (unsigned long long)(uintptr_t)a, len, prot, fl, fd, (unsigned long long)((uintptr_t)__builtin_return_address(0) - g_game_base)); }
        if (fd < 0 || (fl & 0x20)) { void *x = jit_mem_alloc(len); return x ? x : (void *)-1; } }

    /* El recompilador pide su ImageBase (0x140000000) como PISTA de direccion y exige que mmap
       devuelva esa direccion EXACTA. En Horizon, svcMapMemory no vale para direcciones arbitrarias
       (InvalidMemoryRegion); la API correcta para pedir RAM en una direccion concreta es
       svcMapPhysicalMemory, pero SOLO dentro de la region 'alias'. Volcamos las regiones al log
       e intentamos svcMapPhysicalMemory; si la direccion no esta en alias, caemos al heap y el
       log dice las regiones para pivotar. */
    if (a && (uintptr_t)a < 0x200000000ull && !en_heap((uintptr_t)a)) {   /* solo las fijas del mod; el GC de Mono da pistas del heap que da igual cumplir */
        dump_regions_once();
        u64 aslr_b = 0, aslr_s = 0;
        svcGetInfo(&aslr_b, 12, CUR_PROCESS_HANDLE, 0);   /* AslrRegionAddress */
        svcGetInfo(&aslr_s, 13, CUR_PROCESS_HANDLE, 0);   /* AslrRegionSize */
        uintptr_t want = (uintptr_t)a;
        if (want >= aslr_b && want + al <= aslr_b + aslr_s) {
            /* 0x140000000 cae en la region ASLR: lo mapeamos como MEMORIA DE CODIGO en esa
               direccion exacta (igual que el loader carga libmain), puesto RW para que el mod
               copie el PE; luego compat_mprotect lo pasa a RX por tramos. Resuelve la direccion
               fija Y el W^X de Horizon a la vez. */
            void *rw = memalign(0x1000, al);
            if (rw) {
                memset(rw, 0, al);
                Handle proc = envGetOwnProcessHandle();
                Result rc = svcMapProcessCodeMemory(proc, (u64)want, (u64)(uintptr_t)rw, al);
                if (R_SUCCEEDED(rc)) {
                    rc = svcSetProcessMemoryPermission(proc, (u64)want, al, Perm_Rw);
                    if (R_SUCCEEDED(rc)) {
                        virtmemLock(); virtmemAddReservation((void *)want, al); virtmemUnlock();
                        if (g_ncode < MAXCODE) { g_code[g_ncode].base = want; g_code[g_ncode].size = al; g_ncode++; }
                        if (fd >= 0 && !(fl & 0x20)) mmap_readinto((void *)want, len, fd, off);
                        plog("mmap pista 0x%llx (len 0x%zx) OK (CodeMemory RW)", (unsigned long long)want, al);
                        return (void *)want;
                    }
                    plog("mmap pista 0x%llx: setperm Rw rc=0x%x -> heap", (unsigned long long)want, rc);
                    svcUnmapProcessCodeMemory(proc, (u64)want, (u64)(uintptr_t)rw, al);
                } else {
                    plog("mmap pista 0x%llx (len 0x%zx): MapProcessCodeMemory rc=0x%x -> heap",
                         (unsigned long long)want, al, rc);
                }
                free(rw);
            }
        } else {
            plog("mmap pista 0x%llx (len 0x%zx): fuera de ASLR (0x%llx-0x%llx) -> heap",
                 (unsigned long long)want, al, (unsigned long long)aslr_b, (unsigned long long)(aslr_b + aslr_s));
        }
        /* cae al heap normal abajo */
    }

    if ((fl & 0x10) && a && (mapa_dentro(a, al) || gc_dentro(a, al))) {   /* MAP_FIXED sobre memoria que ya es suya: se queda ahi, en blanco */
        memset(a, 0, al);
        if (!(fl & 0x20) && fd >= 0) mmap_readinto(a, len, fd, off);
        return a;
    }
    if (fd < 0 && (uintptr_t)__builtin_return_address(0) - g_game_base == 0x477e4c) {   /* GC_unix_get_mem de libmain */
        void *g = gc_nuevo(al);
        if (g) return g;
        if (g_gc_tope) return (void *)-1;
    }
    if (al >= (8u << 20)) { static int ng; if (ng++ < 40) plog("mmap grande: %zu MB (llama +0x%llx)", al >> 20, (unsigned long long)((uintptr_t)__builtin_return_address(0) - g_game_base)); }
    void *p = mapa_nuevo(al);
    if (!p) { static int nf; if (nf++ < 10) plog("mmap: sin memoria para %zu KB", al >> 10); return (void *)-1; }
    if ((fl & 0x20) || fd < 0) return p;   /* anonimo: memoria en blanco */
    mmap_readinto(p, len, fd, off);   /* respaldado por archivo: reservar y leer */
    return p;
}

/* El mod cambia permisos de las secciones del PE tras mapearlo (p.ej. pide ejecutable).
   Logueamos cada llamada para ver el patron; si pide ejecutable intentamos svcSetMemoryPermission
   (probablemente no permitido en memoria normal -> confirma que hace falta memoria de codigo/JIT).
   Devolvemos 0 (exito) para que el mod avance lo mas posible y el log muestre hasta donde llega. */
int compat_mprotect(void *addr, size_t len, int prot) {
    uintptr_t a = (uintptr_t)addr & ~(uintptr_t)0xfff;
    size_t al = (((uintptr_t)addr + len + 0xfff) & ~(uintptr_t)0xfff) - a;
    if (JIT_IN(a)) {   /* JIT: siempre se puede escribir (excp.s); al pasar a ejecutable solo falta la cache */
        if (prot & 4) jit_mem_sync((void *)a, al);
        return 0;
    }
    int code = in_code_region(a, al);
    static int nmp; if (code || nmp++ < 12) plog("mprotect 0x%llx len 0x%zx prot=%d%s%s%s code=%d", (unsigned long long)(uintptr_t)addr, len, prot,
         (prot & 1) ? " R" : "", (prot & 2) ? " W" : "", (prot & 4) ? " X" : "", code);
    if (code) {
        Handle proc = envGetOwnProcessHandle();
        u32 perm = (prot & 4) ? Perm_Rx : (prot & 2) ? Perm_Rw : (prot & 1) ? Perm_R : Perm_None;
        if (prot & 4) armDCacheFlush((void *)a, al);               /* que lo escrito llegue a RAM */
        Result rc = svcSetProcessMemoryPermission(proc, a, al, perm);
        if (R_FAILED(rc)) plog("  setperm perm=%u rc=0x%x", perm, rc);
        else if (prot & 4) armICacheInvalidate((void *)a, al);     /* que la CPU lea codigo fresco */
    }
    return 0;
}

/* ---------- tiempo ---------- */
typedef struct { int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; long tm_gmtoff; const char *tm_zone; } BTm;
static __thread BTm t_tm;
void *compat_localtime(const time_t *t) {
    struct tm *r = localtime(t);
    if (!r) return NULL;
    memcpy(&t_tm, r, 9 * sizeof(int));
    t_tm.tm_gmtoff = 0; t_tm.tm_zone = "UTC";
    return &t_tm;
}
size_t compat_strftime(char *s, size_t n, const char *fmt, const BTm *b) {
    struct tm t; memset(&t, 0, sizeof t);
    memcpy(&t, b, 9 * sizeof(int));
    return strftime(s, n, fmt, &t);
}
typedef struct { long sec, nsec; } BTs;
/* El juego guarda la hora en 32 bits (LoadSave.Awake: Convert.ToInt32): con la consola despues de enero de 2038 truena y la
   partida nunca arranca (el reloj del usuario decia 2053). Se restan 28 anios las veces que haga falta: mismo calendario. */
static long long hora_ok(long long s) { while (s >= 0x7fffffffll - 366ll * 86400) s -= 883612800ll; return s; }
int compat_gettimeofday(struct timeval *tv, void *tz) { (void)tz; int r = gettimeofday(tv, NULL); if (!r && tv) tv->tv_sec = (time_t)hora_ok(tv->tv_sec); return r; }
time_t compat_time(time_t *t) { time_t v = (time_t)hora_ok(time(NULL)); if (t) *t = v; return v; }
static long long realtime_ns(void) {   /* con fraccion de segundo: con time() las esperas con tope fallaban hasta por 1 s */
    struct timeval tv; compat_gettimeofday(&tv, NULL);
    return (long long)tv.tv_sec * 1000000000ll + (long long)tv.tv_usec * 1000;
}
int compat_clock_gettime(int id, BTs *ts) {
    if (id == 0 || id == 5) {                 /* REALTIME */
        long long r = realtime_ns(); ts->sec = (long)(r / 1000000000ll); ts->nsec = (long)(r % 1000000000ll); return 0;
    }
    u64 ns = armTicksToNs(armGetSystemTick());  /* MONOTONIC, BOOTTIME, CPU... */
    ts->sec = (long)(ns / 1000000000ull); ts->nsec = (long)(ns % 1000000000ull);
    return 0;
}
/* 0 = ceder el turno: -1 deja que entre tambien un hilo de otro nucleo (0 solo miraba el propio) */
static void dormir(s64 ns) { svcSleepThread(ns > 0 ? ns : YieldType_WithCoreMigration); }
int compat_nanosleep(const BTs *r, BTs *rem) { dormir((s64)r->sec * 1000000000ll + r->nsec); if (rem) rem->sec = rem->nsec = 0; return 0; }
int compat_usleep(unsigned us) { dormir((s64)us * 1000); return 0; }
unsigned compat_sleep(unsigned s) { svcSleepThread((s64)s * 1000000000ll); return 0; }
int compat_sched_yield(void) { dormir(0); return 0; }
long compat_gettid(void) { return (long)(uintptr_t)threadGetSelf(); }
long compat_sysconf(int n) {
    switch (n) {
        case 39: case 40: return 4096;      /* _SC_PAGESIZE */
        case 96: case 97: { u64 m = 0; svcGetInfo(&m, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0);
                            int n = __builtin_popcountll(m & 0xf); return n ? n : 3; }   /* 4 desde el forwarder */
        case 98: case 99: return 262144;    /* paginas: ~1 GB */
        case 4: return 1024;                /* _SC_OPEN_MAX */
        case 6: return 100;                 /* _SC_CLK_TCK */
        case 71: case 72: return 4096;      /* tamano de buffer para getgrgid_r / getpwuid_r */
        default: return -1;
    }
}
/* Estas devolvian 0 ("bien") sin llenar la respuesta y el juego usaba basura de la pila: Mono sacaba de getrlimit cuantos
   manejadores reservar y fallaba con "mono_threads_platform_register: failed to create handle". */
int compat_getrlimit(int what, uint64_t *l) { l[0] = what == 7 ? 1024 : what == 3 ? 8u << 20 : ~0ull; l[1] = what == 7 ? 1024 : ~0ull; return 0; }   /* 7 = archivos, 3 = pila */
int compat_uname(char *u) {   /* 6 campos de 65 bytes */
    static const char *const v[6] = { "Linux", "localhost", "4.9.0", "#1", "aarch64", "" };
    memset(u, 0, 6 * 65);
    for (int i = 0; i < 6; i++) strcpy(u + i * 65, v[i]);
    return 0;
}
int compat_gethostname(char *b, size_t n) { snprintf(b, n, "localhost"); return 0; }
int compat_clock_getres(int id, BTs *t) { (void)id; if (t) { t->sec = 0; t->nsec = 52; } return 0; }   /* reloj de 19.2 MHz */
int compat_getrusage(int who, void *r) { (void)who; memset(r, 0, 144); return 0; }
int compat_getresuid(unsigned *r, unsigned *e, unsigned *s) { *r = *e = *s = 0; return 0; }
int compat_statfs(const char *p, uint64_t *o) {   /* arm64: type, bsize, blocks, bfree, bavail, files, ffree, fsid, namelen, frsize... (120 bytes) */
    (void)p; memset(o, 0, 120); o[0] = 0x4d44; o[1] = 4096; o[2] = 8u << 20; o[3] = o[4] = 2u << 20; o[8] = 255; o[9] = 4096; return 0;
}
int compat_statvfs(const char *p, uint64_t *o) {  /* bsize, frsize, blocks, bfree, bavail, files, ffree, favail, fsid, flag, namemax */
    (void)p; memset(o, 0, 112); o[0] = o[1] = 4096; o[2] = 8u << 20; o[3] = o[4] = 2u << 20; o[10] = 255; return 0;
}
int compat_poll(void *f, unsigned long n, int ms) {   /* sin sockets ni pipes de verdad: nada listo, pero se respeta la espera */
    for (unsigned long i = 0; i < n; i++) ((short *)f)[i * 4 + 3] = 0;
    svcSleepThread(ms < 0 ? 100000000ll : (s64)ms * 1000000ll);
    return 0;
}
int compat_select(int n, uint64_t *r, uint64_t *w, uint64_t *e, const long *tv) {   /* sin sockets: solo espera */
    if (r) memset(r, 0, 128);
    if (w) memset(w, 0, 128);
    if (e) memset(e, 0, 128);
    (void)n; svcSleepThread(tv ? (s64)tv[0] * 1000000000ll + tv[1] * 1000 : 100000000ll);
    return 0;
}
int compat_pthread_getschedparam(unsigned long t, int *pol, int *par) { (void)t; if (pol) *pol = 0; if (par) *par = 0; return 0; }
static long futex_call(int *addr, int op, int val, const BTs *to);
/* syscall: gettid (178), rt_sigprocmask (135) y process_vm_readv (270, DXVK lee su propia memoria). */
struct tfx_iov { void *base; size_t len; };
/* El mod lee asi memoria que quiza no exista (pilas, punteros del juego): hay que comprobarla antes de copiar. */
static size_t readable(uintptr_t p, size_t n) {
    size_t ok = 0;
    while (ok < n) {
        MemoryInfo mi; u32 pi;
        if (R_FAILED(svcQueryMemory(&mi, &pi, p + ok)) || !(mi.perm & Perm_R)) break;
        ok = mi.addr + mi.size - p;
    }
    return ok < n ? ok : n;
}
static long vm_read(const struct tfx_iov *l, unsigned long ln, const struct tfx_iov *r, unsigned long rn) {
    if (!l || !r) { errno = EINVAL; return -1; }
    unsigned long li = 0, ri = 0; size_t lo = 0, ro = 0, total = 0;
    while (li < ln && ri < rn) {
        size_t a = l[li].len - lo, b = r[ri].len - ro, c = a < b ? a : b;
        if (c) {
            size_t k = readable((uintptr_t)r[ri].base + ro, c);
            memcpy((char *)l[li].base + lo, (char *)r[ri].base + ro, k);
            total += k;
            if (k < c) { if (!total) { errno = EFAULT; return -1; } return (long)total; }
        }
        lo += c; ro += c;
        if (lo >= l[li].len) { li++; lo = 0; }
        if (ro >= r[ri].len) { ri++; ro = 0; }
    }
    return (long)total;
}
long compat_process_vm_readv(int pid, const struct tfx_iov *l, unsigned long ln, const struct tfx_iov *r, unsigned long rn, unsigned long fl) { (void)pid; (void)fl; return vm_read(l, ln, r, rn); }
long compat_syscall(long n, ...) {
    if (n == 178) return compat_gettid();
    if (n == 98 || n == 278) {
        va_list ap; va_start(ap, n);
        long a = va_arg(ap, long), b = va_arg(ap, long), c = va_arg(ap, long), d = n == 98 ? va_arg(ap, long) : 0;
        va_end(ap);
        if (n == 278) { randomGet((void *)a, (size_t)b); return b; }   /* getrandom */
        return futex_call((int *)a, (int)b, (int)c, (const BTs *)d);
    }
    if (n == 135) return 0;
    if (n == 270) {   /* process_vm_readv: mismo proceso -> copiar remote_iov a local_iov */
        va_list ap; va_start(ap, n);
        (void)va_arg(ap, long);                                  /* pid (nosotros mismos) */
        const struct tfx_iov *liov = va_arg(ap, const struct tfx_iov *);
        unsigned long lcnt = va_arg(ap, unsigned long);
        const struct tfx_iov *riov = va_arg(ap, const struct tfx_iov *);
        unsigned long rcnt = va_arg(ap, unsigned long);
        va_end(ap);
        return vm_read(liov, lcnt, riov, rcnt);
    }
    plog("syscall(%ld) no soportado", n);
    return -1;
}
int compat_strerror_r(int e, char *buf, size_t n) { if (n) { strncpy(buf, strerror(e), n - 1); buf[n - 1] = 0; } return 0; }

/* TLS de Android: el codigo del juego lee el "stack guard" en TPIDR_EL0+0x28 (ranura 5 de bionic). En la Switch
   TPIDR_EL0 vale 0 (libnx usa TPIDRRO_EL0), por eso fallaba con far=0x28. Cada hilo que corre codigo del juego
   necesita su propio bloque de ranuras. */
static uint64_t g_main_tls[16];
#include "tls_mod.h"
static uint8_t *tls_make_block(void) { return tls_block_new((uint64_t)compat_gettid(), compat_stack_guard); }

void compat_tls_setup(void) {
    /* Si el .so ya cargo y trae TLS propio (.tdata/.tbss), cada hilo nuestro recibe su bloque y
       TPIDR_EL0 apunta a el (el TLS del modulo queda en tp + tls_boff). */
    if (tls_mod_count()) {
        uint8_t *tp = tls_make_block();
        if (!tp) return;
        __asm__ volatile("msr tpidr_el0, %0" :: "r"(tp));
        return;
    }
    /* todavia sin TLS del modulo (antes de cargar el .so): solo las ranuras bionic */
    uint64_t *t = g_main_tls;
    static int main_done;
    if (main_done) { t = calloc(16, sizeof(uint64_t)); if (!t) return; } else main_done = 1;
    t[1 + 1] = (uint64_t)compat_gettid();     /* ranura 1: id del hilo */
    t[1 + 5] = compat_stack_guard;           /* ranura 5: stack guard (el mismo valor que __stack_chk_guard) */
    uint64_t v = (uint64_t)(uintptr_t)(t + 1); /* TPIDR_EL0 apunta a la ranura 0; la -1 queda antes */
    __asm__ volatile("msr tpidr_el0, %0" :: "r"(v));
}

/* Helper del resolver TLSDESC (lo llama tlsdesc.s). desc[1] = tls_boff + offset de la variable,
   es decir el desplazamiento desde el tp de un bloque nuestro. Devuelve el offset a sumar al
   TPIDR_EL0 ACTUAL para llegar a la variable, sea cual sea el hilo:
   - hilo nuestro (tp marcado): devuelve desc[1] tal cual (camino rapido).
   - hilo ajeno (p.ej. de NVK, sin bloque): usa un bloque de respaldo compartido y devuelve
     (respaldo + desc[1]) - tp, para que [tp + offset] caiga en el respaldo y no se salga.
   Asi los accesos TLS del mod nunca fallan aunque el hilo no haya pasado por compat_tls_setup. */
static uint8_t *g_tls_fallback;
static Mutex g_tls_fb_mtx;
/* Se reserva el bloque de respaldo EN EL HILO PRINCIPAL al cargar (contexto seguro), para que el
   resolver nunca tenga que reservar memoria dentro de un hilo ajeno de NVK (donde calloc puede
   fallar/reentrar). Lo llama main tras cargar el .so. */
void compat_tls_prealloc(void) {
    if (!g_tls_fallback && tls_mod_count()) {
        g_tls_fallback = tls_make_block();
        plog("tls respaldo pre-reservado: %p (area 0x%x, %d librerias)", (void *)g_tls_fallback, TLS_AREA, tls_mod_count());
    }
}
uint64_t tlsdesc_resolve(const uint64_t *desc) {
    uintptr_t tp;
    __asm__ volatile("mrs %0, tpidr_el0" : "=r"(tp));
    if (tp && ((const uint64_t *)tp)[2] == TLS_MAGIC) return desc[1];   /* hilo nuestro */
    uint8_t *fb = g_tls_fallback;
    if (!fb) {
        mutexLock(&g_tls_fb_mtx);
        if (!g_tls_fallback) g_tls_fallback = tls_make_block();
        fb = g_tls_fallback;
        mutexUnlock(&g_tls_fb_mtx);
    }
    static int nlog;
    if (nlog < 5) { nlog++; plog("tlsdesc ajeno: tp=0x%llx tp2=0x%llx fb=%p desc1=0x%llx",
        (unsigned long long)tp, (unsigned long long)(tp ? ((const uint64_t *)tp)[2] : 0),
        (void *)fb, (unsigned long long)desc[1]); }
    if (!fb) return desc[1];
    return ((uintptr_t)fb + desc[1]) - tp;
}
long compat_zero(void) { return 0; }
long compat_minus1(void) { return -1; }

/* ---------- salida / errores ---------- */
/* ---------- llamadas directas al sistema de Linux (svc #0) que trae el .so (el codigo del mod), ver so_patch_svc ---------- */
long compat_read(int fd, void *buf, size_t n);
long compat_write(int fd, const void *buf, size_t n);
int compat_close(int fd);
long compat_linux_svc(long a0, long a1, long a2, long a3, long a4, long a5, long nr) {
    long r;
    switch (nr) {
    case 34: { const char *p = (const char *)a1; FIX(p); r = mkdir(p, 0777) ? -errno : 0; break; }      /* mkdirat */
    case 56: r = compat_open((const char *)a1, (int)a2, (int)a3); if (r < 0) r = -errno; break;          /* openat */
    case 63: r = compat_read((int)a0, (void *)a1, (size_t)a2); if (r < 0) r = -errno; break;             /* read */
    case 64: r = compat_write((int)a0, (const void *)a1, (size_t)a2); if (r < 0) r = -errno; break;      /* write */
    case 57: r = compat_close((int)a0); if (r < 0) r = -errno; break;                                    /* close */
    case 226: r = 0; break;                                                                              /* mprotect */
    case 93: case 94: plog("syscall directo: exit(%ld)", a0); guard_fail("exit (syscall directo)");
    default: r = -38; break;                                                                             /* ENOSYS */
    }
    static int n; if (n++ < 24) plog("syscall directo %ld (%lx, %lx, %lx) -> %ld", nr, a0, a1, a2, r);
    (void)a3; (void)a4; (void)a5;
    return r;
}

void compat_exit(int c) { plog("el juego llamo exit(%d)", c); guard_fail("exit"); }
void compat__exit(int c) { plog("el juego llamo _exit(%d)", c); guard_fail("_exit"); }
void compat_abort(void) { guard_fail("abort"); }
uint64_t g_game_base;
void compat___stack_chk_fail(void) {
    uint64_t lr = (uint64_t)(uintptr_t)__builtin_return_address(0);
    plog("__stack_chk_fail llamado desde +0x%lx", (unsigned long)(lr - g_game_base));
    guard_fail("__stack_chk_fail (pila corrompida)");
}
void compat___assert2(const char *f, int l, const char *fn, const char *e) { plog("ASSERT %s:%d %s: %s", f, l, fn, e); guard_fail("assert"); }
int compat___android_log_print(int prio, const char *tag, const char *fmt, ...) {
    char b[768]; va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    plog("[A%d:%s] %s", prio, tag ? tag : "", b); return 0;
}
void compat___android_log_assert(const char *cond, const char *tag, const char *fmt, ...) {
    char b[768] = ""; if (fmt) { va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap); }
    plog("[ASSERT:%s] %s (%s)", tag ? tag : "", b, cond ? cond : ""); guard_fail("__android_log_assert");
}
void compat_android_set_abort_message(const char *m) { plog("abort_message: %s", m ? m : "(null)"); }
int compat___cxa_atexit(void *f, void *a, void *d) { (void)f; (void)a; (void)d; return 0; }
void compat___cxa_finalize(void *d) { (void)d; }
int compat___cxa_thread_atexit_impl(void *f, void *a, void *d) { (void)f; (void)a; (void)d; return 0; }
int compat___system_property_get(const char *n, char *v) { (void)n; v[0] = 0; return 0; }
unsigned compat_arc4random(void) { unsigned r; randomGet(&r, 4); return r; }
void compat_arc4random_buf(void *b, size_t n) { randomGet(b, n); }
unsigned compat_arc4random_uniform(unsigned up) { return up ? compat_arc4random() % up : 0; }

/* ======================= hilos (pthread de bionic -> libnx) ======================= */
/* Todos los tipos de bionic arrancan en ceros; guardamos el objeto de libnx a partir del byte 8 (cabe en 40/48/32 bytes). */
#define MTX(m) ((Mutex *)((char *)(m) + 8))
#define RMTX(m) ((RMutex *)((char *)(m) + 8))
#define IS_REC(m) ((((*(unsigned *)(m)) >> 14) & 3) == 1)

int compat_pthread_mutexattr_init(void *a) { *(int *)a = 0; return 0; }
int compat_pthread_mutexattr_settype(void *a, int t) { *(int *)a = t; return 0; }
int compat_pthread_mutexattr_destroy(void *a) { (void)a; return 0; }
int compat_pthread_mutex_init(void *m, const void *a) { memset(m, 0, 40); if (a) *(unsigned *)m = (unsigned)(*(const int *)a & 3) << 14; return 0; }
int compat_pthread_mutex_destroy(void *m) { (void)m; return 0; }
/* 0.29: CAUSA de la carga infinita. El juego bloquea el candado de la pantalla de carga (+0x448f6d4) en su hilo
   principal (+0x399524) y lo SUELTA OTRO HILO (+0x39c2e8, el que arma el mundo, al terminar). En Android (bionic) un
   mutex normal se puede soltar desde cualquier hilo. El Mutex de libnx no: solo su dueno puede soltarlo (el kernel
   rechaza el svcArbitrateUnlock de otro hilo sin avisar), asi que el candado se quedaba cerrado para siempre y el
   bucle de carga (+0x39f41c, su pthread_mutex_trylock en +0x39f754) nunca avanzaba: [0x6c]=0 en el log de la 0.28.
   Ahora los mutex normales son como los de bionic/Linux: una palabra (0 libre, 1 tomado, 2 tomado con esperas) y
   svcWaitForAddress/svcSignalToAddress, sin dueno. Los recursivos siguen con RMutex de libnx. Las variables de
   condicion pasan a un contador + las mismas llamadas, para que sirvan con este mutex. */
#define FX(m) ((volatile int *)((char *)(m) + 8))
static void fx_lock(volatile int *w) {
    int c = 0;
    if (__atomic_compare_exchange_n(w, &c, 1, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return;
    if (c != 2) c = __atomic_exchange_n(w, 2, __ATOMIC_ACQUIRE);
    while (c != 0) {
        svcWaitForAddress((void *)w, ArbitrationType_WaitIfEqual, 2, 100000000ll);   /* 100 ms tope, por si acaso */
        c = __atomic_exchange_n(w, 2, __ATOMIC_ACQUIRE);
    }
}
static int fx_trylock(volatile int *w) {
    int c = 0;
    return __atomic_compare_exchange_n(w, &c, 1, false, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED);
}
static void fx_unlock(volatile int *w) {
    if (__atomic_exchange_n(w, 0, __ATOMIC_RELEASE) == 2) svcSignalToAddress((void *)w, SignalType_Signal, 0, 1);
}
int compat_pthread_mutex_lock(void *m) { if (IS_REC(m)) rmutexLock(RMTX(m)); else fx_lock(FX(m)); return 0; }
int compat_pthread_mutex_unlock(void *m) { if (IS_REC(m)) rmutexUnlock(RMTX(m)); else fx_unlock(FX(m)); return 0; }
int compat_pthread_mutex_trylock(void *m) { return (IS_REC(m) ? rmutexTryLock(RMTX(m)) : fx_trylock(FX(m))) ? 0 : EBUSY; }
static void any_unlock(void *m, unsigned *rec_depth) {
    if (IS_REC(m)) { RMutex *r = RMTX(m); unsigned n = r->counter; *rec_depth = n; for (unsigned i = 0; i < n; i++) rmutexUnlock(r); }
    else fx_unlock(FX(m));
}
static void any_lock(void *m, unsigned rec_depth) {
    if (IS_REC(m)) { for (unsigned i = 0; i < (rec_depth ? rec_depth : 1); i++) rmutexLock(RMTX(m)); }
    else fx_lock(FX(m));
}

/* variable de condicion: contador de avisos en +8; flag "reloj monotonico" en +4 */
#define CSEQ(c) ((volatile int *)((char *)(c) + 8))
int compat_pthread_condattr_init(void *a) { *(int *)a = 0; return 0; }
int compat_pthread_condattr_setclock(void *a, int clk) { *(int *)a = clk; return 0; }
int compat_pthread_condattr_destroy(void *a) { (void)a; return 0; }
int compat_pthread_cond_init(void *c, const void *a) { memset(c, 0, 48); if (a) ((int *)c)[1] = *(const int *)a; return 0; }
int compat_pthread_cond_destroy(void *c) { (void)c; return 0; }
int compat_pthread_cond_signal(void *c) { __atomic_add_fetch(CSEQ(c), 1, __ATOMIC_SEQ_CST); svcSignalToAddress((void *)CSEQ(c), SignalType_Signal, 0, 1); return 0; }
int compat_pthread_cond_broadcast(void *c) { __atomic_add_fetch(CSEQ(c), 1, __ATOMIC_SEQ_CST); svcSignalToAddress((void *)CSEQ(c), SignalType_Signal, 0, -1); return 0; }
/* espera hasta 'ns' (o sin tope si ns < 0); 0 = despertado (o espurio), 110 = se acabo el tiempo */
static int cond_wait_ns(void *c, void *m, long long ns) {
    int seq = __atomic_load_n(CSEQ(c), __ATOMIC_SEQ_CST);
    unsigned depth = 0;
    any_unlock(m, &depth);
    Result r = svcWaitForAddress((void *)CSEQ(c), ArbitrationType_WaitIfEqual, seq, ns < 0 ? -1 : ns);
    any_lock(m, depth);
    return (r == KERNELRESULT(TimedOut)) ? 110 : 0;
}
extern volatile int g_game_thread_dead;
int compat_pthread_cond_wait(void *c, void *m) {
    /* tramos de 200 ms: si un hilo del juego se paro (import que falta), el que espera no se cuelga.
       Despertar de mas esta permitido en pthread (el juego vuelve a revisar su condicion). */
    int r = cond_wait_ns(c, m, 200000000ll);
    if (r == 110 && g_game_thread_dead) { unsigned d = 0; any_unlock(m, &d); guard_fail("esperaba a un hilo del juego que se detuvo"); }
    return 0;
}
int compat_pthread_cond_timedwait(void *c, void *m, const BTs *abs) {
    int clk = ((int *)c)[1];
    long long now, tgt = (long long)abs->sec * 1000000000ll + abs->nsec;
    if (clk == 1) now = (long long)armTicksToNs(armGetSystemTick()); else now = realtime_ns();
    long long d = tgt - now; if (d < 0) d = 0;
    return cond_wait_ns(c, m, d);
}

/* sem_t de bionic arm64 = 16 bytes (count + 3 int reservados); Semaphore de libnx tambien 16. Antes se borraban 32. */
_Static_assert(sizeof(Semaphore) <= 16, "Semaphore no cabe en sem_t");
int compat_sem_init(void *s, int sh, unsigned v) { (void)sh; memset(s, 0, 16); semaphoreInit((Semaphore *)s, v); return 0; }
int compat_sem_post(void *s) { semaphoreSignal((Semaphore *)s); return 0; }
int compat_sem_wait(void *s) { semaphoreWait((Semaphore *)s); return 0; }
int compat_sem_getvalue(void *s, int *v) { *v = (int)((Semaphore *)s)->count; return 0; }
int compat_sem_trywait(void *s) { if (semaphoreTryWait((Semaphore *)s)) return 0; errno = EAGAIN; return -1; }
#define B_ETIMEDOUT 110   /* el numero de Linux: el de newlib es otro */
int compat_sem_timedwait(void *sp, const BTs *abs) {
    Semaphore *s = sp; int r = 0;
    long long tgt = (long long)abs->sec * 1000000000ll + abs->nsec;
    mutexLock(&s->mutex);
    while (!s->count) {
        long long d = tgt - realtime_ns();
        if (d <= 0) { r = -1; break; }
        condvarWaitTimeout(&s->condvar, &s->mutex, (u64)d);
    }
    if (!r) s->count--;
    mutexUnlock(&s->mutex);
    if (r) errno = B_ETIMEDOUT;
    return r;
}

/* futex: lo usa la libreria estandar de Rust (el JIT) para sus candados y esperas */
static long futex_call(int *addr, int op, int val, const BTs *to) {
    int cmd = op & 0x7f;
    if (cmd == 1 || cmd == 10) { svcSignalToAddress(addr, SignalType_Signal, 0, val == 0x7fffffff ? -1 : val); return 0; }
    if (cmd == 0 || cmd == 9) {
        s64 ns = -1;
        if (to) {
            ns = (s64)to->sec * 1000000000ll + to->nsec;
            if (cmd == 9) ns -= (op & 0x100) ? realtime_ns() : (s64)armTicksToNs(armGetSystemTick());   /* tope absoluto */
            if (ns < 0) ns = 0;
        }
        Result rc = svcWaitForAddress(addr, ArbitrationType_WaitIfEqual, val, ns);
        if (R_SUCCEEDED(rc)) return 0;
        errno = rc == KERNELRESULT(TimedOut) ? B_ETIMEDOUT : EAGAIN;   /* EAGAIN: el valor ya habia cambiado */
        return -1;
    }
    static int n; if (n++ < 5) plog("futex: operacion %d no soportada", cmd);
    errno = ENOSYS; return -1;
}

/* rwlock: exclusivo y recursivo (simple y seguro; sin lectores simultaneos) */
int compat_pthread_rwlock_rdlock(void *l) { rmutexLock(RMTX(l)); return 0; }
int compat_pthread_rwlock_wrlock(void *l) { rmutexLock(RMTX(l)); return 0; }
int compat_pthread_rwlock_unlock(void *l) { rmutexUnlock(RMTX(l)); return 0; }

/* claves por hilo */
#define MAXKEYS 64
static int g_key_used[MAXKEYS]; static void (*g_key_dtor[MAXKEYS])(void *);
static __thread void *t_key_val[MAXKEYS];
static Mutex g_key_mtx;
int compat_pthread_key_create(unsigned *k, void (*d)(void *)) {
    mutexLock(&g_key_mtx);
    for (unsigned i = 0; i < MAXKEYS; i++) if (!g_key_used[i]) { g_key_used[i] = 1; g_key_dtor[i] = d; *k = i; mutexUnlock(&g_key_mtx); return 0; }
    mutexUnlock(&g_key_mtx); return EAGAIN;
}
int compat_pthread_key_delete(unsigned k) { if (k < MAXKEYS) { g_key_used[k] = 0; g_key_dtor[k] = NULL; } return 0; }
/* al terminar un hilo: la limpieza que registro cada clave (Mono da de baja ahi sus hilos) */
static void claves_fin(void) {
    for (int v = 0, hubo = 1; v < 4 && hubo; v++) {
        hubo = 0;
        for (int i = 0; i < MAXKEYS; i++) { void *x = t_key_val[i]; void (*d)(void *) = g_key_dtor[i]; if (x && d && g_key_used[i]) { t_key_val[i] = NULL; d(x); hubo = 1; } }
    }
}
int compat_pthread_setspecific(unsigned k, const void *v) { if (k >= MAXKEYS) return EINVAL; t_key_val[k] = (void *)v; return 0; }
void *compat_pthread_getspecific(unsigned k) { return k < MAXKEYS ? t_key_val[k] : NULL; }

/* Limpieza al terminar (como bionic): el recolector de C# da de baja asi a cada hilo de Mono (GC_start_routine). Eran funciones
   vacias: el hilo seguia en la lista del GC y, al devolverse su pila, el GC leia memoria que ya no existe. */
typedef struct Limpia { struct Limpia *antes; void (*fn)(void *); void *arg; } Limpia;
static __thread Limpia *t_limpia;
void compat___pthread_cleanup_push(Limpia *c, void (*fn)(void *), void *arg) { c->fn = fn; c->arg = arg; c->antes = t_limpia; t_limpia = c; }
void compat___pthread_cleanup_pop(Limpia *c, int correr) { t_limpia = c->antes; if (correr) c->fn(c->arg); }
static void limpias_fin(void) { while (t_limpia) { Limpia *c = t_limpia; t_limpia = c->antes; c->fn(c->arg); } }

static RMutex g_once_mtx;
int compat_pthread_once(int *o, void (*f)(void)) {
    rmutexLock(&g_once_mtx);
    if (!*o) { *o = 1; f(); }
    rmutexUnlock(&g_once_mtx);
    return 0;
}

/* hilos: pthread_t es un puntero a ThRec */
typedef struct ThRec { Thread t; void *(*fn)(void *); void *arg; void *ret; int detached, started, fin; } ThRec;
static ThRec g_main_rec;
static __thread ThRec *t_self;
/* hilos vivos, para ver donde esta cada uno si el juego se queda esperando */
#define MAXLIVE 160
static ThRec *g_live[MAXLIVE];
static Mutex g_live_mtx;
static void live_set(ThRec *r, int on) {
    mutexLock(&g_live_mtx);
    for (int i = 0; i < MAXLIVE; i++) if (on ? !g_live[i] : g_live[i] == r) { g_live[i] = on ? r : NULL; break; }
    mutexUnlock(&g_live_mtx);
}
/* Pausa cada hilo un instante, copia pc/lr y la cadena de llamadas (fp) y lo reanuda. Nada de plog ni malloc
   mientras hay uno pausado (podria tener tomado el candado del log o de malloc). */
void compat_sample_threads(uint64_t base, uint64_t size, int reps) {
    /* cada hilo: pc y la cadena de llamadas (solo las direcciones dentro del juego, hasta 12) */
    #define NFR 12
    static struct { uint64_t fn, pc, fr[NFR]; int ok, nfr; } out[MAXLIVE * 4];
    int n = 0;
    for (int rep = 0; rep < reps; rep++) {
        mutexLock(&g_live_mtx);
        for (int i = 0; i < MAXLIVE && n < MAXLIVE * 4; i++) {
            ThRec *r = g_live[i];
            if (!r) continue;
            /* repeticiones: solo el hilo principal del juego (android_app_entry), para ver varias partes de su cuadro */
            if (rep && (uint64_t)(uintptr_t)r->fn != base + 0x423274) continue;
            memset(&out[n], 0, sizeof out[n]);
            out[n].fn = (uint64_t)(uintptr_t)r->fn;
            if (R_SUCCEEDED(threadPause(&r->t))) {
                ThreadContext c;
                if (R_SUCCEEDED(threadDumpContext(&c, &r->t))) {
                    out[n].ok = 1; out[n].pc = c.pc.x;
                    uint64_t lo = (uint64_t)(uintptr_t)r->t.stack_mirror, hi = lo + r->t.stack_sz, fp = c.fp;
                    if (c.lr >= base && c.lr < base + size) out[n].fr[out[n].nfr++] = c.lr;
                    for (int k = 0; k < 64 && out[n].nfr < NFR && fp >= lo && fp + 16 <= hi && !(fp & 7); k++) {
                        const uint64_t *f = (const uint64_t *)(uintptr_t)fp;
                        if (f[1] >= base && f[1] < base + size) out[n].fr[out[n].nfr++] = f[1];
                        if (f[0] <= fp) break;
                        fp = f[0];
                    }
                }
                threadResume(&r->t);
            }
            n++;
        }
        mutexUnlock(&g_live_mtx);
        if (rep + 1 < reps) svcSleepThread(37000000);   /* 37 ms: cae en distintas partes del cuadro */
    }
#define OFS(a) ((a) >= base && (a) < base + size ? (unsigned long)((a) - base) : 0ul)
    plog("== donde esta cada hilo (pc +0 = fuera del juego: nuestro codigo o NVK) ==");
    for (int i = 0; i < n; i++) {
        if (!out[i].ok) { plog("  hilo +0x%lx: no se pudo leer", OFS(out[i].fn)); continue; }
        char b[400]; int k = snprintf(b, sizeof b, "  hilo +0x%lx pc +0x%lx | juego:", OFS(out[i].fn), OFS(out[i].pc));
        for (int j = 0; j < out[i].nfr && k < (int)sizeof b - 12; j++) k += snprintf(b + k, sizeof b - k, " %lx", OFS(out[i].fr[j]));
        plog("%s", b);
    }
#undef OFS
}

/* Estado del bucle de la pantalla de carga del juego (funcion +0x39f41c; el juego la llama en +0x2e89e4 y, cuando
   vuelve, llama a ANDROID_GameLoaded). Ese bucle tiene fases guardadas en su pila: [sp+0x24] (ya empezo a cargar el
   mundo), [sp+0x20] (esperando que el mundo este listo), [sp+0x14], [sp+0x18] (vueltas), [sp+0x1c] (tiempo),
   [sp+0x58] (seguir en el bucle). Se busca su marco en la cadena fp del hilo principal (el registro cuya direccion de
   vuelta es +0x2e89e8) y se copian esas palabras. sp = fp - 0x180 (prologo: add x29, sp, #0x180). */
void compat_dump_loadloop(uint64_t base, uint64_t size) {
    uint32_t w[24]; int found = 0, ok = 0; uint64_t pcs[8]; int npc = 0;
    for (int rep = 0; rep < 8; rep++) {
        mutexLock(&g_live_mtx);
        for (int i = 0; i < MAXLIVE; i++) {
            ThRec *r = g_live[i];
            if (!r || (uint64_t)(uintptr_t)r->fn != base + 0x423274) continue;
            if (R_SUCCEEDED(threadPause(&r->t))) {
                ThreadContext c;
                if (R_SUCCEEDED(threadDumpContext(&c, &r->t))) {
                    ok = 1;
                    uint64_t lo = (uint64_t)(uintptr_t)r->t.stack_mirror, hi = lo + r->t.stack_sz, fp = c.fp, inner = 0;
                    for (int k = 0; k < 64 && fp >= lo && fp + 16 <= hi && !(fp & 7); k++) {
                        const uint64_t *f = (const uint64_t *)(uintptr_t)fp;
                        if (!inner && f[1] >= base && f[1] < base + size) inner = f[1];
                        if (f[1] == base + 0x2e89e8) {
                            uint64_t sp = fp - 0x180;
                            if (sp + 0x10 >= lo && sp + 0x70 <= hi) { memcpy(w, (const void *)(uintptr_t)(sp + 0x10), sizeof w); found = 1; }
                            break;
                        }
                        if (f[0] <= fp) break;
                        fp = f[0];
                    }
                    if (npc < 8) pcs[npc++] = inner ? inner - base : 0;
                }
                threadResume(&r->t);
            }
        }
        mutexUnlock(&g_live_mtx);
        svcSleepThread(29000000);
    }
    const uint8_t *g = (const uint8_t *)(uintptr_t)base;
    plog("== bucle de carga del juego ==");
    if (!ok) { plog("  no se pudo leer el hilo principal"); return; }
    if (!found) plog("  el hilo principal NO esta en el bucle de carga (+0x39f41c): ya salio de la pantalla de carga");
    else plog("  fase: [0x24]=%u (mundo pedido) [0x20]=%u (esperando mundo) [0x14]=%u [0x18]=%u vueltas [0x1c]=%u tiempo [0x58]=%u seguir [0x10]=%u [0x50]=%u [0x5c]=%u [0x60]=%u [0x64]=%u [0x6c]=%u",
              w[5], w[4], w[1], w[2], w[3], w[18], w[0], w[16], w[19], w[20], w[21], w[23]);
    plog("  modo +0x448f2f8=%u  +0x5dbe48=%u  +0x448f908=%u  HQ listo=%u",
         *(const uint32_t *)(g + 0x448f2f8), g[0x5dbe48], g[0x448f908], *(const uint32_t *)(g + 0x5f06c8));
    char b[200]; int k = snprintf(b, sizeof b, "  a donde llama el bucle:");
    for (int i = 0; i < npc && k < (int)sizeof b - 10; i++) k += snprintf(b + k, sizeof b - k, " %lx", (unsigned long)pcs[i]);
    plog("%s", b);
}

/* Hilos sueltos (detach) ya terminados: su pila se devuelve al crear el siguiente hilo */
static ThRec *g_dead[256]; static int g_ndead; static Mutex g_dead_mtx;
static void muerto(ThRec *r, int termino) {
    mutexLock(&g_dead_mtx);
    if (termino) r->fin = 1; else r->detached = 1;
    if (r->fin && r->detached && g_ndead < 256) g_dead[g_ndead++] = r;
    mutexUnlock(&g_dead_mtx);
}
/* si el GC de Mono todavia tiene al hilo en su tabla, no se puede devolver su pila */
static int gc_lo_tiene(ThRec *r) {
    extern void *gc_buscar_hilo(unsigned long); return gc_buscar_hilo((unsigned long)(uintptr_t)r) != NULL;
}
static void recoger_muertos(void) {
    mutexLock(&g_dead_mtx);
    for (int i = 0; i < g_ndead; ) {
        ThRec *r = g_dead[i];
        if (R_FAILED(waitSingleHandle(r->t.handle, 0))) { i++; continue; }   /* todavia saliendo */
        if (gc_lo_tiene(r)) { i++; static int k; if (k++ < 4) plog("hilo %p termino pero el GC lo sigue revisando: se guarda su pila", (void *)r->fn); continue; }
        g_dead[i] = g_dead[--g_ndead];
        threadWaitForExit(&r->t); threadClose(&r->t); free(r);
    }
    mutexUnlock(&g_dead_mtx);
}
static void hilo_fin(ThRec *r) { limpias_fin(); claves_fin(); live_set(r, 0); muerto(r, 1); }
static void th_entry(void *p) {
    ThRec *r = p; t_self = r; compat_tls_setup();
    live_set(r, 1);
    /* el juego crea y termina grupos de hilos todo el tiempo al cargar: solo se anotan los primeros (cada linea es
       una escritura en la SD que compite con la carga) */
    static int nlog; int lg = __atomic_fetch_add(&nlog, 1, __ATOMIC_RELAXED) < 40;
    if (lg) plog("hilo del juego empieza: %p", (void *)r->fn);
    r->ret = r->fn(r->arg);
    if (lg) plog("hilo del juego termino: %p", (void *)r->fn);
    hilo_fin(r);
}
/* Asi terminan los hilos de Windows (ExitThread) y los de Mono. Antes solo paraba el hilo: quedaba en g_live para siempre (el
   GC y el medidor tocaban un registro ya liberado), no corrian sus destructores y su pila no se devolvia. */
void compat_pthread_exit(void *ret) {
    ThRec *r = t_self;
    if (r) { r->ret = ret; hilo_fin(r); }
    threadExit();
    for (;;) svcSleepThread(1000000000ll);
}

/* pthread_attr_t de bionic arm64 (64 bytes): flags u32 @0, stack_base @8, stack_size @16 */
/* pthread_attr_t de bionic arm64 mide 56 bytes (no 64): escribir 64 pisaba el "stack guard" del juego, que lo tiene
   justo despues en la pila (+0x398ab0: attr en sp, guard en sp+0x38) -> __stack_chk_fail al crear sus hilos de trabajo */
int compat_pthread_attr_init(void *a) { memset(a, 0, 56); *(size_t *)((char *)a + 16) = 1 << 20; return 0; }
int compat_pthread_attr_destroy(void *a) { (void)a; return 0; }
int compat_pthread_attr_setstacksize(void *a, size_t s) { *(size_t *)((char *)a + 16) = s; return 0; }
int compat_pthread_attr_setdetachstate(void *a, int st) { if (st) *(unsigned *)a |= 1; else *(unsigned *)a &= ~1u; return 0; }

/* Prioridad 0x3B (59): es la unica en la que el kernel reparte el tiempo entre hilos iguales (cada 10 ms). Con 0x2C y el
   hilo clavado a un nucleo, uno que trabajaba sin parar dejaba sin correr a los demas de ese nucleo aunque hubiera
   otros libres (un nucleo al 100 % y el resto en 0, pantalla negra). */
#define HILO_PRIO 0x3B
int compat_pthread_create(unsigned long *out, const void *a, void *(*fn)(void *), void *arg) {
    size_t stack = 1 << 20; int det = 0;
    if (a) { stack = *(const size_t *)((const char *)a + 16); det = *(const unsigned *)a & 1; }
    /* Las pilas de libnx salen del mismo heap que malloc: si un hilo del juego se pasa de su pila, pisa memoria
       de malloc sin avisar. Minimo 4 MB (Android da 1 MB, pero su pila tiene pagina de guarda y la de libnx no). */
    /* los de libmain (fn suyo) usan la pila x86 aparte: con 1 MB de la nativa les basta. Los de DXVK compilan shaders: 2 MB */
    int suyo = (uint64_t)(uintptr_t)fn - g_game_base < 0x1000000;
    if (stack < (4u << 20)) stack = suyo ? 1u << 20 : 2u << 20;   /* medido: la mas llena uso el 2 % */
    /* El mod pide 512 MB para el hilo principal y 64 MB para cada hilo de Windows: en Android solo ocupan lo que se usa,
       aqui se apartan completos (1.5 GB). */
    if (stack >= (512u << 20)) stack = 8u << 20; else if (stack > (4u << 20)) stack = stack >= (64u << 20) ? 1u << 20 : stack < (16u << 20) ? stack : 16u << 20;
    stack = (stack + 0xfff) & ~(size_t)0xfff;
    recoger_muertos();
    ThRec *r = calloc(1, sizeof *r);
    if (!r) return EAGAIN;
    r->fn = fn; r->arg = arg; r->detached = det;
    static int next_core;
    u64 mask = 0; svcGetInfo(&mask, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0); mask &= 0xf;
    int core = -2;
    if (mask) { do { next_core = (next_core + 1) & 3; } while (!(mask & (1u << next_core))); core = next_core; }
    if (R_FAILED(threadCreate(&r->t, th_entry, r, NULL, stack, HILO_PRIO, core))) { free(r); return EAGAIN; }
    if (r->t.stack_mirror && r->t.stack_sz > 0x4000) memset(r->t.stack_mirror, 0, r->t.stack_sz - 0x2000);   /* pila en ceros, como en Linux (arriba van los datos de arranque) */
    if (mask) svcSetThreadCoreMask(r->t.handle, core, (u32)mask);   /* libre de moverse a un nucleo desocupado */
    if (R_FAILED(threadStart(&r->t))) { threadClose(&r->t); free(r); return EAGAIN; }
    r->started = 1;
    *out = (unsigned long)(uintptr_t)r;
    return 0;
}
int compat_pthread_join(unsigned long th, void **ret) {
    ThRec *r = (ThRec *)(uintptr_t)th;
    if (!r || !r->started) return EINVAL;
    threadWaitForExit(&r->t); threadClose(&r->t);
    if (ret) *ret = r->ret;
    free(r);
    return 0;
}
int compat_pthread_detach(unsigned long th) { ThRec *r = (ThRec *)(uintptr_t)th; if (r && r != &g_main_rec) muerto(r, 0); return 0; }
unsigned long compat_pthread_self(void) {
    if (t_self) return (unsigned long)(uintptr_t)t_self;
    if (!g_main_rec.started) { g_main_rec.t = *threadGetSelf(); g_main_rec.started = 1; }   /* hilo que no creo el juego */
    return (unsigned long)(uintptr_t)&g_main_rec;
}
/* El GC de Mono necesita saber donde esta la pila de cada hilo */
int compat_pthread_getattr_np(unsigned long th, void *a) {
    const Thread *t = th == compat_pthread_self() ? threadGetSelf() : &((ThRec *)(uintptr_t)th)->t;
    memset(a, 0, 56);
    *(void **)((char *)a + 8) = t->stack_mirror; *(size_t *)((char *)a + 16) = t->stack_sz;
    return 0;
}
int compat_pthread_attr_getstack(const void *a, void **base, size_t *sz) { *base = *(void *const *)((const char *)a + 8); *sz = *(const size_t *)((const char *)a + 16); return 0; }
int compat_pthread_attr_getdetachstate(const void *a, int *st) { *st = *(const unsigned *)a & 1; return 0; }

/* ---------- parada de hilos para el GC de Mono (Boehm) ----------
   En Android manda una senal a cada hilo; su manejador (GC_suspend_handler, +0x47c828) anota el sp, avisa por un
   semaforo y duerme hasta la otra senal. Aqui no hay senales: el hilo se pausa desde fuera y se anota por el lo mismo,
   con sus registros copiados debajo de su pila para que el GC tambien los revise.
   Con hilos pausados no se puede usar plog ni malloc (el pausado podria tener su candado). */
#include "loader.h"
extern SoImage g_so;
extern volatile uint32_t g_fx_busy;                       /* excp.s: hay una excepcion a medias */
extern char __libnx_exception_entry[], g_fx_code_end[];
#define GC_SIG_SUSPEND 0x1e
#define GC_SIG_RESTART 0x18
typedef struct { void *next; unsigned long id; int sig, pad; uint64_t last_stop; uint64_t stack_ptr; } GcThread;   /* +0x10 sig, +0x18, +0x20 */
_Static_assert(offsetof(GcThread, last_stop) == 0x18 && offsetof(GcThread, stack_ptr) == 0x20, "GC_Thread_Rep de libmain");
unsigned g_gc_stops;
void *gc_buscar_hilo(unsigned long th) {
    static void *(*f)(unsigned long); if (!f) f = (void *(*)(unsigned long))so_find(&g_so, "GC_lookup_thread");
    return f ? f(th) : NULL;
}
static Mutex g_stop_mtx;   /* la parada del GC y el medidor de hilos no deben pausar el mismo hilo a la vez */
int compat_pthread_kill(unsigned long th, int sig) {
    ThRec *r = (ThRec *)(uintptr_t)th;
    if (sig != GC_SIG_SUSPEND && sig != GC_SIG_RESTART) return 0;
    if (!r || r == t_self) return 0;
    { int vivo = 0; for (int i = 0; i < MAXLIVE; i++) if (g_live[i] == r) { vivo = 1; break; } if (!vivo) return 3; }   /* ESRCH; sin candado: un hilo pausado podria tenerlo */
    static GcThread *(*lookup)(unsigned long);
    static uint64_t *stop_count; static void *ack;
    if (!lookup) {
        stop_count = so_find(&g_so, "GC_stop_count");
        ack = so_find(&g_so, "GC_suspend_ack_sem");
        lookup = (GcThread *(*)(unsigned long))so_find(&g_so, "GC_lookup_thread");
        if (!lookup || !stop_count || !ack) { lookup = NULL; return 3; }
    }
    if (sig == GC_SIG_RESTART) {
        if (R_FAILED(svcSetThreadActivity(r->t.handle, ThreadActivity_Runnable))) return 3;
        semaphoreSignal(ack);
        return 0;
    }
    mutexLock(&g_stop_mtx);
    static ThreadContext c;                                /* solo el hilo del GC pasa por aqui */
    for (;;) {
        if (R_FAILED(svcSetThreadActivity(r->t.handle, ThreadActivity_Paused))) { mutexUnlock(&g_stop_mtx); return 3; }   /* ESRCH: ya termino */
        if (R_FAILED(svcGetThreadContext3(&c, r->t.handle))) { svcSetThreadActivity(r->t.handle, ThreadActivity_Runnable); mutexUnlock(&g_stop_mtx); return 3; }
        uintptr_t pc = c.pc.x;
        if (!g_fx_busy && !(pc >= (uintptr_t)__libnx_exception_entry && pc < (uintptr_t)g_fx_code_end)) break;
        svcSetThreadActivity(r->t.handle, ThreadActivity_Runnable);   /* estaba en una excepcion: dejarla acabar */
        svcSleepThread(20000);
    }
    mutexUnlock(&g_stop_mtx);
    uint64_t *save = (uint64_t *)((c.sp - 512) & ~15ull);
    for (int i = 0; i < 29; i++) save[i] = c.cpu_gprs[i].x;
    save[29] = c.fp; save[30] = c.lr; save[31] = 0;
    GcThread *g = lookup(th);
    if (g) { g->stack_ptr = (uint64_t)(uintptr_t)save; g->sig = 0; g->last_stop = *stop_count; }
    __atomic_add_fetch(&g_gc_stops, 1, __ATOMIC_RELAXED);
    semaphoreSignal(ack);
    return 0;
}

/* ---------- medidor: que hilo gasta el CPU y en que funcion ---------- */
#include "jitmem.h"
int compat_dladdr(void *addr, void *info);
static ThRec g_sdl_rec;
void compat_cpu_main(const Thread *t) { g_sdl_rec.t = *t; g_sdl_rec.started = 1; }
typedef struct { uint64_t v[9]; int n; } Muestra;   /* [0] = pc, despues quien lo llamo */
static void nombre(char *o, size_t n, uint64_t a) {
    extern char _start[]; struct { const char *f; void *b; const char *s; void *sa; } d = { 0 };
    if (JIT_IN(a)) snprintf(o, n, "jit+%llx", (unsigned long long)(a - g_jit_base));
    else if (compat_dladdr((void *)(uintptr_t)a, &d)) snprintf(o, n, "%s+%llx", strstr(d.f, "dxvk") ? "dxvk" : "mod", (unsigned long long)(a - (uint64_t)(uintptr_t)d.b));
    else if (a >= (uint64_t)(uintptr_t)_start && a < (uint64_t)(uintptr_t)_start + (256u << 20)) snprintf(o, n, "nro+%llx", (unsigned long long)(a - (uint64_t)(uintptr_t)_start));
    else snprintf(o, n, "%llx", (unsigned long long)a);
}
static int muestra(ThRec *r, Muestra *m) {
    static ThreadContext c; int ok = 0;
    m->n = 0;
    mutexLock(&g_stop_mtx);
    if (R_SUCCEEDED(svcSetThreadActivity(r->t.handle, ThreadActivity_Paused))) {   /* falla si el GC ya lo tiene parado */
        if (R_SUCCEEDED(svcGetThreadContext3(&c, r->t.handle))) {
            ok = 1; m->v[m->n++] = c.pc.x; m->v[m->n++] = c.lr;
            uint64_t lo = (uint64_t)(uintptr_t)r->t.stack_mirror, hi = lo + r->t.stack_sz, fp = c.fp;
            while (m->n < 9 && fp >= lo && fp + 16 <= hi && !(fp & 7)) {
                const uint64_t *f = (const uint64_t *)(uintptr_t)fp;
                if (f[1] != c.lr) m->v[m->n++] = f[1];
                if (f[0] <= fp) break;
                fp = f[0];
            }
        }
        svcSetThreadActivity(r->t.handle, ThreadActivity_Runnable);
    }
    mutexUnlock(&g_stop_mtx);
    return ok;
}
extern volatile size_t g_gpu_mem;   /* vulkan_bridge.c */
void compat_cpu_report(void) {
    static struct { ThRec *r; u64 fn, t; } prev[MAXLIVE + 1], cur[MAXLIVE + 1];
    static Muestra ms[24]; static u64 lt; static int vez;
    extern volatile unsigned long g_rd_calls, g_rd_sd, g_rd_bytes, g_rd_ns; extern volatile unsigned g_jit_stores, g_jit_viejo;
    u64 now = armGetSystemTick(); int nc = 0, nh = 0; ThRec *top[3] = { 0 }; u64 tv[3] = { 0 }, tf[3] = { 0 };
    if (++vez > 40 && vez % 6) return;
    mutexLock(&g_live_mtx);
    for (int i = -1; i < MAXLIVE; i++) {
        ThRec *r = i < 0 ? (g_sdl_rec.started ? &g_sdl_rec : NULL) : g_live[i];
        if (!r) continue;
        u64 t = 0; nh++;
        if (R_FAILED(svcGetInfo(&t, InfoType_ThreadTickCount, r->t.handle, TickCountInfo_Total))) continue;
        u64 fn = (u64)(uintptr_t)r->fn, p = 0;
        for (int k = 0; k < MAXLIVE + 1; k++) if (prev[k].r == r && prev[k].fn == fn) { p = prev[k].t; break; }
        cur[nc].r = r; cur[nc].fn = fn; cur[nc++].t = t;
        u64 d = t >= p ? t - p : 0;
        for (int k = 0; k < 3; k++) if (d > tv[k]) { for (int j = 2; j > k; j--) { tv[j] = tv[j - 1]; top[j] = top[j - 1]; tf[j] = tf[j - 1]; } tv[k] = d; top[k] = r; tf[k] = fn; break; }
    }
    int nm[2] = { 0, 0 };                                    /* 0: el que mas gasta; 1: el principal, si es otro */
    ThRec *quien[2] = { top[0], NULL };
    for (int i = 0; i < MAXLIVE; i++) if (g_live[i] && g_live[i] != top[0] && (uint64_t)(uintptr_t)g_live[i]->fn == g_game_base + 0x95188c) quien[1] = g_live[i];
    for (int q = 0; q < 2; q++) for (int i = 0; quien[q] && i < (q ? 4 : 20); i++) { if (muestra(quien[q], &ms[q * 20 + nm[q]])) nm[q]++; svcSleepThread(3000000); }
    mutexUnlock(&g_live_mtx);
    u64 dt = now - lt; memset(prev, 0, sizeof prev); memcpy(prev, cur, sizeof cur[0] * (size_t)nc);
    if (lt) {
        char b[700], a[40]; int k = snprintf(b, sizeof b, "cpu: %d hilos, mmap %u MB, gc %u MB, gpu %u MB |", nh, (unsigned)(g_map_live >> 20), (unsigned)(g_gc_mem >> 20), (unsigned)(g_gpu_mem >> 20));
        for (int i = 0; i < 3 && top[i]; i++) { nombre(a, sizeof a, tf[i]); k += snprintf(b + k, sizeof b - (size_t)k, " %s %u%%", top[i] == &g_sdl_rec ? "PRINCIPAL" : a, (unsigned)(tv[i] * 100 / dt)); }
        plog("%s | lecturas %lu (a la SD %lu, %lu MB, %lu ms) | escrituras emuladas %u, codigo viejo %u", b, g_rd_calls, g_rd_sd, g_rd_bytes >> 20, g_rd_ns / 1000000, g_jit_stores, g_jit_viejo);
        {   /* lugares que aun pasan por el emulador: cuando aparecen nuevos */
            extern uint64_t g_emu_pc[48]; extern unsigned g_emu_n[48]; static int antes; int c = 0;
            while (c < 48 && g_emu_pc[c]) c++;
            if (c != antes) { antes = c; k = snprintf(b, sizeof b, "escrituras emuladas desde:"); for (int i = 0; i < c && k < (int)sizeof b - 40; i++) { nombre(a, sizeof a, g_emu_pc[i]); k += snprintf(b + k, sizeof b - (size_t)k, " %s(%u)", a, g_emu_n[i]); } plog("%s", b); }
        }
        for (int q = 0; q < 2; q++) for (int i = 0; i < nm[q]; i += q ? 2 : 4) {
            Muestra *m = &ms[q * 20 + i]; k = snprintf(b, sizeof b, "   %s:", q ? "principal" : "gasta mas");
            for (int j = 0; j < m->n && k < (int)sizeof b - 50; j++) { nombre(a, sizeof a, m->v[j]); k += snprintf(b + k, sizeof b - (size_t)k, "%s%s", j ? " < " : " ", a); }
            plog("%s", b);
        }
    }
    lt = now;
}
int compat_pthread_equal(unsigned long a, unsigned long b) { return a == b; }
int compat_pthread_setname_np(unsigned long t, const char *n) { (void)t; (void)n; return 0; }

/* Mono exige que exista /proc ("Mono requires /proc to be mounted") y lee algunas cosas de ahi. fixpath manda esas rutas
   a ROOT/proc y ROOT/dev: se dejan archivos normales con datos validos. */
static void put_file(const char *rel, const void *d, size_t n) {
    char p[256]; snprintf(p, sizeof p, ROOT "%s", rel);
    mkdir_parents(p);
    FILE *f = fopen(p, "wb");
    if (!f) { plog("no pude crear %s", p); return; }
    fwrite(d, 1, n, f); fclose(f);
}
void compat_proc_files(void) {
    char b[1024]; int n;
    n = snprintf(b, sizeof b, "%llx-%llx r-xp 00000000 00:00 1 /data/app/libmain.so\n", (unsigned long long)g_so.base, (unsigned long long)(g_so.base + g_so.span));
    put_file("/proc/self/maps", b, (size_t)n);
    n = snprintf(b, sizeof b, "1 (theforest) R 1 1 1 0 -1 0 0 0 0 0 0 0 0 0 20 0 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n");
    put_file("/proc/self/stat", b, (size_t)n);
    n = snprintf(b, sizeof b, "Name:\ttheforest\nState:\tR (running)\nPid:\t1\nVmSize:\t2000000 kB\nVmRSS:\t1000000 kB\nVmSwap:\t0 kB\nThreads:\t32\n");
    put_file("/proc/self/status", b, (size_t)n);
    put_file("/proc/self/statm", "500000 250000 1000 1000 0 200000 0\n", 35);
    n = snprintf(b, sizeof b, "cpu  100 0 100 1000 0 0 0 0 0 0\ncpu0 25 0 25 250 0 0 0 0 0 0\ncpu1 25 0 25 250 0 0 0 0 0 0\ncpu2 25 0 25 250 0 0 0 0 0 0\ncpu3 25 0 25 250 0 0 0 0 0 0\n");
    put_file("/proc/stat", b, (size_t)n);
    n = snprintf(b, sizeof b, "MemTotal: 3400000 kB\nMemFree: 1500000 kB\nMemAvailable: 1500000 kB\nSwapTotal: 0 kB\nSwapFree: 0 kB\n");
    put_file("/proc/meminfo", b, (size_t)n);
    put_file("/dev/null", "", 0);
    size_t rn = 256 * 1024; void *r = malloc(rn);
    if (r) { randomGet(r, rn); put_file("/dev/urandom", r, rn); put_file("/dev/random", r, rn); free(r); }
}
