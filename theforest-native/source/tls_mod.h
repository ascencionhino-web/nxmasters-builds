/* TLS de los .so cargados (libmain, DXVK...): un solo bloque por hilo, con un sitio propio para cada libreria. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#define TLS_MAGIC 0x54465f544c53ULL   /* "TF_TLS" en tp[2]: este tp es un bloque nuestro */
#define TLS_AREA  0x8000               /* bytes desde tp: ranuras bionic + TLS de todas las librerias */

/* Reserva sitio para el TLS de una libreria. Devuelve su desplazamiento desde tp, o 0 si no cabe. */
size_t tls_mod_reserve(size_t memsz, size_t align);
/* La libreria ya esta mapeada: su plantilla (.tdata) se copia a los hilos que ya existen y a los nuevos. */
int tls_mod_ready(size_t boff, const void *tdata, size_t filesz);
int tls_mod_count(void);
/* Bloque nuevo para un hilo (devuelve tp, o NULL sin memoria). */
uint8_t *tls_block_new(uint64_t tid, uint64_t guard);
