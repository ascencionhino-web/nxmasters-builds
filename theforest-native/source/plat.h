/* Capa de plataforma del cargador: en la Switch mapea el .so como codigo; en la PC (prueba) solo reserva memoria. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define PLAT_R 1
#define PLAT_W 2
#define PLAT_X 4

typedef struct { uint64_t off, size; int prot; } SegPerm;

typedef struct {
    void *rw;        /* copia escribible (se rellena y se relocaliza aqui) */
    uint64_t base;   /* direccion donde correra el juego (alineada a 0x4000) */
    size_t size;     /* tamano, multiplo de 0x1000 */
    void *priv;
} PlatImage;

/* Reserva la copia escribible (en ceros) y decide la direccion final. 0 = bien. */
int plat_image_alloc(PlatImage *im, size_t size, char *err, size_t errn);
/* Mapea la copia en `base` con los permisos de cada tramo. Despues `rw` ya no se debe usar. 0 = bien. */
int plat_image_activate(PlatImage *im, const SegPerm *segs, int nsegs, char *err, size_t errn);
/* Deshace el mapa de codigo y libera la memoria (al salir: si se queda mapeado, la consola marca error al volver al menu). */
void plat_image_release(PlatImage *im);
