/* Memoria para los JIT (el del mod y el de Mono). Horizon no permite W+X en la misma direccion, asi que cada trozo se ve
   en dos direcciones: A (lectura + ejecucion, la que recibe el juego) y B = A + JIT_SPAN (lectura + escritura). */
#pragma once
#include <stddef.h>
#include <stdint.h>
#define JIT_SPAN 0x20000000ull     /* 512 MB de direcciones para A y otros tantos para B */
extern uintptr_t g_jit_base;       /* principio de A */
#define JIT_IN(p) ((uintptr_t)(p) - g_jit_base < JIT_SPAN)
#define JIT_W(p)  ((void *)((uintptr_t)(p) + (JIT_IN(p) ? JIT_SPAN : 0)))

/* Registros del hilo que fallo (los llena excp.s; el emulador puede cambiarlos). */
typedef struct {
    uint64_t x[31];                /* x30 = lr */
    uint64_t sp, pc;
    uint64_t far;
    uint32_t esr, error_desc;
    uint32_t pstate, pad;
    __uint128_t q[32];
} FaultRegs;

uintptr_t jit_mem_base(void);                    /* aparta las direcciones si falta; 0 = no se puede */
void *jit_mem_alloc(size_t size);               /* paginas en cero; NULL si no hay */
void jit_mem_sync(void *a, size_t size);        /* codigo nuevo visible para la CPU */
/* Fallo por escribir en A: hace la escritura en B y avanza el pc. 1 = resuelto. */
int jit_emulate_store(FaultRegs *r);
/* Lo que llama excp.s: escritura del JIT, vuelta de una senal o SIGSEGV para el juego. 0 = error de verdad. */
int fault_fix(FaultRegs *r);
