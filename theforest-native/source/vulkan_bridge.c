/* Puente Vulkan: el juego (Android) habla Vulkan 1.0 y la Switch tiene NVK (Mesa). Es el mismo Vulkan, asi que casi
   todo pasa directo (vk_thunks.s: la primera llamada pide la funcion a NVK con vkGetInstanceProcAddr). Solo cambia
   lo que es de Android:
   - vkCreateInstance: VK_KHR_android_surface -> VK_NN_vi_surface (sin capas de validacion).
   - vkCreateAndroidSurfaceKHR -> vkCreateViSurfaceNN sobre la ventana de la Switch (nwindowGetDefault), despues de
     apagar la consola de texto (los dos no pueden usar la misma ventana).
   - vkCreateDevice: quita extensiones que NVK no tiene (anotadas en el log). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <switch.h>
#include <sys/stat.h>
#include "log.h"
#include "guard.h"

typedef void (*PFN)(void);
extern PFN vkGetInstanceProcAddr(void *instance, const char *name);   /* de libvulkan.a (NVK) */

static const char *k_vk[] = {
#include "vk_names.inc"
};
#define NVK ((int)(sizeof k_vk / sizeof k_vk[0]))
void *g_vk_real[NVK];
static void *g_instance, *g_device;
static void *g_insts[8];   /* instancias vivas */
static Mutex g_vk_mtx;

/* ---- estructuras de Vulkan (64 bits), solo los campos que se tocan ---- */
typedef struct { int32_t sType; const void *pNext; uint32_t flags; const void *pApp; uint32_t nLayers; const char *const *layers;
                 uint32_t nExt; const char *const *exts; } VkInstCI;
typedef struct { int32_t sType; const void *pNext; uint32_t flags; uint32_t nQueues; const void *queues; uint32_t nLayers;
                 const char *const *layers; uint32_t nExt; const char *const *exts; const void *features; } VkDevCI;
typedef struct { char name[256]; uint32_t ver; } VkExtProp;
typedef struct { int32_t sType; const void *pNext; uint32_t flags; void *window; } VkViSurfCI;

static PFN real(void *inst, const char *n) { return vkGetInstanceProcAddr(inst, n); }
/* Funciones que usa el puente por su cuenta, guardadas la primera vez (n siempre es un texto fijo del codigo: su direccion
   sirve de clave). NVK devuelve funciones generales, validas para cualquier instancia o dispositivo. Antes se pedian a
   g_instance en cada llamada: DXVK crea una 2a instancia y la cierra, g_instance quedaba apuntando a la cerrada y
   vkAllocateMemory salia NULL (salto a 0). Ademas era una busqueda por nombre en cada dibujo. */
static PFN real_c(const char *n) {
    static struct { const char *k; PFN f; } tab[1024];
    unsigned h = (unsigned)(((uintptr_t)n >> 3) * 2654435761u) >> 22;
    for (unsigned i = 0; i < 1024; i++) {
        unsigned j = (h + i) & 1023;
        const char *k = __atomic_load_n(&tab[j].k, __ATOMIC_ACQUIRE);
        if (k == n) return tab[j].f;
        if (!k) break;
    }
    static Mutex m;
    mutexLock(&m);
    PFN f = g_instance ? real(g_instance, n) : NULL;
    if (f) for (unsigned i = 0; i < 1024; i++) {
        unsigned j = (h + i) & 1023;
        if (tab[j].k == n) break;
        if (!tab[j].k) { tab[j].f = f; __atomic_store_n(&tab[j].k, n, __ATOMIC_RELEASE); break; }
    }
    mutexUnlock(&m);
    return f;
}

/* Mensajes de error de NVK (por que se pierde la GPU: tipo de error del canal, fallo de memoria, etc.). En Mesa de
   produccion solo salen si hay un "messenger" de VK_EXT_debug_utils registrado. */
static uint32_t dbg_cb(uint32_t sev, uint32_t types, const void *data, void *user) {
    (void)types; (void)user;
    const char *msg = *(const char * const *)((const char *)data + 40);   /* VkDebugUtilsMessengerCallbackDataEXT.pMessage */
    static int n;
    if (n++ < 60) plog("nvk %s: %s", sev >= 0x1000 ? "ERROR" : sev >= 0x100 ? "aviso" : "info", msg ? msg : "?");
    if (sev >= 0x1000 && stderr) fflush(stderr);   /* que la lista de rangos de NVK quede en mesa_log.txt */
    return 0;
}
static void dbg_install(void *inst) {
    typedef struct { int32_t sType; const void *pNext; uint32_t flags, severity, types; void *cb; void *user; } MsgCI;
    _Static_assert(__builtin_offsetof(MsgCI, cb) == 32 && sizeof(MsgCI) == 48, "VkDebugUtilsMessengerCreateInfoEXT");
    int32_t (*f)(void *, const MsgCI *, const void *, uint64_t *) = (void *)real(inst, "vkCreateDebugUtilsMessengerEXT");
    if (!f) { plog("vk: sin vkCreateDebugUtilsMessengerEXT"); return; }
    MsgCI c = { 1000128004, NULL, 0, 0x1100 /* aviso + error */, 0x7, (void *)dbg_cb, NULL };
    uint64_t m = 0;
    plog("vk: mensajes de error de NVK al log -> %d", f(inst, &c, NULL, &m));
}

static int32_t my_vkCreateInstance(const VkInstCI *ci, const void *alloc, void **out) {
    const char *ext[32]; uint32_t n = 0;
    for (uint32_t i = 0; i < ci->nExt && n < 31; i++) {
        const char *e = ci->exts[i];
        plog("vk: el juego pide la extension de instancia %s", e);
        if (!strcmp(e, "VK_KHR_android_surface")) e = "VK_NN_vi_surface";
        if (!strcmp(e, "VK_EXT_debug_report") || !strcmp(e, "VK_EXT_debug_utils")) continue;
        ext[n++] = e;
    }
    int has_dbg = 0;
    {
        typedef struct { char name[256]; uint32_t ver; } ExtP;
        int32_t (*en)(const char *, uint32_t *, ExtP *) = (void *)real(NULL, "vkEnumerateInstanceExtensionProperties");
        uint32_t k = 0;
        if (en && en(NULL, &k, NULL) == 0 && k) {
            ExtP *pr = calloc(k, sizeof *pr);
            if (pr && en(NULL, &k, pr) == 0) for (uint32_t i = 0; i < k; i++) if (!strcmp(pr[i].name, "VK_EXT_debug_utils")) has_dbg = 1;
            free(pr);
        }
        if (has_dbg && n < 31) ext[n++] = "VK_EXT_debug_utils";
    }
    VkInstCI c = *ci;
    c.nLayers = 0; c.layers = NULL;
    c.nExt = n; c.exts = ext;
    int32_t (*f)(const VkInstCI *, const void *, void **) = (void *)real(NULL, "vkCreateInstance");
    int32_t r = f ? f(&c, alloc, out) : -7;
    plog("vk: vkCreateInstance -> %d%s", r, r == 0 ? " (NVK listo)" : "");
    if (r == 0) {
        for (int i = 0; i < 8; i++) if (!g_insts[i]) { g_insts[i] = *out; break; }
        if (!g_instance) g_instance = *out;
        if (has_dbg) dbg_install(*out);
    }
    return r;
}
static void my_vkDestroyInstance(void *inst, const void *alloc) {
    if (!inst) return;
    void (*f)(void *, const void *) = (void *)real(inst, "vkDestroyInstance");
    for (int i = 0; i < 8; i++) if (g_insts[i] == inst) g_insts[i] = NULL;
    if (g_instance == inst) { g_instance = NULL; for (int i = 0; i < 8; i++) if (g_insts[i]) { g_instance = g_insts[i]; break; } }
    plog("vk: el juego cierra la instancia %p, queda en uso %p", inst, g_instance);
    if (f) f(inst, alloc);
}

extern volatile int g_console_off_req, g_console_off_done;
static int32_t my_vkCreateAndroidSurfaceKHR(void *inst, const void *info, const void *alloc, uint64_t *surf) {
    (void)info;
    g_console_off_req = 1;   /* el hilo principal cierra la consola de texto y deja de pintar */
    for (int i = 0; i < 300 && !g_console_off_done; i++) svcSleepThread(10000000);
    int32_t (*f)(void *, const VkViSurfCI *, const void *, uint64_t *) = (void *)real(inst, "vkCreateViSurfaceNN");
    if (!f) { plog("vk: NVK no tiene vkCreateViSurfaceNN"); return -7; }
    VkViSurfCI c = { 1000062000, NULL, 0, nwindowGetDefault() };
    int32_t r = f(inst, &c, alloc, surf);
    plog("vk: superficie de la Switch (vkCreateViSurfaceNN) -> %d", r);
    return r;
}

static void *g_physdev_for_mem;
static int32_t my_vkCreateDevice(void *phys, const VkDevCI *ci, const void *alloc, void **out) {
    g_physdev_for_mem = phys;
    int32_t (*en)(void *, const char *, uint32_t *, VkExtProp *) = (void *)real_c("vkEnumerateDeviceExtensionProperties");
    uint32_t have = 0; VkExtProp *props = NULL;
    if (en && en(phys, NULL, &have, NULL) == 0 && have) { props = calloc(have, sizeof *props); en(phys, NULL, &have, props); }
    const char *ext[64]; uint32_t n = 0;
    for (uint32_t i = 0; i < ci->nExt && n < 63; i++) {
        int ok = 0;
        for (uint32_t k = 0; k < have; k++) if (!strcmp(props[k].name, ci->exts[i])) { ok = 1; break; }
        plog("vk: extension de dispositivo %s%s", ci->exts[i], ok ? "" : "  (NVK no la tiene: se quita)");
        if (ok) ext[n++] = ci->exts[i];
    }
    free(props);
    VkDevCI c = *ci;
    c.nLayers = 0; c.layers = NULL; c.nExt = n; c.exts = ext;
    /* robustBufferAccess: los drivers de Android (Adreno/Mali) devuelven 0 al leer fuera de un buffer; en NVK eso es
       un fallo de memoria de la GPU -> canal caido -> VK_ERROR_DEVICE_LOST (0.16 y 0.19). Se activa si NVK lo tiene. */
    static uint32_t feats[55];
    void (*gf)(void *, uint32_t *) = (void *)real_c("vkGetPhysicalDeviceFeatures");
    uint32_t sup[55] = {0};
    if (gf) gf(phys, sup);
    int has_f2 = 0;
    for (const int32_t *pn = ci->pNext; pn; pn = *(const int32_t * const *)((const char *)pn + 8)) if (*pn == 1000059000) has_f2 = 1;
    if (sup[0] && !has_f2) {
        memset(feats, 0, sizeof feats);
        if (ci->features) memcpy(feats, ci->features, sizeof feats);
        feats[0] = 1;
        c.features = feats;
        plog("vk: robustBufferAccess activado (lecturas fuera de un buffer devuelven 0, como en Android)");
    } else plog("vk: robustBufferAccess no: NVK %s, Features2 %d", sup[0] ? "si" : "no", has_f2);
    int32_t (*f)(void *, const VkDevCI *, const void *, void **) = (void *)real_c("vkCreateDevice");
    int32_t r = f(phys, &c, alloc, out);
    plog("vk: vkCreateDevice -> %d", r);
    if (r == 0) g_device = *out;
    return r;
}

/* ---- formato de pantalla: el juego exige un formato SRGB (43 R8G8B8A8_SRGB, 50 B8G8R8A8_SRGB o 57) con espacio de
   color 0; si no lo ve, llama a ANDROID_ShowUnsupportedDevice y sale (log de la 0.10). Si NVK no lo ofrece, se le
   ensena la version SRGB de sus formatos UNORM y al crear la cadena de imagenes se intenta primero tal cual y, si NVK
   no la acepta, con el UNORM (y las vistas de esas imagenes igual). ---- */
typedef struct { int32_t format, colorSpace; } VkSurfFmt;
static int srgb_to_unorm(int f) { return f == 43 ? 37 : f == 50 ? 44 : f == 57 ? 51 : 0; }
static int unorm_to_srgb(int f) { return f == 37 ? 43 : f == 44 ? 50 : f == 51 ? 57 : 0; }
static int32_t my_vkGetPhysicalDeviceSurfaceFormatsKHR(void *phys, uint64_t surf, uint32_t *count, VkSurfFmt *out) {
    int32_t (*f)(void *, uint64_t, uint32_t *, VkSurfFmt *) = (void *)real_c("vkGetPhysicalDeviceSurfaceFormatsKHR");
    uint32_t n = 0;
    int32_t r = f(phys, surf, &n, NULL);
    if (r != 0) return r;
    VkSurfFmt all[64];
    if (n > 32) n = 32;
    f(phys, surf, &n, all);
    uint32_t total = n;
    int has_srgb = 0;
    for (uint32_t i = 0; i < n; i++) if (srgb_to_unorm(all[i].format) && all[i].colorSpace == 0) has_srgb = 1;
    if (!has_srgb)
        for (uint32_t i = 0; i < n; i++) { int s2 = unorm_to_srgb(all[i].format); if (s2 && all[i].colorSpace == 0) all[total++] = (VkSurfFmt){ s2, 0 }; }
    static int logged;
    if (!logged++) for (uint32_t i = 0; i < total; i++) plog("vk: formato de pantalla %d (espacio %d)%s", all[i].format, all[i].colorSpace, i >= n ? "  [anadido]" : "");
    if (!out) { *count = total; return 0; }
    uint32_t k = *count < total ? *count : total;
    memcpy(out, all, k * sizeof *out);
    *count = k;
    return k < total ? 5 : 0;   /* VK_INCOMPLETE */
}
typedef struct { int32_t sType; const void *pNext; uint32_t flags; uint64_t surface; uint32_t minImages; int32_t format, colorSpace;
                 uint32_t w, h, layers, usage; int32_t sharing; uint32_t nQfi; const uint32_t *qfi; int32_t transform, alpha, present;
                 uint32_t clipped; uint64_t old; } VkSwapCI;
static int g_swap_unorm;   /* formato al que se cambiaron las vistas de las imagenes de pantalla (0 = ninguno) */
static int g_swap_srgb; static int g_swap_fmt; static uint32_t g_swap_w, g_swap_h;
static uint64_t g_swap_imgs[16]; static uint32_t g_nswap;
/* 0.40: gamma. NVK no acepta la cadena SRGB (43) y se creo UNORM (37): el juego escribia luz lineal en una imagen que
   la pantalla muestra tal cual -> todo mucho mas oscuro y con colores lavados. Ahora el juego recibe imagenes PROPIAS
   en formato SRGB (la GPU codifica la gamma al dibujar, como en Android) y al presentar se copian los bytes tal cual
   (vkCmdCopyImage, 43 y 37 son compatibles) a la imagen real de la pantalla. */
static uint64_t g_swap_real[16], g_own_mem[16]; static int g_own; static uint32_t g_swap_game_usage;
static int own_create(void *dev, uint32_t n);
static int32_t my_vkCreateSwapchainKHR(void *dev, const VkSwapCI *ci, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, const VkSwapCI *, const void *, uint64_t *) = (void *)real_c("vkCreateSwapchainKHR");
    plog("vk: cadena de imagenes %ux%u formato %d, %u imagenes, transform %d, alpha %d, presente %d", ci->w, ci->h, ci->format,
         ci->minImages, ci->transform, ci->alpha, ci->present);
    VkSwapCI c0 = *ci; c0.usage |= 0x3;   /* TRANSFER_SRC (captura) y TRANSFER_DST (0.37: reponer el ultimo cuadro bueno) */
    g_swap_fmt = ci->format; g_swap_w = ci->w; g_swap_h = ci->h; g_swap_game_usage = ci->usage;
    plog("vk: uso de las imagenes de pantalla 0x%x", ci->usage);
    int32_t r = f(dev, &c0, alloc, out);
    if (r != 0) r = f(dev, ci, alloc, out);
    g_swap_unorm = 0;
    if (r != 0 && srgb_to_unorm(ci->format)) {
        VkSwapCI c = c0; c.format = srgb_to_unorm(ci->format);
        r = f(dev, &c, alloc, out);
        if (r == 0) { g_swap_unorm = c.format; g_swap_srgb = ci->format; }
        plog("vk: NVK no acepto el formato SRGB; con %d -> %d", c.format, r);
    }
    plog("vk: vkCreateSwapchainKHR -> %d", r);
    return r;
}
static int32_t my_vkGetSwapchainImagesKHR(void *dev, uint64_t sc, uint32_t *count, uint64_t *imgs) {
    int32_t (*f)(void *, uint64_t, uint32_t *, uint64_t *) = (void *)real_c("vkGetSwapchainImagesKHR");
    int32_t r = f(dev, sc, count, imgs);
    if (imgs && r >= 0) {
        g_nswap = *count < 16 ? *count : 16; memcpy(g_swap_real, imgs, g_nswap * 8); memcpy(g_swap_imgs, imgs, g_nswap * 8);
        plog("vk: %u imagenes de pantalla", *count);
        g_own = 0;
        if (g_swap_unorm && own_create(dev, g_nswap)) { memcpy(imgs, g_swap_imgs, g_nswap * 8); g_own = 1; }
    }
    return r;
}
typedef struct { int32_t sType; const void *pNext; uint32_t flags; uint64_t image; int32_t viewType, format; } VkViewCIHead;
typedef struct { uint64_t v, img; } ViewRec;
#define NVIEW 4096
static ViewRec g_view[NVIEW]; static unsigned g_nview;
static uint64_t view_img(uint64_t v) { for (unsigned i = 0; i < NVIEW; i++) if (g_view[i].v == v) return g_view[i].img; return 0; }
static int32_t my_vkCreateImageView_in(void *dev, const VkViewCIHead *ci, const void *alloc, uint64_t *out);
static int32_t my_vkCreateImageView(void *dev, const VkViewCIHead *ci, const void *alloc, uint64_t *out) {
    int32_t r = my_vkCreateImageView_in(dev, ci, alloc, out);
    if (r == 0 && out) { unsigned k = __atomic_fetch_add(&g_nview, 1, __ATOMIC_RELAXED) % NVIEW; g_view[k].v = *out; g_view[k].img = ci->image; }
    return r;
}
static int32_t my_vkCreateImageView_in(void *dev, const VkViewCIHead *ci, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateImageView");
    if (!g_own && g_swap_unorm && ci->format == g_swap_srgb)
        for (uint32_t i = 0; i < g_nswap; i++) if (g_swap_imgs[i] == ci->image) {
            unsigned char tmp[128]; memcpy(tmp, ci, sizeof tmp);   /* VkImageViewCreateInfo mide 80 bytes */
            ((VkViewCIHead *)tmp)->format = g_swap_unorm;
            return f(dev, tmp, alloc, out);
        }
    return f(dev, ci, alloc, out);
}

/* Diagnostico: imagenes (formato/tamano) y fallos al crear shaders o pipelines. */
typedef struct { int32_t sType; const void *pNext; uint32_t flags; int32_t type, format; uint32_t w, h, d, mips, layers;
                 int32_t samples, tiling; uint32_t usage; } VkImgCIHead;
typedef struct { uint64_t h; int32_t fmt; uint32_t w, hh; } ImgRec;
#define NIMG 4096
static ImgRec g_img[NIMG]; static unsigned g_nimg;
static const ImgRec *img_find(uint64_t h) { for (unsigned i = 0; i < NIMG; i++) if (g_img[i].h == h) return &g_img[i]; return NULL; }
static int32_t my_vkCreateImage(void *dev, const VkImgCIHead *ci, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateImage");
    int32_t r = f(dev, ci, alloc, out);
    if (r == 0 && out) { unsigned k = __atomic_fetch_add(&g_nimg, 1, __ATOMIC_RELAXED) % NIMG; g_img[k].h = *out; g_img[k].fmt = ci->format; g_img[k].w = ci->w; g_img[k].hh = ci->h; }
    static int n;
    if (r != 0 || n++ < 40) plog("vk: imagen formato %d %ux%u mips %u capas %u tiling %d uso 0x%x -> %d", ci->format, ci->w, ci->h,
                                 ci->mips, ci->layers, ci->tiling, ci->usage, r);
    return r;
}
/* 0.41: la 0.39/0.40 cambiaba TODOS los push constants de 112 bytes, y otros dibujos del juego (el menu, el logo)
   tambien usan 112 bytes: se les metia la exposicion encima -> dibujos rotos al azar y el logo desaparecia.
   Ahora solo se tocan los pipelines hechos con los shaders del tonemap (se reconocen por el nombre del bloque). */
#define NTM 256
static uint64_t g_tm_mod[NTM], g_tm_layout[NTM]; static int g_ntm_mod, g_ntm_layout; static Mutex g_tm_mtx;
static int find_bytes(const char *h, size_t n, const char *k, size_t m) { for (size_t i = 0; i + m <= n; i++) if (h[i] == k[0] && !memcmp(h + i, k, m)) return 1; return 0; }
static int tm_is_layout(uint64_t l) { for (int i = 0; i < g_ntm_layout; i++) if (g_tm_layout[i] == l) return 1; return 0; }
static int32_t my_vkCreateShaderModule(void *dev, const void *ci, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateShaderModule");
    int32_t r = f(dev, ci, alloc, out);
    static int n; if (r != 0 || n++ < 3) plog("vk: shader (%zu bytes) -> %d", *(const size_t *)((const char *)ci + 24), r);
    if (r == 0 && out) {   /* 0.41: shaders del tonemap (TonemapLens/Lens/LensDrop llevan el bloque TTonemapPushConstants) */
        size_t sz = *(const size_t *)((const char *)ci + 24); const char *code = *(const char *const *)((const char *)ci + 32);
        static const char key[] = "TTonemapPushConstants";
        if (code && sz > sizeof key && find_bytes(code, sz, key, sizeof key - 1)) {
            mutexLock(&g_tm_mtx);
            if (g_ntm_mod < NTM) g_tm_mod[g_ntm_mod++] = *out;
            mutexUnlock(&g_tm_mtx);
        }
    }
    return r;
}
/* El juego compila pipelines en hilos de fondo mientras su hilo de render envia trabajo a la GPU. La 0.16 perdio el
   dispositivo (vkQueueSubmit -> -4, VK_ERROR_DEVICE_LOST) justo "building 'WaterUnderside_frag:1'", y la 0.15 con la
   misma carga no: carrera entre la subida de shaders de NVK y los envios. Se hacen de uno en uno. */
static RMutex g_gpu_lock;
static void *g_pc_dev; static uint64_t g_pc; static volatile unsigned g_pc_compiles, g_pc_saved_at; static u64 g_pc_last_compile;
static int32_t my_vkCreateGraphicsPipelines(void *dev, uint64_t cache, uint32_t cnt, const void *ci, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, uint64_t, uint32_t, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateGraphicsPipelines");
    rmutexLock(&g_gpu_lock);
    int32_t r = f(dev, cache, cnt, ci, alloc, out);
    rmutexUnlock(&g_gpu_lock);
    g_pc_compiles += cnt; g_pc_last_compile = armTicksToNs(armGetSystemTick());
    static int n; if (r != 0 || n++ < 3) plog("vk: %u pipeline(s) graficos -> %d", cnt, r);
    for (uint32_t i = 0; i < cnt && ci; i++) {
        const uint8_t *pc = (const uint8_t *)ci + (size_t)i * 144;
        uint32_t ns = *(const uint32_t *)(pc + 20); const uint8_t *st = *(const uint8_t *const *)(pc + 24);
        uint64_t layout = *(const uint64_t *)(pc + 104); int hit = 0;
        mutexLock(&g_tm_mtx);
        for (uint32_t k = 0; k < ns && st; k++) { uint64_t m = *(const uint64_t *)(st + k * 48 + 24); for (int j = 0; j < g_ntm_mod; j++) if (g_tm_mod[j] == m) hit = 1; }
        if (hit && !tm_is_layout(layout) && g_ntm_layout < NTM) { g_tm_layout[g_ntm_layout++] = layout; plog("tonemap: pipeline del tonemap reconocido (%d layouts)", g_ntm_layout); }
        mutexUnlock(&g_tm_mtx);
    }
    return r;
}
static int32_t my_vkCreateComputePipelines(void *dev, uint64_t cache, uint32_t cnt, const void *ci, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, uint64_t, uint32_t, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateComputePipelines");
    rmutexLock(&g_gpu_lock);
    int32_t r = f(dev, cache, cnt, ci, alloc, out);
    rmutexUnlock(&g_gpu_lock);
    g_pc_compiles += cnt; g_pc_last_compile = armTicksToNs(armGetSystemTick());
    if (r != 0) plog("vk: %u pipeline(s) de computo -> %d", cnt, r);
    return r;
}
/* ---- cache de pipelines en la SD (como FH2): NVK compila una vez; las siguientes veces lee lo compilado ---- */
#define PCACHE_PATH "sdmc:/switch/theforest-native/fs/cache/nvk_pipelines.bin"
typedef struct { int32_t sType; const void *pNext; uint32_t flags; size_t size; const void *data; } VkPCacheCI;
static int32_t my_vkCreatePipelineCache(void *dev, const VkPCacheCI *ci, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreatePipelineCache");
    VkPCacheCI c = *ci; void *buf = NULL;
    {   /* la nuestra si es mas grande: la que trae el mod (vk_pipeline.cache) se queda a medias al salir con HOME */
        FILE *fp = fopen(PCACHE_PATH, "rb");
        if (fp) {
            fseek(fp, 0, SEEK_END); long n = ftell(fp); fseek(fp, 0, SEEK_SET);
            if (n > 0 && (size_t)n > ci->size && (buf = malloc((size_t)n)) && fread(buf, 1, (size_t)n, fp) == (size_t)n) { c.size = (size_t)n; c.data = buf; }
            fclose(fp);
        }
    }
    int32_t r = f(dev, &c, alloc, out);
    if (r != 0 && c.size) { c.size = 0; c.data = NULL; r = f(dev, &c, alloc, out); plog("vk: cache de la SD no valida, se empieza de cero"); }
    plog("vk: cache de pipelines: el juego trae %zu bytes, se usan %zu %s -> %d", ci->size, c.size, buf ? "de la nuestra" : "de la suya", r);
    free(buf);
    if (r == 0 && !g_pc) { g_pc_dev = dev; g_pc = *out; }
    return r;
}
/* se llama desde el hilo principal cada 10 s: guarda si hubo compilaciones y ya lleva 5 s sin compilar */
void vk_cache_tick(void) {
    if (!g_pc || g_pc_compiles == g_pc_saved_at) return;
    if (armTicksToNs(armGetSystemTick()) - g_pc_last_compile < 5000000000ull) return;
    int32_t (*get)(void *, uint64_t, size_t *, void *) = (void *)real_c("vkGetPipelineCacheData");
    unsigned now_c = g_pc_compiles;
    rmutexLock(&g_gpu_lock);
    size_t n = 0; void *b = NULL; int32_t r = get(g_pc_dev, g_pc, &n, NULL);
    if (r == 0 && n && (b = malloc(n))) r = get(g_pc_dev, g_pc, &n, b);
    rmutexUnlock(&g_gpu_lock);
    if (r == 0 && b) {
        mkdir("sdmc:/switch/theforest-native/fs", 0777); mkdir("sdmc:/switch/theforest-native/fs/cache", 0777);
        FILE *fp = fopen(PCACHE_PATH ".tmp", "wb");
        if (fp) {
            size_t w = fwrite(b, 1, n, fp); fclose(fp);
            if (w == n) { remove(PCACHE_PATH); rename(PCACHE_PATH ".tmp", PCACHE_PATH); g_pc_saved_at = now_c;
                          plog("vk: cache de pipelines guardada en la SD: %zu KB (%u compilaciones)", n >> 10, now_c); }
        }
    } else plog("vk: vkGetPipelineCacheData -> %d", r);
    free(b);
}

/* ---- 0.28: CAUSA REAL del mmu fault: la memoria de trabajo de los shaders (SLM) de NVK ----
   0.23, 0.26 y 0.27 tronaron EXACTAMENTE en el mismo bloque [0x1ec3440000, 0x1ec36e0000) de 2.6 MB, y la 0.27 prueba
   que no lo libero el juego (ninguna "memoria liberada de verdad" en el log). Es el bloque SLM de NVK: cuando el juego
   usa por primera vez un shader que necesita mas memoria de trabajo, NVK (nvk_slm_area_ensure, al grabar el
   vkCmdBindPipeline) crea uno mas grande y en el SIGUIENTE vkQueueSubmit suelta el viejo (nvk_queue_state_update).
   En Linux el kernel lo mantiene vivo hasta que la GPU termina; el backend de Switch quita la direccion al instante,
   y lo que la GPU todavia esta ejecutando con el bloque viejo truena.
   Arreglo: si desde el ultimo envio se uso un pipeline nuevo, antes de enviar se espera a que la GPU termine
   (vkQueueWaitIdle). Asi, cuando NVK suelta el bloque viejo, ya nadie lo usa. Solo pasa la primera vez que se usa cada
   pipeline (casi todo durante la carga). */
static volatile unsigned g_newpipe_gen, g_newpipe_seen;
#define NPSET 16384
static uint64_t g_pipeset[NPSET]; static Mutex g_pipeset_mtx; static unsigned g_npipes, g_idles;
static void my_vkCmdBindPipeline(void *cb, uint32_t bp, uint64_t pipe) {
    void (*f)(void *, uint32_t, uint64_t) = (void *)real_c("vkCmdBindPipeline");
    int fresh = 0;
    if (pipe) {
        mutexLock(&g_pipeset_mtx);
        unsigned h = (unsigned)((pipe * 0x9E3779B97F4A7C15ull) >> 50) & (NPSET - 1);
        for (unsigned k = 0; k < NPSET; k++, h = (h + 1) & (NPSET - 1)) {
            if (g_pipeset[h] == pipe) break;
            if (!g_pipeset[h]) { if (g_npipes < NPSET - 64) { g_pipeset[h] = pipe; g_npipes++; } fresh = 1; break; }
        }
        mutexUnlock(&g_pipeset_mtx);
    }
    if (fresh) __atomic_add_fetch(&g_newpipe_gen, 1, __ATOMIC_SEQ_CST);
    f(cb, bp, pipe);
    if (fresh) __atomic_add_fetch(&g_newpipe_gen, 1, __ATOMIC_SEQ_CST);   /* NVK pudo agrandar el SLM dentro de f */
}
static void cb_after_submit(void *q, uint32_t cnt, const void *sub);

/* ---------- 0.31b: memoria visible con cache NO coherente (tipo 0 de NVK en Tegra) ----------
   NVK (nvk_physical_device.c, rama SOC) da 0 = DEVICE_LOCAL|HOST_VISIBLE|HOST_CACHED sin HOST_COHERENT y
   1 = HOST_VISIBLE|HOST_COHERENT. El juego pide a proposito el tipo con cache para leer resultados de la GPU
   (AGAPI_FindMemoryType; 0.31a lo escondio y el juego se paro con un assert), pero nunca llama
   vkInvalidateMappedMemoryRanges: en Android ese tipo es coherente. Aqui el CPU leeria datos viejos de su cache
   (exposicion/luz -> ciudad negra). Se hace lo que falta: limpiar+invalidar la cache de esos mapeos al enviar a
   la GPU y cuando el juego ve que la GPU termino (fences, WaitIdle). */
typedef struct { uint64_t mem; uint8_t *ptr; uint64_t size; } NcMap;
#define NNC 1024
static NcMap g_nc[NNC]; static int g_nnc; static Mutex g_nc_mtx;
static uint32_t g_memtype_flags[32]; static int g_memtype_ok;
typedef struct { uint64_t h; uint32_t type; uint64_t size; } MemType;
#define NMT 16384
static MemType g_mt[NMT]; static int g_nmt;
static volatile u64 g_nc_bytes_synced; static volatile unsigned g_nc_syncs;
static void memtypes_load(void) {
    if (g_memtype_ok || !g_physdev_for_mem) return;
    uint8_t p[520]; memset(p, 0, sizeof p);
    void (*f)(void *, void *) = (void *)real_c("vkGetPhysicalDeviceMemoryProperties");
    if (!f) return;
    f(g_physdev_for_mem, p);
    uint32_t n; memcpy(&n, p, 4); if (n > 32) n = 32;
    for (uint32_t i = 0; i < n; i++) { memcpy(&g_memtype_flags[i], p + 4 + i * 8, 4);
        plog("vk: tipo de memoria %u: 0x%x%s", i, g_memtype_flags[i], ((g_memtype_flags[i] & 6) == 2) ? "  <- visible SIN coherencia: se sincroniza a mano" : ""); }
    g_memtype_ok = 1;
}
static int own_create(void *dev, uint32_t n) {
    memtypes_load();
    int32_t (*ci)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateImage");
    void (*gr)(void *, uint64_t, uint64_t *) = (void *)real_c("vkGetImageMemoryRequirements");
    int32_t (*am)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkAllocateMemory");
    int32_t (*bm)(void *, uint64_t, uint64_t, uint64_t) = (void *)real_c("vkBindImageMemory");
    uint32_t usage = g_swap_game_usage | 0x3 | 0x10;   /* lo que pide el juego + copias + dibujar */
    for (uint32_t k = 0; k < n; k++) {
        struct { int32_t sType; const void *pNext; uint32_t flags; int32_t type, format; uint32_t w, h, d, mips, layers, samples; int32_t tiling;
                 uint32_t usage; int32_t sharing; uint32_t nq; const uint32_t *q; int32_t layout; } ici =
            { 14, NULL, 0, 1, g_swap_srgb, g_swap_w, g_swap_h, 1, 1, 1, 1, 0, usage, 0, 0, NULL, 0 };
        uint64_t img = 0, mem = 0;
        if (ci(dev, &ici, NULL, &img) != 0) { plog("gamma: no se pudo crear la imagen SRGB %u", k); return 0; }
        uint64_t req[3]; gr(dev, img, req);
        uint32_t bits = (uint32_t)req[2], type = 99;
        for (uint32_t i = 0; i < 32; i++) if ((bits >> i & 1) && (g_memtype_flags[i] & 1)) { type = i; break; }
        if (type == 99) for (uint32_t i = 0; i < 32; i++) if (bits >> i & 1) { type = i; break; }
        struct { int32_t sType; const void *pNext; uint64_t size; uint32_t type; } ai = { 5, NULL, req[0], type };
        if (type == 99 || am(dev, &ai, NULL, &mem) != 0 || bm(dev, img, mem, 0) != 0) { plog("gamma: sin memoria para la imagen %u", k); return 0; }
        g_swap_imgs[k] = img; g_own_mem[k] = mem;
    }
    plog("gamma: el juego dibuja en %u imagenes propias formato %d (SRGB) y se copian a la pantalla (formato %d)", n, g_swap_srgb, g_swap_unorm);
    return 1;
}
static int g_nc_on;   /* 0.33: apagado. 0.32 lo probo (64 MB por envio, ~20 ms) y la pantalla siguio negra */
static void nc_sync(void) {
    if (!g_nc_on || !g_nnc) return;
    mutexLock(&g_nc_mtx);
    u64 tot = 0;
    for (int i = 0; i < g_nnc; i++) { armDCacheFlush(g_nc[i].ptr, g_nc[i].size); tot += g_nc[i].size; }
    mutexUnlock(&g_nc_mtx);
    g_nc_bytes_synced += tot; g_nc_syncs++;
}
static void nc_remove(uint64_t mem) {
    mutexLock(&g_nc_mtx);
    for (int i = 0; i < g_nnc; i++) if (g_nc[i].mem == mem) { g_nc[i] = g_nc[--g_nnc]; break; }
    mutexUnlock(&g_nc_mtx);
}
static int32_t my_vkMapMemory(void *dev, uint64_t mem, uint64_t off, uint64_t size, uint32_t fl, void **pp) {
    int32_t (*f)(void *, uint64_t, uint64_t, uint64_t, uint32_t, void **) = (void *)real_c("vkMapMemory");
    int32_t r = f(dev, mem, off, size, fl, pp);
    if (r != 0 || !pp || !*pp) return r;
    memtypes_load();
    uint32_t type = 99; uint64_t asz = 0;
    mutexLock(&g_nc_mtx);
    for (int i = g_nmt - 1; i >= 0; i--) if (g_mt[i].h == mem) { type = g_mt[i].type; asz = g_mt[i].size; break; }
    {   /* 0.33: se guardan todos los mapeos (para leer lo que la GPU copia al CPU) */
        uint64_t sz = (size == ~0ull) ? (asz > off ? asz - off : 0) : size;
        if (sz && g_nnc < NNC) { g_nc[g_nnc].mem = mem; g_nc[g_nnc].ptr = (uint8_t *)*pp - off; g_nc[g_nnc].size = sz + off; g_nnc++; }
    }
    mutexUnlock(&g_nc_mtx);
    return r;
}
static void my_vkUnmapMemory(void *dev, uint64_t mem) {
    void (*f)(void *, uint64_t) = (void *)real_c("vkUnmapMemory");
    nc_sync();          /* lo ultimo que escribio el CPU llega a la memoria antes de soltar el mapeo */
    nc_remove(mem);
    f(dev, mem);
}
static int32_t my_vkGetFenceStatus(void *d, uint64_t fe) {
    int32_t (*f)(void *, uint64_t) = (void *)real_c("vkGetFenceStatus");
    int32_t r = f(d, fe);
    if (r == 0) nc_sync();
    return r;
}


typedef struct { uint64_t buf, mem, off; } BufBind;
#define NBB 8192
static BufBind g_bb[NBB]; static unsigned g_nbb;
static int32_t my_vkBindBufferMemory(void *dev, uint64_t buf, uint64_t mem, uint64_t off) {
    int32_t (*f)(void *, uint64_t, uint64_t, uint64_t) = (void *)real_c("vkBindBufferMemory");
    int32_t r = f(dev, buf, mem, off);
    if (r == 0) { unsigned k = __atomic_fetch_add(&g_nbb, 1, __ATOMIC_RELAXED) % NBB; g_bb[k].buf = buf; g_bb[k].mem = mem; g_bb[k].off = off; }
    return r;
}
/* la ultima copia imagen->buffer (en el menu: 1 por cuadro, lo mas seguro la luz media para la exposicion) */
static volatile uint64_t g_c2b_img, g_c2b_buf, g_c2b_boff; static volatile uint32_t g_c2b_w, g_c2b_h, g_c2b_n, g_c2b_rowlen;
static void c2b_note(uint64_t img, uint64_t buf, uint32_t n, const void *regions) {
    const uint8_t *r = regions; g_c2b_img = img; g_c2b_buf = buf; g_c2b_n = n;
    if (r) { g_c2b_boff = *(const uint64_t *)r; g_c2b_rowlen = *(const uint32_t *)(r + 8); g_c2b_w = *(const uint32_t *)(r + 44); g_c2b_h = *(const uint32_t *)(r + 48); }
}
static float h2f(uint16_t h) {
    uint32_t s = (h >> 15) & 1, e = (h >> 10) & 31, m = h & 1023; float v;
    if (e == 0) v = m / 1024.0f / 16384.0f; else if (e == 31) v = m ? __builtin_nanf("") : __builtin_inff(); else v = (1.0f + m / 1024.0f) * (float)(1u << e) / 32768.0f;
    return s ? -v : v;
}
static void c2b_report(void) {
    uint64_t buf = g_c2b_buf; if (!buf) return;
    uint64_t mem = 0, boff = 0;
    for (unsigned i = 0; i < NBB; i++) if (g_bb[i].buf == buf) { mem = g_bb[i].mem; boff = g_bb[i].off; }
    const ImgRec *im = img_find(g_c2b_img);
    uint8_t *p = NULL;
    mutexLock(&g_nc_mtx);
    for (int i = 0; i < g_nnc; i++) if (g_nc[i].mem == mem) { if (boff + g_c2b_boff + 32 <= g_nc[i].size) p = g_nc[i].ptr + boff + g_c2b_boff; break; }
    mutexUnlock(&g_nc_mtx);
    uint32_t type = 99; for (int i = g_nmt - 1; i >= 0; i--) if (g_mt[i].h == mem) { type = g_mt[i].type; break; }
    if (!p) { plog("lectura GPU->CPU: imagen formato %d %ux%u -> buffer (memoria tipo %u) NO mapeado ahora", im ? im->fmt : -1, g_c2b_w, g_c2b_h, type); return; }
    armDCacheFlush(p, 32);    /* leer lo que hay en la RAM, no lo viejo de la cache */
    uint32_t w[8]; memcpy(w, p, 32); float fl[8]; memcpy(fl, p, 32); uint16_t hf[8]; memcpy(hf, p, 16);
    plog("lectura GPU->CPU: imagen formato %d %ux%u, memoria tipo %u | hex %08x %08x %08x %08x %08x %08x %08x %08x | float %g %g %g %g | half %g %g %g %g %g %g %g %g",
         im ? im->fmt : -1, g_c2b_w, g_c2b_h, type, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], fl[0], fl[1], fl[2], fl[3],
         h2f(hf[0]), h2f(hf[1]), h2f(hf[2]), h2f(hf[3]), h2f(hf[4]), h2f(hf[5]), h2f(hf[6]), h2f(hf[7]));
}
/* 0.40: exposicion propia desde el histograma de luz del juego (Exposure_frag: imagen R32F 31x2, columna = log2(luz)+18,
   fila 1 = solo la vista, fila 0 = vista + cielo). La GPU si lo llena (foto captura_pase083 de la 0.39), pero el
   juego manda exposicion 0 en el tonemap casi siempre. Cuando la manda en 0 se usa esta: media logaritmica de la
   luz de la fila 1 -> exposicion que pone esa luz media en gris medio con la curva del juego (0.526 / luz media). */
static float g_hist_last[62]; static int g_hist_ok;
static int hist_read(float *out) {
    uint64_t buf = g_c2b_buf; if (!buf || g_c2b_w != 31 || g_c2b_h != 2) return 0;
    const ImgRec *im = img_find(g_c2b_img); if (!im || im->fmt != 100) return 0;
    uint64_t mem = 0, boff = 0; int found = 0;
    for (unsigned i = 0; i < NBB; i++) if (g_bb[i].buf == buf) { mem = g_bb[i].mem; boff = g_bb[i].off; found = 1; }
    if (!found) return 0;
    uint32_t row = g_c2b_rowlen ? g_c2b_rowlen : 31;
    uint64_t need = (uint64_t)(row + 31) * 4;
    int ok = 0;
    mutexLock(&g_nc_mtx);
    for (int i = 0; i < g_nnc; i++) if (g_nc[i].mem == mem) {
        if (boff + g_c2b_boff + need <= g_nc[i].size) {
            uint8_t *p = g_nc[i].ptr + boff + g_c2b_boff;
            armDCacheFlush(p, need);
            memcpy(out, p, 31 * 4); memcpy(out + 31, p + row * 4, 31 * 4); ok = 1;
        }
        break;
    }
    mutexUnlock(&g_nc_mtx);
    return ok;
}
static float g_hist_exp = 0.0f; static float g_hist_avgbin;
static float hist_exposure(void) {
    float h[62];
    if (!hist_read(h)) return g_hist_exp;
    memcpy(g_hist_last, h, sizeof h); g_hist_ok = 1;
    double sw = 0, sb = 0;
    for (int i = 0; i < 31; i++) { float v = h[31 + i]; if (v > 0 && v < 1e6f) { sw += v; sb += v * i; } }
    if (sw < 1.0) {   /* fila 1 vacia: probar con la fila 0 */
        sw = 0; sb = 0;
        for (int i = 0; i < 31; i++) { float v = h[i]; if (v > 0 && v < 1e6f) { sw += v; sb += v * i; } }
    }
    if (sw < 1.0) return g_hist_exp;
    float avg = (float)(sb / sw); g_hist_avgbin = avg;
    float target = 0.526f / exp2f(avg - 18.0f);
    if (target < 1e-4f) target = 1e-4f; if (target > 1e5f) target = 1e5f;
    if (!(g_hist_exp > 0)) g_hist_exp = target;
    else g_hist_exp = exp2f(log2f(g_hist_exp) + (log2f(target) - log2f(g_hist_exp)) * 0.15f);   /* adaptacion suave */
    return g_hist_exp;
}
static void capture_on_present(void *q, const void *info);
static const void *keep_on_present(void *q, const uint8_t *info, uint8_t *tmp);
static void bcap_after_submit(uint32_t cnt, const uint8_t *sub);
static int32_t my_vkQueueSubmit_in(void *q, uint32_t cnt, const void *sub, uint64_t fence) {
    int32_t (*f)(void *, uint32_t, const void *, uint64_t) = (void *)real_c("vkQueueSubmit");
    nc_sync();          /* lo que el CPU escribio en memoria con cache llega a la RAM antes de que la GPU lo lea */
    rmutexLock(&g_gpu_lock);
    {
        unsigned g = __atomic_load_n(&g_newpipe_gen, __ATOMIC_SEQ_CST);
        if (g != g_newpipe_seen) {
            int32_t (*wi)(void *) = (void *)real_c("vkQueueWaitIdle");
            wi(q);
            g_newpipe_seen = g;
            unsigned n = ++g_idles;
            if (n == 1 || n == 10 || n == 100 || n == 1000)
                plog("vk: pipeline nuevo -> espera a la GPU antes de enviar (SLM de NVK): %u veces, %u pipelines", n, g_npipes);
        }
    }
    int32_t r = f(q, cnt, sub, fence);
    if (r == 0) { cb_after_submit(q, cnt, sub); bcap_after_submit(cnt, sub); }
    rmutexUnlock(&g_gpu_lock);
    if (r != 0) { static int n; if (n++ < 5) plog("vk: vkQueueSubmit -> %d%s", r, r == -4 ? " (GPU perdida: ver mesa_log.txt)" : ""); }
    return r;
}
static int32_t my_vkQueueWaitIdle(void *q) {
    int32_t (*f)(void *) = (void *)real_c("vkQueueWaitIdle");
    rmutexLock(&g_gpu_lock);
    int32_t r = f(q);
    rmutexUnlock(&g_gpu_lock);
    nc_sync();
    return r;
}

volatile unsigned g_stat_frames;
/* ---- liberar memoria/imagenes de la GPU cuando ningun command buffer pueda usarlas ----
   0.23 (NVK_DEBUG=vm): la direccion del mmu fault (..c358d000) cae en [0x1ec3440000, 0x1ec36e0000), un bloque de
   memoria de 2.6 MB que NVK libero ("free va") justo antes: el juego graba una copia desde un buffer en un command
   buffer, libera esa memoria y manda el command buffer MAS TARDE. En Android (Adreno/Mali) el command buffer guarda una
   referencia a la memoria hasta que se reinicia; en NVK se desmapea al instante. Esperar 8 cuadros no basto porque
   ese command buffer se envio muchos cuadros despues.
   Aqui: al liberar se anotan los command buffers que estaban grabando / listos / en vuelo; la memoria se libera de
   verdad cuando cada uno de ellos se volvio a empezar (vkBegin/vkReset) o termino en la GPU un envio posterior
   (vigilado con una fence propia tras cada vkQueueSubmit). */
#define MAXCB 1024
typedef struct { void *h; unsigned gen; int st; int fence; uint64_t pool; int secondary; int multi; } CbRec;   /* st: 0 nuevo, 1 grabando, 2 listo, 3 en vuelo, 4 termino */
static CbRec g_cb[MAXCB]; static int g_ncb;
#define MAXF 64
typedef struct { uint64_t f; int id; } MyFence;
static MyFence g_fences[MAXF]; static int g_nf, g_fence_id;
/* 0.26: 48 no alcanzaba: los command buffers que el juego libera con vkFreeCommandBuffers (o los secundarios, que
   nunca se envian) se quedaban "listos" para siempre en la tabla y llenaban los 48 lugares; el que de verdad usaba
   la memoria quedaba fuera y la memoria se liberaba antes de tiempo. Ahora se quitan al liberarse y hay 160. */
#define CBPER 160
typedef struct { void *dev; uint64_t h; int kind; int n; int over; uint64_t t0; uint64_t size; short cb[CBPER]; unsigned gen[CBPER]; unsigned char multi[CBPER]; } LateFree;   /* kind 0 memoria, 1 imagen */
#define NLATE 8192
/* 0.26: ademas, nada se libera antes de 5 s. En Android (Adreno/Mali) usar memoria ya liberada no rompe nada (la
   direccion sigue mapeada hasta que se reutiliza); en NVK se desmapea al instante y la GPU se cae (mmu fault). Si el
   juego todavia apunta a esa memoria desde una tabla de descriptores un rato despues, con esto no truena. */
/* 0.27: 5 s no basto. La 0.26 trono en ..c3470000, dentro de un bloque de 2.6 MB (0x2a0000) que se libero de verdad
   justo antes (mesa_log). Ahora 30 s, y abajo se anotan los command buffers que el juego vuelve a enviar sin volver a
   grabarlos (el mismo contenido varias veces): esos tambien se esperan. */
#define LATE_MIN_NS 5000000000ull   /* 0.28: de vuelta a 5 s: el cierre no venia de aqui (ver SLM abajo) */
static LateFree g_late[NLATE]; static int g_nlate;
static Mutex g_late_mtx;
static unsigned long g_late_total, g_late_done;

static int cb_find(void *h, int add) {   /* con g_late_mtx tomado */
    for (int i = 0; i < g_ncb; i++) if (g_cb[i].h == h) return i;
    if (!add) return -1;
    if (g_ncb >= MAXCB) {   /* reusar un lugar libre (command buffer ya liberado): su gen sigue subiendo */
        for (int i = 0; i < g_ncb; i++) if (!g_cb[i].h) { g_cb[i].h = h; g_cb[i].gen++; g_cb[i].st = 0; g_cb[i].fence = -1; g_cb[i].pool = 0; g_cb[i].secondary = 0; g_cb[i].multi = 0; return i; }
        return -1;
    }
    g_cb[g_ncb] = (CbRec){ h, 0, 0, -1, 0, 0, 0 };
    return g_ncb++;
}
#define NMSZ 4096
static struct { uint64_t h, size; } g_msz[NMSZ]; static int g_nmsz;
static uint64_t msz_take(uint64_t h) {   /* con g_late_mtx */
    for (int i = 0; i < g_nmsz; i++) if (g_msz[i].h == h) { uint64_t s = g_msz[i].size; g_msz[i] = g_msz[--g_nmsz]; return s; }
    return 0;
}
static void real_free(LateFree *e) {
    { static int nl; if (nl++ < 200) plog("vk: memoria liberada de verdad: %s %#llx (%llu KB) tras %llu ms", e->kind ? "imagen" : "memoria",
           (unsigned long long)e->h, (unsigned long long)(e->size >> 10), (unsigned long long)((armTicksToNs(armGetSystemTick()) - e->t0) / 1000000)); }
    if (e->kind == 1) { void (*di)(void *, uint64_t, const void *) = (void *)real_c("vkDestroyImage"); di(e->dev, e->h, NULL); }
    else { void (*fm)(void *, uint64_t, const void *) = (void *)real_c("vkFreeMemory"); fm(e->dev, e->h, NULL); }
    g_late_done++;
}
/* con g_late_mtx tomado: revisa las fences propias y libera lo que ya no usa nadie */
static void late_flush_locked(int all) {
    int32_t (*gs)(void *, uint64_t) = (void *)real_c("vkGetFenceStatus");
    void (*df)(void *, uint64_t, const void *) = (void *)real_c("vkDestroyFence");
    for (int i = 0; i < g_nf; ) {
        if (all || gs(g_device, g_fences[i].f) == 0) {
            for (int k = 0; k < g_ncb; k++) if (g_cb[k].st == 3 && g_cb[k].fence == g_fences[i].id) g_cb[k].st = 4;
            df(g_device, g_fences[i].f, NULL);
            g_fences[i] = g_fences[--g_nf];
        } else i++;
    }
    for (int i = 0; i < g_nlate; ) {
        LateFree *e = &g_late[i];
        /* vkDeviceWaitIdle (all=1): lo enviado ya termino, pero un command buffer grabado y aun NO enviado puede
           usar esta memoria cuando se envie (0.23): esos se siguen esperando. */
        int ok = all == 2 || armTicksToNs(armGetSystemTick()) - e->t0 >= LATE_MIN_NS;
        if (ok && e->over && all != 2) ok = armTicksToNs(armGetSystemTick()) - e->t0 >= 4 * LATE_MIN_NS;
        uint64_t age = armTicksToNs(armGetSystemTick()) - e->t0;
        for (int k = 0; k < e->n && ok; k++) {
            CbRec *c = &g_cb[e->cb[k]];
            if (c->gen != e->gen[k]) continue;                       /* se volvio a grabar, se reinicio o se libero */
            if (e->multi[k]) { if (all != 2 && age < 4 * LATE_MIN_NS) ok = 0; }   /* se reenvia tal cual: esperar */
            else if (c->st != 4) ok = 0;
        }
        if (ok) { real_free(e); g_late[i] = g_late[--g_nlate]; } else i++;
    }
}
static void late_flush(int all) { mutexLock(&g_late_mtx); late_flush_locked(all); mutexUnlock(&g_late_mtx); }
static void late_push(void *dev, uint64_t h, int kind) {
    mutexLock(&g_late_mtx);
    if (g_nlate >= NLATE) {   /* lleno (no deberia): se espera a que la GPU termine todo y se libera lo seguro */
        void (*wi)(void *) = (void *)real_c("vkDeviceWaitIdle");
        mutexUnlock(&g_late_mtx); rmutexLock(&g_gpu_lock); wi(g_device); rmutexUnlock(&g_gpu_lock); mutexLock(&g_late_mtx);
        late_flush_locked(2);
        if (g_nlate >= NLATE) { real_free(&g_late[0]); g_late[0] = g_late[--g_nlate]; }
        plog("vk: aviso: lista de memoria retenida llena");
    }
    LateFree *e = &g_late[g_nlate++];
    e->dev = dev; e->h = h; e->kind = kind; e->n = 0; e->over = 0; e->t0 = armTicksToNs(armGetSystemTick());
    e->size = kind ? 0 : msz_take(h);
    for (int i = 0; i < g_ncb; i++)
        if (g_cb[i].h && !g_cb[i].secondary && ((g_cb[i].st >= 1 && g_cb[i].st <= 3) || (g_cb[i].multi && g_cb[i].st == 4))) {
            if (e->n < CBPER) { e->cb[e->n] = (short)i; e->gen[e->n] = g_cb[i].gen; e->multi[e->n] = (unsigned char)g_cb[i].multi; e->n++; }
            else e->over = 1;   /* no cupieron todos: se espera 20 s */
        }
    { static int no; if (e->over && no++ < 3) plog("vk: aviso: mas de %d command buffers activos al liberar memoria", CBPER); }
    mutexUnlock(&g_late_mtx);
}
static void my_vkDestroyImage(void *dev, uint64_t img, const void *alloc) {
    (void)alloc;
    if (!img) return;
    late_push(dev, img, 1);
}
static void my_vkFreeMemory(void *dev, uint64_t mem, const void *alloc) {
    (void)alloc;   /* el juego no usa asignador propio (alloc = NULL en todo el log) */
    if (!mem) return;
    nc_remove(mem);
    late_push(dev, mem, 0);
    unsigned long n = __atomic_add_fetch(&g_late_total, 1, __ATOMIC_RELAXED);
    if (n == 1 || n == 10 || n == 100 || n == 1000) plog("vk: vkFreeMemory retenido (5 s minimo y hasta que sus command buffers terminen): %lu pedidos, %lu hechos", n, g_late_done);
}
/* estado de los command buffers */
static int32_t my_vkBeginCommandBuffer(void *cb, const void *info) {
    int32_t (*f)(void *, const void *) = (void *)real_c("vkBeginCommandBuffer");
    mutexLock(&g_late_mtx);
    int i = cb_find(cb, 1); if (i >= 0) { g_cb[i].gen++; g_cb[i].st = 1; g_cb[i].multi = 0; }
    mutexUnlock(&g_late_mtx);
    return f(cb, info);
}
static int32_t my_vkEndCommandBuffer(void *cb) {
    int32_t (*f)(void *) = (void *)real_c("vkEndCommandBuffer");
    mutexLock(&g_late_mtx);
    int i = cb_find(cb, 1); if (i >= 0 && g_cb[i].st == 1) g_cb[i].st = 2;
    mutexUnlock(&g_late_mtx);
    return f(cb);
}
static int32_t my_vkResetCommandBuffer(void *cb, uint32_t flags) {
    int32_t (*f)(void *, uint32_t) = (void *)real_c("vkResetCommandBuffer");
    mutexLock(&g_late_mtx);
    int i = cb_find(cb, 1); if (i >= 0) { g_cb[i].gen++; g_cb[i].st = 0; }
    mutexUnlock(&g_late_mtx);
    return f(cb, flags);
}
static int32_t my_vkAllocateMemory(void *dev, const void *info, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkAllocateMemory");
    int32_t r = f(dev, info, alloc, out);
    if (r == 0 && out) {   /* VkMemoryAllocateInfo: allocationSize en +16 */
        mutexLock(&g_late_mtx);
        if (g_nmsz < NMSZ) { g_msz[g_nmsz].h = *out; g_msz[g_nmsz].size = *(const uint64_t *)((const char *)info + 16); g_nmsz++; }
        mutexUnlock(&g_late_mtx);
        /* tipo de memoria (memoryTypeIndex +24), para saber luego si un mapeo es coherente */
        mutexLock(&g_nc_mtx);
        if (g_nmt >= NMT) { memmove(g_mt, g_mt + NMT / 2, sizeof(MemType) * (NMT / 2)); g_nmt = NMT / 2; }
        g_mt[g_nmt].h = *out; g_mt[g_nmt].type = *(const uint32_t *)((const char *)info + 24);
        g_mt[g_nmt].size = *(const uint64_t *)((const char *)info + 16); g_nmt++;
        mutexUnlock(&g_nc_mtx);
    }
    return r;
}
/* 0.26: altas y bajas de command buffers, para que la tabla no se llene de command buffers muertos */
static int32_t my_vkAllocateCommandBuffers(void *dev, const void *info, void **out) {
    int32_t (*f)(void *, const void *, void **) = (void *)real_c("vkAllocateCommandBuffers");
    int32_t r = f(dev, info, out);
    if (r == 0) {
        /* VkCommandBufferAllocateInfo: commandPool +16, level +24 (1 = secundario), commandBufferCount +28 */
        const char *ai = info; uint64_t pool = *(const uint64_t *)(ai + 16);
        uint32_t lvl = *(const uint32_t *)(ai + 24), n = *(const uint32_t *)(ai + 28);
        mutexLock(&g_late_mtx);
        for (uint32_t k = 0; k < n; k++) {
            int i = cb_find(out[k], 1);
            if (i >= 0) { g_cb[i].gen++; g_cb[i].st = 0; g_cb[i].pool = pool; g_cb[i].secondary = lvl == 1; }
        }
        mutexUnlock(&g_late_mtx);
    }
    return r;
}
static void my_vkFreeCommandBuffers(void *dev, uint64_t pool, uint32_t n, void *const *cbs) {
    void (*f)(void *, uint64_t, uint32_t, void *const *) = (void *)real_c("vkFreeCommandBuffers");
    mutexLock(&g_late_mtx);
    for (uint32_t k = 0; k < n && cbs; k++) {
        int i = cbs[k] ? cb_find(cbs[k], 0) : -1;
        if (i >= 0) { g_cb[i].gen++; g_cb[i].st = 0; g_cb[i].h = NULL; }
    }
    mutexUnlock(&g_late_mtx);
    f(dev, pool, n, cbs);
}
static int32_t my_vkResetCommandPool(void *dev, uint64_t pool, uint32_t flags) {
    int32_t (*f)(void *, uint64_t, uint32_t) = (void *)real_c("vkResetCommandPool");
    mutexLock(&g_late_mtx);
    for (int i = 0; i < g_ncb; i++) if (g_cb[i].h && g_cb[i].pool == pool) { g_cb[i].gen++; g_cb[i].st = 0; }
    mutexUnlock(&g_late_mtx);
    return f(dev, pool, flags);
}
static void my_vkDestroyCommandPool(void *dev, uint64_t pool, const void *alloc) {
    void (*f)(void *, uint64_t, const void *) = (void *)real_c("vkDestroyCommandPool");
    mutexLock(&g_late_mtx);
    for (int i = 0; i < g_ncb; i++) if (g_cb[i].h && g_cb[i].pool == pool) { g_cb[i].gen++; g_cb[i].st = 0; g_cb[i].h = NULL; }
    mutexUnlock(&g_late_mtx);
    f(dev, pool, alloc);
}
/* tras un vkQueueSubmit del juego (con g_gpu_lock): fence propia detras, y sus command buffers pasan a "en vuelo" */
static void cb_after_submit(void *q, uint32_t cnt, const void *sub) {
    if (!g_device) return;
    int32_t (*cf)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateFence");
    int32_t (*qs)(void *, uint32_t, const void *, uint64_t) = (void *)real_c("vkQueueSubmit");
    mutexLock(&g_late_mtx);
    if (g_nf >= MAXF) late_flush_locked(0);
    int id = -1;
    if (g_nf < MAXF) {
        struct { int32_t sType; const void *pNext; uint32_t flags; } fci = { 8 /* VK_STRUCTURE_TYPE_FENCE_CREATE_INFO */, NULL, 0 };
        uint64_t fe = 0;
        if (cf(g_device, &fci, NULL, &fe) == 0 && qs(q, 0, NULL, fe) == 0) { id = ++g_fence_id; g_fences[g_nf++] = (MyFence){ fe, id }; }
    }
    /* VkSubmitInfo (72 bytes): commandBufferCount en +40, pCommandBuffers en +48 */
    for (uint32_t s2 = 0; s2 < cnt; s2++) {
        const char *si = (const char *)sub + 72 * s2;
        uint32_t n = *(const uint32_t *)(si + 40);
        void *const *cbs = *(void *const *const *)(si + 48);
        for (uint32_t k = 0; k < n && cbs; k++) {
            int i = cb_find(cbs[k], 1);
            if (i >= 0) {
                if (g_cb[i].st == 3 || g_cb[i].st == 4) {   /* enviado otra vez sin volver a grabarlo */
                    if (!g_cb[i].multi) { static int nm; if (nm++ < 5) plog("vk: el juego reenvia un command buffer sin volver a grabarlo (%p)", cbs[k]); }
                    g_cb[i].multi = 1;
                }
                g_cb[i].st = id >= 0 ? 3 : 2; g_cb[i].fence = id;
            }
        }
    }
    mutexUnlock(&g_late_mtx);
}


/* ---------- 0.31: a donde se va el tiempo del cuadro (el menu iba a ~11 cuadros/s con la GPU casi parada) ----------
   tiempo dentro de acquire / submit / esperar fences / present, y cuantos dibujos de cada tipo manda el juego.
   El fondo del menu es la ciudad en 3D (no hay videos en el apk) y sale negra: si casi todo es DrawIndexedIndirect
   (dibujos que decide la GPU con un compute) y eso falla, se veria justo asi: solo particulas y 2D. */
static volatile u64 g_t_acq, g_t_sub, g_t_wf, g_t_pre;
static volatile unsigned g_n_draw, g_n_drawi, g_n_ind, g_n_indcnt, g_n_disp, g_n_dispind, g_n_c2b;
static inline u64 tnow(void) { return armTicksToNs(armGetSystemTick()); }
static int32_t my_vkQueueSubmit(void *q, uint32_t cnt, const void *sub, uint64_t fence) {
    u64 t = tnow(); int32_t r = my_vkQueueSubmit_in(q, cnt, sub, fence); __atomic_add_fetch(&g_t_sub, tnow() - t, __ATOMIC_RELAXED); return r;
}
static int32_t my_vkAcquireNextImageKHR(void *d, uint64_t sc, uint64_t to, uint64_t sem, uint64_t fe, uint32_t *idx) {
    int32_t (*f)(void *, uint64_t, uint64_t, uint64_t, uint64_t, uint32_t *) = (void *)real_c("vkAcquireNextImageKHR");
    u64 t = tnow(); int32_t r = f(d, sc, to, sem, fe, idx); __atomic_add_fetch(&g_t_acq, tnow() - t, __ATOMIC_RELAXED);
    if (r != 0) { static int n; if (n++ < 5) plog("vk: vkAcquireNextImageKHR -> %d", r); }
    return r;
}
static int32_t my_vkWaitForFences(void *d, uint32_t n, const uint64_t *fs, uint32_t all, uint64_t to) {
    int32_t (*f)(void *, uint32_t, const uint64_t *, uint32_t, uint64_t) = (void *)real_c("vkWaitForFences");
    u64 t = tnow(); int32_t r = f(d, n, fs, all, to); __atomic_add_fetch(&g_t_wf, tnow() - t, __ATOMIC_RELAXED);
    if (r == 0) nc_sync();
    return r;
}
static inline void bb_draw(void *c);
#define CNT_WRAP(name, ctr, sig, args) \
    static void my_##name sig { void (*f) sig = (void *)real(g_instance, #name); __atomic_add_fetch(&ctr, 1, __ATOMIC_RELAXED); bb_draw(c); f args; }
CNT_WRAP(vkCmdDraw, g_n_draw, (void *c, uint32_t a, uint32_t b, uint32_t d, uint32_t e), (c, a, b, d, e))
CNT_WRAP(vkCmdDrawIndexed, g_n_drawi, (void *c, uint32_t a, uint32_t b, uint32_t d, int32_t e, uint32_t g), (c, a, b, d, e, g))
CNT_WRAP(vkCmdDrawIndexedIndirect, g_n_ind, (void *c, uint64_t b, uint64_t o, uint32_t n, uint32_t st), (c, b, o, n, st))
CNT_WRAP(vkCmdDrawIndexedIndirectCount, g_n_indcnt, (void *c, uint64_t b, uint64_t o, uint64_t cb, uint64_t co, uint32_t n, uint32_t st), (c, b, o, cb, co, n, st))
CNT_WRAP(vkCmdDispatch, g_n_disp, (void *c, uint32_t x, uint32_t y, uint32_t z), (c, x, y, z))
CNT_WRAP(vkCmdDispatchIndirect, g_n_dispind, (void *c, uint64_t b, uint64_t o), (c, b, o))
static void my_vkCmdCopyImageToBuffer(void *c, uint64_t i, uint32_t l, uint64_t b, uint32_t n, const void *r) {
    void (*f)(void *, uint64_t, uint32_t, uint64_t, uint32_t, const void *) = (void *)real_c("vkCmdCopyImageToBuffer");
    __atomic_add_fetch(&g_n_c2b, 1, __ATOMIC_RELAXED); c2b_note(i, b, n, r); f(c, i, l, b, n, r);
    /* 0.40: el juego no pone barrera "la copia termino -> el CPU lee" (en Android no hace falta). En NVK esa barrera
       es la que espera a la GPU antes de dar por buena la memoria (nvk_cmd_buffer.c: HOST_READ -> WFI). */
    void (*pb)(void *, uint32_t, uint32_t, uint32_t, uint32_t, const void *, uint32_t, const void *, uint32_t, const void *) =
        (void *)real_c("vkCmdPipelineBarrier");
    struct { int32_t sType; const void *pNext; uint32_t sa, da; } mb = { 46, NULL, 0x1000 /* TRANSFER_WRITE */, 0x2000 /* HOST_READ */ };
    pb(c, 0x1000 /* TRANSFER */, 0x4000 /* HOST */, 0, 1, &mb, 0, NULL, 0, NULL);
}
void vk_frame_report(void) {
    static unsigned lf; static u64 la, ls, lw, lp; static unsigned l1, l2, l3, l4, l5, l6, l7;
    unsigned fr = g_stat_frames - lf; if (!fr) fr = 1;
    plog("tiempo por cuadro (ms): acquire %.1f, submit %.1f, esperar fences %.1f, present %.1f | por cuadro: draw %u, drawIndexed %u, indirect %u, indirectCount %u, dispatch %u, dispatchIndirect %u, copia imagen->buffer %u",
         (g_t_acq - la) / 1e6 / fr, (g_t_sub - ls) / 1e6 / fr, (g_t_wf - lw) / 1e6 / fr, (g_t_pre - lp) / 1e6 / fr,
         (g_n_draw - l1) / fr, (g_n_drawi - l2) / fr, (g_n_ind - l3) / fr, (g_n_indcnt - l4) / fr, (g_n_disp - l5) / fr, (g_n_dispind - l6) / fr, (g_n_c2b - l7) / fr);
    c2b_report();
    { void vk_frames_report(void); vk_frames_report(); }
    { static u64 lb; static unsigned lsn; if (g_nc_syncs != lsn) plog("cache a mano: %u sincronizaciones, %llu KB por cuadro, %d mapeos", g_nc_syncs - lsn, (unsigned long long)((g_nc_bytes_synced - lb) / fr >> 10), g_nnc); lb = g_nc_bytes_synced; lsn = g_nc_syncs; }
    lf = g_stat_frames; la = g_t_acq; ls = g_t_sub; lw = g_t_wf; lp = g_t_pre;
    l1 = g_n_draw; l2 = g_n_drawi; l3 = g_n_ind; l4 = g_n_indcnt; l5 = g_n_disp; l6 = g_n_dispind; l7 = g_n_c2b;
}

static int32_t my_vkDeviceWaitIdle(void *dev) {
    int32_t (*f)(void *) = (void *)real_c("vkDeviceWaitIdle");
    rmutexLock(&g_gpu_lock); int32_t r = f(dev); rmutexUnlock(&g_gpu_lock);
    nc_sync();
    late_flush(1);   /* la GPU ya termino todo */
    return r;
}

static int32_t my_vkQueuePresentKHR(void *q, const void *info) {
    int32_t (*f)(void *, const void *) = (void *)real_c("vkQueuePresentKHR");
    capture_on_present(q, info);
    uint8_t ptmp[64]; info = keep_on_present(q, info, ptmp);
    u64 t0 = tnow();
    rmutexLock(&g_gpu_lock);
    int32_t r = f(q, info);
    rmutexUnlock(&g_gpu_lock);
    __atomic_add_fetch(&g_t_pre, tnow() - t0, __ATOMIC_RELAXED);
    g_stat_frames++;
    late_flush(0);
    if (r != 0) { static int n; if (n++ < 5) plog("vk: vkQueuePresentKHR -> %d", r); }
    return r;
}




/* ---------- 0.35: captura de imagenes a la SD ----------
   El menu dibuja (~90 dibujos por cuadro) pero se ve negro. Para saber en que paso se pierde la imagen se guardan
   fotos .bmp en sdmc:/switch/payback3/: la imagen que va a la pantalla (en la carga y en el menu) y la imagen interna
   del juego que se copia a la pantalla con vkCmdBlitImage. Tambien se anota la lista de pases de un cuadro. */
typedef struct { uint64_t h; int32_t fmt[8]; int32_t fin[8]; uint32_t natt, nsub; } RpRec;
#define NRP 512
static RpRec g_rp[NRP]; static unsigned g_nrp;
static void rp_note(uint64_t h, uint32_t natt, uint32_t nsub, const uint8_t *atts) {
    unsigned k = __atomic_fetch_add(&g_nrp, 1, __ATOMIC_RELAXED) % NRP;
    g_rp[k].h = h; g_rp[k].natt = natt; g_rp[k].nsub = nsub;
    for (uint32_t a = 0; a < 8; a++) { g_rp[k].fmt[a] = a < natt ? *(const int32_t *)(atts + a * 36 + 4) : 0; g_rp[k].fin[a] = a < natt ? *(const int32_t *)(atts + a * 36 + 32) : 0; }
}
static const RpRec *rp_find(uint64_t h) { for (unsigned i = 0; i < NRP; i++) if (g_rp[i].h == h) return &g_rp[i]; return NULL; }
typedef struct { uint64_t h; uint32_t w, hh; uint64_t att[8]; uint32_t natt; int sw; } FbRec;
static int swap_index(uint64_t img);
#define NFB 1024
static FbRec g_fb[NFB]; static unsigned g_nfb;
static int32_t my_vkCreateFramebuffer(void *dev, const uint8_t *ci, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateFramebuffer");
    int32_t r = f(dev, ci, alloc, out);
    if (r == 0 && out) { unsigned k = __atomic_fetch_add(&g_nfb, 1, __ATOMIC_RELAXED) % NFB; g_fb[k].h = *out; g_fb[k].w = *(const uint32_t *)(ci + 48); g_fb[k].hh = *(const uint32_t *)(ci + 52);
        uint32_t na = *(const uint32_t *)(ci + 32); const uint64_t *av = *(const uint64_t *const *)(ci + 40); g_fb[k].natt = na;
        for (uint32_t a = 0; a < 8; a++) g_fb[k].att[a] = (a < na && av) ? av[a] : 0;
        g_fb[k].sw = -1; for (uint32_t a = 0; a < na && a < 8; a++) { int si = swap_index(view_img(g_fb[k].att[a])); if (si >= 0) g_fb[k].sw = si; } }
    return r;
}
static volatile int g_pass_log;           /* >0: anotar los pases de este cuadro */
static int g_pass_n; static unsigned g_pass_d0;
static void cap_pass_after(void *c);
static int swap_index(uint64_t img);
static void pc_after_submit(uint32_t cnt, const uint8_t *sub);
static const FbRec *fb_find(uint64_t h) { for (unsigned i = 0; i < NFB; i++) if (g_fb[i].h == h) return &g_fb[i]; return NULL; }
static uint64_t g_cur_rp, g_cur_fb;
/* 0.37: por cada pase que dibuja en una imagen de pantalla se cuentan los dibujos de SU command buffer */
typedef struct { void *c; int idx; unsigned d; } BBPass;
#define NBB 6
static BBPass g_bbp[NBB]; static Mutex g_bb_mtx;
static volatile int g_img_draws[16] = { -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 };
static volatile unsigned g_pass_total;
static inline void bb_draw(void *c) {
    for (int i = 0; i < NBB; i++) if (g_bbp[i].c == c) { __atomic_add_fetch(&g_bbp[i].d, 1, __ATOMIC_RELAXED); return; }
}
static void bb_begin(void *c, uint64_t fbh) {
    __atomic_add_fetch(&g_pass_total, 1, __ATOMIC_RELAXED);
    const FbRec *fb = NULL; for (unsigned i = 0; i < NFB; i++) if (g_fb[i].h == fbh) { fb = &g_fb[i]; break; }
    if (!fb || fb->sw < 0) return;
    mutexLock(&g_bb_mtx);
    for (int i = 0; i < NBB; i++) if (!g_bbp[i].c || g_bbp[i].c == c) { g_bbp[i].idx = fb->sw; g_bbp[i].d = 0; g_bbp[i].c = c; break; }
    mutexUnlock(&g_bb_mtx);
}
static void bb_end(void *c) {
    for (int i = 0; i < NBB; i++) if (g_bbp[i].c == c) {
        mutexLock(&g_bb_mtx);
        if (g_bbp[i].c == c) { if (g_bbp[i].idx >= 0 && g_bbp[i].idx < 16) g_img_draws[g_bbp[i].idx] = (int)g_bbp[i].d; g_bbp[i].c = NULL; }
        mutexUnlock(&g_bb_mtx);
        return;
    }
}
static void my_vkCmdBeginRenderPass(void *c, const uint8_t *bi, int32_t contents) {
    void (*f)(void *, const void *, int32_t) = (void *)real_c("vkCmdBeginRenderPass");
    bb_begin(c, *(const uint64_t *)(bi + 24));
    if (g_pass_log && g_pass_n < 250) {
        g_cur_rp = *(const uint64_t *)(bi + 16); g_cur_fb = *(const uint64_t *)(bi + 24);
        const RpRec *rp = rp_find(g_cur_rp); const FbRec *fb = fb_find(g_cur_fb);
        int sw = 0; if (fb) for (uint32_t a = 0; a < fb->natt && a < 8; a++) if (swap_index(view_img(fb->att[a])) >= 0) sw = 1;
        uint32_t w = *(const uint32_t *)(bi + 40), h = *(const uint32_t *)(bi + 44), ncl = *(const uint32_t *)(bi + 48);
        const float *cl = *(const float *const *)(bi + 56);
        char b[300]; int o = snprintf(b, sizeof b, "  pase %d: area %ux%u (framebuffer %ux%u)%s, adjuntos [", g_pass_n, w, h, fb ? fb->w : 0, fb ? fb->hh : 0, sw ? " A LA PANTALLA" : "");
        if (rp) for (uint32_t a = 0; a < rp->natt && a < 8; a++) o += snprintf(b + o, sizeof b - o, "%s%d", a ? " " : "", rp->fmt[a]);
        o += snprintf(b + o, sizeof b - o, "] subpases %u", rp ? rp->nsub : 0);
        if (ncl && cl) o += snprintf(b + o, sizeof b - o, ", limpia a %g %g %g %g", cl[0], cl[1], cl[2], cl[3]);
        plog("%s", b);
        g_pass_d0 = g_n_draw + g_n_drawi + g_n_ind;
    }
    f(c, bi, contents);
}
static void my_vkCmdEndRenderPass(void *c) {
    void (*f)(void *) = (void *)real_c("vkCmdEndRenderPass");
    f(c);
    bb_end(c);
    if (g_pass_log && g_pass_n < 250) { plog("    -> %u dibujos", g_n_draw + g_n_drawi + g_n_ind - g_pass_d0); cap_pass_after(c); g_pass_n++; }
}
static void my_vkCmdSetViewport(void *c, uint32_t first, uint32_t n, const float *vp) {
    void (*f)(void *, uint32_t, uint32_t, const float *) = (void *)real_c("vkCmdSetViewport");
    if (g_pass_log && g_pass_n < 250 && vp) { static int lastn = -1; if (lastn != g_pass_n) { lastn = g_pass_n; plog("    viewport %g,%g %gx%g prof %g-%g", vp[0], vp[1], vp[2], vp[3], vp[4], vp[5]); } }
    f(c, first, n, vp);
}

/* buffer propio (memoria visible y coherente) donde la GPU copia las imagenes */
int g_capturas;   /* opciones.txt CAPTURAS=si: fotos de la pantalla a la SD; la primera aparta 56 MB que ya no se devuelven */
#define CAP_SZ (56u << 20)
static uint64_t g_cap_buf, g_cap_mem; static uint8_t *g_cap_ptr; static int g_cap_fail;
static int cap_init(void) {
    if (g_cap_ptr) return 1;
    if (g_cap_fail || !g_device) return 0;
    g_cap_fail = 1;
    memtypes_load();
    struct { int32_t sType; const void *pNext; uint32_t flags; uint64_t size; uint32_t usage; int32_t sharing; uint32_t nq; const uint32_t *q; } bci =
        { 12, NULL, 0, CAP_SZ, 0x2 /* TRANSFER_DST */, 0, 0, NULL };
    int32_t (*cb)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateBuffer");
    void (*gr)(void *, uint64_t, uint64_t *) = (void *)real_c("vkGetBufferMemoryRequirements");
    int32_t (*am)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkAllocateMemory");
    int32_t (*bm)(void *, uint64_t, uint64_t, uint64_t) = (void *)real_c("vkBindBufferMemory");
    int32_t (*mm)(void *, uint64_t, uint64_t, uint64_t, uint32_t, void **) = (void *)real_c("vkMapMemory");
    if (cb(g_device, &bci, NULL, &g_cap_buf) != 0) { plog("captura: no se pudo crear el buffer"); return 0; }
    uint64_t req[3]; gr(g_device, g_cap_buf, req);      /* size, alignment, memoryTypeBits (u32) */
    uint32_t bits = (uint32_t)req[2], type = 99;
    for (uint32_t i = 0; i < 32; i++) if ((bits >> i & 1) && (g_memtype_flags[i] & 6) == 6) { type = i; break; }
    if (type == 99) { plog("captura: no hay memoria visible y coherente"); return 0; }
    struct { int32_t sType; const void *pNext; uint64_t size; uint32_t type; } ai = { 5, NULL, req[0], type };
    if (am(g_device, &ai, NULL, &g_cap_mem) != 0 || bm(g_device, g_cap_buf, g_cap_mem, 0) != 0) { plog("captura: sin memoria"); return 0; }
    void *p = NULL;
    if (mm(g_device, g_cap_mem, 0, ~0ull, 0, &p) != 0 || !p) { plog("captura: no se pudo mapear"); return 0; }
    g_cap_ptr = p; g_cap_fail = 0;
    return 1;
}
static int fmt_bpp(int f) {
    switch (f) { case 37: case 38: case 41: case 43: case 44: case 50: case 64: case 122: case 100: case 83: return 4;
                 case 97: return 8; case 76: return 2; default: return 0; }
}
static float uf11(uint32_t v, int mb) {     /* float sin signo de 11 o 10 bits (B10G11R11) */
    uint32_t m = v & ((1u << mb) - 1), e = v >> mb;
    if (e == 0) return m / (float)(1u << mb) / 16384.0f;
    if (e == 31) return 65504.0f;
    return (1.0f + m / (float)(1u << mb)) * (float)(1u << e) / 32768.0f;
}
static void px_rgb(int f, const uint8_t *p, float *rgb) {
    uint32_t v; memcpy(&v, p, 4);
    switch (f) {
    case 37: case 43: case 41: rgb[0] = p[0] / 255.f; rgb[1] = p[1] / 255.f; rgb[2] = p[2] / 255.f; break;
    case 44: case 50: rgb[0] = p[2] / 255.f; rgb[1] = p[1] / 255.f; rgb[2] = p[0] / 255.f; break;
    case 38: rgb[0] = (int8_t)p[0] / 127.f; rgb[1] = (int8_t)p[1] / 127.f; rgb[2] = (int8_t)p[2] / 127.f; break;
    case 64: rgb[0] = (v & 1023) / 1023.f; rgb[1] = (v >> 10 & 1023) / 1023.f; rgb[2] = (v >> 20 & 1023) / 1023.f; break;
    case 122: rgb[0] = uf11(v & 2047, 6); rgb[1] = uf11(v >> 11 & 2047, 6); rgb[2] = uf11(v >> 22, 5); break;
    case 97: { uint16_t h[3]; memcpy(h, p, 6); rgb[0] = h2f(h[0]); rgb[1] = h2f(h[1]); rgb[2] = h2f(h[2]); } break;
    case 83: { uint16_t h[2]; memcpy(h, p, 4); rgb[0] = h2f(h[0]); rgb[1] = h2f(h[1]); rgb[2] = 0; } break;
    case 100: { float x; memcpy(&x, p, 4); rgb[0] = rgb[1] = rgb[2] = x; } break;
    case 76: { uint16_t h; memcpy(&h, p, 2); rgb[0] = rgb[1] = rgb[2] = h2f(h); } break;
    default: rgb[0] = rgb[1] = rgb[2] = 0;
    }
}
/* guarda la imagen como .bmp (los valores mayores que 1 se recortan) y anota promedio, maximo y pixeles no negros */
static void cap_save(const char *name, const uint8_t *src, int fmt, uint32_t w, uint32_t h) {
    int bpp = fmt_bpp(fmt); if (!bpp || !w || !h) return;
    char path[128]; snprintf(path, sizeof path, "sdmc:/switch/theforest-native/%s.bmp", name);
    uint32_t row = (w * 3 + 3) & ~3u, img = row * h;
    uint8_t *out = calloc(1, img + 54); if (!out) return;
    double sum[3] = { 0, 0, 0 }; float mx = 0; uint32_t nz = 0, nnan = 0;
    for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) {
        float c[3]; px_rgb(fmt, src + ((size_t)y * w + x) * bpp, c);
        int any = 0;
        for (int k = 0; k < 3; k++) {
            float v = c[k];
            if (v != v) { nnan++; v = 0; }
            sum[k] += v; if (v > mx) mx = v; if (v > 0.004f) any = 1;
            float t = v < 0 ? 0 : v > 1 ? 1 : v;
            out[54 + (size_t)(h - 1 - y) * row + x * 3 + (2 - k)] = (uint8_t)(t * 255.f + 0.5f);
        }
        nz += any;
    }
    uint32_t fsz = img + 54;
    uint8_t *hd = out; hd[0] = 'B'; hd[1] = 'M'; memcpy(hd + 2, &fsz, 4); uint32_t v = 54; memcpy(hd + 10, &v, 4);
    v = 40; memcpy(hd + 14, &v, 4); memcpy(hd + 18, &w, 4); memcpy(hd + 22, &h, 4); hd[26] = 1; hd[28] = 24; memcpy(hd + 34, &img, 4);
    FILE *fp = fopen(path, "wb"); int ok = 0;
    if (fp) { ok = fwrite(out, 1, fsz, fp) == fsz; fclose(fp); }
    free(out);
    double n = (double)w * h;
    plog("captura %s: formato %d %ux%u | promedio R %.3f G %.3f B %.3f | maximo %.3f | pixeles no negros %u de %u (%.1f%%)%s | %s",
         name, fmt, w, h, sum[0] / n, sum[1] / n, sum[2] / n, mx, nz, w * h, 100.0 * nz / n, nnan ? " | HAY NaN" : "",
         ok ? path : "no se pudo guardar el .bmp");
}
typedef struct { int32_t sType; const void *pNext; uint32_t srcAcc, dstAcc; int32_t oldL, newL; uint32_t sq, dq; uint64_t img;
                 uint32_t aspect, mip0, nmip, layer0, nlayer; uint32_t pad; } ImgBar;
typedef struct { uint64_t off; uint32_t rowlen, imgh; uint32_t aspect, mip, layer0, nlayer; int32_t x, y, z; uint32_t w, h, d; } BufImgCopy;
static void cmd_copy_img(void *c, uint64_t img, int32_t layout, uint32_t w, uint32_t h, uint64_t off) {
    void (*cp)(void *, uint64_t, int32_t, uint64_t, uint32_t, const void *) = (void *)real_c("vkCmdCopyImageToBuffer");
    BufImgCopy r = { off, 0, 0, 1, 0, 0, 1, 0, 0, 0, w, h, 1 };
    cp(c, img, layout, g_cap_buf, 1, &r);
}
static void cmd_bar(void *c, uint64_t img, int32_t ol, int32_t nl, uint32_t sa, uint32_t da) {
    void (*pb)(void *, uint32_t, uint32_t, uint32_t, uint32_t, const void *, uint32_t, const void *, uint32_t, const void *) =
        (void *)real_c("vkCmdPipelineBarrier");
    ImgBar b = { 45, NULL, sa, da, ol, nl, ~0u, ~0u, img, 1, 0, 1, 0, 1, 0 };
    pb(c, 0x10000 /* ALL_COMMANDS */, 0x10000, 0, 0, NULL, 0, NULL, 1, &b);
}
static int swap_index(uint64_t img) { for (uint32_t i = 0; i < g_nswap; i++) if (g_swap_imgs[i] == img) return (int)i; return -1; }

/* captura de la imagen interna (origen del blit a la pantalla): se graba en el command buffer del juego */
static volatile int g_bcap_state;   /* 0 nada, 1 grabado en g_bcap_cmd, 2 enviado */
static void *g_bcap_cmd; static int g_bcap_fmt; static uint32_t g_bcap_w, g_bcap_h; static char g_bcap_name[48];
static unsigned g_nblit, g_nblit_swap;
static int g_bcap_want = 150;       /* numero de blit a la pantalla que se captura */
static void my_vkCmdBlitImage(void *c, uint64_t src, int32_t sl, uint64_t dst, int32_t dl, uint32_t n, const uint8_t *reg, int32_t filter) {
    void (*f)(void *, uint64_t, int32_t, uint64_t, int32_t, uint32_t, const void *, int32_t) = (void *)real_c("vkCmdBlitImage");
    f(c, src, sl, dst, dl, n, reg, filter);
    unsigned k = ++g_nblit;
    const ImgRec *si = img_find(src), *di = img_find(dst);
    int sw = swap_index(dst);
    if (k <= 6 && reg) {
        const int32_t *so = (const int32_t *)(reg + 16), *dof = (const int32_t *)(reg + 56);
        plog("vk: blit %u: de imagen formato %d %ux%u (layout %d) [%d,%d]-[%d,%d] a %s formato %d [%d,%d]-[%d,%d], filtro %d, %u regiones",
             k, si ? si->fmt : -1, si ? si->w : 0, si ? si->hh : 0, sl, so[0], so[1], so[3], so[4],
             sw >= 0 ? "PANTALLA" : "imagen", sw >= 0 ? (g_swap_unorm ? g_swap_unorm : g_swap_fmt) : (di ? di->fmt : -1), dof[0], dof[1], dof[3], dof[4], filter, n);
    }
    if (sw < 0) return;
    unsigned ks = ++g_nblit_swap;
    
    if (ks != (unsigned)g_bcap_want) return;
    if (!si || g_bcap_state != 0 || !cap_init()) return;
    int bpp = fmt_bpp(si->fmt);
    if (!bpp || (uint64_t)si->w * si->hh * bpp > CAP_SZ / 2) { plog("captura: formato %d %ux%u no soportado", si->fmt, si->w, si->hh); return; }
    cmd_copy_img(c, src, sl, si->w, si->hh, CAP_SZ / 2);
    g_bcap_cmd = c; g_bcap_fmt = si->fmt; g_bcap_w = si->w; g_bcap_h = si->hh;
    snprintf(g_bcap_name, sizeof g_bcap_name, "captura_menu%d_interna", g_bcap_want < 500 ? 1 : 2);
    g_bcap_state = 1;
}
static void bcap_after_submit(uint32_t cnt, const uint8_t *sub) {
    pc_after_submit(cnt, sub);
    if (g_bcap_state != 1) return;
    for (uint32_t i = 0; i < cnt; i++) {
        const uint8_t *s = sub + i * 72; uint32_t nc = *(const uint32_t *)(s + 40); void *const *cbs = *(void *const *const *)(s + 48);
        for (uint32_t j = 0; j < nc; j++) if (cbs[j] == g_bcap_cmd) g_bcap_state = 2;
    }
}

/* captura de lo que va a la pantalla: antes de presentar se copia la imagen con un command buffer propio */
static uint64_t g_cap_pool; static void *g_cap_cb;
static int g_pcap_done;
static void present_capture(void *q, const uint8_t *info, const char *name) {
    if (!cap_init()) return;
    uint32_t idx = **(const uint32_t *const *)(info + 48);
    if (idx >= g_nswap) return;
    uint64_t img = g_swap_imgs[idx];
    if (!g_cap_cb) {
        struct { int32_t sType; const void *pNext; uint32_t flags, qf; } pci = { 39, NULL, 0x2 /* RESET */, 0 };
        int32_t (*cp)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateCommandPool");
        int32_t (*ac)(void *, const void *, void **) = (void *)real_c("vkAllocateCommandBuffers");
        if (cp(g_device, &pci, NULL, &g_cap_pool) != 0) { plog("captura: sin command pool"); return; }
        struct { int32_t sType; const void *pNext; uint64_t pool; int32_t level; uint32_t n; } aci = { 40, NULL, g_cap_pool, 0, 1 };
        if (ac(g_device, &aci, &g_cap_cb) != 0) { plog("captura: sin command buffer"); g_cap_cb = NULL; return; }
    }
    int32_t (*bg)(void *, const void *) = (void *)real_c("vkBeginCommandBuffer");
    int32_t (*en)(void *) = (void *)real_c("vkEndCommandBuffer");
    int32_t (*qs)(void *, uint32_t, const void *, uint64_t) = (void *)real_c("vkQueueSubmit");
    int32_t (*wi)(void *) = (void *)real_c("vkQueueWaitIdle");
    struct { int32_t sType; const void *pNext; uint32_t flags; const void *inh; } bi = { 42, NULL, 1, NULL };
    rmutexLock(&g_gpu_lock);
    wi(q);                          /* lo del juego (incluida la imagen interna) ya termino */
    if (g_bcap_state == 2) { cap_save(g_bcap_name, g_cap_ptr + CAP_SZ / 2, g_bcap_fmt, g_bcap_w, g_bcap_h); g_bcap_state = 3; }
    if (name && bg(g_cap_cb, &bi) == 0) {
        cmd_bar(g_cap_cb, img, 1000001002 /* PRESENT_SRC */, 6 /* TRANSFER_SRC */, 0, 0x800);
        cmd_copy_img(g_cap_cb, img, 6, g_swap_w, g_swap_h, 0);
        cmd_bar(g_cap_cb, img, 6, 1000001002, 0x800, 0);
        if (en(g_cap_cb) == 0) {
            struct { int32_t sType; const void *pNext; uint32_t nw; const void *w; const void *m; uint32_t nc; void *const *cb; uint32_t ns; const void *s; } si =
                { 4, NULL, 0, NULL, NULL, 1, &g_cap_cb, 0, NULL };
            if (qs(q, 1, &si, 0) == 0 && wi(q) == 0) {
                rmutexUnlock(&g_gpu_lock);
                cap_save(name, g_cap_ptr, g_swap_unorm ? g_swap_unorm : g_swap_fmt, g_swap_w, g_swap_h);
                return;
            }
        }
        plog("captura: no se pudo copiar la imagen de pantalla");
    }
    rmutexUnlock(&g_gpu_lock);
}

/* 0.36: en un cuadro del menu, despues de cada pase se copia su primer adjunto de color, para ver donde se pierde */
typedef struct { int fmt; uint32_t w, h; uint64_t off; int pass; int sw; } PassCap;
/* 0.38: anillo con los ultimos NSLOT pases (asi quedan los del final del cuadro, los que arman la imagen) */
#define NSLOT 28
#define SLOT 0x1A0000ull
static PassCap g_pcs[NSLOT]; static int g_npc; static uint64_t g_pc_off;
static void *g_pc_cmds[64]; static int g_npc_cmds, g_pc_sub[64];
static void cap_pass_after(void *c) {
    if (!cap_init()) return;
    const RpRec *rp = rp_find(g_cur_rp); const FbRec *fb = fb_find(g_cur_fb);
    if (!rp || !fb) return;
    for (uint32_t a = 0; a < rp->natt && a < fb->natt && a < 8; a++) {
        int fmt = rp->fmt[a]; if (!fmt_bpp(fmt)) continue;
        uint64_t img = view_img(fb->att[a]); if (!img) continue;
        if (swap_index(img) >= 0) return;                 /* la pantalla ya se sabe que sale negra */
        const ImgRec *im = img_find(img);
        uint32_t w = im ? im->w : 0, h = im ? im->hh : 0;
        int realfmt = im ? im->fmt : fmt;
        uint64_t sz = (uint64_t)w * h * fmt_bpp(realfmt);
        if (!w || !sz || sz > SLOT) return;
        uint64_t off = (uint64_t)(g_npc % NSLOT) * SLOT;
        int32_t fl = rp->fin[a];
        cmd_bar(c, img, fl, 6, 0x100 | 0x400 | 0x1000 | 0x40, 0x800);
        cmd_copy_img(c, img, 6, w, h, off);
        cmd_bar(c, img, 6, fl, 0x800, 0x20 | 0x80 | 0x100 | 0x800 | 0x1000 | 0x10);
        g_pcs[g_npc % NSLOT] = (PassCap){ realfmt, w, h, off, g_pass_n, 0 };
        g_npc++;
        int k; for (k = 0; k < g_npc_cmds; k++) if (g_pc_cmds[k] == c) break;
        if (k == g_npc_cmds && k < 64) { g_pc_cmds[g_npc_cmds] = c; g_pc_sub[g_npc_cmds++] = 0; }
        return;
    }
}
static void pc_after_submit(uint32_t cnt, const uint8_t *sub) {
    for (uint32_t i = 0; i < cnt; i++) {
        const uint8_t *s = sub + i * 72; uint32_t nc = *(const uint32_t *)(s + 40); void *const *cbs = *(void *const *const *)(s + 48);
        for (uint32_t j = 0; j < nc; j++) for (int k = 0; k < g_npc_cmds; k++) if (cbs[j] == g_pc_cmds[k]) g_pc_sub[k] = 1;
    }
}
static int g_pc_state;    /* 0 espera, 1 anotando este cuadro, 2 esperando envio, 3 hecho */
static unsigned g_pc_frame;
/* 0.38: se anotan los pases de un cuadro del menu QUE SI DIBUJA (el que sigue a uno vacio) */
static void pc_on_present2(void *q, int d) {
    if (g_pc_state == 0) {
        return;   /* 0.40: las fotos de los pases ya hicieron su trabajo (la escena si se dibuja); apagadas */
        if (g_nblit < 1 || d != 0) return;
        if (!g_pc_frame) g_pc_frame = g_stat_frames + 300;
        if (g_stat_frames < g_pc_frame) return;
        g_pc_state = 1; g_pass_n = 0; g_npc = 0; g_pc_off = 0; g_npc_cmds = 0;
        plog("== pases de un cuadro del menu que si dibuja (despues del cuadro %u) ==", g_stat_frames);
        g_pass_log = 1;
        return;
    }
    if (g_pc_state == 1) { g_pass_log = 0; g_pc_state = 2; g_pc_frame = g_stat_frames; plog("  (fin del cuadro: %d pases, dibujos en la pantalla %d)", g_pass_n, d); }
    if (g_pc_state == 2) {
        int all = 1; for (int k = 0; k < g_npc_cmds; k++) if (!g_pc_sub[k]) all = 0;
        if (!all && g_stat_frames < g_pc_frame + 5) return;
        int32_t (*wi)(void *) = (void *)real_c("vkQueueWaitIdle");
        rmutexLock(&g_gpu_lock); wi(q); rmutexUnlock(&g_gpu_lock);
        if (!all) plog("captura: algunos command buffers no se enviaron a tiempo");
        int i0 = g_npc > NSLOT ? g_npc - NSLOT : 0;
        for (int i = i0; i < g_npc; i++) {
            const PassCap *pc = &g_pcs[i % NSLOT];
            char nm[48]; snprintf(nm, sizeof nm, "captura_pase%03d", pc->pass);
            cap_save(nm, g_cap_ptr + pc->off, pc->fmt, pc->w, pc->h);
        }
        g_pc_state = 3;
    }
}
/* ---------- 0.37: cuadros vacios ----------
   La 0.36 mostro que en el cuadro del menu que se anoto, el unico pase hacia la pantalla tenia 0 dibujos (solo limpia
   a negro), y en ese cuadro no hubo ningun otro pase, aunque el menu hace ~90 dibujos por cuadro en promedio. O sea: hay
   cuadros que se presentan vacios (negros). Aqui se cuenta cuantos cuadros llegan con dibujos y cuantos vacios, y a
   un cuadro vacio se le copia encima el ultimo cuadro que si tenia dibujos (la pantalla no se pone negra). */
static uint64_t g_keep_img, g_keep_mem; static int g_keep_ok, g_keep_have, g_keep_fail;
static uint64_t g_kp_pool, g_kp_sem[16], g_kp_fence[16]; static void *g_kp_cb[16];
static unsigned g_fr_full, g_fr_empty, g_fr_none, g_fr_fixed, g_seq_left = 0, g_seq_pass0;
static int keep_init(void) {
    if (g_keep_ok) return 1;
    if (g_keep_fail || !g_device || !g_nswap) return 0;
    g_keep_fail = 1;
    memtypes_load();
    int fmt = g_swap_unorm ? g_swap_unorm : g_swap_fmt;
    struct { int32_t sType; const void *pNext; uint32_t flags; int32_t type, format; uint32_t w, h, d, mips, layers, samples; int32_t tiling;
             uint32_t usage; int32_t sharing; uint32_t nq; const uint32_t *q; int32_t layout; } ici =
        { 14, NULL, 0, 1, fmt, g_swap_w, g_swap_h, 1, 1, 1, 1, 0, 0x3, 0, 0, NULL, 0 };
    int32_t (*ci)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateImage");
    void (*gr)(void *, uint64_t, uint64_t *) = (void *)real_c("vkGetImageMemoryRequirements");
    int32_t (*am)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkAllocateMemory");
    int32_t (*bm)(void *, uint64_t, uint64_t, uint64_t) = (void *)real_c("vkBindImageMemory");
    if (ci(g_device, &ici, NULL, &g_keep_img) != 0) { plog("reponer: no se pudo crear la imagen"); return 0; }
    uint64_t req[3]; gr(g_device, g_keep_img, req);
    uint32_t bits = (uint32_t)req[2], type = 99;
    for (uint32_t i = 0; i < 32; i++) if ((bits >> i & 1) && (g_memtype_flags[i] & 1)) { type = i; break; }
    if (type == 99) for (uint32_t i = 0; i < 32; i++) if (bits >> i & 1) { type = i; break; }
    struct { int32_t sType; const void *pNext; uint64_t size; uint32_t type; } ai = { 5, NULL, req[0], type };
    if (type == 99 || am(g_device, &ai, NULL, &g_keep_mem) != 0 || bm(g_device, g_keep_img, g_keep_mem, 0) != 0) { plog("reponer: sin memoria"); return 0; }
    struct { int32_t sType; const void *pNext; uint32_t flags, qf; } pci = { 39, NULL, 0x2, 0 };
    int32_t (*cp)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateCommandPool");
    int32_t (*ac)(void *, const void *, void **) = (void *)real_c("vkAllocateCommandBuffers");
    int32_t (*cs)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateSemaphore");
    int32_t (*cf)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateFence");
    if (cp(g_device, &pci, NULL, &g_kp_pool) != 0) { plog("reponer: sin command pool"); return 0; }
    struct { int32_t sType; const void *pNext; uint64_t pool; int32_t level; uint32_t n; } aci = { 40, NULL, g_kp_pool, 0, g_nswap };
    if (ac(g_device, &aci, g_kp_cb) != 0) { plog("reponer: sin command buffers"); return 0; }
    struct { int32_t sType; const void *pNext; uint32_t flags; } sci = { 9, NULL, 0 }, fci = { 8, NULL, 1 /* SIGNALED */ };
    for (uint32_t i = 0; i < g_nswap; i++)
        if (cs(g_device, &sci, NULL, &g_kp_sem[i]) != 0 || cf(g_device, &fci, NULL, &g_kp_fence[i]) != 0) { plog("reponer: sin semaforos"); return 0; }
    g_keep_ok = 1; g_keep_fail = 0;
    plog("reponer: listo (imagen %ux%u formato %d)", g_swap_w, g_swap_h, fmt);
    return 1;
}
/* graba y envia: dir 0 = pantalla -> guardada, dir 1 = guardada -> pantalla. Espera los semaforos del present y
   devuelve en *sem el semaforo propio que el present debe esperar. */
static int keep_copy(void *q, const uint8_t *info, uint32_t idx, int dir, uint64_t *sem) {
    int32_t (*wf)(void *, uint32_t, const uint64_t *, uint32_t, uint64_t) = (void *)real_c("vkWaitForFences");
    int32_t (*rf)(void *, uint32_t, const uint64_t *) = (void *)real_c("vkResetFences");
    int32_t (*bg)(void *, const void *) = (void *)real_c("vkBeginCommandBuffer");
    int32_t (*en)(void *) = (void *)real_c("vkEndCommandBuffer");
    int32_t (*qs)(void *, uint32_t, const void *, uint64_t) = (void *)real_c("vkQueueSubmit");
    void (*cpy)(void *, uint64_t, int32_t, uint64_t, int32_t, uint32_t, const void *) = (void *)real_c("vkCmdCopyImage");
    if (wf(g_device, 1, &g_kp_fence[idx], 1, 2000000000ull) != 0) return 0;
    rf(g_device, 1, &g_kp_fence[idx]);
    void *cb = g_kp_cb[idx]; uint64_t sw = g_swap_imgs[idx];
    struct { int32_t sType; const void *pNext; uint32_t flags; const void *inh; } bi = { 42, NULL, 1, NULL };
    if (bg(cb, &bi) != 0) return 0;
    struct { uint32_t asp, mip, l0, nl; int32_t ox, oy, oz; uint32_t asp2, mip2, l02, nl2; int32_t dx, dy, dz; uint32_t w, h, d; } rg =
        { 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, g_swap_w, g_swap_h, 1 };
    if (!dir) {
        cmd_bar(cb, sw, 1000001002, 6, 0, 0x800);
        cmd_bar(cb, g_keep_img, g_keep_have ? 1 : 0, 1 /* GENERAL */, 0x800, 0x1000);
        cpy(cb, sw, 6, g_keep_img, 1, 1, &rg);
        cmd_bar(cb, sw, 6, 1000001002, 0x800, 0);
    } else {
        cmd_bar(cb, sw, 1000001002, 7, 0, 0x1000);
        cmd_bar(cb, g_keep_img, 1, 1, 0x1000, 0x800);
        cpy(cb, g_keep_img, 1, sw, 7, 1, &rg);
        cmd_bar(cb, sw, 7, 1000001002, 0x1000, 0);
    }
    if (en(cb) != 0) return 0;
    uint32_t nw = *(const uint32_t *)(info + 16); const uint64_t *ws = *(const uint64_t *const *)(info + 24);
    uint32_t masks[8]; for (int i = 0; i < 8; i++) masks[i] = 0x10000;
    if (nw > 8) nw = 8;
    struct { int32_t sType; const void *pNext; uint32_t nw; const uint64_t *w; const uint32_t *m; uint32_t nc; void *const *cb; uint32_t ns; const uint64_t *s; } si =
        { 4, NULL, nw, ws, masks, 1, &cb, 1, &g_kp_sem[idx] };
    rmutexLock(&g_gpu_lock);
    int32_t r = qs(q, 1, &si, g_kp_fence[idx]);
    rmutexUnlock(&g_gpu_lock);
    if (r != 0) { static int n; if (n++ < 3) plog("reponer: vkQueueSubmit -> %d", r); return 0; }
    *sem = g_kp_sem[idx];
    return 1;
}
/* 0.40: con imagenes propias. mode 0 = propia -> pantalla (y si save, propia -> guardada); mode 1 = guardada -> pantalla */
static int own_copy(void *q, const uint8_t *info, uint32_t idx, int mode, int save, uint64_t *sem) {
    int32_t (*wf)(void *, uint32_t, const uint64_t *, uint32_t, uint64_t) = (void *)real_c("vkWaitForFences");
    int32_t (*rf)(void *, uint32_t, const uint64_t *) = (void *)real_c("vkResetFences");
    int32_t (*bg)(void *, const void *) = (void *)real_c("vkBeginCommandBuffer");
    int32_t (*en)(void *) = (void *)real_c("vkEndCommandBuffer");
    int32_t (*qs)(void *, uint32_t, const void *, uint64_t) = (void *)real_c("vkQueueSubmit");
    void (*cpy)(void *, uint64_t, int32_t, uint64_t, int32_t, uint32_t, const void *) = (void *)real_c("vkCmdCopyImage");
    if (wf(g_device, 1, &g_kp_fence[idx], 1, 2000000000ull) != 0) return 0;
    rf(g_device, 1, &g_kp_fence[idx]);
    void *cb = g_kp_cb[idx]; uint64_t own = g_swap_imgs[idx], scr = g_swap_real[idx];
    struct { int32_t sType; const void *pNext; uint32_t flags; const void *inh; } bi = { 42, NULL, 1, NULL };
    if (bg(cb, &bi) != 0) return 0;
    struct { uint32_t asp, mip, l0, nl; int32_t ox, oy, oz; uint32_t asp2, mip2, l02, nl2; int32_t dx, dy, dz; uint32_t w, h, d; } rg =
        { 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 1, 0, 0, 0, g_swap_w, g_swap_h, 1 };
    cmd_bar(cb, scr, 0 /* UNDEFINED */, 7 /* TRANSFER_DST */, 0, 0x1000);
    if (mode == 0) {
        cmd_bar(cb, own, 1000001002 /* PRESENT_SRC */, 6 /* TRANSFER_SRC */, 0x100, 0x800);
        cpy(cb, own, 6, scr, 7, 1, &rg);
        if (save) {
            cmd_bar(cb, g_keep_img, g_keep_have ? 1 : 0, 1 /* GENERAL */, 0x800, 0x1000);
            cpy(cb, own, 6, g_keep_img, 1, 1, &rg);
        }
        cmd_bar(cb, own, 6, 1000001002, 0x800, 0);
    } else {
        cmd_bar(cb, g_keep_img, 1, 1, 0x1000, 0x800);
        cpy(cb, g_keep_img, 1, scr, 7, 1, &rg);
    }
    cmd_bar(cb, scr, 7, 1000001002, 0x1000, 0);
    if (en(cb) != 0) return 0;
    uint32_t nw = *(const uint32_t *)(info + 16); const uint64_t *ws = *(const uint64_t *const *)(info + 24);
    uint32_t masks[8]; for (int i = 0; i < 8; i++) masks[i] = 0x10000;
    if (nw > 8) nw = 8;
    struct { int32_t sType; const void *pNext; uint32_t nw; const uint64_t *w; const uint32_t *m; uint32_t nc; void *const *cb; uint32_t ns; const uint64_t *s; } si =
        { 4, NULL, nw, ws, masks, 1, &cb, 1, &g_kp_sem[idx] };
    rmutexLock(&g_gpu_lock);
    int32_t r = qs(q, 1, &si, g_kp_fence[idx]);
    rmutexUnlock(&g_gpu_lock);
    if (r != 0) { static int n; if (n++ < 3) plog("gamma: vkQueueSubmit de la copia -> %d", r); return 0; }
    *sem = g_kp_sem[idx];
    return 1;
}
static unsigned g_menu_cap_frame;
/* devuelve el present a usar (el mismo o una copia en tmp que espera nuestro semaforo) */
static const void *keep_on_present(void *q, const uint8_t *info, uint8_t *tmp) {
    if (*(const uint32_t *)(info + 32) != 1) return info;
    uint32_t idx = **(const uint32_t *const *)(info + 48);
    if (idx >= g_nswap || idx >= 16) return info;
    int d = g_img_draws[idx]; g_img_draws[idx] = -1;
    pc_on_present2(q, d);
    if (d > 0) g_fr_full++; else if (d == 0) g_fr_empty++; else g_fr_none++;
    if (g_own) {   /* 0.40: siempre hay que copiar la imagen propia (SRGB) a la pantalla, tambien en la carga */
        if (!keep_init()) { static int n; if (!n++) plog("gamma: sin la copia a la pantalla se vera negro"); return info; }
        uint64_t sem = 0;
        int mode = (d == 0 && g_keep_have && g_nblit >= 1) ? 1 : 0;
        if (!own_copy(q, info, idx, mode, d > 0, &sem)) return info;
        if (mode == 0 && d > 0) g_keep_have = 1;
        if (mode == 1) g_fr_fixed++;
        memcpy(tmp, info, 64);
        *(uint32_t *)(tmp + 16) = 1; *(const uint64_t **)(tmp + 24) = &g_kp_sem[idx];
        if (g_nblit >= 1) {
            if (!g_seq_left && !g_menu_cap_frame) { g_menu_cap_frame = g_stat_frames + 300; }
            static int capd; if (!capd && d > 0 && g_menu_cap_frame && g_stat_frames >= g_menu_cap_frame) { capd = 1; present_capture(q, info, "captura_menu_pantalla"); }
        }
        return tmp;
    }
    if (g_nblit < 1) return info;                       /* en la carga no se toca nada */
    if (!g_seq_left && !g_menu_cap_frame) { g_menu_cap_frame = g_stat_frames + 300; }
    if (g_menu_cap_frame && g_stat_frames == g_menu_cap_frame) { g_seq_left = 16; g_seq_pass0 = g_pass_total; plog("== 16 cuadros seguidos del menu =="); }
    if (g_seq_left) {
        plog("  cuadro %u: imagen %u, dibujos en la pantalla %d, pases desde el cuadro anterior %u", g_stat_frames, idx, d, g_pass_total - g_seq_pass0);
        g_seq_pass0 = g_pass_total; g_seq_left--;
    }
    /* foto de un cuadro del menu que SI trae dibujos */
    static int capd; if (!capd && d > 0 && g_menu_cap_frame && g_stat_frames >= g_menu_cap_frame) { capd = 1; present_capture(q, info, "captura_menu_con_dibujos_pantalla"); }
    if (!keep_init()) return info;
    uint64_t sem = 0;
    if (d > 0) { if (keep_copy(q, info, idx, 0, &sem)) g_keep_have = 1; else return info; }
    else if (d == 0 && g_keep_have) { if (!keep_copy(q, info, idx, 1, &sem)) return info; g_fr_fixed++; }
    else return info;
    memcpy(tmp, info, 64);
    *(uint32_t *)(tmp + 16) = 1; *(const uint64_t **)(tmp + 24) = &g_kp_sem[idx];
    return tmp;
}
void vk_frames_report(void) {
    static unsigned lf, le, ln, lx;
    if (g_fr_full == lf && g_fr_empty == le && g_fr_none == ln) return;
    plog("cuadros a la pantalla: %u con dibujos, %u vacios (solo negro), %u sin pase a la pantalla | vacios repuestos con el ultimo bueno: %u",
         g_fr_full - lf, g_fr_empty - le, g_fr_none - ln, g_fr_fixed - lx);
    lf = g_fr_full; le = g_fr_empty; ln = g_fr_none; lx = g_fr_fixed;
}
static void capture_on_present(void *q, const void *info) {
    if (!g_pcap_done && g_nblit == 0 && g_stat_frames == 400) { g_pcap_done = 1; present_capture(q, info, "captura_carga_pantalla"); }
}

/* ---------- render passes (0.34 probo agregar dependencias; no era eso) ----------
   El menu dibuja (35+52 dibujos por cuadro) pero sale negro, y la lectura GPU->CPU (imagen R32F 31x2 con uso
   "input attachment") llega en 0 casi siempre. En NVK (nvk_cmd_buffer.c) la cache de texturas solo se invalida
   antes de leer un "input attachment" si la dependencia del render pass dice INPUT_ATTACHMENT_READ; el runtime de
   Mesa (vk_render_pass.c) solo pone barreras con lo que el juego declara. En Android (GPU por mosaicos) leer el
   subpase anterior funciona aunque falte la dependencia; en NVK se lee lo viejo (0) -> luz 0 -> todo negro.
   Se agregan dependencias completas: de cada subpase a los siguientes, de fuera al primero y del ultimo a fuera. */
typedef struct { uint32_t src, dst, srcStage, dstStage, srcAcc, dstAcc, flags; } VkSubDep;
static int32_t my_vkCreateRenderPass(void *dev, const uint8_t *ci, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkCreateRenderPass");
    uint32_t nsub = *(const uint32_t *)(ci + 32), ndep = *(const uint32_t *)(ci + 48), natt = *(const uint32_t *)(ci + 20);
    const uint8_t *subs = *(const uint8_t *const *)(ci + 40);
    const VkSubDep *deps = *(const VkSubDep *const *)(ci + 56);
    const uint8_t *atts = *(const uint8_t *const *)(ci + 24);
    static int nlog;
    if (nlog < 90) {
        nlog++;
        char b[900]; int o = snprintf(b, sizeof b, "vk: render pass %u subpases, %u adjuntos [", nsub, natt);
        for (uint32_t a = 0; a < natt && a < 8 && o < 800; a++) o += snprintf(b + o, sizeof b - o, "%s%d", a ? " " : "", *(const int32_t *)(atts + a * 36 + 4));
        o += snprintf(b + o, sizeof b - o, "]");
        for (uint32_t i = 0; i < nsub && i < 6 && o < 800; i++) {
            const uint8_t *sp = subs + i * 72;
            uint32_t ni = *(const uint32_t *)(sp + 8), nc = *(const uint32_t *)(sp + 24);
            const uint32_t *in = *(const uint32_t *const *)(sp + 16), *co = *(const uint32_t *const *)(sp + 32), *ds = *(const uint32_t *const *)(sp + 48);
            o += snprintf(b + o, sizeof b - o, " | sp%u lee", i);
            for (uint32_t k = 0; k < ni && k < 4; k++) o += snprintf(b + o, sizeof b - o, " %d", (int)in[k * 2]);
            o += snprintf(b + o, sizeof b - o, " escribe");
            for (uint32_t k = 0; k < nc && k < 4; k++) o += snprintf(b + o, sizeof b - o, " %d", (int)co[k * 2]);
            if (ds) o += snprintf(b + o, sizeof b - o, " prof %d", (int)ds[0]);
        }
        for (uint32_t d = 0; d < ndep && d < 6 && o < 860; d++)
            o += snprintf(b + o, sizeof b - o, " | dep %d->%d acc %x->%x", (int)deps[d].src, (int)deps[d].dst, deps[d].srcAcc, deps[d].dstAcc);
        plog("%s", b);
    }
    /* 0.35: la 0.34 agregaba dependencias; el log mostro que el juego ya las declara bien (INPUT_ATTACHMENT_READ)
       y la pantalla siguio negra. Se quitaron: solo costaban tiempo. Se guarda la forma del render pass para la captura. */
    int32_t r = f(dev, ci, alloc, out);
    if (r == 0 && out) rp_note(*out, natt, nsub, atts);
    return r;
}

static PFN my_vkGetDeviceProcAddr(void *dev, const char *name);

/* ---------- 0.39: la exposicion del tonemap ----------
   El ultimo paso (Tonemap: 1 dibujo a la pantalla) saca negro EXACTO. En su shader (Shaders.pack -> TonemapLens_vert /
   Tonemap_frag_Opt) el color final es curva(color * exposicion) * blanco - blanco*0.0667: con exposicion 0 el
   resultado es 0 exacto, y con blanco 0 tambien. Las dos vienen del CPU en los push constants del tonemap
   (TTonemapPushConstants, 112 bytes: exposure_frame_vignetting = exposicion, cuadro, vinieta, blanco).
   La exposicion la calcula el juego con el histograma de luz que lee de la GPU. Se anotan esos valores y, si
   llegan en 0 o invalidos, se ponen valores normales (exposicion: la ultima buena o 1; blanco: 1.38 de la curva). */
static unsigned g_tm_n, g_tm_fix_e, g_tm_fix_w; static float g_tm_last_e;
static int tm_bad(float v) { return !(v > 0.0f) || v > 1e30f; }
static void my_vkCmdPushConstants(void *c, uint64_t layout, uint32_t stages, uint32_t off, uint32_t size, const void *vals) {
    void (*f)(void *, uint64_t, uint32_t, uint32_t, uint32_t, const void *) = (void *)real_c("vkCmdPushConstants");
    if (off == 0 && size == 112 && vals && tm_is_layout(layout)) {
        float t[28]; memcpy(t, vals, sizeof t);
        unsigned n = ++g_tm_n;
        if (n <= 6 || n % 600 == 0)
            plog("tonemap %u: exposicion %g cuadro %g vinieta %g blanco %g | scotopic %g %g %g %g | lente %g %g %g %g",
                 n, t[0], t[1], t[2], t[3], t[4], t[5], t[6], t[7], t[20], t[21], t[22], t[23]);
        int ch = 0;
        float he = hist_exposure();
        if (tm_bad(t[0])) { t[0] = he > 0 ? he : (g_tm_last_e > 0 ? g_tm_last_e : 1.0f); g_tm_fix_e++; ch = 1; }
        else {
            g_tm_last_e = t[0];
            static unsigned ng; if (ng++ < 8) plog("tonemap: el juego SI mando exposicion %g (cuadro %g vinieta %g blanco %g) en el envio %u", t[0], t[1], t[2], t[3], n);
        }
        if (n % 600 == 0 && g_hist_ok) {
            char b[400]; int k = 0;
            for (int i = 0; i < 31 && k < 380; i++) k += snprintf(b + k, sizeof b - k, "%.1f ", g_hist_last[31 + i]);
            plog("histograma (fila 1, de log2 luz -18 a +12): %s| media %.2f -> exposicion propia %g", b, g_hist_avgbin, he);
        }
        if (tm_bad(t[3])) { t[3] = 1.379f; g_tm_fix_w++; ch = 1; }
        if (ch) {
            if (g_tm_fix_e + g_tm_fix_w <= 3 || (g_tm_fix_e + g_tm_fix_w) % 600 == 0)
                plog("tonemap: arreglado (exposicion puesta %u veces, blanco puesto %u veces)", g_tm_fix_e, g_tm_fix_w);
            f(c, layout, stages, off, size, t);
            return;
        }
    }
    f(c, layout, stages, off, size, vals);
}
PFN vk_bridge_gipa(void *inst, const char *name);   /* vkGetInstanceProcAddr del puente (DXVK arranca por aqui) */
/* ---------- The Forest (DXVK) ----------
   DXVK ya lleva la cuenta de la memoria, los command buffers y los cuadros: los arreglos hechos para Payback (retener
   memoria 5 s, exposicion, copia SRGB, reponer cuadros) sobran y gastan RAM y CPU. Solo se queda lo que es de NVK. */
static int32_t dx_vkQueueSubmit(void *q, uint32_t cnt, const void *sub, uint64_t fence) {
    int32_t (*f)(void *, uint32_t, const void *, uint64_t) = (void *)real_c("vkQueueSubmit");
    rmutexLock(&g_gpu_lock);
    unsigned g = __atomic_load_n(&g_newpipe_gen, __ATOMIC_SEQ_CST);
    if (g != g_newpipe_seen) {   /* SLM de NVK: ver g_newpipe_gen */
        int32_t (*wi)(void *) = (void *)real_c("vkQueueWaitIdle");
        wi(q); g_newpipe_seen = g; g_idles++;
    }
    int32_t r = f(q, cnt, sub, fence);
    rmutexUnlock(&g_gpu_lock);
    if (r != 0) { static int n; if (n++ < 5) plog("vk: vkQueueSubmit -> %d%s", r, r == -4 ? " (GPU perdida: ver mesa_log.txt)" : ""); }
    return r;
}
static int32_t dx_vkDeviceWaitIdle(void *dev) {
    int32_t (*f)(void *) = (void *)real_c("vkDeviceWaitIdle");
    rmutexLock(&g_gpu_lock); int32_t r = f(dev); rmutexUnlock(&g_gpu_lock);
    return r;
}
static int32_t dx_vkQueuePresentKHR(void *q, const void *info) {
    int32_t (*f)(void *, const void *) = (void *)real_c("vkQueuePresentKHR");
    unsigned k = ++g_stat_frames;
    if (k == 1) plog("vk: PRIMER CUADRO a la pantalla");
    if (g_capturas && k == 60) present_capture(q, info, "captura_60");      /* fotos para saber que se ve sin depender de una foto a mano */
    if (g_capturas && k == 1200) present_capture(q, info, "captura_1200");
    if (g_capturas && k == 1260) present_capture(q, info, "captura_1260");   /* 2 s despues: se ve si el fondo se mueve */
    rmutexLock(&g_gpu_lock);
    int32_t r = f(q, info);
    rmutexUnlock(&g_gpu_lock);
    if (r != 0) { static int n; if (n++ < 5) plog("vk: vkQueuePresentKHR -> %d", r); }
    return r;
}
/* cuanta memoria de la GPU tiene DXVK (sale de la misma RAM) */
volatile size_t g_gpu_mem;
#define NMEM 8192
static struct { uint64_t h; size_t n; } g_mems[NMEM]; static Mutex g_mems_mtx;
static int32_t dx_vkAllocateMemory(void *dev, const void *info, const void *alloc, uint64_t *out) {
    int32_t (*f)(void *, const void *, const void *, uint64_t *) = (void *)real_c("vkAllocateMemory");
    size_t n = *(const uint64_t *)((const char *)info + 16);
    int32_t r = f(dev, info, alloc, out);
    if (r != 0) { static int k; if (k++ < 10) plog("vk: vkAllocateMemory de %zu KB -> %d (DXVK ya tiene %zu MB)", n >> 10, r, g_gpu_mem >> 20); return r; }
    mutexLock(&g_mems_mtx);
    for (int i = 0; i < NMEM; i++) if (!g_mems[i].h) { g_mems[i].h = *out; g_mems[i].n = n; g_gpu_mem += n; break; }
    mutexUnlock(&g_mems_mtx);
    return r;
}
static void dx_vkFreeMemory(void *dev, uint64_t mem, const void *alloc) {
    void (*f)(void *, uint64_t, const void *) = (void *)real_c("vkFreeMemory");
    if (mem) {
        mutexLock(&g_mems_mtx);
        for (int i = 0; i < NMEM; i++) if (g_mems[i].h == mem) { g_gpu_mem -= g_mems[i].n; g_mems[i].h = 0; break; }
        mutexUnlock(&g_mems_mtx);
    }
    f(dev, mem, alloc);
}

static void *override_dx(const char *n) {
    static const struct { const char *n; void *f; } o[] = {
        { "vkCreateInstance", my_vkCreateInstance }, { "vkDestroyInstance", my_vkDestroyInstance },
        { "vkCreateAndroidSurfaceKHR", my_vkCreateAndroidSurfaceKHR }, { "vkCreateDevice", my_vkCreateDevice },
        { "vkGetInstanceProcAddr", vk_bridge_gipa }, { "vkGetDeviceProcAddr", my_vkGetDeviceProcAddr },
        { "vkCreateSwapchainKHR", my_vkCreateSwapchainKHR }, { "vkGetSwapchainImagesKHR", my_vkGetSwapchainImagesKHR },
        { "vkCreateGraphicsPipelines", my_vkCreateGraphicsPipelines }, { "vkCreateComputePipelines", my_vkCreateComputePipelines },
        { "vkCreatePipelineCache", my_vkCreatePipelineCache }, { "vkCmdBindPipeline", my_vkCmdBindPipeline },
        { "vkQueueSubmit", dx_vkQueueSubmit }, { "vkQueueWaitIdle", my_vkQueueWaitIdle }, { "vkDeviceWaitIdle", dx_vkDeviceWaitIdle },
        { "vkQueuePresentKHR", dx_vkQueuePresentKHR }, { "vkAllocateMemory", dx_vkAllocateMemory }, { "vkFreeMemory", dx_vkFreeMemory },
    };
    for (unsigned i = 0; i < sizeof o / sizeof o[0]; i++) if (!strcmp(n, o[i].n)) return o[i].f;
    return NULL;
}
/* se llama cada 10 s desde el hilo principal */
void vk_dx_report(void) {
    static unsigned lf; static u64 lt; u64 t = armTicksToNs(armGetSystemTick());
    unsigned k = g_stat_frames;
    if (k && lt) plog("cuadros: %u (%.1f por segundo) | pipelines usados %u, esperas por pipeline nuevo %u", k, (k - lf) * 1e9 / (double)(t - lt), g_npipes, g_idles);
    lf = k; lt = t;
}
#define TF_DXVK 1
static void *override_of(const char *n) {
    if (TF_DXVK) return override_dx(n);
    if (!strcmp(n, "vkCreateInstance")) return (void *)my_vkCreateInstance;
    if (!strcmp(n, "vkCreateAndroidSurfaceKHR")) return (void *)my_vkCreateAndroidSurfaceKHR;
    if (!strcmp(n, "vkCreateDevice")) return (void *)my_vkCreateDevice;
    if (!strcmp(n, "vkGetInstanceProcAddr")) return (void *)vk_bridge_gipa;
    if (!strcmp(n, "vkGetDeviceProcAddr")) return (void *)my_vkGetDeviceProcAddr;
    if (!strcmp(n, "vkGetPhysicalDeviceSurfaceFormatsKHR")) return (void *)my_vkGetPhysicalDeviceSurfaceFormatsKHR;
    if (!strcmp(n, "vkCreateSwapchainKHR")) return (void *)my_vkCreateSwapchainKHR;
    if (!strcmp(n, "vkGetSwapchainImagesKHR")) return (void *)my_vkGetSwapchainImagesKHR;
    if (!strcmp(n, "vkCreateImageView")) return (void *)my_vkCreateImageView;
    if (!strcmp(n, "vkQueuePresentKHR")) return (void *)my_vkQueuePresentKHR;
    if (!strcmp(n, "vkCreateImage")) return (void *)my_vkCreateImage;
    if (!strcmp(n, "vkCreateShaderModule")) return (void *)my_vkCreateShaderModule;
    if (!strcmp(n, "vkCreateGraphicsPipelines")) return (void *)my_vkCreateGraphicsPipelines;
    if (!strcmp(n, "vkCreateComputePipelines")) return (void *)my_vkCreateComputePipelines;
    if (!strcmp(n, "vkCreatePipelineCache")) return (void *)my_vkCreatePipelineCache;
    if (!strcmp(n, "vkFreeMemory")) return (void *)my_vkFreeMemory;
    if (!strcmp(n, "vkAllocateMemory")) return (void *)my_vkAllocateMemory;
    if (!strcmp(n, "vkBeginCommandBuffer")) return (void *)my_vkBeginCommandBuffer;
    if (!strcmp(n, "vkEndCommandBuffer")) return (void *)my_vkEndCommandBuffer;
    if (!strcmp(n, "vkResetCommandBuffer")) return (void *)my_vkResetCommandBuffer;
    if (!strcmp(n, "vkAllocateCommandBuffers")) return (void *)my_vkAllocateCommandBuffers;
    if (!strcmp(n, "vkFreeCommandBuffers")) return (void *)my_vkFreeCommandBuffers;
    if (!strcmp(n, "vkResetCommandPool")) return (void *)my_vkResetCommandPool;
    if (!strcmp(n, "vkDestroyCommandPool")) return (void *)my_vkDestroyCommandPool;
    if (!strcmp(n, "vkDestroyImage")) return (void *)my_vkDestroyImage;
    if (!strcmp(n, "vkDeviceWaitIdle")) return (void *)my_vkDeviceWaitIdle;
    if (!strcmp(n, "vkQueueSubmit")) return (void *)my_vkQueueSubmit;
    if (!strcmp(n, "vkCmdBindPipeline")) return (void *)my_vkCmdBindPipeline;
    if (!strcmp(n, "vkQueueWaitIdle")) return (void *)my_vkQueueWaitIdle;
    if (!strcmp(n, "vkMapMemory")) return (void *)my_vkMapMemory;
    if (!strcmp(n, "vkCreateRenderPass")) return (void *)my_vkCreateRenderPass;
    if (!strcmp(n, "vkCreateFramebuffer")) return (void *)my_vkCreateFramebuffer;
    if (!strcmp(n, "vkCmdBeginRenderPass")) return (void *)my_vkCmdBeginRenderPass;
    if (!strcmp(n, "vkCmdEndRenderPass")) return (void *)my_vkCmdEndRenderPass;
    if (!strcmp(n, "vkCmdBlitImage")) return (void *)my_vkCmdBlitImage;
    if (!strcmp(n, "vkCmdSetViewport")) return (void *)my_vkCmdSetViewport;
    if (!strcmp(n, "vkCmdPushConstants")) return (void *)my_vkCmdPushConstants;
    if (!strcmp(n, "vkBindBufferMemory")) return (void *)my_vkBindBufferMemory;
    if (!strcmp(n, "vkUnmapMemory")) return (void *)my_vkUnmapMemory;
    if (!strcmp(n, "vkGetFenceStatus")) return (void *)my_vkGetFenceStatus;
    if (!strcmp(n, "vkAcquireNextImageKHR")) return (void *)my_vkAcquireNextImageKHR;
    if (!strcmp(n, "vkWaitForFences")) return (void *)my_vkWaitForFences;
    if (!strcmp(n, "vkCmdDraw")) return (void *)my_vkCmdDraw;
    if (!strcmp(n, "vkCmdDrawIndexed")) return (void *)my_vkCmdDrawIndexed;
    if (!strcmp(n, "vkCmdDrawIndexedIndirect")) return (void *)my_vkCmdDrawIndexedIndirect;
    if (!strcmp(n, "vkCmdDrawIndexedIndirectCount")) return (void *)my_vkCmdDrawIndexedIndirectCount;
    if (!strcmp(n, "vkCmdDispatch")) return (void *)my_vkCmdDispatch;
    if (!strcmp(n, "vkCmdDispatchIndirect")) return (void *)my_vkCmdDispatchIndirect;
    if (!strcmp(n, "vkCmdCopyImageToBuffer")) return (void *)my_vkCmdCopyImageToBuffer;
    return NULL;
}
static PFN my_vkGetDeviceProcAddr(void *dev, const char *name) {
    void *o = override_of(name);
    if (o) return (PFN)o;
    PFN (*f)(void *, const char *) = (void *)real_c("vkGetDeviceProcAddr");
    PFN r = f ? f(dev, name) : NULL;
    static int n; if (n++ < 40) plog("vk: vkGetDeviceProcAddr(%s) -> %s", name, r ? "si" : "NO");
    return r;
}

/* vkGetInstanceProcAddr del puente: aplica las overrides (my_*) para que DXVK, que resuelve Vulkan
   dinamicamente, tambien pase por la traduccion de superficie (android_surface -> vi_surface). */
PFN vk_bridge_gipa(void *inst, const char *name) {
    if (!name) return NULL;
    if (!strcmp(name, "vkGetInstanceProcAddr")) return (PFN)vk_bridge_gipa;
    void *o = override_of(name);
    if (o) return (PFN)o;
    PFN r = real(inst, name);
    static int n; if (n++ < 100) plog("vk: gipa(%s) -> %s", name, r ? "si" : "NO");
    return r;
}

/* Llamado desde vk_thunks.s la primera vez que el juego usa la funcion i. */
void *vk_resolve(unsigned i) {
    if (i >= (unsigned)NVK) guard_fail("vk_resolve: indice raro");
    mutexLock(&g_vk_mtx);
    void *p = g_vk_real[i];
    if (!p) {
        const char *n = k_vk[i];
        p = override_of(n);
        if (!p) p = (void *)real(g_instance, n);
        if (!p && g_device) { PFN (*f)(void *, const char *) = (void *)real_c("vkGetDeviceProcAddr"); if (f) p = (void *)f(g_device, n); }
        plog("vk: %s%s", n, p ? "" : "  <-- NVK NO LA TIENE");
        /* las de instancia/dispositivo solo se guardan cuando ya existe la instancia (antes NVK no las da) */
        if (p && (g_instance || override_of(n))) g_vk_real[i] = p;
    }
    mutexUnlock(&g_vk_mtx);
    if (!p) { char m[128]; snprintf(m, sizeof m, "Vulkan: NVK no tiene %s", k_vk[i]); guard_fail(m); }
    return p;
}
