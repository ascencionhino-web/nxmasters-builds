/* dlopen/dlsym reales: cargan una 2a libreria de Android (p.ej. libhp_dxvk_192.so = DXVK) desde la SD con el
   mismo loader, y enrutan Vulkan por el puente. libvulkan.so -> handle especial (NVK estatico via vk_bridge_gipa). */
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "loader.h"
#include "elf64.h"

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
        { extern void *d3dtex_dlsym(const char *, void *, uint64_t); p = d3dtex_dlsym(name, p, g_libs[i].img.base); }
        return p;
    }
    return NULL;
}
int compat_dlclose(void *h) { (void)h; return 0; }
char *compat_dlerror(void) { char *e = g_dlerr[0] ? g_dlerr : (char *)0; g_dlerr[0] = 0; return e; }

/* El codigo del mod busca su propia imagen en memoria con dl_iterate_phdr ("native_call: own image not found") y
   libunwind la usa para las excepciones de C++. Se informan las librerias cargadas por nosotros. */
extern SoImage g_so;
static const SoImage *img_at(int i, const char **name) {   /* 0 = libmain, 1.. = dlopen */
    static char path[MAXLIB][160];
    if (i == 0) { *name = "sdmc:/switch/theforest-native/libmain.so"; return g_so.active ? &g_so : NULL; }
    i--;
    if (i >= MAXLIB || g_libs[i].vulkan || !g_libs[i].img.active) return NULL;
    /* durante su init_array todavia no tiene nombre puesto */
    snprintf(path[i], sizeof path[i], "sdmc:/switch/theforest-native/%s", g_libs[i].name[0] ? g_libs[i].name : "libhp_dxvk_192.so");
    *name = path[i];
    return &g_libs[i].img;
}
typedef struct { uint64_t addr; const char *name; const void *phdr; uint16_t phnum; uint64_t adds, subs; size_t tls_modid; void *tls_data; } BPhdrInfo;
_Static_assert(sizeof(BPhdrInfo) == 64, "dl_phdr_info de bionic arm64");
int compat_dl_iterate_phdr(int (*cb)(void *, size_t, void *), void *data) {
    int n = 0, r = 0;
    const char *nm;
    for (int i = 0; i <= MAXLIB; i++) if (img_at(i, &nm)) n++;
    static int nlog; if (nlog < 4) { nlog++; plog("dl_iterate_phdr: %d librerias (llama 0x%llx)", n, (unsigned long long)(uintptr_t)__builtin_return_address(0)); }
    for (int i = 0; i <= MAXLIB && !r; i++) {
        const SoImage *im = img_at(i, &nm);
        if (!im) continue;
        BPhdrInfo bi = { im->base, nm, im->phdr, im->phnum, (uint64_t)n, 0, im->tls_memsz ? (size_t)i + 1 : 0, NULL };
        r = cb(&bi, sizeof bi, data);
    }
    return r;
}
typedef struct { const char *fname; void *fbase; const char *sname; void *saddr; } BDlInfo;
int compat_dladdr(void *addr, void *info) {
    uint64_t a = (uint64_t)(uintptr_t)addr;
    const char *nm;
    for (int i = 0; i <= MAXLIB; i++) {
        const SoImage *im = img_at(i, &nm);
        if (!im || a < im->base || a >= im->base + im->span) continue;
        BDlInfo *d = info;
        d->fname = nm; d->fbase = (void *)(uintptr_t)im->base; d->sname = NULL; d->saddr = NULL;
        const E64_Sym *s = (const E64_Sym *)(uintptr_t)(im->base + im->symtab);
        const char *str = (const char *)(uintptr_t)(im->base + im->strtab);
        for (size_t k = 1; k < im->nsyms; k++) {
            uint64_t v = im->base + s[k].st_value;
            if (s[k].st_shndx == 0 || (s[k].st_info & 15) == 6 || s[k].st_name >= im->strsz) continue;   /* 6 = TLS */
            if (a == v || (a > v && a < v + s[k].st_size)) { d->sname = str + s[k].st_name; d->saddr = (void *)(uintptr_t)v; break; }
        }
        return 1;
    }
    return 0;
}
