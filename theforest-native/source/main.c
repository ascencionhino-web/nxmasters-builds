/* Payback 3 para Switch - prototipo 0.1.  Carga libpayback3.so (el del APK, tal cual), lo relocaliza y lo mapea.
#include <stdalign.h>
   Etapa A (automatica): cargar y contar. Etapa B (A): ejecutar init_array. Etapa C (X): JNI_OnLoad. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <switch.h>
#include "guard.h"
#include "imports.h"
#include "jni_fake.h"
#include "loader.h"
#include "log.h"
void compat_tls_setup(void);
void fwd_revisar(void);
#include "creditos_bin.h"   /* data/creditos.bin: imagen 1280x720 RGBA */

#define DIR_ "sdmc:/switch/theforest-native"
#define SO_PATH DIR_ "/libmain.so"

alignas(16) u8 __nx_exception_stack[0x4000];
/* Desde el forwarder el juego corre como aplicacion y Atmosphere (dmnt) se "engancha" como depurador a las
   aplicaciones: con esto en 0, libnx ve "proceso depurado" y cierra el programa sin llamar a nuestro manejador
   (por eso la 0.5 y la 0.6 se cerraban sin linea de EXCEPCION). Con 1 el manejador siempre corre. */
u32 __nx_exception_ignoredebug = 1;
u64 __nx_exception_stack_size = sizeof __nx_exception_stack;

static SoImage g_so;
static jmp_buf g_jb;
static Thread *g_main_thr;
static const char *g_why;
volatile int g_game_thread_dead;
volatile int g_console_off_req, g_console_off_done;
/* avance de la carga, para el log: assets abiertos, bytes, cuadros presentados */
volatile unsigned g_stat_assets; volatile unsigned long long g_stat_bytes; char g_stat_last[96];
extern volatile unsigned g_stat_frames;   /* Vulkan necesita la ventana: la consola de texto se cierra */

void guard_fail(const char *why) {
    plog("!! parada: %s", why);
    if (stderr) fflush(stderr);
    if (threadGetSelf() == g_main_thr) { g_why = why; longjmp(g_jb, 1); }
    plog("!! (en un hilo del juego: se queda dormido; el log ya esta guardado)");
    g_game_thread_dead = 1;
    for (;;) svcSleepThread(1000000000ll);
}

/* A esto saltan los stubs de los imports que todavia no hay: dice cual era. */
static void trap(uint64_t idx) {
    char m[160];
    snprintf(m, sizeof m, "FALTA IMPLEMENTAR: %s", idx < (uint64_t)g_so.nstub ? g_so.stub_name[idx] : "(indice raro)");
    guard_fail(m);
}

/* Pantalla de creditos: 5 segundos al abrir, antes de la consola de texto. */
static void creditos(void) {
    Framebuffer fb;
    if (creditos_bin_size != 1280 * 720 * 4) return;
    if (R_FAILED(framebufferCreate(&fb, nwindowGetDefault(), 1280, 720, PIXEL_FORMAT_RGBA_8888, 2))) return;
    framebufferMakeLinear(&fb);
    for (int i = 0; i < 2; i++) {
        u32 stride;
        u8 *px = framebufferBegin(&fb, &stride);
        for (int y = 0; y < 720; y++) memcpy(px + (size_t)y * stride, creditos_bin + (size_t)y * 1280 * 4, 1280 * 4);
        framebufferEnd(&fb);
    }
    svcSleepThread(5000000000ll);
    framebufferClose(&fb);
}

static uint64_t off_of(uint64_t a) { return a - g_so.base; }
void __libnx_exception_handler(ThreadExceptionDump *c) {
    plog_crash("!!! EXCEPCION tipo %u  pc=+0x%llx lr=+0x%llx far=0x%llx esr=0x%x  (base=0x%llx)", c->error_desc,
         (unsigned long long)off_of(c->pc.x), (unsigned long long)off_of(c->lr.x), (unsigned long long)c->far.x, c->esr,
         (unsigned long long)g_so.base);
    plog_crash("    hilo=%s sp=0x%llx fp=0x%llx", threadGetSelf() == g_main_thr ? "principal" : "del juego",
         (unsigned long long)c->sp.x, (unsigned long long)c->fp.x);
    for (int i = 0; i < 24; i += 4)
        plog_crash("    x%d..x%d: %llx %llx %llx %llx", i, i + 3, (unsigned long long)c->cpu_gprs[i].x, (unsigned long long)c->cpu_gprs[i + 1].x,
             (unsigned long long)c->cpu_gprs[i + 2].x, (unsigned long long)c->cpu_gprs[i + 3].x);
    /* camino de llamadas por los fp (solo direcciones dentro del juego) */
    uint64_t fp = c->fp.x;
    uint64_t sp0 = c->sp.x;
    for (int i = 0; i < 12 && fp && !(fp & 7) && fp >= sp0 && fp - sp0 < (16u << 20); i++) {   /* solo fp dentro de la pila */
        uint64_t *f = (uint64_t *)fp;
        uint64_t ret = f[1];
        if (ret >= g_so.base && ret < g_so.base + g_so.span) plog_crash("    llamado desde +0x%llx", (unsigned long long)(ret - g_so.base));
        else plog_crash("    llamado desde 0x%llx (fuera del juego)", (unsigned long long)ret);
        if (f[0] <= fp) break;
        fp = f[0];
    }
    svcExitProcess();
}

static void run_init(void) {
    uint64_t *a = (uint64_t *)(g_so.base + g_so.init_array);
    plog("-- init_array: %zu funciones", g_so.init_n);
    for (size_t i = 0; i < g_so.init_n; i++) {
        uint64_t f = a[i];
        plog("init[%zu] -> +0x%llx", i, (unsigned long long)off_of(f));
        if (setjmp(g_jb)) { plog("init[%zu] se detuvo: %s", i, g_why); return; }
        ((void (*)(void))f)();
    }
    plog("-- init_array terminado sin problemas");
}

static void run_onload(void) {
    int (*f)(void *, void *) = so_find(&g_so, "JNI_OnLoad");
    if (!f) { plog("no encuentro JNI_OnLoad"); return; }
    plog("-- JNI_OnLoad en +0x%llx", (unsigned long long)off_of((uint64_t)(uintptr_t)f));
    if (setjmp(g_jb)) { plog("JNI_OnLoad se detuvo: %s", g_why); return; }
    int v = f(jni_vm(), NULL);
    plog("-- JNI_OnLoad devolvio 0x%x (1.6 = 0x10006)", v);
    plog("   GAME_AdsMode registrado: %s", jni_native("GAME_AdsMode") ? "si" : "no");
}

/* ---- Arranque del juego: lo que haria Android al abrir la app (GameActivity de AGDK, glue dentro del .so) ---- */
typedef struct {
    void **callbacks;      /* 0x00 GameActivityCallbacks (21 funciones) */
    void *vm, *env;        /* 0x08 0x10 */
    void *java_activity;   /* 0x18 */
    const char *internal_path, *external_path;  /* 0x20 0x28 */
    int32_t sdk;           /* 0x30 */
    void *instance;        /* 0x38 la glue guarda aqui su android_app */
    void *asset_manager;   /* 0x40 */
    const char *obb_path;  /* 0x48 */
} FakeActivity;
enum { CB_START = 0, CB_RESUME = 1, CB_FOCUS = 6, CB_WIN_CREATED = 7 };
static void *g_cbs[21];
static FakeActivity g_act;
static int g_game_started;
void *android_window(void);
extern void *compat_AAssetManager_fromJava(void *, void *);

static int step(const char *what, int cb, long arg) {
    void (*f)(void *, long) = g_cbs[cb];
    if (!f) { plog("   (%s: el juego no puso funcion)", what); return 0; }
    plog("-> %s", what);
    if (setjmp(g_jb)) { plog("%s se detuvo: %s", what, g_why); return -1; }
    f(&g_act, arg);
    plog("   %s ok", what);
    return 0;
}

static void run_game(void) {
    void (*on_create)(void *, void *, size_t) = so_find(&g_so, "GameActivity_onCreate");
    if (!on_create) { plog("no encuentro GameActivity_onCreate"); return; }
    mkdir("sdmc:/switch/payback3/fs", 0777); mkdir("sdmc:/switch/payback3/fs/data", 0777); mkdir("sdmc:/switch/payback3/fs/ext", 0777);
    g_act.callbacks = g_cbs;
    g_act.vm = jni_vm(); g_act.env = jni_env();
    g_act.java_activity = (void *)0x7000;
    g_act.internal_path = "sdmc:/switch/payback3/fs/data";
    g_act.external_path = "sdmc:/switch/payback3/fs/ext";
    g_act.obb_path = "sdmc:/switch/payback3/fs/obb";
    g_act.sdk = 33;
    g_act.asset_manager = compat_AAssetManager_fromJava(NULL, NULL);
    plog("-- GameActivity_onCreate (arranca el hilo del juego)");
    if (setjmp(g_jb)) { plog("onCreate se detuvo: %s", g_why); return; }
    on_create(&g_act, NULL, 0);
    plog("   onCreate ok, android_app en %p", g_act.instance);
    g_game_started = 1;
    if (step("onStart", CB_START, 0)) return;
    if (step("onResume", CB_RESUME, 0)) return;
    if (step("onNativeWindowCreated (1280x720)", CB_WIN_CREATED, (long)(uintptr_t)android_window())) return;
    if (step("onWindowFocusChanged", CB_FOCUS, 1)) return;
    /* En Android, la parte Java del juego llama al arrancar GAME_OnlinePermission*(): el resultado del aviso de
       privacidad. Sin esa llamada la bandera "permiso resuelto" (+0x5e3a90, leida por +0x10e6a0 desde ~10 sitios)
       se queda en 0 y el juego no pasa de la pantalla de carga. NotRequired = lo que pasa fuera de Europa:
       resuelto = 1, en linea = 0 (sin red, como esta la Switch). */
    void (*perm)(void *, void *) = jni_native("GAME_OnlinePermissionNotRequired");
    plog("-- GAME_OnlinePermissionNotRequired: %s", perm ? "llamado" : "NO registrado");
    if (perm) perm(jni_env(), (void *)0x7000);
    /* 0.42: avisos que la parte Java manda al arrancar (sacados de classes2.dex): DisplayRateStart -> GAME_SetRotation
       (horizontal = 1), y el listener de bordes -> GAME_SetStableInsets / GAME_SetRoundedCorner (la Switch: sin muesca
       ni esquinas redondeadas = 0). Sin ellos la rotacion del juego se quedaba en -1 ("no se sabe"). */
    {
        void (*rot)(void *, void *, int) = jni_native("GAME_SetRotation");
        if (!rot) rot = so_find(&g_so, "Java_net_apex_1designs_pb3_PaybackActivity_GAME_1SetRotation");
        void (*ins)(void *, void *, int, int, int, int) = jni_native("GAME_SetStableInsets");
        if (!ins) ins = so_find(&g_so, "Java_net_apex_1designs_pb3_PaybackActivity_GAME_1SetStableInsets");
        void (*rc)(void *, void *, int, int, int) = jni_native("GAME_SetRoundedCorner");
        if (!rc) rc = so_find(&g_so, "Java_net_apex_1designs_pb3_PaybackActivity_GAME_1SetRoundedCorner");
        if (ins) ins(jni_env(), (void *)0x7000, 0, 0, 0, 0);
        if (rc) rc(jni_env(), (void *)0x7000, 0, 0, 0);
        if (rot) rot(jni_env(), (void *)0x7000, 1);
        plog("-- avisos de Java: rotacion %s, bordes %s, esquinas %s", rot ? "si" : "NO", ins ? "si" : "NO", rc ? "si" : "NO");
    }
    plog("-- el juego ya tiene ventana y foco; lo siguiente lo dice su hilo");
}

static int load_so(void) {
    FILE *f = fopen(SO_PATH, "rb");
    if (!f) { plog("No encuentro %s", SO_PATH); return -1; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc(n);
    if (!buf || fread(buf, 1, n, f) != (size_t)n) { plog("no pude leer el .so"); return -1; }
    fclose(f);
    char err[256] = "";
    plog("libmain.so: %ld bytes", n);
    if (so_begin(&g_so, buf, n, imports_resolve, (void *)trap, err, sizeof err)) { plog("ERROR al cargar: %s", err); return -1; }
    free(buf);
    plog("relocaciones: %zu RELA (abs64 %zu, glob_dat %zu, jump_slot %zu) + %zu RELR", g_so.n_rela, g_so.n_abs64, g_so.n_glob, g_so.n_jump, g_so.n_relr);
    plog("imports: %zu reales, %zu sin implementar (stubs), %zu debiles a 0", g_so.n_import_real, g_so.n_import_stub, g_so.n_weak0);
    if (jni_prepare(&g_so)) return -1;
    { extern uint64_t g_game_base; g_game_base = g_so.base; }
    { extern void linux_svc_entry(void); int k = so_patch_svc(&g_so, (void *)linux_svc_entry);
      plog("llamadas directas al sistema (svc) redirigidas: %d", k); if (k < 0) return -1; }
#if 0  /* parches especificos de Payback3 (offsets de ese juego): no aplican a The Forest */
    /* El codigo del mod (AdarshMPro, segmento +0x5380000) pone 99999999 en el dinero (+0x7ef8 del perfil)
       y TAMBIEN en +0x7ea8, que es un puntero del juego (tabla de bytes de tamano +0x7eb0).
       Al entrar a Campana el juego lee ese "puntero" -> cierre en +0x38a6e4. Se quita solo esa escritura. */
    /* 0.55: el juego se detenia en la carga (assert AGAPI.c:7130/7158 _WriteShaderBindings: tex fuera de rango): un
       numero de textura invalido (ya liberada) al armar los descriptores. En vez de detener todo, ese dibujo usa la
       textura 0: "tst x10, #0xfffff000; b.ne assert" -> "tst ...; csel x10, x10, xzr, eq". */
    { int a = so_patch_word(&g_so, 0x169fd4, 0x54001221u /* b.ne 0x16a218 */, 0x9A9F014Au /* csel x10, x10, xzr, eq */);
      int b = so_patch_word(&g_so, 0x16a04c, 0x54001061u /* b.ne 0x16a258 */, 0x9A9F014Au);
      plog("textura invalida en la carga -> textura 0 (en vez de assert): %s", a == 1 && b == 1 ? "aplicado" : "NO coincide"); }
    { int r = so_patch_word(&g_so, 0x538083c, 0xF93F5528u /* str x8, [x9, #0x7ea8] */, 0xD503201Fu /* nop */);
      plog("arreglo del mod (no escribir 99999999 en el puntero +0x7ea8): %s", r == 1 ? "aplicado" : r == 0 ? "no coincide, sin cambios" : "error"); }
    /* Transparencia de los controles tactiles: el unico llamado a DisplayControls (+0x20bf7c) en +0x2131fc pasa
       por pb_dc_wrap, que baja la transparencia global del HUD (+0x5db900) solo mientras se dibujan. */
    { extern void pb_dc_wrap(void); extern uint64_t g_dc_orig; g_dc_orig = g_so.base + 0x20bf7c;
      int r = so_patch_bl(&g_so, 0x2131fc, 0x97ffe360u, (void *)pb_dc_wrap);
      plog("transparencia de los controles (DisplayControls): %s", r == 1 ? "lista" : r == 0 ? "no coincide, sin cambios" : "error"); }
    /* y el primitivo de cuadros del HUD (+0x24ce30): mientras DisplayControls dibuja, baja el alfa de cada cuadro */
    { extern void pb_quad_hook(void); extern uint64_t g_quad_back; g_quad_back = g_so.base + 0x24ce34;
      int r = so_patch_b(&g_so, 0x24ce30, 0x6dbc2bebu, (void *)pb_quad_hook);
      plog("transparencia por cuadro (+0x24ce30): %s", r == 1 ? "lista" : r == 0 ? "no coincide, sin cambios" : "error"); }
    /* y la funcion de sprites del HUD (+0x24d374): baja el alfa de lo que cae en los cuadros de los controles */
    { extern void pb_sprite_hook(void); extern uint64_t g_sprite_back; g_sprite_back = g_so.base + 0x24d378;
      int r = so_patch_b(&g_so, 0x24d374, 0xfc190feeu, (void *)pb_sprite_hook);
      plog("transparencia por sprite (+0x24d374): %s", r == 1 ? "lista" : r == 0 ? "no coincide, sin cambios" : "error"); }
#endif
    if (so_activate(&g_so, err, sizeof err)) { plog("ERROR al mapear: %s", err); return -1; }
    plog("mapeado en 0x%llx (%zu MB)", (unsigned long long)g_so.base, g_so.total >> 20);
    plog("lista de imports sin implementar:");
    for (int i = 0; i < g_so.nstub; i++) if (strncmp(g_so.stub_name[i], "JNI::", 5) && strncmp(g_so.stub_name[i], "JavaVM::", 8)) plog("  %s", g_so.stub_name[i]);
    return 0;
}

int main(void) {
    mkdir(DIR_, 0777);
    plog_open(DIR_ "/log.txt");
    creditos();
    consoleInit(NULL);
    /* lo que Mesa/NVK escriba (errores de la GPU, fallos de memoria de la GPU) va a su propio archivo */
    freopen("sdmc:/switch/payback3/mesa_log.txt", "w", stderr);
    if (stderr) setvbuf(stderr, NULL, _IOFBF, 64 * 1024);   /* se vacia cada 10 s y al pararse */
    /* NVK_DEBUG=vm: NVK anota cada rango de direcciones de la GPU que reserva, mapea y libera. La GPU se pierde por
       "mmu fault" en una direccion (0.21: ..ceb76000, 0.22: ..c2c6a000) y con esta lista se ve de quien era. */
    /* 0.26: otra vez encendido. La 0.25 volvio a perder la GPU (mmu fault en ..c7a78000) con la liberacion aplazada
       puesta; si pasa de nuevo, esta lista dice si esa direccion era memoria ya liberada o es otra cosa. */
    setenv("NVK_DEBUG", "vm", 1);
    /* (sin MESA_LOG_FILE: Mesa abria el mismo archivo otra vez y se pisaban; sus errores van a stderr = este archivo)
       Las mejoras experimentales de NVK hechas para FH2/prototype2 (dibujo por partes, set 4 por diferencias) se
       apagan: Payback 3 no las pide y son sospechosas de la GPU perdida. */
    setenv("NVK_SWITCH_DRAW", "false", 1);
    setenv("NVK_SWITCH_DYN_UBO_DELTA", "false", 1);
    g_main_thr = threadGetSelf();
    compat_tls_setup();   /* TPIDR_EL0 para el codigo del juego (hilo principal) */
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad; padInitializeDefault(&pad);
    { extern void input_init(void); input_init(); }
    plog("The Forest NX (nativo) 0.1 - Etapa A: cargar libmain.so");
    fwd_revisar();
    int ok = load_so() == 0;
    if (ok) compat_tls_setup();   /* rehacer el TLS del hilo principal ya con el bloque del modulo */
    plog(ok ? "\nA = arrancar el juego | + = salir" : "\nNo se pudo cargar. + = salir");
    while (appletMainLoop()) {
        padUpdate(&pad);
        u64 d = padGetButtonsDown(&pad);
        if ((d & HidNpadButton_Plus) && !g_game_started) break;   /* ya en el juego, (+) = pausa y mapa; salir con HOME */
        if (ok && !g_game_started && (d & HidNpadButton_A)) { run_init(); run_onload(); run_game(); g_game_started = 1; }
        if (g_console_off_req && !g_console_off_done) { plog("consola de texto cerrada: la pantalla es del juego"); consoleExit(NULL); g_console_off_done = 1; }
        if (!g_console_off_done) { plog_pump(); consoleUpdate(NULL); }
        else {
            { extern void input_poll(void *, void **, PadState *); input_poll(&g_act, g_cbs, &pad); }
            /* En Android, Java llama GAME_Vsync(tiempo en ns) en cada vsync (Choreographer): el juego guarda la hora del
               vsync y la cuenta (+0x5f0710 / +0x5f0718) y su marcapasos de cuadros (+0x10e40c) se guia por ella. */
            if (g_game_started) {
                static void (*vs)(void *, void *, int64_t); static int looked;
                if (!looked) {
                    looked = 1; vs = jni_native("GAME_Vsync");
                    /* no va por RegisterNatives: es una funcion exportada Java_..._GAME_1Vsync (0.21: "GAME_Vsync NO") */
                    if (!vs) vs = so_find(&g_so, "Java_net_apex_1designs_pb3_PaybackActivity_GAME_1Vsync");
                    void (*rr)(void *, void *, float) = jni_native("GAME_SetRefreshRate");
                    if (rr) rr(jni_env(), (void *)0x7000, 60.0f);
                    plog("-- GAME_Vsync %s, GAME_SetRefreshRate(60) %s", vs ? "si" : "NO", rr ? "si" : "NO");
                }
                if (vs) vs(jni_env(), (void *)0x7000, (int64_t)armTicksToNs(armGetSystemTick()));
                /* Monedas ilimitadas y sin anuncios: el juego las guarda como banderas del perfil (+0x4271f00):
                   +0x79d3 = "coin_unlimited" y +0x79d4 = "noads" (las revisa la rutina de compras +0x1183a4, casos
                   16 y 17). El mod le quito al juego la revision de compras (+0x117ec8 devuelve 0), asi que se ponen
                   directo, cada cuadro, por si el juego recarga el perfil. */
                { volatile uint8_t *pf = (volatile uint8_t *)(g_so.base + 0x4271f00);
                  static int said;
                  if (!pf[0x79d3] || !pf[0x79d4]) { pf[0x79d3] = 1; pf[0x79d4] = 1; if (said++ < 3) plog("monedas: ilimitadas y sin anuncios puestas en el perfil"); } }
            }
            svcSleepThread(16000000);
            static u64 last; u64 now = armTicksToNs(armGetSystemTick());
            if (now - last > 10000000000ull) {   /* cada 10 s */
                last = now;
                { extern void vk_cache_tick(void); vk_cache_tick(); }
                { extern void pb_sprite_report(void); if (g_game_started) pb_sprite_report(); }
                if (g_game_started) {   /* dinero: perfil (+0x4271f00, campo +0x7ef8) y el numero que dibuja el HUD (+0x5dbf78) */
                    int64_t din = *(volatile int64_t *)(g_so.base + 0x4271f00 + 0x7ef8);
                    int64_t hud = *(volatile int64_t *)(g_so.base + 0x5dbf78);
                    plog("dinero: perfil %lld, en pantalla %lld (el mod pone 99999999)", (long long)din, (long long)hud);
                }
                if (stderr) fflush(stderr);
                plog("avance: %u assets (%llu MB), %u cuadros, ultimo: %s", g_stat_assets, g_stat_bytes >> 20, g_stat_frames, g_stat_last);
                { extern void compat_wcache_report(void); compat_wcache_report(); extern void vk_frame_report(void); if (g_stat_frames > 50) vk_frame_report(); }
                /* si la carga se queda quieta (mas de 2000 cuadros), ver donde espera cada hilo: 3 veces */
                /* 0.24 tomo las muestras a los 2000 cuadros, cuando todavia cargaba (270 de 364 assets): llegaron
                   tarde para nada. Ahora se miden cuando la carga YA se quedo quieta: 30 s sin abrir assets nuevos.
                   Se mira el bucle de la pantalla de carga del juego (+0x39f41c) y donde esta cada hilo. 3 veces. */
                static unsigned last_assets; static u64 still_since; static int nsamp; static u64 last_samp;
                if (g_stat_assets != last_assets) { last_assets = g_stat_assets; still_since = now; }
                if (g_stat_frames > 3000 && now - still_since > 30000000000ull && nsamp < 3 && now - last_samp > 50000000000ull) {
                    nsamp++; last_samp = now;
                    extern void compat_dump_loadloop(uint64_t, uint64_t); compat_dump_loadloop(g_so.base, g_so.span);
                    if (nsamp == 1) { extern void compat_sample_threads(uint64_t, uint64_t, int); compat_sample_threads(g_so.base, g_so.span, 12); }
                    if (stderr) fflush(stderr);
                }
            }
        }
    }
    { extern void compat_wcache_flush_all(void); compat_wcache_flush_all(); }   /* guardados pendientes a la SD */
    if (g_game_started) {   /* hay hilos del juego vivos: no se puede desmapear su codigo; se cierra el proceso */
        plog_crash("salida con el juego arrancado: se cierra el proceso");
        svcExitProcess();
    }
    __asm__ volatile("msr tpidr_el0, xzr");   /* dejar TPIDR_EL0 como lo espera el sistema */
    if (g_so.active) { plat_image_release(&g_so.img); plog("mapa del .so liberado"); }
    if (g_log) fclose(g_log);
    if (!g_console_off_done) consoleExit(NULL);
    return 0;
}
