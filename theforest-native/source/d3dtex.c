/* Texturas mas chicas. El juego llena la memoria (log 944f7928: con 3015 de 3189 MB la GPU ya no dio mas, CreateTexture2D
   fallo y el juego uso una textura que no existia). Android lo aguanta con su memoria comprimida; aqui no hay eso.
   Se enganchan 4 funciones de DXVK: las texturas comprimidas grandes con todos sus tamanos (mips) se crean sin el mas
   grande, y las copias a ese tamano se saltan. Las de la interfaz no tienen mips y quedan igual.
   opciones.txt: TEXTURAS=media (de fabrica), completa o baja. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#ifdef HOST_TEST
#include <pthread.h>
static pthread_mutex_t g_m = PTHREAD_MUTEX_INITIALIZER;
#define LOCK() pthread_mutex_lock(&g_m)
#define UNLOCK() pthread_mutex_unlock(&g_m)
#else
#include <switch.h>
static Mutex g_m;
#define LOCK() mutexLock(&g_m)
#define UNLOCK() mutexUnlock(&g_m)
#endif
void plog(const char *fmt, ...);
typedef struct { uint32_t w, h, mips, arr, fmt, sc, sq, usage, bind, cpu, misc; } Desc;     /* D3D11_TEXTURE2D_DESC */
typedef struct { const void *p; uint32_t row, slice; } Sub;                                 /* D3D11_SUBRESOURCE_DATA */
typedef struct { uint32_t fmt, dim, a, b, c, d; } SrvDesc;
typedef int32_t (*FnTex)(void *, const Desc *, const Sub *, void **);
typedef int32_t (*FnSrv)(void *, void *, const SrvDesc *, void **);
typedef void (*FnCopy)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, void *, uint32_t, const void *);
typedef void (*FnUpd)(void *, void *, uint32_t, const void *, const void *, uint32_t, uint32_t);
typedef int32_t (*FnDev)(void *, int, void *, uint32_t, const void *, uint32_t, uint32_t, void **, void *, void **);
static FnTex o_tex; static FnSrv o_srv; static FnCopy o_copy; static FnUpd o_upd; static FnDev o_dev;
int g_tex_modo = 1;                     /* 0 completa, 1 media, 2 baja */
extern volatile size_t g_gpu_mem;
static uint64_t g_full, g_real; static unsigned g_nred, g_nfail;

/* textura -> cuantos tamanos se le quitaron. Nunca se borran casillas: si DXVK reusa la direccion se reescribe */
#define NT 16384
static struct { void *volatile t; volatile uint32_t k; } g_t[NT]; static unsigned g_nt;
static unsigned hp(const void *p) { return (unsigned)(((uint64_t)(uintptr_t)p >> 4) * 0x9E3779B97F4A7C15ull >> 50) & (NT - 1); }
static uint32_t quitados(const void *p) {
    if (!p) return 0;
    for (unsigned i = hp(p), n = 0; n < NT; n++, i = (i + 1) & (NT - 1)) { void *q = __atomic_load_n(&g_t[i].t, __ATOMIC_ACQUIRE); if (q == p) return __atomic_load_n(&g_t[i].k, __ATOMIC_ACQUIRE); if (!q) return 0; }
    return 0;
}
static int anota(void *p, uint32_t k) {
    int ok = 1;
    LOCK();
    for (unsigned i = hp(p);; i = (i + 1) & (NT - 1)) {
        if (g_t[i].t == p) { __atomic_store_n(&g_t[i].k, k, __ATOMIC_RELEASE); break; }
        if (!g_t[i].t) {
            if (!k) break;
            if (g_nt >= NT * 3 / 4) { ok = 0; break; }
            g_nt++; g_t[i].k = k; __atomic_store_n(&g_t[i].t, p, __ATOMIC_RELEASE); break;
        }
    }
    UNLOCK();
    return ok;
}
static int bc(uint32_t f) { return (f >= 70 && f <= 84) || (f >= 94 && f <= 99); }
static uint64_t pesa(const Desc *d) {   /* bytes con todos sus mips */
    uint64_t t = 0; int b8 = (d->fmt >= 70 && d->fmt <= 72) || (d->fmt >= 79 && d->fmt <= 81);
    for (uint32_t m = 0; m < d->mips; m++) { uint32_t w = d->w >> m, h = d->h >> m; if (!w) w = 1; if (!h) h = 1; t += (uint64_t)((w + 3) / 4) * ((h + 3) / 4) * (b8 ? 8 : 16); }
    return t;
}
static int apta(const Desc *d, uint32_t k) {   /* se le pueden quitar k tamanos sin que cambie nada mas */
    return bc(d->fmt) && d->arr == 1 && d->sc <= 1 && d->usage <= 1 && d->bind == 8 && !d->cpu && !d->misc && d->mips > k + 2
        && !((d->w >> k) & 3) && !((d->h >> k) & 3) && !(d->w & ((1u << k) - 1)) && !(d->h & ((1u << k) - 1));
}
static int32_t crea(void *dev, const Desc *d, const Sub *s, void **out, uint32_t k) {
    Desc n = *d; n.w >>= k; n.h >>= k; n.mips -= k;
    int32_t r = o_tex(dev, &n, s ? s + k : NULL, out);
    if (r >= 0 && out && *out && !anota(*out, k)) {   /* tabla llena: se queda completa */
        void *t = *out; *out = NULL; ((uint32_t (*)(void *))(*(void ***)t)[2])(t);
        return o_tex(dev, d, s, out);
    }
    if (r >= 0 && k) { __atomic_add_fetch(&g_full, pesa(d), __ATOMIC_RELAXED); __atomic_add_fetch(&g_real, pesa(&n), __ATOMIC_RELAXED); __atomic_add_fetch(&g_nred, 1, __ATOMIC_RELAXED); }
    return r;
}
static int32_t h_tex(void *dev, const Desc *d, const Sub *s, void **out) {
    if (!d || !out) return o_tex(dev, d, s, out);
    uint32_t k = 0, g = d->w > d->h ? d->w : d->h;
    if (g_tex_modo && g >= 1024) { k = g_tex_modo; if (g_gpu_mem > (900u << 20)) k++; if (k > 2) k = 2; }
    while (k && !apta(d, k)) k--;
    int32_t r = crea(dev, d, s, out, k);
    while (r < 0 && g >> (k + 1) >= 64 && apta(d, k + 1)) {   /* no hubo memoria: mas chica antes que fallar */
        r = crea(dev, d, s, out, ++k);
        static int n; if (n++ < 10) plog("texturas: sin memoria para %ux%u, a %ux%u -> %s", d->w, d->h, d->w >> k, d->h >> k, r < 0 ? "tampoco" : "bien");
    }
    if (r < 0) { g_nfail++; static int n; if (n++ < 20) plog("texturas: fallo %ux%u mips %u formato %u uso %u enlace %x -> 0x%x", d->w, d->h, d->mips, d->fmt, d->usage, d->bind, r); }
    return r;
}
static int32_t h_srv(void *dev, void *res, const SrvDesc *d, void **out) {
    if (!res) { if (out) *out = NULL; static int n; if (n++ < 10) plog("texturas: vista de una textura que no existe, se ignora"); return (int32_t)0x80070057; }
    uint32_t k = quitados(res);
    if (!k || !d || d->dim != 4) return o_srv(dev, res, d, out);
    SrvDesc n = *d; n.a = d->a > k ? d->a - k : 0;
    if (d->b != 0xFFFFFFFFu) { uint32_t fin = d->a + d->b; n.b = fin > k + n.a ? fin - k - n.a : 1; }
    return o_srv(dev, res, &n, out);
}
static void h_upd(void *c, void *res, uint32_t sub, const void *box, const void *p, uint32_t row, uint32_t slice) {
    uint32_t k = quitados(res);
    if (k) { if (sub < k) return; sub -= k; }
    o_upd(c, res, sub, box, p, row, slice);
}
static void h_copy(void *c, void *dst, uint32_t ds, uint32_t x, uint32_t y, uint32_t z, void *src, uint32_t ss, const void *box) {
    uint32_t a = quitados(dst), b = quitados(src);
    if (a) { if (ds < a) return; ds -= a; }
    if (b) { if (ss < b) { static int n; if (n++ < 10) plog("texturas: copia desde un tamano quitado (se salta)"); return; } ss -= b; }
    o_copy(c, dst, ds, x, y, z, src, ss, box);
}
/* las tablas de DXVK 1.9.2 (revisadas en la libreria): si algo no coincide no se toca nada */
static uint64_t g_base;
static int32_t h_dev(void *ad, int dt, void *sw, uint32_t fl, const void *lv, uint32_t nl, uint32_t sdk, void **dev, void *got, void **ctx) {
    void *c = NULL; void **pc = ctx ? ctx : &c;
    int32_t r = o_dev(ad, dt, sw, fl, lv, nl, sdk, dev, got, pc);
    if (r < 0 || !dev || !*dev || !*pc || o_tex) return r;
    void **vd = *(void ***)*dev, **vc = *(void ***)*pc;
    uint64_t t[4] = { (uint64_t)(uintptr_t)vd[5], (uint64_t)(uintptr_t)vd[7], (uint64_t)(uintptr_t)vc[46], (uint64_t)(uintptr_t)vc[48] };
    if (t[0] - g_base != 0x29e9cc || t[1] - g_base != 0x29f12c || t[2] - g_base != 0x2745d8 || t[3] - g_base != 0x29b054)
        plog("texturas: DXVK distinto, sin cambios (+%llx +%llx +%llx +%llx)", (unsigned long long)(t[0] - g_base), (unsigned long long)(t[1] - g_base), (unsigned long long)(t[2] - g_base), (unsigned long long)(t[3] - g_base));
    else {
        o_srv = (FnSrv)vd[7]; o_copy = (FnCopy)vc[46]; o_upd = (FnUpd)vc[48]; o_tex = (FnTex)vd[5];
        vc[46] = (void *)h_copy; vc[48] = (void *)h_upd; vd[7] = (void *)h_srv; vd[5] = (void *)h_tex;
        plog("texturas: enganchadas (%s)", g_tex_modo == 0 ? "completas" : g_tex_modo == 1 ? "media" : "baja");
    }
    if (c) ((uint32_t (*)(void *))(*(void ***)c)[2])(c);
    return r;
}
void *d3dtex_dlsym(const char *name, void *p, uint64_t base) {
    if (!p || strcmp(name, "D3D11CreateDevice")) return p;
    o_dev = (FnDev)p; g_base = base; return (void *)h_dev;
}
void d3dtex_report(void) {
    static unsigned a; if (g_nred == a) return; a = g_nred;
    plog("texturas: %u mas chicas (creadas desde el inicio: completas serian %u MB, quedaron en %u MB), fallos %u", g_nred, (unsigned)(g_full >> 20), (unsigned)(g_real >> 20), g_nfail);
}
