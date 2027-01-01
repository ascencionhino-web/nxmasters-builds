/* Entrada: pantalla tactil y botones de la Switch -> eventos de GameActivity (AGDK) que la glue del juego encola.
   Medidas sacadas del .so: GameActivityMotionEvent = 1760 bytes (memcpy 0x6e0 en onTouchEvent +0x422408),
   punteros en +0x3c de 208 bytes (el juego los lee asi en +0x1123a0), accion en +8 (indice de puntero en bits 8..15).
   GameActivityKeyEvent = 64 bytes. Callbacks: 13 = onTouchEvent (+0x68), 14/15 = onKeyDown/onKeyUp (+0x70/+0x78). */
#include <switch.h>
#include <string.h>
#include <stdint.h>
#include "log.h"

typedef struct {
    int32_t id, tool_type;
    float axis[48];          /* AMOTION_EVENT_AXIS_X = 0, AXIS_Y = 1, PRESSURE = 2, SIZE = 3 */
    float raw_x, raw_y;
} PtrAxes;                   /* 208 bytes */
typedef struct {
    int32_t device_id, source, action, _pad0;
    int64_t event_time, down_time;
    int32_t flags, meta_state, action_button, button_state, classification, edge_flags;
    uint32_t pointer_count;
    PtrAxes p[8];
    int32_t history_size;
    void *hist_ms, *hist_ns, *hist_axes;
    float precision_x, precision_y;
} MotionEv;
_Static_assert(sizeof(PtrAxes) == 208, "PtrAxes");
_Static_assert(__builtin_offsetof(MotionEv, p) == 0x3c, "punteros en +0x3c");
_Static_assert(sizeof(MotionEv) == 1760, "GameActivityMotionEvent = 1760");
_Static_assert(__builtin_offsetof(MotionEv, history_size) == 1724 && __builtin_offsetof(MotionEv, precision_x) == 1752, "cola");
typedef struct {
    int32_t device_id, source, action, _pad0;
    int64_t event_time, down_time;
    int32_t flags, meta_state, modifiers, repeat_count, key_code, scan_code, unicode_char, _pad1;
} KeyEv;
_Static_assert(sizeof(KeyEv) == 64, "GameActivityKeyEvent = 64");

typedef struct { uint32_t fid; float x, y; } Finger;
static Finger g_act_f[8]; static int g_nact;
static int64_t g_down_time;
static int g_nlog;

static int64_t now_ns(void) { return (int64_t)armTicksToNs(armGetSystemTick()); }

static void send_motion(void *activity, void **cbs, int action) {
    int (*f)(void *, const void *) = cbs[13];
    if (!f) return;
    static MotionEv e;   /* 1760 bytes: fuera de la pila */
    memset(&e, 0, sizeof e);
    e.source = 0x1002;   /* AINPUT_SOURCE_TOUCHSCREEN */
    e.action = action;
    e.event_time = now_ns(); e.down_time = g_down_time;
    e.pointer_count = (uint32_t)g_nact;
    for (int i = 0; i < g_nact; i++) {
        e.p[i].id = (int32_t)g_act_f[i].fid; e.p[i].tool_type = 1;   /* dedo */
        e.p[i].axis[0] = e.p[i].raw_x = g_act_f[i].x;
        e.p[i].axis[1] = e.p[i].raw_y = g_act_f[i].y;
        e.p[i].axis[2] = 1.0f; e.p[i].axis[3] = 0.05f;
    }
    e.precision_x = e.precision_y = 1.0f;
    int r = f(activity, &e);
    if (g_nlog < 12) { g_nlog++; plog("toque: accion 0x%x, %d dedo(s), (%.0f,%.0f) -> %d", action, g_nact,
                                      g_nact ? g_act_f[0].x : 0.f, g_nact ? g_act_f[0].y : 0.f, r); }
}

static void send_key(void *activity, void **cbs, int down, int code) {
    int (*f)(void *, const void *) = cbs[down ? 14 : 15];
    if (!f) return;
    KeyEv k; memset(&k, 0, sizeof k);
    k.source = 0x401;    /* AINPUT_SOURCE_GAMEPAD */
    k.action = down ? 0 : 1;
    k.event_time = k.down_time = now_ns();
    k.key_code = code;
    f(activity, &k);
}

/* ---------- botones fisicos -> toques en pantalla (el juego de Android no tiene soporte de mando) ----------
   Cada boton se asigna a un punto de la pantalla; al apretarlo se "toca" ahi. Se guarda en botones.txt.
   Asignar: mantener (-), tocar la pantalla donde esta el control del juego y apretar el boton
   (o mover el stick: izquierdo = centro del joystick, derecho = punto para mover la camara). */
#include <stdio.h>
#include <stdlib.h>
#define BT_FILE "sdmc:/switch/payback3/botones.txt"
enum { T_A, T_B, T_X, T_Y, T_L, T_R, T_ZL, T_ZR, T_UP, T_DOWN, T_LEFT, T_RIGHT, T_LS, T_RS, T_PLUS, T_STICKL, T_STICKR, T_N };
static const char *t_name[T_N] = { "A", "B", "X", "Y", "L", "R", "ZL", "ZR", "ARRIBA", "ABAJO", "IZQUIERDA", "DERECHA",
                                   "L3", "R3", "MAS", "STICK_IZQ", "STICK_DER" };
static const u64 t_btn[T_STICKL] = { HidNpadButton_A, HidNpadButton_B, HidNpadButton_X, HidNpadButton_Y, HidNpadButton_L,
    HidNpadButton_R, HidNpadButton_ZL, HidNpadButton_ZR, HidNpadButton_Up, HidNpadButton_Down, HidNpadButton_Left,
    HidNpadButton_Right, HidNpadButton_StickL, HidNpadButton_StickR, HidNpadButton_Plus };
static float g_px[T_N], g_py[T_N]; static int g_set[T_N];
/* Posiciones de fabrica, medidas en capturas de la PROPIA Switch (1280x720) del editor de controles del juego:
   A pie / tanque: joystick (245,512), saltar (927,512), disparar (1087,512; cuadro 1005-1169 x 431-593).
   Carro / aeronave: girar <- (190,512) -> (305,512), disparar (952,512; cuadro 841-1020),
   acelerar (1075,450) / frenar (1075,570) en el cuadro 1023-1169 x 350-660 (aeronave usa joystick en vez de girar).
   Iconos de arriba y=48: personaje 838, policia 914, escudo 991, vehiculo 1068, arma 1145, camara 1221.
   En vehiculo, segunda fila y=122: bajar 1014. Minimapa (145,122) = pausa y mapa.
   Un mismo punto sirve en los dos modos: (940,512) = saltar a pie y disparar en carro; (1087,470) = disparar a pie y
   acelerar en carro; (1087,610) = frenar (a pie cae fuera del boton de disparar). */
static void bt_defaults(void) {
    static const struct { int t; float x, y; } def[] = {
        { T_A, 940, 512 },   { T_R, 940, 512 },    /* saltar a pie / disparar en carro y aeronave */
        { T_ZR, 1087, 470 },                       /* disparar a pie y tanque / acelerar */
        { T_ZL, 1087, 610 },                       /* frenar y reversa */
        { T_X, 1014, 122 },                        /* bajar del vehiculo */
        { T_L, 1145, 48 },                         /* icono del arma (AK47): ruleta de armas */
        { T_LEFT, 838, 48 }, { T_DOWN, 914, 48 },  /* iconos de arriba: personaje, policia */
        { T_UP, 1068, 48 },  { T_RIGHT, 1221, 48 },   /* vehiculo, camara */
        { T_PLUS, 145, 122 },                      /* minimapa: pausa y mapa */
        { T_STICKL, 245, 512 }, { T_STICKR, 800, 300 },
    };
    for (size_t i = 0; i < sizeof def / sizeof def[0]; i++) { g_px[def[i].t] = def[i].x; g_py[def[i].t] = def[i].y; g_set[def[i].t] = 1; }
}
static float g_radio = 110.f, g_cam_vel = 14.f, g_aim_vel = 16.f;   /* pixeles por cuadro que se mueve el dedo de apuntar con el stick a tope */
/* Transparencia de los controles tactiles (0..100). Se aplica en la envoltura de DisplayControls (dc_wrap.s). */
static int g_opac = 100;
uint64_t g_dc_orig;                 /* +0x20bf7c, lo pone main.c */
uint64_t g_quad_back;               /* +0x24ce34 */
int g_in_dc;
int g_opac_mul = 256;               /* g_opac en 0..256 para el asm */
/* A pie o en vehiculo: mientras DisplayControls dibuja, la flecha de acelerar (solo en carro y aeronave) cae en
   x 1030..1120, y 400..445; a pie ahi no hay nada (el boton de disparar empieza en y ~462). */
static int g_vehicle, g_car_now, g_dc_nv; static float g_minx = 1e9, g_maxx = -1e9, g_miny = 1e9, g_maxy = -1e9;
uint32_t pb_dc_vertex(uint32_t color, float x, float y) {
    if (x >= 1030.f && x <= 1120.f && y >= 400.f && y <= 445.f) g_car_now = 1;
    if (g_dc_nv < 100000) { g_dc_nv++; if (x < g_minx) g_minx = x; if (x > g_maxx) g_maxx = x; if (y < g_miny) g_miny = y; if (y > g_maxy) g_maxy = y; }
    if (g_opac_mul < 256) { uint32_t a = (color >> 24) * (uint32_t)g_opac_mul >> 8; color = (color & 0xFFFFFFu) | (a << 24); }
    return color;
}
extern uint64_t g_game_base;
static float g_dc_old;
void pb_dc_before(void) {
    volatile float *fade = (volatile float *)(g_game_base + 0x5db900);
    g_dc_old = *fade;
    g_opac_mul = g_opac * 256 / 100;
    g_car_now = 0;
    { static int n; if (n++ == 0) plog("controles: el juego dibuja sus controles (DisplayControls), transparencia %d", g_opac); }
    if (g_opac < 100) *fade = g_dc_old * (float)g_opac / 100.f;
}
/* Sprites del HUD (+0x24d374). Para la transparencia: los que caen en los cuadros de los controles tactiles
   (izquierda x 40..460, derecha x 820..1200, y 330..700) mientras se juega (el dinero en pantalla ya no es -1).
   Ademas se anota que numero de sprite se dibuja en cada zona para poder quitarlos por numero despues. */
uint64_t g_sprite_back;
#define NSPR 0x313
static uint16_t g_spr_x[NSPR], g_spr_y[NSPR]; static uint32_t g_spr_n[NSPR];
uint32_t pb_sprite(uint32_t id, uint32_t color, float x, float y) {
    if (id >= NSPR) return color;
    int inzone = y >= 330.f && y <= 700.f && ((x >= 40.f && x <= 460.f) || (x >= 820.f && x <= 1200.f));
    if (inzone) { g_spr_n[id]++; g_spr_x[id] = (uint16_t)(x < 0 ? 0 : x); g_spr_y[id] = (uint16_t)(y < 0 ? 0 : y); }
    if (inzone && g_opac < 100 && *(volatile int64_t *)(g_game_base + 0x5dbf78) != -1) {
        uint32_t a = (color >> 24) * (uint32_t)g_opac / 100u;
        color = (color & 0xFFFFFFu) | (a << 24);
    }
    return color;
}
void pb_sprite_report(void) {
    char buf[600]; int n = 0, k = 0;
    for (int i = 0; i < NSPR && n < (int)sizeof buf - 40; i++)
        if (g_spr_n[i]) { n += snprintf(buf + n, sizeof buf - n, " %d@(%d,%d)x%u", i, g_spr_x[i], g_spr_y[i], (unsigned)g_spr_n[i]); g_spr_n[i] = 0; k++; }
    if (k) plog("sprites en la zona de los controles:%s", buf);
}

void pb_dc_after_mode(void) {
    if (g_car_now != g_vehicle) { g_vehicle = g_car_now; plog("controles: %s", g_vehicle ? "en vehiculo" : "a pie"); }
    static int said; if (!said && g_dc_nv > 50) { said = 1; plog("controles: puntos dibujados x %.0f..%.0f y %.0f..%.0f", g_minx, g_maxx, g_miny, g_maxy); }
    g_car_now = 0;
}
void pb_dc_after(void) {
    pb_dc_after_mode(); if (g_opac < 100) *(volatile float *)(g_game_base + 0x5db900) = g_dc_old; }   /* joystick: radio en pixeles; camara: pixeles por cuadro con el stick a tope */

static void bt_save(void) {
    FILE *f = fopen(BT_FILE, "w"); if (!f) { plog("botones: no pude guardar " BT_FILE); return; }
    fprintf(f, "# boton X Y (pixeles de 1280x720). Asignar en el juego: mantener (-), tocar el control y apretar el boton.\n");
    fprintf(f, "RADIO_JOYSTICK %.0f\nVELOCIDAD_CAMARA %.0f\nOPACIDAD_CONTROLES %d\n", g_radio, g_cam_vel, g_opac);
    for (int i = 0; i < T_N; i++) if (g_set[i]) fprintf(f, "%s %.0f %.0f\n", t_name[i], g_px[i], g_py[i]);
    fclose(f);
}
static void bt_load(void) {
    FILE *f = fopen(BT_FILE, "r");
    if (!f) { plog("botones: posiciones de fabrica (sin " BT_FILE ")"); return; }
    char line[128], name[32]; float x, y; int n = 0;
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#') continue;
        if (sscanf(line, "RADIO_JOYSTICK %f", &x) == 1) { g_radio = x; continue; }
        if (sscanf(line, "VELOCIDAD_CAMARA %f", &x) == 1) { g_cam_vel = x; continue; }
        { int o; if (sscanf(line, "OPACIDAD_CONTROLES %d", &o) == 1) { g_opac = o < 0 ? 0 : o > 100 ? 100 : o; continue; } }
        if (sscanf(line, "%31s %f %f", name, &x, &y) != 3) continue;
        for (int i = 0; i < T_N; i++) if (!strcmp(name, t_name[i])) { g_px[i] = x; g_py[i] = y; g_set[i] = 1; n++; }
    }
    fclose(f);
    plog("botones: fabrica + %d cambiados en " BT_FILE ", opacidad de los controles %d", n, g_opac);
}

void input_init(void) { hidInitializeTouchScreen(); bt_defaults(); bt_load(); }

#define VID 1000u   /* ids de dedos virtuales (los reales de la Switch son chicos) */

/* se llama desde el hilo principal ~60 veces por segundo, cuando el juego ya tiene ventana */
void input_poll(void *activity, void **cbs, PadState *pad) {
    HidTouchScreenState ts = {0};
    Finger cur[8]; int ncur = 0;
    if (hidGetTouchScreenStates(&ts, 1)) {
        for (int i = 0; i < ts.count && ncur < 8; i++) {
            cur[ncur].fid = ts.touches[i].finger_id;
            cur[ncur].x = (float)ts.touches[i].x; cur[ncur].y = (float)ts.touches[i].y;
            ncur++;
        }
    }
    u64 held = padGetButtons(pad), d = padGetButtonsDown(pad);
    HidAnalogStickState sl = padGetStickPos(pad, 0), sr = padGetStickPos(pad, 1);
    float lx = sl.x / 32767.f, ly = -sl.y / 32767.f, rx = sr.x / 32767.f, ry = -sr.y / 32767.f;

    /* modo asignar: (-) mantenido. Los toques no van al juego. */
    static float ax = -1, ay = -1; static int amode, a_stick_done[2];
    /* (+) y (-) juntos: ajustar la transparencia de los controles con la cruceta (arriba/abajo). Nada va al juego. */
    static int combo, plus_combo;
    int both = (held & HidNpadButton_Minus) && (held & HidNpadButton_Plus);
    if (d & HidNpadButton_Plus) plus_combo = 0;
    if ((held & HidNpadButton_Plus) && (held & HidNpadButton_Minus)) plus_combo = 1;
    if (both) {
        int o = g_opac;
        if (!combo) {   /* cada vez que se aprietan juntos: siguiente nivel 100 -> 60 -> 30 -> 0 -> 100 (se ve al momento) */
            combo = 1;
            o = o > 60 ? 60 : o > 30 ? 30 : o > 0 ? 0 : 100;
            plog("controles: + y - juntos, transparencia %d -> %d", g_opac, o);
        }
        if (d & HidNpadButton_Up) o += 10;
        if (d & HidNpadButton_Down) o -= 10;
        o = o < 0 ? 0 : o > 100 ? 100 : o;
        if (o != g_opac) { g_opac = o; bt_save(); plog("controles: transparencia %d", g_opac); }
        ncur = 0; amode = 0;
    } else if (combo && (held & (HidNpadButton_Minus | HidNpadButton_Plus))) {
        ncur = 0;   /* soltando el combo: todavia nada al juego */
    } else if (held & HidNpadButton_Minus) {
        if (!amode) { amode = 1; ax = ay = -1; a_stick_done[0] = a_stick_done[1] = 0; plog("botones: modo asignar (toca el control y aprieta el boton)"); }
        if (ncur) { ax = cur[0].x; ay = cur[0].y; }
        int t = -1;
        for (int i = 0; i < T_STICKL; i++) if (d & t_btn[i]) t = i;
        if (t < 0 && !a_stick_done[0] && lx * lx + ly * ly > 0.5f) { t = T_STICKL; a_stick_done[0] = 1; }
        if (t < 0 && !a_stick_done[1] && rx * rx + ry * ry > 0.5f) { t = T_STICKR; a_stick_done[1] = 1; }
        if (t >= 0) {
            if (ax < 0) plog("botones: primero toca la pantalla, luego aprieta %s", t_name[t]);
            else { g_px[t] = ax; g_py[t] = ay; g_set[t] = 1; bt_save(); plog("botones: %s -> (%.0f,%.0f) guardado", t_name[t], ax, ay); }
        }
        ncur = 0;   /* nada al juego mientras se asigna */
    } else if (amode) amode = 0;
    else {
        combo = 0;
        /* botones asignados: un dedo virtual mientras esten apretados */
        /* (+) toca el minimapa al SOLTARLO (asi no abre el mapa si era el combo + y -) */
        static int plus_tap;
        if (padGetButtonsUp(pad) & HidNpadButton_Plus) { if (!plus_combo) plus_tap = 3; plus_combo = 0; }
        if (plus_tap > 0 && g_set[T_PLUS] && ncur < 8) { cur[ncur].fid = VID + T_PLUS; cur[ncur].x = g_px[T_PLUS]; cur[ncur].y = g_py[T_PLUS]; ncur++; plus_tap--; }
        for (int i = 0; i < T_STICKL && ncur < 8; i++)
            if (i != T_PLUS && !(!g_vehicle && i == T_ZR) && g_set[i] && (held & t_btn[i])) {
                cur[ncur].fid = VID + i; cur[ncur].x = g_px[i]; cur[ncur].y = g_py[i]; ncur++;
            }
        /* A pie: dedo de disparar como en Android: mientras mantienes ZR el dedo sigue en el boton de disparar (el
           juego dispara) y el stick derecho lo arrastra libremente para apuntar (sin limite, 360); al soltar ZR se
           levanta. Apuntar sin disparar = el stick derecho solo (camara), con o sin ZL. */
        static int aim_on; static float aox, aoy;
        if (!g_vehicle && g_set[T_ZR] && (held & HidNpadButton_ZR)) {
            if (!aim_on) { aim_on = 1; aox = aoy = 0; }
            else { aox += rx * g_aim_vel; aoy += ry * g_aim_vel; }
            float x = g_px[T_ZR] + aox, y = g_py[T_ZR] + aoy;
            if (x < 2) { aox += 2 - x; x = 2; } if (x > 1277) { aox -= x - 1277; x = 1277; }
            if (y < 2) { aoy += 2 - y; y = 2; } if (y > 717) { aoy -= y - 717; y = 717; }
            if (ncur < 8) { cur[ncur].fid = VID + T_ZR; cur[ncur].x = x; cur[ncur].y = y; ncur++; }
        } else aim_on = 0;
        /* stick izquierdo: arrastra el joystick del juego desde su centro */
        static int joy_on;
        if (g_set[T_STICKL] && ncur < 8 && lx * lx + ly * ly > 0.04f) {
            float k = joy_on ? g_radio : 0.f;   /* primer cuadro en el centro: el joystick del juego toma ahi su centro */
            cur[ncur].fid = VID + T_STICKL; cur[ncur].x = g_px[T_STICKL] + lx * k; cur[ncur].y = g_py[T_STICKL] + ly * k; ncur++;
            joy_on = 1;
        } else joy_on = 0;
        /* stick derecho: arrastra para la camara; si el dedo se aleja mucho, se suelta y vuelve a empezar */
        static float cox, coy; static int cam_on;
        if (g_set[T_STICKR] && !(!g_vehicle && (held & HidNpadButton_ZR)) && ncur < 8 && rx * rx + ry * ry > 0.04f) {   /* con ZR el stick apunta */
            if (!cam_on || cox * cox + coy * coy > 250.f * 250.f) {
                if (cam_on) cam_on = 0;   /* este cuadro sin dedo: el juego ve que se levanto */
                else { cam_on = 1; cox = coy = 0; }
            } else { cox += rx * g_cam_vel; coy += ry * g_cam_vel; }
            if (cam_on) { cur[ncur].fid = VID + T_STICKR; cur[ncur].x = g_px[T_STICKR] + cox; cur[ncur].y = g_py[T_STICKR] + coy; ncur++; }
        } else cam_on = 0;
    }
    /* dedos que se levantaron: UP (el ultimo) o POINTER_UP con su indice */
    for (int i = 0; i < g_nact; ) {
        int still = 0;
        for (int j = 0; j < ncur; j++) if (cur[j].fid == g_act_f[i].fid) still = 1;
        if (still) { i++; continue; }
        send_motion(activity, cbs, g_nact == 1 ? 1 : (6 | (i << 8)));
        memmove(&g_act_f[i], &g_act_f[i + 1], (size_t)(g_nact - i - 1) * sizeof(Finger));
        g_nact--;
    }
    /* dedos nuevos: DOWN (el primero) o POINTER_DOWN */
    for (int j = 0; j < ncur; j++) {
        int known = 0;
        for (int i = 0; i < g_nact; i++) if (g_act_f[i].fid == cur[j].fid) known = 1;
        if (known || g_nact >= 8) continue;
        if (g_nact == 0) g_down_time = now_ns();
        g_act_f[g_nact++] = cur[j];
        send_motion(activity, cbs, g_nact == 1 ? 0 : (5 | ((g_nact - 1) << 8)));
    }
    /* movimiento */
    int moved = 0;
    for (int i = 0; i < g_nact; i++)
        for (int j = 0; j < ncur; j++)
            if (cur[j].fid == g_act_f[i].fid && (cur[j].x != g_act_f[i].x || cur[j].y != g_act_f[i].y)) {
                g_act_f[i].x = cur[j].x; g_act_f[i].y = cur[j].y; moved = 1;
            }
    if (moved && g_nact) send_motion(activity, cbs, 2);

    /* B sin asignar = "atras" de Android (es la unica tecla que el juego atiende) */
    if (!g_set[T_B] && !(held & HidNpadButton_Minus)) {
        if (d & HidNpadButton_B) send_key(activity, cbs, 1, 4);
        if (padGetButtonsUp(pad) & HidNpadButton_B) send_key(activity, cbs, 0, 4);
    }
}
