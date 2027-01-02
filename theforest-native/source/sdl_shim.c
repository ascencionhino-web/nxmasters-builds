/* Mini-SDL3 nativo: solo las 23 funciones que usa The Forest (libmain.so). La ventana real la da libnx
   (nwindowGetDefault) y la superficie Vulkan la crea el puente (vkCreateAndroidSurfaceKHR -> vi_surface).
   Audio y vibracion van como stub por ahora; la entrada se agrega despues. */
#include <switch.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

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
bool SDL_WaitEventTimeout(void *ev, int timeout) { (void)ev; if (timeout > 0) svcSleepThread((int64_t)timeout * 1000000LL); return false; }

/* ---- audio (stub silencioso) ---- */
static uint8_t g_stream[64] = { 1 };
void *SDL_OpenAudioDeviceStream(uint32_t dev, const void *spec, void *cb, void *ud) { (void)dev; (void)spec; (void)cb; (void)ud; return g_stream; }
uint32_t SDL_GetAudioStreamDevice(void *st) { (void)st; return 1; }
bool SDL_GetAudioDeviceFormat(uint32_t dev, void *spec, int *count) { (void)dev; (void)spec; if (count) *count = 0; return true; }
const char *SDL_GetCurrentAudioDriver(void) { return "switch"; }
bool SDL_ResumeAudioStreamDevice(void *st) { (void)st; return true; }
bool SDL_PauseAudioStreamDevice(void *st) { (void)st; return true; }
bool SDL_PutAudioStreamData(void *st, const void *buf, int len) { (void)st; (void)buf; (void)len; return true; }
int  SDL_GetAudioStreamQueued(void *st) { (void)st; return 0; }
bool SDL_ClearAudioStream(void *st) { (void)st; return true; }

/* ---- gamepad (basico) ---- */
static uint8_t g_pad[64] = { 1 };
void *SDL_OpenGamepad(uint32_t id) { (void)id; return g_pad; }
const char *SDL_GetGamepadName(void *g) { (void)g; return "Nintendo Switch"; }
void SDL_CloseGamepad(void *g) { (void)g; }
uint32_t SDL_GetGamepadID(void *g) { (void)g; return 1; }
bool SDL_RumbleGamepad(void *g, uint16_t lo, uint16_t hi, uint32_t ms) { (void)g; (void)lo; (void)hi; (void)ms; return true; }
