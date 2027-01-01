/* Version de PC (solo para probar el cargador, sin ejecutar nada del juego). */
#include "plat.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int plat_image_alloc(PlatImage *im, size_t size, char *err, size_t errn) {
    void *p = aligned_alloc(0x4000, (size + 0x3fff) & ~(size_t)0x3fff);
    if (!p) { snprintf(err, errn, "sin memoria (%zu bytes)", size); return -1; }
    memset(p, 0, size);
    im->rw = p; im->base = (uint64_t)(uintptr_t)p; im->size = size; im->priv = NULL;
    return 0;
}
int plat_image_activate(PlatImage *im, const SegPerm *segs, int nsegs, char *err, size_t errn) {
    (void)im; (void)segs; (void)nsegs; (void)err; (void)errn;
    return 0;
}

void plat_image_release(PlatImage *im) { free(im->rw); im->rw = NULL; }
