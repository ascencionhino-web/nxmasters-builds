/* dlopen/dlsym reales: cargan una 2a libreria de Android (p.ej. libhp_dxvk_192.so = DXVK) desde la SD con el
   mismo loader, y enrutan Vulkan por el puente. libvulkan.so -> handle especial (NVK estatico via vk_bridge_gipa). */
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "loader.h"

void plog(const char *fmt, ...);
void guard_fail(const char *why) __attribute__((noreturn));
void *imports_resolve(const char *name);
typedef void (*PFN)(void);
PFN vk_bridge_gipa(void *inst, const char *name);   /* del puente Vulkan */

#define MAXLIB 8
static struct { char name[96]; SoImage img; int used, vulkan, loaded; } g_libs[MAXLIB];
static char g_dlerr[192];
static SoImage *g_dl_img;   /* imagen que se esta cargando / ultima cargada (para el trap) */

static void dl_trap(uint64_t idx) {
    const char *nm = (g_dl_img && idx < (uint64_t)g_dl_img->nstub) ? g_dl_img->stub_name[idx] : "(?)";
    char m[160]; snprintf(m, sizeof m, "FALTA IMPLEMENTAR (lib dinamica): %s", nm);
    guard_fail(m);
}

static const char *base_name(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }

void *compat_dlopen(const char *name, int flags) {
    (void)flags;
    if (!name) return (void *)1;   /* dlopen(NULL) = proceso principal */
    const char *bn = base_name(name);
    plog("[dl] dlopen('%s')", name);

    if (strstr(bn, "vulkan")) {     /* libvulkan.so -> NVK estatico */
        for (int i = 0; i < MAXLIB; i++) if (g_libs[i].used && g_libs[i].vulkan) return &g_libs[i];
        for (int i = 0; i < MAXLIB; i++) if (!g_libs[i].used) { g_libs[i].used = 1; g_libs[i].vulkan = 1; snprintf(g_libs[i].name, 96, "%s", bn); plog("[dl] libvulkan -> NVK del puente"); return &g_libs[i]; }
        return NULL;
    }
    for (int i = 0; i < MAXLIB; i++) if (g_libs[i].used && !g_libs[i].vulkan && !strcmp(g_libs[i].name, bn)) return &g_libs[i];

    char path[288]; snprintf(path, sizeof path, "sdmc:/switch/theforest-native/%s", bn);
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(g_dlerr, sizeof g_dlerr, "no encuentro %s", path); plog("[dl] %s", g_dlerr); return NULL; }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc(n);
    if (!buf || fread(buf, 1, n, f) != (size_t)n) { fclose(f); free(buf); snprintf(g_dlerr, sizeof g_dlerr, "no pude leer %s", bn); return NULL; }
    fclose(f);
    int slot = -1; for (int i = 0; i < MAXLIB; i++) if (!g_libs[i].used) { slot = i; break; }
    if (slot < 0) { free(buf); snprintf(g_dlerr, sizeof g_dlerr, "demasiadas libs"); return NULL; }

    char err[192] = "";
    g_dl_img = &g_libs[slot].img;
    plog("[dl] cargando %s (%ld bytes)...", bn, n);
    if (so_begin(&g_libs[slot].img, buf, n, imports_resolve, (void *)dl_trap, err, sizeof err)) {
        plog("[dl] ERROR al cargar %s: %s", bn, err); snprintf(g_dlerr, sizeof g_dlerr, "%s", err); free(buf); g_dl_img = NULL; return NULL;
    }
    free(buf);
    plog("[dl] %s: imports %zu reales, %zu stub", bn, g_libs[slot].img.n_import_real, g_libs[slot].img.n_import_stub);
    if (so_activate(&g_libs[slot].img, err, sizeof err)) { plog("[dl] ERROR al mapear %s: %s", bn, err); snprintf(g_dlerr, sizeof g_dlerr, "%s", err); g_dl_img = NULL; return NULL; }
    SoImage *im = &g_libs[slot].img;
    if (im->init_n) {
        uint64_t *ia = (uint64_t *)(im->base + im->init_array);
        plog("[dl] %s: init_array (%zu funciones)", bn, im->init_n);
        for (size_t i = 0; i < im->init_n; i++) ((void (*)(void))ia[i])();
    }
    g_libs[slot].used = 1; g_libs[slot].loaded = 1;
    snprintf(g_libs[slot].name, 96, "%s", bn);
    plog("[dl] %s cargada en 0x%llx", bn, (unsigned long long)im->base);
    return &g_libs[slot];
}

void *compat_dlsym(void *handle, const char *name) {
    if (!name) return NULL;
    if (handle == (void *)1) return imports_resolve(name);   /* proceso principal */
    for (int i = 0; i < MAXLIB; i++) if (handle == &g_libs[i]) {
        if (g_libs[i].vulkan) return (void *)vk_bridge_gipa(NULL, name);   /* todo Vulkan por el puente */
        void *p = so_find(&g_libs[i].img, name);
        if (!p) { static int c; if (c++ < 40) plog("[dl] dlsym('%s') -> NO en %s", name, g_libs[i].name); }
        return p;
    }
    return NULL;
}
int compat_dlclose(void *h) { (void)h; return 0; }
char *compat_dlerror(void) { char *e = g_dlerr[0] ? g_dlerr : (char *)0; g_dlerr[0] = 0; return e; }
int compat_dladdr(void *addr, void *info) { (void)addr; (void)info; return 0; }
