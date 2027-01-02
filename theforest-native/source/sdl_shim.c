/* Mini-SDL3 nativo: solo las 23 funciones que usa The Forest (libmain.so). La ventana real la da libnx
   (nwindowGetDefault) y la superficie Vulkan la crea el puente (vkCreateAndroidSurfaceKHR -> vi_surface).
   La vibracion todavia no hace nada. */
#include <switch.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stddef.h>
#include <stdlib.h>

void plog(const char *fmt, ...);

/* En SDL3 muchas funciones devuelven bool (true = exito). */
const char *SDL_GetError(void) { return ""; }
bool SDL_SetHint(const char *name, const char *value) { (void)name; (void)value; return true; }
bool SDL_Init(uint32_t flags) { plog("[sdl] SDL_Init(0x%x)", flags); return true; }

/* Ventana y "ventana nativa" ficticias: al juego/DXVK solo le importa recibir un puntero no-nulo;
   la superficie de verdad la arma el puente Vulkan sobre la ventana de la Switch. */
static uint8_t g_window[128] = { 1 };
static uint8_t g_native_window[128] = { 1 };

void *SDL_CreateWindow(const char *title, int w, int h, uint64_t flags) {
    plog("[sdl] SDL_CreateWindow('%s', %d, %d, 0x%llx)", title ? title : "?", w, h, (unsigned long long)flags);
    return g_window;
}
bool SDL_GetWindowSizeInPixels(void *win, int *w, int *h) { extern int g_res_w, g_res_h; (void)win; if (w) *w = g_res_w; if (h) *h = g_res_h; return true; }
uint32_t SDL_GetWindowProperties(void *win) { (void)win; return 0x1001; }
void *SDL_GetPointerProperty(uint32_t props, const char *name, void *def) {
    (void)props; (void)def;
    plog("[sdl] GetPointerProperty('%s')", name ? name : "?");
    return g_native_window;   /* cualquier propiedad de ventana nativa/Vulkan -> nuestro handle */
}
bool SDL_AddEventWatch(void *cb, void *ud) { (void)cb; (void)ud; return true; }

/* ---------- eventos: control y pantalla tactil ----------
   El mod no pregunta por el control: solo escucha eventos de SDL3 (+0x950a4c). Cada vuelta se compara el estado de la
   Switch con lo ultimo que se le dijo y se manda lo que cambio. SDL_Event: tipo +0, tiempo +8, control +0x10,
   eje o boton +0x14, apretado +0x15, valor del eje +0x18; dedo: toque +0x10, dedo +0x18, x +0x20, y +0x24 (0 a 1). */
typedef union {
    struct { uint32_t type, res; uint64_t ts; uint32_t which; uint8_t code, down, p1, p2; int16_t value; } g;
    struct { uint32_t type, res; uint64_t ts, touch, finger; float x, y, dx, dy, pressure; uint32_t win; } f;
    uint8_t raw[128];
} Ev;
_Static_assert(offsetof(Ev, g.code) == 0x14 && offsetof(Ev, g.value) == 0x18 && offsetof(Ev, f.finger) == 0x18 && offsetof(Ev, f.x) == 0x20, "SDL_Event");
enum { EV_AXIS = 0x650, EV_DOWN = 0x651, EV_UP = 0x652, EV_ADDED = 0x653, EV_FDOWN = 0x700, EV_FUP = 0x701, EV_FMOVE = 0x702 };
static Ev g_q[64]; static unsigned g_qr, g_qw;
static Ev *ev_new(uint32_t type) {
    if (g_qw - g_qr >= 64) return NULL;      /* lleno: se vuelve a comparar en la siguiente vuelta */
    Ev *e = &g_q[g_qw++ % 64]; memset(e, 0, sizeof *e);
    e->g.type = type; e->g.ts = armTicksToNs(armGetSystemTick());
    return e;
}
int g_botones_xbox;   /* opciones.txt BOTONES=posicion: A/B y X/Y por lugar (como un control de Xbox) en vez de por letra */
static const u64 BT[15] = { HidNpadButton_A, HidNpadButton_B, HidNpadButton_X, HidNpadButton_Y, HidNpadButton_Minus, 0, HidNpadButton_Plus,
    HidNpadButton_StickL, HidNpadButton_StickR, HidNpadButton_L, HidNpadButton_R, HidNpadButton_Up, HidNpadButton_Down, HidNpadButton_Left, HidNpadButton_Right };
static const u64 BP[4] = { HidNpadButton_B, HidNpadButton_A, HidNpadButton_Y, HidNpadButton_X };
static int clamp16(int v) { return v > 32767 ? 32767 : v < -32767 ? -32767 : v; }
/* Una palanca gastada no vuelve al centro. En los menus el mod mueve un raton con la derecha desde el 7.6 %: con la palanca
   apenas corrida el raton camina solo y el menu suelta lo que estaba marcado. Zona muerta del 20 %, y de ahi sube desde 0. */
#define ZONA 6550
static HidAnalogStickState palanca(const PadState *pad, int i) {
    HidAnalogStickState s = padGetStickPos(pad, i);
    int ax = s.x < 0 ? -s.x : s.x, ay = s.y < 0 ? -s.y : s.y; float m = __builtin_sqrtf((float)ax * ax + (float)ay * ay);
    static u64 quieta[2]; static int veces;
    if (m < 2500.f || m > ZONA) quieta[i] = 0;
    else if (!quieta[i]) quieta[i] = armGetSystemTick();
    else if (veces < 6 && armTicksToNs(armGetSystemTick() - quieta[i]) > 1500000000ull) { veces++; quieta[i] = 0; plog("[sdl] la palanca %s no vuelve al centro: %d, %d", i ? "derecha" : "izquierda", s.x, s.y); }
    if (m <= ZONA) { s.x = s.y = 0; return s; }
    float k = (m - ZONA) / (32767.f - ZONA); if (k > 1.f) k = 1.f;
    k *= 32767.f / m; s.x = (int)(s.x * k); s.y = (int)(s.y * k); return s;
}
static void leer_control(void) {
    static PadState pad; static int listo; static uint8_t antes[15]; static int eje[6]; static u64 desde[15];
    if (!listo) { padInitializeDefault(&pad); hidInitializeTouchScreen(); Ev *e = ev_new(EV_ADDED); if (e) e->g.which = 1; listo = 1; plog("[sdl] control conectado"); }
    padUpdate(&pad);
    u64 h = padGetButtons(&pad);
    for (int i = 0; i < 15; i++) {
        u64 m = i < 4 && g_botones_xbox ? BP[i] : BT[i];
        uint8_t d = m && (h & m);
        if (d == antes[i]) continue;
        /* el juego mira el control una vez por cuadro: un toque corto se alarga a 120 ms para que alcance a verlo */
        u64 ya = armGetSystemTick();
        if (!d && armTicksToNs(ya - desde[i]) < 120000000ull) continue;
        Ev *e = ev_new(d ? EV_DOWN : EV_UP); if (!e) return;
        e->g.which = 1; e->g.code = (uint8_t)i; e->g.down = d; antes[i] = d; if (d) desde[i] = ya;
        static int n; if (d && n++ < 6) plog("[sdl] boton %d", i);
    }
    HidAnalogStickState l = palanca(&pad, 0), r = palanca(&pad, 1);
    int v[6] = { clamp16(l.x), clamp16(-l.y), clamp16(r.x), clamp16(-r.y), h & HidNpadButton_ZL ? 32767 : 0, h & HidNpadButton_ZR ? 32767 : 0 };   /* SDL: y positiva hacia abajo */
    for (int i = 0; i < 6; i++) {
        int dif = v[i] - eje[i]; if (dif < 0) dif = -dif;
        if (!dif || (dif < 256 && v[i])) continue;   /* temblor de la palanca */
        Ev *e = ev_new(EV_AXIS); if (!e) return;
        e->g.which = 1; e->g.code = (uint8_t)i; e->g.value = (int16_t)v[i]; eje[i] = v[i];
    }
    /* un dedo: el mod lo convierte en raton */
    static int dedo; static u32 id; static float ux, uy; HidTouchScreenState ts;
    if (!hidGetTouchScreenStates(&ts, 1)) return;
    const HidTouchState *t = NULL;
    for (int i = 0; i < ts.count && i < 16; i++) if (!dedo || ts.touches[i].finger_id == id) { t = &ts.touches[i]; break; }
    float x = t ? (float)t->x / 1280.f : ux, y = t ? (float)t->y / 720.f : uy;
    if (!t && !dedo) return;
    if (t && dedo && x == ux && y == uy) return;
    Ev *e = ev_new(!t ? EV_FUP : dedo ? EV_FMOVE : EV_FDOWN); if (!e) return;
    if (t) id = t->finger_id;
    dedo = t != NULL; ux = x; uy = y;
    e->f.touch = 1; e->f.finger = (uint64_t)id + 1; e->f.x = x; e->f.y = y; e->f.pressure = t ? 1.f : 0.f;
}
bool SDL_WaitEventTimeout(void *ev, int timeout) {
    /* este hilo casi siempre duerme: pasa antes que los del juego para que el boton no espere turno */
    static int alta; if (!alta) { alta = 1; svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2C); }
    u64 fin = armGetSystemTick() + armNsToTicks((u64)(timeout > 0 ? timeout : 0) * 1000000ull);
    for (;;) {
        if (g_qr == g_qw) leer_control();
        if (g_qr != g_qw) { if (ev) memcpy(ev, &g_q[g_qr % 64], sizeof(Ev)); g_qr++; return true; }
        if (timeout >= 0 && armGetSystemTick() >= fin) return false;
        svcSleepThread(4000000);
    }
}

/* ---------- sonido ----------
   El mod mezcla y entrega muestras float; decide cuanto mandar segun SDL_GetAudioStreamQueued. Aqui van a un anillo en
   16 bits estereo y un hilo las pasa a audout (48000 Hz). Si no hay datos sale silencio. */
typedef struct { uint32_t format; int channels, freq; } ASpec;
#define RING 48000u                 /* cuadros: 1 segundo */
#define ABUF 1024u                  /* cuadros por buffer: 21 ms */
#define NAB 3
static uint8_t g_stream[64] = { 1 };
static int16_t g_ring[RING][2]; static u32 g_rr, g_rw;   /* contadores que solo crecen */
static Mutex g_amtx; static ASpec g_spec = { 0x8120, 2, 48000 }; static int g_aon, g_aready; static Thread g_athr;
static AudioOutBuffer g_ab[NAB]; static double g_rpos; static float g_rprev[2];
static void audio_hilo(void *a) {
    (void)a; AudioOutBuffer *rel; u32 n;
    for (;;) {
        rel = NULL; n = 0;
        if (R_FAILED(audoutWaitPlayFinish(&rel, &n, 1000000000ull)) || !rel || !n) continue;
        int16_t (*o)[2] = rel->buffer; u32 k = 0;
        mutexLock(&g_amtx);
        if (g_aon) for (; k < ABUF && g_rr != g_rw; k++, g_rr++) { o[k][0] = g_ring[g_rr % RING][0]; o[k][1] = g_ring[g_rr % RING][1]; }
        mutexUnlock(&g_amtx);
        if (k < ABUF) memset(o[k], 0, (ABUF - k) * 4);
        armDCacheFlush(rel->buffer, ABUF * 4);
        audoutAppendAudioOutBuffer(rel);
    }
}
void *SDL_OpenAudioDeviceStream(uint32_t dev, const ASpec *spec, void *cb, void *ud) {
    (void)dev; (void)cb; (void)ud;
    if (spec) g_spec = *spec;
    plog("[sdl] sonido: formato 0x%x, %d canales, %d Hz", g_spec.format, g_spec.channels, g_spec.freq);
    if (g_spec.channels < 1 || g_spec.freq < 4000 || g_spec.format != 0x8120) { plog("[sdl] sonido: formato no soportado"); return g_stream; }
    if (g_aready) return g_stream;
    Result r = audoutInitialize(); if (R_SUCCEEDED(r)) r = audoutStartAudioOut();
    if (R_FAILED(r)) { plog("[sdl] sonido: audout fallo 0x%x", r); return g_stream; }
    for (int i = 0; i < NAB; i++) {
        void *m = aligned_alloc(0x1000, 0x1000); if (!m) return g_stream;
        memset(m, 0, 0x1000); armDCacheFlush(m, 0x1000);
        g_ab[i].next = NULL; g_ab[i].buffer = m; g_ab[i].buffer_size = 0x1000; g_ab[i].data_size = ABUF * 4; g_ab[i].data_offset = 0;
        audoutAppendAudioOutBuffer(&g_ab[i]);
    }
    if (R_FAILED(threadCreate(&g_athr, audio_hilo, NULL, NULL, 0x8000, 0x2B, -2)) || R_FAILED(threadStart(&g_athr))) { plog("[sdl] sonido: sin hilo"); return g_stream; }
    g_aready = 1; plog("[sdl] sonido: listo");
    return g_stream;
}
uint32_t SDL_GetAudioStreamDevice(void *st) { (void)st; return 1; }
bool SDL_GetAudioDeviceFormat(uint32_t dev, ASpec *spec, int *count) { (void)dev; if (spec) { spec->format = 0x8120; spec->channels = 2; spec->freq = 48000; } if (count) *count = (int)ABUF; return true; }
const char *SDL_GetCurrentAudioDriver(void) { return "switch"; }
bool SDL_ResumeAudioStreamDevice(void *st) { (void)st; g_aon = 1; return true; }
bool SDL_PauseAudioStreamDevice(void *st) { (void)st; g_aon = 0; return true; }
static int16_t f16(float v) { if (!(v > -1.f)) return v != v ? 0 : -32767; if (v > 1.f) v = 1.f; return (int16_t)(v * 32767.f); }
static void ring_put(float l, float r) { if (g_rw - g_rr >= RING) return; g_ring[g_rw % RING][0] = f16(l); g_ring[g_rw % RING][1] = f16(r); g_rw++; }
bool SDL_PutAudioStreamData(void *st, const void *buf, int len) {
    (void)st; const float *p = buf; int ch = g_spec.channels;
    if (!g_aready || !p || len <= 0) return true;
    int n = len / (4 * ch);
    static int av; if (av++ == 0) plog("[sdl] sonido: primeras muestras (%d cuadros)", n);
    mutexLock(&g_amtx);
    for (int i = 0; i < n; i++, p += ch) {
        float l = p[0], r = ch > 1 ? p[1] : p[0];
        if (g_spec.freq == 48000) { ring_put(l, r); continue; }
        double paso = (double)g_spec.freq / 48000.0;          /* otra frecuencia: interpolacion lineal */
        for (; g_rpos < 1.0; g_rpos += paso) ring_put(g_rprev[0] + (l - g_rprev[0]) * (float)g_rpos, g_rprev[1] + (r - g_rprev[1]) * (float)g_rpos);
        g_rpos -= 1.0; g_rprev[0] = l; g_rprev[1] = r;
    }
    mutexUnlock(&g_amtx);
    return true;
}
int SDL_GetAudioStreamQueued(void *st) {   /* en bytes del formato del mod */
    (void)st; mutexLock(&g_amtx); u32 q = g_rw - g_rr; mutexUnlock(&g_amtx);
    return (int)((u64)q * (u64)g_spec.freq / 48000u) * 4 * g_spec.channels;
}
bool SDL_ClearAudioStream(void *st) { (void)st; mutexLock(&g_amtx); g_rr = g_rw; g_rpos = 0; mutexUnlock(&g_amtx); return true; }

/* ---- gamepad (basico) ---- */
static uint8_t g_pad[64] = { 1 };
void *SDL_OpenGamepad(uint32_t id) { (void)id; return g_pad; }
const char *SDL_GetGamepadName(void *g) { (void)g; return "Nintendo Switch"; }
void SDL_CloseGamepad(void *g) { (void)g; }
uint32_t SDL_GetGamepadID(void *g) { (void)g; return 1; }
bool SDL_RumbleGamepad(void *g, uint16_t lo, uint16_t hi, uint32_t ms) { (void)g; (void)lo; (void)hi; (void)ms; return true; }
