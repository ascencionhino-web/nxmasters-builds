/* Cargador de .so de Android (ELF64 AArch64): copia los segmentos, aplica las relocaciones y resuelve los imports. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "plat.h"

#define SO_STUB_MAX 1024     /* imports sin implementar + funciones JNI falsas */
#define SO_STUB_SIZE 32
#define SO_WSTUB_MAX 2400    /* desvios de escritura de codigo (jitpatch.c), 64 bytes cada uno */

typedef void *(*SoResolver)(const char *name);   /* devuelve la direccion del import, o NULL si no existe */

typedef struct {
    PlatImage img;
    uint8_t *rw;             /* copia escribible: solo vale hasta so_activate */
    uint64_t base;           /* direccion donde corre el juego */
    size_t span, stub_off, total;
    int active;
    uint64_t symtab, strtab, strsz;
    size_t nsyms;
    uint64_t init_array, fini_array;
    size_t init_n, fini_n;
    void *trap;              /* funcion a la que saltan los stubs: void trap(uint64_t indice) */
    int nstub, nwstub;
    char *stub_name[SO_STUB_MAX];
    SoResolver res;
    uint64_t *symval;        /* valor ya resuelto de cada simbolo */
    uint8_t *symdone;
    SegPerm segs[16];
    int nsegs;
    size_t n_rela, n_relr, n_abs64, n_glob, n_jump, n_rel, n_import_real, n_import_stub, n_local, n_weak0;
    size_t n_tls;
    void *phdr; uint16_t phnum;  /* copia de los program headers (dl_iterate_phdr) */
    uint64_t tls_vaddr;          /* offset del template TLS (.tdata) dentro de la imagen */
    size_t tls_filesz, tls_memsz, tls_boff;   /* tamanos del TLS y offset del bloque desde TPIDR_EL0 */
} SoImage;

extern void tlsdesc_resolver(void);   /* resolver estatico (tlsdesc.s) */

/* Reserva, copia y relocaliza. Despues se pueden crear mas stubs (so_stub_new) y al final so_activate. 0 = bien. */
int so_begin(SoImage *so, const uint8_t *file, size_t len, SoResolver res, void *trap, char *err, size_t errn);
/* Crea una funcion falsa que, al llamarla, entra en trap(indice) con el nombre `label`. 0 si ya no caben. */
uint64_t so_stub_new(SoImage *so, const char *label);
int so_activate(SoImage *so, char *err, size_t errn);
/* Cambia cada "svc #0" (llamada directa al sistema de Linux, con mov w8,#n justo antes) del codigo del juego por un salto a
   un trampolin que llama entry() con x8 = numero de syscall. Devuelve cuantos cambio, o -1 si no caben. */
int so_patch_svc(SoImage *so, void *entry);
int so_patch_cache(SoImage *so);
int so_patch_writes(SoImage *so, uint64_t jitbase, uint64_t desde, uint64_t hasta);   /* escrituras de codigo sin excepcion */
int so_patch_b(SoImage *so, uint64_t off, uint32_t expect, void *entry);
int so_patch_bl(SoImage *so, uint64_t off, uint32_t expect, void *entry);
int so_patch_word(SoImage *so, uint64_t off, uint32_t expect, uint32_t val);   /* 1 = parcheado, 0 = no coincide */
/* Direccion de un simbolo exportado (solo despues de so_activate). NULL si no existe. */
void *so_find(const SoImage *so, const char *name);
