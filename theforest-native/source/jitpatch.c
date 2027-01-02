/* Escrituras de codigo sin excepcion. Emular cada escritura (excp.s) tiene un hueco sin arreglo: si otro hilo esta en una
   excepcion, el kernel deja esperando al segundo y le pierde q0-q7/q16-q31; Mono lleva pares de instrucciones en un registro
   d y salia codigo con dos instrucciones en blanco. Cada escritura de las partes de libmain que generan codigo pasa por un
   desvio: si la base cae en la cara ejecutable (A), escribe en la otra (B = A + 512 MB); si no, queda igual. */
#include <stdint.h>
#include <string.h>
#include "jitpatch.h"
static int64_t sx(uint32_t v, int b) { return (int64_t)((uint64_t)v << (64 - b)) >> (64 - b); }
/* base de la escritura y cuanto avanza (post/pre); -1 = no es una escritura que se sepa desviar */
static int store_base(uint32_t x, int64_t *wb) {
    int rn = (x >> 5) & 31, V = (x >> 26) & 1, sz = x >> 30, rt = x & 31, rt2 = (x >> 10) & 31;
    *wb = 0;
    if (rn == 31 || rn == 16 || rn == 17) return -1;
    if ((x & 0x3a000000) == 0x28000000) {                       /* STP */
        if (x & (1u << 22) || sz == 3 || (!V && sz == 1)) return -1;
        if (!V && (rt == 16 || rt == 17 || rt2 == 16 || rt2 == 17)) return -1;
        int m = (x >> 23) & 3; if (m == 1 || m == 3) *wb = sx((x >> 15) & 0x7f, 7) * (V ? 4 << sz : sz ? 8 : 4);
        return rn;
    }
    if ((x & 0x3a000000) == 0x38000000) {                       /* STR */
        int opc = (x >> 22) & 3;
        if (!(opc == 0 || (V && sz == 0 && opc == 2))) return -1;
        if (!V && (rt == 16 || rt == 17)) return -1;
        if (x & (1u << 24)) return rn;
        if (!(x & (1u << 21))) { int m = (x >> 10) & 3; if (m == 1 || m == 3) *wb = sx((x >> 12) & 0x1ff, 9); return rn; }
        if (((x >> 10) & 3) != 2) return -1;
        int rm = (x >> 16) & 31; return rm == 16 || rm == 17 ? -1 : rn;
    }
    return -1;
}
/* arma el desvio en c[16]; 'back' = distancia en bytes de c[0] a la instruccion siguiente a la original. 1 = listo */
int jit_store_stub(uint32_t op, uint64_t jitbase, uint32_t *c, int64_t back) {
    int64_t wb; int rn = store_base(op, &wb);
    if (rn < 0) return 0;
    uint32_t n = (uint32_t)rn << 5;
    c[0] = 0xA9BF47F0u;                                  /* stp x16, x17, [sp, #-16]! */
    c[1] = 0x580001B1u;                                  /* ldr x17, c[14] */
    c[2] = 0xCB110010u | n;                              /* sub x16, xn, x17 */
    c[3] = 0xD35DFE10u;                                  /* lsr x16, x16, #29 */
    c[4] = 0xB50000F0u;                                  /* cbnz x16, c[11] */
    c[5] = 0xD2A40010u;                                  /* mov x16, #0x20000000 */
    c[6] = 0x8B100010u | n;                              /* add x16, xn, x16 */
    c[7] = (op & ~(31u << 5)) | (16u << 5);              /* la escritura, por la otra cara */
    c[8] = wb > 0 ? 0x91000000u | (uint32_t)wb << 10 | n | (uint32_t)rn : wb < 0 ? 0xD1000000u | (uint32_t)-wb << 10 | n | (uint32_t)rn : 0xD503201Fu;
    c[9] = 0xA8C147F0u;                                  /* ldp x16, x17, [sp], #16 */
    c[10] = 0x14000000u | ((uint32_t)((back - 40) >> 2) & 0x3FFFFFFu);
    c[11] = 0xA8C147F0u;
    c[12] = op;
    c[13] = 0x14000000u | ((uint32_t)((back - 52) >> 2) & 0x3FFFFFFu);
    memcpy(&c[14], &jitbase, 8);
    return 1;
}
