/* OpenSL ES (lo que usa Payback 3) -> audout de la Switch.
   El juego (+0x113ab4) pide: motor, mezclador de salida y un reproductor con cola de buffers de Android, PCM 16 bits
   estereo 48000 Hz (igual que audout), 3 buffers de 2048 bytes. Su hilo de sonido espera un semaforo que la funcion
   de aviso (+0x113a14) suelta cada vez que un buffer termina; entonces mezcla y encola el siguiente.
   Aqui: Enqueue copia el buffer a uno de audout y lo encola; un hilo propio espera a que audout termine cada uno y
   llama la funcion de aviso del juego. */
#include <switch.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "log.h"

typedef uint32_t SLresult;
#define SL_OK 0u
#define SL_FEATURE_UNSUPPORTED 12u
typedef const void *SLIID;

/* identificadores de interfaz: cada SL_IID_* es una variable que guarda un puntero distinto */
static const char iid_engine[16] = "eng", iid_play[16] = "play", iid_bq[16] = "bq", iid_cfg[16] = "cfg";
SLIID compat_sl_iid_engine = iid_engine, compat_sl_iid_play = iid_play;
SLIID compat_sl_iid_bq = iid_bq, compat_sl_iid_cfg = iid_cfg;

/* cada interfaz es un puntero a su tabla de funciones; el objeto empieza con ese puntero */
typedef struct Obj Obj;
typedef struct { const void *vt; Obj *o; } Itf;
struct Obj {
    const void *vt;       /* SLObjectItf: (*obj)->Realize(obj, ...) */
    int kind;             /* 0 motor, 1 mezclador, 2 reproductor */
    Itf engine, play, bq, cfg;
};

static SLresult ok_any(void) { return SL_OK; }

/* ---------- audout ---------- */
#define NBUF 6
#define BUFSZ 0x1000
static AudioOutBuffer g_ab[NBUF];
static void *g_mem[NBUF];
static int g_free[NBUF];
static Mutex g_mtx;
static CondVar g_cv;
static int g_ready, g_playing, g_queued;
static void (*g_cb)(void *, void *);
static void *g_cb_ctx;
static Itf *g_cb_itf;
static Thread g_thr;
static unsigned long g_nenq;

static void audio_thread(void *arg) {
    (void)arg;
    extern void compat_tls_setup(void);
    compat_tls_setup();                  /* la funcion de aviso es codigo del juego: necesita su TLS */
    for (;;) {
        mutexLock(&g_mtx);
        while (!g_queued) condvarWait(&g_cv, &g_mtx);
        mutexUnlock(&g_mtx);
        AudioOutBuffer *rel = NULL; u32 cnt = 0;
        if (R_FAILED(audoutWaitPlayFinish(&rel, &cnt, 1000000000ull)) || !rel) continue;
        mutexLock(&g_mtx);
        for (int i = 0; i < NBUF; i++) if (rel == &g_ab[i]) g_free[i] = 1;
        g_queued--;
        condvarWakeAll(&g_cv);
        void (*cb)(void *, void *) = g_cb; void *ctx = g_cb_ctx; Itf *itf = g_cb_itf;
        mutexUnlock(&g_mtx);
        if (cb) cb(itf, ctx);
    }
}

static int audio_start(void) {
    if (g_ready) return 0;
    Result r = audoutInitialize();
    if (R_FAILED(r)) { plog("sonido: audoutInitialize fallo 0x%x", r); return -1; }
    r = audoutStartAudioOut();
    if (R_FAILED(r)) { plog("sonido: audoutStartAudioOut fallo 0x%x", r); return -1; }
    plog("sonido: audout listo, %u Hz, %u canales", audoutGetSampleRate(), audoutGetChannelCount());
    for (int i = 0; i < NBUF; i++) {
        g_mem[i] = aligned_alloc(0x1000, BUFSZ);
        if (!g_mem[i]) return -1;
        memset(g_mem[i], 0, BUFSZ);
        g_ab[i].next = NULL; g_ab[i].buffer = g_mem[i]; g_ab[i].buffer_size = BUFSZ;
        g_ab[i].data_size = 0; g_ab[i].data_offset = 0;
        g_free[i] = 1;
    }
    mutexInit(&g_mtx); condvarInit(&g_cv);
    if (R_FAILED(threadCreate(&g_thr, audio_thread, NULL, NULL, 0x10000, 0x2B, -2)) || R_FAILED(threadStart(&g_thr))) {
        plog("sonido: no pude crear el hilo"); return -1;
    }
    g_ready = 1;
    return 0;
}

/* ---------- cola de buffers ---------- */
static SLresult bq_enqueue(Itf *self, const void *buf, uint32_t size) {
    (void)self;
    if (!g_ready || !buf) return SL_OK;
    if (size > BUFSZ) size = BUFSZ;
    mutexLock(&g_mtx);
    int idx = -1;
    for (;;) {
        for (int i = 0; i < NBUF; i++) if (g_free[i]) { idx = i; break; }
        if (idx >= 0) break;
        condvarWaitTimeout(&g_cv, &g_mtx, 100000000ull);
    }
    g_free[idx] = 0;
    memcpy(g_mem[idx], buf, size);
    armDCacheFlush(g_mem[idx], size);
    g_ab[idx].data_size = size;
    Result r = audoutAppendAudioOutBuffer(&g_ab[idx]);
    if (R_SUCCEEDED(r)) { g_queued++; condvarWakeAll(&g_cv); } else g_free[idx] = 1;
    mutexUnlock(&g_mtx);
    if (g_nenq++ < 3 || R_FAILED(r)) plog("sonido: buffer de %u bytes encolado -> 0x%x", size, r);
    return SL_OK;
}
static SLresult bq_clear(Itf *self) { (void)self; return SL_OK; }
static SLresult bq_getstate(Itf *self, uint32_t *st) {
    (void)self;
    mutexLock(&g_mtx); st[0] = (uint32_t)g_queued; st[1] = (uint32_t)g_nenq; mutexUnlock(&g_mtx);
    return SL_OK;
}
static SLresult bq_register(Itf *self, void (*cb)(void *, void *), void *ctx) {
    mutexLock(&g_mtx); g_cb = cb; g_cb_ctx = ctx; g_cb_itf = self; mutexUnlock(&g_mtx);
    plog("sonido: funcion de aviso del juego registrada");
    return SL_OK;
}
static const void *vt_bq[] = { bq_enqueue, bq_clear, bq_getstate, bq_register };

/* ---------- reproduccion ---------- */
static SLresult play_setstate(Itf *self, uint32_t st) { (void)self; g_playing = st == 3; plog("sonido: estado de reproduccion %u", st); return SL_OK; }
static SLresult play_getstate(Itf *self, uint32_t *st) { (void)self; *st = g_playing ? 3 : 1; return SL_OK; }
static SLresult play_u32(Itf *self, uint32_t *v) { (void)self; if (v) *v = 0; return SL_OK; }
static const void *vt_play[] = { play_setstate, play_getstate, play_u32, play_u32, ok_any, ok_any, play_u32,
                                 ok_any, ok_any, play_u32, ok_any, play_u32 };
/* ---------- configuracion de Android (tipo de stream, modo de rendimiento): se acepta y se ignora ---------- */
static const void *vt_cfg[] = { ok_any, ok_any, ok_any, ok_any };

/* ---------- motor ---------- */
static Obj *new_obj(int kind);
static SLresult eng_unsup(void) { return SL_FEATURE_UNSUPPORTED; }
static SLresult eng_player(Itf *self, Obj **out, const void *src, const void *snk, uint32_t n, const SLIID *ids, const uint32_t *req) {
    (void)self; (void)snk; (void)n; (void)ids; (void)req;
    /* SLDataSource { void *locator; void *format }: formato PCM { type, canales, milliHz, bits, contenedor, mascara, endian } */
    const uint32_t *fmt = src ? ((const uint32_t * const *)src)[1] : NULL;
    if (fmt) plog("sonido: reproductor PCM %u canales, %u Hz, %u bits", fmt[1], fmt[2] / 1000, fmt[3]);
    if (fmt && (fmt[1] != 2 || fmt[2] != 48000000 || fmt[3] != 16)) plog("sonido: OJO formato distinto de 48 kHz estereo 16 bits");
    *out = new_obj(2);
    return SL_OK;
}
static SLresult eng_mix(Itf *self, Obj **out, uint32_t n, const SLIID *ids, const uint32_t *req) {
    (void)self; (void)n; (void)ids; (void)req; *out = new_obj(1); return SL_OK;
}
static SLresult eng_query(Itf *self, uint32_t *n) { (void)self; if (n) *n = 0; return SL_OK; }
static const void *vt_engine[] = { eng_unsup, eng_unsup, eng_player, eng_unsup, eng_unsup, eng_unsup, eng_unsup, eng_mix,
                                   eng_unsup, eng_unsup, eng_query, eng_unsup, eng_query, eng_unsup, eng_unsup };

/* ---------- objeto ---------- */
static SLresult obj_realize(Obj *o, uint32_t async) {
    (void)async;
    if (o->kind == 2 && audio_start()) return 13;   /* SL_RESULT_RESOURCE_ERROR */
    return SL_OK;
}
static SLresult obj_getstate(Obj *o, uint32_t *st) { (void)o; *st = 2; return SL_OK; }   /* REALIZED */
static SLresult obj_getitf(Obj *o, SLIID iid, Itf **out) {
    Itf *r = NULL;
    if (iid == compat_sl_iid_engine && o->kind == 0) r = &o->engine;
    else if (iid == compat_sl_iid_play && o->kind == 2) r = &o->play;
    else if (iid == compat_sl_iid_bq && o->kind == 2) r = &o->bq;
    else if (iid == compat_sl_iid_cfg && o->kind == 2) r = &o->cfg;
    if (!r) { plog("sonido: interfaz pedida no disponible (objeto %d)", o->kind); return SL_FEATURE_UNSUPPORTED; }
    *out = r;
    return SL_OK;
}
static void obj_destroy(Obj *o) { (void)o; /* el juego vive hasta que se cierra el proceso */ }
static const void *vt_obj[] = { obj_realize, ok_any, obj_getstate, obj_getitf, ok_any, ok_any, obj_destroy, ok_any, ok_any, ok_any };

static Obj *new_obj(int kind) {
    Obj *o = calloc(1, sizeof *o);
    o->vt = vt_obj; o->kind = kind;
    o->engine = (Itf){ vt_engine, o }; o->play = (Itf){ vt_play, o };
    o->bq = (Itf){ vt_bq, o }; o->cfg = (Itf){ vt_cfg, o };
    return o;
}

int compat_slCreateEngine(Obj **eng, uint32_t n, const void *opt, uint32_t ni, const void *ids, const void *req) {
    (void)n; (void)opt; (void)ni; (void)ids; (void)req;
    *eng = new_obj(0);
    plog("sonido: slCreateEngine (OpenSL -> audout)");
    return SL_OK;
}
