/* Version de la Switch: el .so se escribe en una copia de la memoria normal y despues se "alias" como codigo
   (svcMapProcessCodeMemory), igual que hace la API Jit de libnx; cada tramo recibe su permiso (RX / RW / R). */
#include "plat.h"
#include <switch.h>
#include <malloc.h>
#include <stdio.h>
#include <string.h>

#define UP(x, a) (((x) + (a) - 1) & ~((uint64_t)(a) - 1))

int plat_image_alloc(PlatImage *im, size_t size, char *err, size_t errn) {
    if (!envIsSyscallHinted(0x73) || !envIsSyscallHinted(0x77)) {
        snprintf(err, errn, "el menu homebrew no deja usar svcMapProcessCodeMemory (0x77) / svcSetProcessMemoryPermission (0x73): "
                            "abre el NRO desde el Homebrew Menu en modo titulo (mantener R al abrir un juego), no como applet");
        return -1;
    }
    size = (size_t)UP(size, 0x1000);
    void *rw = memalign(0x1000, size);
    if (!rw) { snprintf(err, errn, "sin memoria para la copia (%zu MB)", size >> 20); return -1; }
    memset(rw, 0, size);
    virtmemLock();
    void *found = virtmemFindCodeMemory(size + 0x4000, 0x1000);
    uint64_t base = found ? UP((uint64_t)found, 0x4000) : 0;
    if (base) im->priv = virtmemAddReservation((void *)base, size);
    virtmemUnlock();
    if (!base) { free(rw); snprintf(err, errn, "no hay hueco de direcciones para %zu MB", size >> 20); return -1; }
    im->rw = rw; im->base = base; im->size = size;
    return 0;
}

int plat_image_activate(PlatImage *im, const SegPerm *segs, int nsegs, char *err, size_t errn) {
    Handle proc = envGetOwnProcessHandle();
    for (int i = 0; i < nsegs; i++)   /* lo que se va a ejecutar: que la CPU vea el dato escrito */
        if (segs[i].prot & PLAT_X) armDCacheFlush((uint8_t *)im->rw + segs[i].off, segs[i].size);
    Result rc = svcMapProcessCodeMemory(proc, im->base, (u64)(uintptr_t)im->rw, im->size);
    if (R_FAILED(rc)) { snprintf(err, errn, "svcMapProcessCodeMemory fallo: 0x%x", rc); return -1; }
    for (int i = 0; i < nsegs; i++) {
        u32 perm = (segs[i].prot & PLAT_X) ? Perm_Rx : (segs[i].prot & PLAT_W) ? Perm_Rw : Perm_R;
        rc = svcSetProcessMemoryPermission(proc, im->base + segs[i].off, segs[i].size, perm);
        if (R_FAILED(rc)) {
            snprintf(err, errn, "svcSetProcessMemoryPermission fallo en +0x%llx (0x%llx bytes, perm %u): 0x%x",
                     (unsigned long long)segs[i].off, (unsigned long long)segs[i].size, perm, rc);
            return -1;
        }
        if (segs[i].prot & PLAT_X) armICacheInvalidate((void *)(im->base + segs[i].off), segs[i].size);
    }
    return 0;
}

void plat_image_release(PlatImage *im) {
    if (!im->rw) return;
    Result rc = svcUnmapProcessCodeMemory(envGetOwnProcessHandle(), im->base, (u64)(uintptr_t)im->rw, im->size);
    if (R_FAILED(rc)) {   /* por si el kernel pide el permiso original: todo RX y otra vez */
        svcSetProcessMemoryPermission(envGetOwnProcessHandle(), im->base, im->size, Perm_Rx);
        rc = svcUnmapProcessCodeMemory(envGetOwnProcessHandle(), im->base, (u64)(uintptr_t)im->rw, im->size);
    }
    if (R_SUCCEEDED(rc)) {
        virtmemLock(); if (im->priv) virtmemRemoveReservation(im->priv); virtmemUnlock();
        free(im->rw);
    }
    im->rw = NULL;
}
