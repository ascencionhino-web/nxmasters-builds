/* Emula las instrucciones de escritura que tocan la cara ejecutable (A) del JIT, escribiendo en la otra cara (B).
   Mono parchea su codigo en el sitio (pocas instrucciones por metodo); las copias grandes ya van por memcpy/memset. */
#include <string.h>
#include "jitmem.h"
uintptr_t g_jit_base = (uintptr_t)1 << 62;

static int64_t sx(uint64_t v, int bits) { return (int64_t)(v << (64 - bits)) >> (64 - bits); }
static uint64_t rx(const FaultRegs *r, int n) { return n == 31 ? 0 : r->x[n]; }
/* volatile: una sola escritura por dato, para que otro hilo no vea una instruccion a medias */
static void put(uintptr_t b, const void *src, unsigned n) {
    switch (n) {
    case 1: *(volatile uint8_t *)b = *(const uint8_t *)src; break;
    case 2: { uint16_t v; memcpy(&v, src, 2); *(volatile uint16_t *)b = v; break; }
    case 4: { uint32_t v; memcpy(&v, src, 4); *(volatile uint32_t *)b = v; break; }
    default: for (unsigned i = 0; i < n; i += 8) { uint64_t v; memcpy(&v, (const char *)src + i, 8); *(volatile uint64_t *)(b + i) = v; }
    }
}

int jit_emulate_store(FaultRegs *r) {
    uint32_t w = *(const uint32_t *)(uintptr_t)r->pc;
    int rt = w & 31, rn = (w >> 5) & 31, rt2 = (w >> 10) & 31, rm = (w >> 16) & 31, V = (w >> 26) & 1, sz = w >> 30;
    uint64_t base = rn == 31 ? r->sp : r->x[rn], addr = base, wb = base;
    unsigned n, cnt = 1;
    int status = -1;
    int reg[4] = { rt, rt2, 0, 0 };

    if ((w & 0x3a000000) == 0x28000000) {                      /* STP / STNP */
        if (w & (1u << 22) || sz == 3 || (!V && sz == 1)) return 0;
        n = V ? 4u << sz : sz ? 8 : 4; cnt = 2;
        int64_t imm = sx((w >> 15) & 0x7f, 7) * (int64_t)n;
        int idx = (w >> 23) & 3;                               /* 0 no temporal, 1 post, 2 offset, 3 pre */
        if (idx != 1) addr = base + (uint64_t)imm;
        if (idx & 1) wb = base + (uint64_t)imm;
    } else if ((w & 0x3a000000) == 0x38000000) {               /* STR y familia */
        int opc = (w >> 22) & 3;
        if (V && sz == 0 && opc == 2) n = 16; else if (opc == 0) n = 1u << sz; else return 0;
        if (w & (1u << 24)) addr = base + (uint64_t)((w >> 10) & 0xfff) * n;
        else if (!(w & (1u << 21))) {
            int64_t imm = sx((w >> 12) & 0x1ff, 9); int idx = (w >> 10) & 3;   /* 0 unscaled, 1 post, 2 unpriv, 3 pre */
            if (idx != 1) addr = base + (uint64_t)imm;
            if (idx & 1) wb = base + (uint64_t)imm;
        } else if (((w >> 10) & 3) == 2) {
            uint64_t o = rx(r, rm); int opt = (w >> 13) & 7;
            if (opt == 2) o = (uint32_t)o; else if (opt == 6) o = (uint64_t)(int64_t)(int32_t)o; else if (opt != 3 && opt != 7) return 0;
            unsigned lg = n == 16 ? 4 : (unsigned)sz;
            addr = base + (o << ((w >> 12) & 1 ? lg : 0));
        } else return 0;
    } else if ((w & 0x3f000000) == 0x08000000) {               /* STLR, STXR, STLXR, STXP */
        if (w & (1u << 22)) return 0;
        n = 1u << sz;
        if (w & (1u << 23)) { if (w & (1u << 21)) return 0; }
        else { status = rm; if (w & (1u << 21)) { if (sz < 2) return 0; cnt = 2; } }
    } else if ((w & 0xbf600000) == 0x0c000000) {               /* ST1 de 1 a 4 registros completos */
        switch ((w >> 12) & 15) { case 7: cnt = 1; break; case 10: cnt = 2; break; case 6: cnt = 3; break; case 2: cnt = 4; break; default: return 0; }
        n = (w >> 30) & 1 ? 16 : 8; V = 1;
        for (unsigned i = 0; i < 4; i++) reg[i] = (rt + (int)i) & 31;
        if (w & (1u << 23)) wb = base + (rm == 31 ? (uint64_t)n * cnt : r->x[rm]); else if (rm) return 0;
    } else return 0;

    if (!JIT_IN(addr) || !JIT_IN(addr + n * cnt - 1)) return 0;
    for (unsigned i = 0; i < cnt; i++) {
        uint64_t v = V ? 0 : rx(r, reg[i]);
        put((uintptr_t)addr + JIT_SPAN + i * n, V ? (const void *)&r->q[reg[i]] : (const void *)&v, n);
    }
    if (wb != base) { if (rn == 31) r->sp = wb; else r->x[rn] = wb; }
    if (status >= 0 && status != 31) r->x[status] = 0;         /* exclusiva: salio bien */
    r->pc += 4;
    return 1;
}
