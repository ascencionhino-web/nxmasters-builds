#include "loader.h"
#include "jitpatch.h"
#include "elf64.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UP(x, a) (((x) + (a) - 1) & ~((uint64_t)(a) - 1))

static int fail(char *err, size_t n, const char *fmt, ...);
#include "tls_mod.h"
void plog(const char *fmt, ...);

/* Desplazamiento de un simbolo TLS dentro del template (.tdata/.tbss). Para reloc locales (si==0) va en el addend. */
static int tls_symoff(SoImage *so, uint32_t si, uint64_t *out, char *err, size_t errn) {
    if (si == 0) { *out = 0; return 0; }
    if (si >= so->nsyms) return fail(err, errn, "simbolo TLS %u fuera de la tabla", si);
    const E64_Sym *s = (const E64_Sym *)(so->rw + so->symtab) + si;
    *out = s->st_value;   /* para STT_TLS, st_value = offset dentro del bloque TLS */
    return 0;
}

static int fail(char *err, size_t n, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(err, n, fmt, ap);
    va_end(ap);
    return -1;
}

/* una direccion virtual del juego, [v, v+n), cabe dentro de la imagen */
static int fits(const SoImage *so, uint64_t v, uint64_t n) { return v <= so->span && n <= so->span - v; }

uint64_t so_stub_new(SoImage *so, const char *label) {
    if (so->active || so->nstub >= SO_STUB_MAX) return 0;
    int idx = so->nstub++;
    uint32_t *code = (uint32_t *)(so->rw + so->stub_off + (size_t)idx * SO_STUB_SIZE);
    code[0] = 0xD2800000u | ((uint32_t)idx << 5);   /* movz x0, #idx           */
    code[1] = 0x58000070u;                          /* ldr  x16, [pc, #12]     (la direccion de trap, mas abajo) */
    code[2] = 0xD61F0200u;                          /* br   x16                */
    code[3] = 0xD503201Fu;                          /* nop                     */
    uint64_t t = (uint64_t)(uintptr_t)so->trap;
    memcpy(&code[4], &t, 8);
    so->stub_name[idx] = strdup(label);
    return so->base + so->stub_off + (uint64_t)idx * SO_STUB_SIZE;
}

/* valor (direccion) de un simbolo: del propio .so, de nuestros imports, o un stub que avisa */
static int sym_value(SoImage *so, uint32_t si, uint64_t *out, char *err, size_t errn) {
    if (si == 0) { *out = 0; return 0; }
    if (si >= so->nsyms) return fail(err, errn, "simbolo %u fuera de la tabla (%zu)", si, so->nsyms);
    if (so->symdone[si]) { *out = so->symval[si]; return 0; }
    const E64_Sym *s = (const E64_Sym *)(so->rw + so->symtab) + si;
    uint64_t v = 0;
    if (s->st_shndx != 0) {
        v = so->base + s->st_value;
        so->n_local++;
    } else {
        if (s->st_name >= so->strsz) return fail(err, errn, "nombre de simbolo %u fuera de la tabla", si);
        const char *name = (const char *)(so->rw + so->strtab) + s->st_name;
        void *a = so->res ? so->res(name) : NULL;
        if (a) { v = (uint64_t)(uintptr_t)a; so->n_import_real++; }
        else if ((s->st_info >> 4) == E64_STB_WEAK) { v = 0; so->n_weak0++; }
        else {
            v = so_stub_new(so, name);
            if (!v) return fail(err, errn, "demasiados imports sin implementar (maximo %d)", SO_STUB_MAX);
            so->n_import_stub++;
        }
    }
    so->symval[si] = v; so->symdone[si] = 1;
    *out = v;
    return 0;
}

static int do_rela(SoImage *so, uint64_t tab, uint64_t sz, int is_plt, char *err, size_t errn) {
    if (!sz) return 0;
    if (!fits(so, tab, sz)) return fail(err, errn, "tabla de relocaciones fuera de la imagen");
    const E64_Rela *r = (const E64_Rela *)(so->rw + tab);
    for (size_t i = 0; i < sz / sizeof(E64_Rela); i++, r++) {
        uint32_t type = (uint32_t)(r->r_info & 0xffffffffu), si = (uint32_t)(r->r_info >> 32);
        if (type == E64_R_AARCH64_NONE) continue;
        if (!fits(so, r->r_offset, 8)) return fail(err, errn, "relocacion %zu (+0x%llx) fuera de la imagen", i, (unsigned long long)r->r_offset);
        uint64_t *where = (uint64_t *)(so->rw + r->r_offset), s = 0;
        switch (type) {
        case E64_R_AARCH64_ABS64:
            if (sym_value(so, si, &s, err, errn)) return -1;
            *where = s + (uint64_t)r->r_addend; so->n_abs64++; break;
        case E64_R_AARCH64_GLOB_DAT:
            if (sym_value(so, si, &s, err, errn)) return -1;
            *where = s + (uint64_t)r->r_addend; so->n_glob++; break;
        case E64_R_AARCH64_JUMP_SLOT:
            if (sym_value(so, si, &s, err, errn)) return -1;
            *where = s; so->n_jump++; break;
        case E64_R_AARCH64_RELATIVE:
            *where = so->base + (uint64_t)r->r_addend; so->n_rel++; break;
        case E64_R_AARCH64_TLS_TPREL64: {   /* offset desde TPIDR_EL0 */
            uint64_t o; if (tls_symoff(so, si, &o, err, errn)) return -1;
            *where = so->tls_boff + o + (uint64_t)r->r_addend; so->n_tls++; break; }
        case E64_R_AARCH64_TLS_DTPMOD64:    /* un solo modulo */
            *where = 1; so->n_tls++; break;
        case E64_R_AARCH64_TLS_DTPREL64: {  /* offset dentro del bloque del modulo */
            uint64_t o; if (tls_symoff(so, si, &o, err, errn)) return -1;
            *where = o + (uint64_t)r->r_addend; so->n_tls++; break; }
        case E64_R_AARCH64_TLSDESC: {       /* descriptor de 16 bytes: [resolver][offset desde TP] */
            if (!fits(so, r->r_offset, 16)) return fail(err, errn, "TLSDESC %zu fuera de la imagen", i);
            uint64_t o; if (tls_symoff(so, si, &o, err, errn)) return -1;
            where[0] = (uint64_t)(uintptr_t)tlsdesc_resolver;
            where[1] = so->tls_boff + o + (uint64_t)r->r_addend;
            so->n_tls++; break; }
        default:
            return fail(err, errn, "tipo de relocacion %u no soportado (en %s, indice %zu)", type, is_plt ? ".rela.plt" : ".rela.dyn", i);
        }
        so->n_rela++;
    }
    return 0;
}

/* RELR: una direccion (par) y luego mapas de 63 palabras (impares); a cada palabra se le suma la base */
static int do_relr(SoImage *so, uint64_t tab, uint64_t sz, char *err, size_t errn) {
    if (!sz) return 0;
    if (!fits(so, tab, sz)) return fail(err, errn, "tabla RELR fuera de la imagen");
    const uint64_t *e = (const uint64_t *)(so->rw + tab);
    uint64_t where = 0;
    for (size_t i = 0; i < sz / 8; i++) {
        uint64_t v = e[i];
        if ((v & 1) == 0) {
            if (!fits(so, v, 8)) return fail(err, errn, "RELR: direccion 0x%llx fuera de la imagen", (unsigned long long)v);
            *(uint64_t *)(so->rw + v) += so->base; so->n_relr++;
            where = v + 8;
        } else {
            uint64_t bits = v >> 1;
            for (unsigned k = 0; bits; bits >>= 1, k++)
                if (bits & 1) {
                    uint64_t a = where + (uint64_t)k * 8;
                    if (!fits(so, a, 8)) return fail(err, errn, "RELR: palabra 0x%llx fuera de la imagen", (unsigned long long)a);
                    *(uint64_t *)(so->rw + a) += so->base; so->n_relr++;
                }
            where += 63 * 8;
        }
    }
    return 0;
}

int so_begin(SoImage *so, const uint8_t *file, size_t len, SoResolver res, void *trap, char *err, size_t errn) {
    memset(so, 0, sizeof *so);
    so->res = res; so->trap = trap;
    if (len < sizeof(E64_Ehdr)) return fail(err, errn, "archivo demasiado chico");
    const E64_Ehdr *eh = (const E64_Ehdr *)file;
    if (memcmp(eh->e_ident, "\x7f" "ELF", 4) || eh->e_ident[4] != 2 || eh->e_ident[5] != 1)
        return fail(err, errn, "no es un ELF de 64 bits little-endian");
    if (eh->e_machine != 183 || eh->e_type != 3) return fail(err, errn, "no es un .so AArch64 (machine %u, type %u)", eh->e_machine, eh->e_type);
    if (eh->e_phentsize != sizeof(E64_Phdr) || eh->e_phoff > len || (uint64_t)eh->e_phnum * sizeof(E64_Phdr) > len - eh->e_phoff)
        return fail(err, errn, "tabla de program headers invalida");
    const E64_Phdr *ph = (const E64_Phdr *)(file + eh->e_phoff);

    uint64_t hi = 0, dyn = 0, dynsz = 0, tls_al = 1;
    for (int i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type == E64_PT_DYNAMIC) dyn = ph[i].p_vaddr, dynsz = ph[i].p_memsz;
        if (ph[i].p_type == E64_PT_TLS) {
            so->tls_vaddr = ph[i].p_vaddr; so->tls_filesz = ph[i].p_filesz; so->tls_memsz = ph[i].p_memsz;
            tls_al = ph[i].p_align ? ph[i].p_align : 1;
        }
        if (ph[i].p_type != E64_PT_LOAD) continue;
        if (ph[i].p_filesz > ph[i].p_memsz || ph[i].p_offset > len || ph[i].p_filesz > len - ph[i].p_offset)
            return fail(err, errn, "segmento %d fuera del archivo", i);
        if (ph[i].p_vaddr > (1ull << 30) || ph[i].p_memsz > (1ull << 30)) return fail(err, errn, "segmento %d demasiado grande", i);
        if (ph[i].p_vaddr + ph[i].p_memsz > hi) hi = ph[i].p_vaddr + ph[i].p_memsz;
    }
    if (!hi || !dyn) return fail(err, errn, "sin segmentos LOAD o sin DYNAMIC");
    so->span = (size_t)UP(hi, 0x1000);
    so->stub_off = so->span;
    so->total = (size_t)UP(so->span + (uint64_t)SO_STUB_MAX * SO_STUB_SIZE + (uint64_t)SO_WSTUB_MAX * 64, 0x1000);
    if (plat_image_alloc(&so->img, so->total, err, errn)) return -1;
    so->rw = (uint8_t *)so->img.rw; so->base = so->img.base;
    so->phdr = malloc((size_t)eh->e_phnum * sizeof(E64_Phdr));
    if (!so->phdr) return fail(err, errn, "sin memoria para los program headers");
    memcpy(so->phdr, ph, (size_t)eh->e_phnum * sizeof(E64_Phdr)); so->phnum = eh->e_phnum;

    /* segmentos: se copian y se anota el permiso de cada uno (por paginas) */
    for (int i = 0; i < eh->e_phnum; i++) {
        if (ph[i].p_type != E64_PT_LOAD) continue;
        memcpy(so->rw + ph[i].p_vaddr, file + ph[i].p_offset, ph[i].p_filesz);
        if (so->nsegs >= 15) return fail(err, errn, "demasiados segmentos");
        uint64_t a = ph[i].p_vaddr & ~0xfffull, b = UP(ph[i].p_vaddr + ph[i].p_memsz, 0x1000);
        for (int k = 0; k < so->nsegs; k++)
            if (a < so->segs[k].off + so->segs[k].size && so->segs[k].off < b)
                return fail(err, errn, "los segmentos %d y %d comparten una pagina: no se pueden separar los permisos", k, i);
        int prot = ((ph[i].p_flags & E64_PF_R) ? PLAT_R : 0) | ((ph[i].p_flags & E64_PF_W) ? PLAT_W : 0) | ((ph[i].p_flags & E64_PF_X) ? PLAT_X : 0);
        so->segs[so->nsegs++] = (SegPerm){a, b - a, prot};
    }
    so->segs[so->nsegs++] = (SegPerm){so->stub_off, so->total - so->stub_off, PLAT_R | PLAT_X};

    /* seccion dinamica */
    if (!fits(so, dyn, dynsz)) return fail(err, errn, "DYNAMIC fuera de la imagen");
    uint64_t rela = 0, relasz = 0, jmprel = 0, pltrelsz = 0, relr = 0, relrsz = 0, symend = ~0ull;
    uint64_t cand[8]; int ncand = 0;
    for (const E64_Dyn *d = (const E64_Dyn *)(so->rw + dyn); (uint8_t *)d < so->rw + dyn + dynsz && d->d_tag != E64_DT_NULL; d++) {
        switch (d->d_tag) {
        case E64_DT_SYMTAB: so->symtab = d->d_val; break;
        case E64_DT_STRTAB: so->strtab = d->d_val; cand[ncand++ % 8] = d->d_val; break;
        case E64_DT_STRSZ: so->strsz = d->d_val; break;
        case E64_DT_RELA: rela = d->d_val; break;
        case E64_DT_RELASZ: relasz = d->d_val; break;
        case E64_DT_JMPREL: jmprel = d->d_val; break;
        case E64_DT_PLTRELSZ: pltrelsz = d->d_val; break;
        case E64_DT_RELR: case E64_DT_ANDROID_RELR: relr = d->d_val; break;
        case E64_DT_RELRSZ: case E64_DT_ANDROID_RELRSZ: relrsz = d->d_val; break;
        case E64_DT_INIT_ARRAY: so->init_array = d->d_val; break;
        case E64_DT_INIT_ARRAYSZ: so->init_n = d->d_val / 8; break;
        case E64_DT_FINI_ARRAY: so->fini_array = d->d_val; break;
        case E64_DT_FINI_ARRAYSZ: so->fini_n = d->d_val / 8; break;
        case E64_DT_GNU_HASH: case E64_DT_VERSYM: case E64_DT_VERNEED: case E64_DT_HASH: cand[ncand++ % 8] = d->d_val; break;
        case E64_DT_ANDROID_REL: case E64_DT_ANDROID_RELA:
            return fail(err, errn, "este .so usa relocaciones empaquetadas APS2 (DT_ANDROID_REL/RELA): falta soportarlas");
        default: break;
        }
    }
    if (!so->symtab || !so->strtab || !so->strsz) return fail(err, errn, "faltan SYMTAB/STRTAB/STRSZ");
    for (int i = 0; i < ncand && i < 8; i++) if (cand[i] > so->symtab && cand[i] < symend) symend = cand[i];
    if (symend == ~0ull || !fits(so, so->symtab, 24) || symend > so->span) return fail(err, errn, "no pude calcular el tamano de la tabla de simbolos");
    so->nsyms = (size_t)((symend - so->symtab) / sizeof(E64_Sym));
    if (!fits(so, so->strtab, so->strsz)) return fail(err, errn, "STRTAB fuera de la imagen");

    so->symval = calloc(so->nsyms, sizeof(uint64_t));
    so->symdone = calloc(so->nsyms, 1);
    if (!so->symval || !so->symdone) return fail(err, errn, "sin memoria para la tabla de simbolos");

    /* Bloque TLS del modulo: se coloca en TPIDR_EL0 + tls_boff (despues de las ranuras bionic).
       Cada libreria recibe su propio tls_boff (tls_mod.c): si no, DXVK pisaba el de libmain. */
    if (so->tls_memsz) {
        so->tls_boff = tls_mod_reserve(so->tls_memsz, (size_t)tls_al);
        if (!so->tls_boff) return fail(err, errn, "el TLS no cabe (memsz 0x%zx, align 0x%llx)", so->tls_memsz, (unsigned long long)tls_al);
        plog("tls: memsz=0x%zx filesz=0x%zx align=0x%llx -> tp+0x%zx", so->tls_memsz, so->tls_filesz, (unsigned long long)tls_al, so->tls_boff);
    }

    if (do_relr(so, relr, relrsz, err, errn)) return -1;     /* primero las relativas: no dependen de simbolos */
    if (do_rela(so, rela, relasz, 0, err, errn)) return -1;
    if (do_rela(so, jmprel, pltrelsz, 1, err, errn)) return -1;

    /* mrs xN, cntvct_el0 (reloj virtual) esta bloqueado en Horizon: se cambia por cntpct_el0, que es el mismo reloj */
    int nclk = 0;
    for (int k = 0; k < so->nsegs; k++) {
        const SegPerm *sg = &so->segs[k];
        if (!(sg->prot & PLAT_X) || sg->off == so->stub_off) continue;
        uint32_t *w = (uint32_t *)(so->rw + sg->off);
        for (size_t i = 0; i < sg->size / 4; i++) if ((w[i] & ~31u) == 0xD53BE040u) { w[i] ^= 0x60; nclk++; }
    }
    if (nclk) plog("reloj cntvct -> cntpct: %d lugares", nclk);
    return 0;
}

int so_patch_svc(SoImage *so, void *entry) {
    int n = 0;
    for (int k = 0; k < so->nsegs; k++) {
        const SegPerm *sg = &so->segs[k];
        if (!(sg->prot & PLAT_X) || sg->off == so->stub_off) continue;
        for (uint64_t off = sg->off; off + 4 <= sg->off + sg->size && off + 4 <= so->span; off += 4) {
            uint32_t *w = (uint32_t *)(so->rw + off);
            if (*w != 0xD4000001u) continue;                     /* svc #0 */
            int ok = 0;
            for (int j = 1; j <= 8 && off >= sg->off + 4u * j; j++)
                if ((w[-j] & 0xFFE0001Fu) == 0x52800008u) { ok = 1; break; }   /* mov w8, #numero */
            if (!ok) continue;
            if (so->active || so->nstub >= SO_STUB_MAX) return -1;
            int idx = so->nstub++;
            uint64_t toff = so->stub_off + (uint64_t)idx * SO_STUB_SIZE;
            int64_t to = (int64_t)toff - (int64_t)off, back = (int64_t)(off + 4) - (int64_t)(toff + 16);
            if (to >= (1 << 27) || back < -(1 << 27)) return -1;
            uint32_t *c = (uint32_t *)(so->rw + toff);
            c[0] = 0xA9BF7BF0u;                                  /* stp  x16, x30, [sp, #-16]!  (el kernel no toca x16) */
            c[1] = 0x580000B0u;                                  /* ldr  x16, [pc, #20]  (entry, en c[6]) */
            c[2] = 0xD63F0200u;                                  /* blr  x16 */
            c[3] = 0xA8C17BF0u;                                  /* ldp  x16, x30, [sp], #16 */
            c[4] = 0x14000000u | ((uint32_t)(back >> 2) & 0x3FFFFFFu);   /* b    (instruccion siguiente al svc) */
            c[5] = 0xD503201Fu;                                  /* nop */
            uint64_t e = (uint64_t)(uintptr_t)entry; memcpy(&c[6], &e, 8);
            so->stub_name[idx] = strdup("svc");
            *w = 0x14000000u | ((uint32_t)(to >> 2) & 0x3FFFFFFu);      /* b trampolin */
            n++;
        }
    }
    return n;
}

int so_patch_writes(SoImage *so, uint64_t jitbase, uint64_t desde, uint64_t hasta) {
    int n = 0;
    if (so->active || !so->rw || hasta > so->span) return -1;
    for (uint64_t off = desde; off < hasta; off += 4) {
        uint32_t *w = (uint32_t *)(so->rw + off), c[16];
        if (so->nwstub >= SO_WSTUB_MAX) return -1;
        uint64_t toff = so->stub_off + (uint64_t)SO_STUB_MAX * SO_STUB_SIZE + (uint64_t)so->nwstub * 64;
        if (!jit_store_stub(*w, jitbase, c, (int64_t)(off + 4) - (int64_t)toff)) continue;
        memcpy(so->rw + toff, c, sizeof c);
        *w = 0x14000000u | ((uint32_t)(((int64_t)toff - (int64_t)off) >> 2) & 0x3FFFFFFu);
        so->nwstub++; n++;
    }
    return n;
}

/* Codigo nuevo (JIT) visto por todos los nucleos. "dc"/"ic" solo quedan completos con un "dsb" en el MISMO nucleo: si el
   kernel mueve el hilo entre medio, otro nucleo puede ejecutar codigo viejo (instruccion invalida, a veces). Horizon lo
   cubre solo si el hilo lo avisa con el byte +0x104 de su TLS de sistema (igual que armDCacheFlush de libnx): cada dc/ic
   del mod pasa por un trampolin que lo pone en 1 y el isb del final lo regresa a 0. */
int so_patch_cache(SoImage *so) {
    int n = 0;
    for (int k = 0; k < so->nsegs; k++) {
        const SegPerm *sg = &so->segs[k];
        if (!(sg->prot & PLAT_X) || sg->off == so->stub_off) continue;
        uint64_t fin = sg->off + sg->size, hasta = 0;
        if (fin > so->span) fin = so->span;
        for (uint64_t off = sg->off; off + 4 <= fin; off += 4) {
            uint32_t *w = (uint32_t *)(so->rw + off), op = *w, r = op & ~31u;
            int dc = r == 0xD50B7B20u || r == 0xD50B7E20u, ic = r == 0xD50B7520u, isb = op == 0xD5033FDFu && off < hasta;
            if (!dc && !ic && !isb) continue;
            if (so->active || so->nstub >= SO_STUB_MAX) return -1;
            int idx = so->nstub++;
            uint64_t toff = so->stub_off + (uint64_t)idx * SO_STUB_SIZE;
            int64_t to = (int64_t)toff - (int64_t)off, back = (int64_t)(off + 4) - (int64_t)(toff + 24);
            if (to >= (1 << 27) || back < -(1 << 27)) return -1;
            uint32_t *c = (uint32_t *)(so->rw + toff);
            c[0] = 0xA9BF47F0u;                                  /* stp  x16, x17, [sp, #-16]! */
            c[1] = 0xD53BD070u;                                  /* mrs  x16, tpidrro_el0 */
            c[2] = isb ? 0x52800011u : 0x52800031u;              /* mov  w17, #0 / #1 */
            c[3] = 0x39041211u;                                  /* strb w17, [x16, #0x104] */
            c[4] = 0xA8C147F0u;                                  /* ldp  x16, x17, [sp], #16 */
            c[5] = op;                                           /* la instruccion original */
            c[6] = 0x14000000u | ((uint32_t)(back >> 2) & 0x3FFFFFFu);
            so->stub_name[idx] = strdup("cache");
            *w = 0x14000000u | ((uint32_t)(to >> 2) & 0x3FFFFFFu);
            if (ic) hasta = off + 16 * 4;
            if (isb) hasta = 0;
            n++;
        }
    }
    return n;
}

/* Cambia el "bl" en +off (si es el esperado) por un bl a un trampolin que salta a entry (codigo nuestro, lejos). */
static int patch_far(SoImage *so, uint64_t off, uint32_t expect, void *entry, uint32_t opc);
int so_patch_bl(SoImage *so, uint64_t off, uint32_t expect, void *entry) { return patch_far(so, off, expect, entry, 0x94000000u); }
int so_patch_b(SoImage *so, uint64_t off, uint32_t expect, void *entry) { return patch_far(so, off, expect, entry, 0x14000000u); }
static int patch_far(SoImage *so, uint64_t off, uint32_t expect, void *entry, uint32_t opc) {
    if (so->active || !so->rw || off + 4 > so->span || so->nstub >= SO_STUB_MAX) return -1;
    uint32_t *w = (uint32_t *)(so->rw + off);
    if (*w != expect) return 0;
    int idx = so->nstub++;
    uint64_t toff = so->stub_off + (uint64_t)idx * SO_STUB_SIZE;
    int64_t to = (int64_t)toff - (int64_t)off;
    if (to >= (1 << 27) || to < -(1 << 27)) return -1;
    uint32_t *c = (uint32_t *)(so->rw + toff);
    c[0] = 0x58000050u;                                  /* ldr x16, [pc, #8] */
    c[1] = 0xD61F0200u;                                  /* br  x16 */
    uint64_t e = (uint64_t)(uintptr_t)entry; memcpy(&c[2], &e, 8);
    so->stub_name[idx] = strdup(opc == 0x94000000u ? "bl" : "b");
    *w = opc | ((uint32_t)(to >> 2) & 0x3FFFFFFu);
    return 1;
}

int so_patch_word(SoImage *so, uint64_t off, uint32_t expect, uint32_t val) {
    if (so->active || !so->rw || off + 4 > so->span) return -1;
    uint32_t *w = (uint32_t *)(so->rw + off);
    if (*w != expect) return 0;
    *w = val;
    return 1;
}

int so_activate(SoImage *so, char *err, size_t errn) {
    if (so->active) return 0;
    if (plat_image_activate(&so->img, so->segs, so->nsegs, err, errn)) return -1;
    so->active = 1;
    if (so->tls_memsz && tls_mod_ready(so->tls_boff, (const void *)(uintptr_t)(so->base + so->tls_vaddr), so->tls_filesz))
        return fail(err, errn, "demasiadas librerias con TLS");
    so->rw = NULL;
    free(so->symval); free(so->symdone);
    so->symval = NULL; so->symdone = NULL;
    return 0;
}

void *so_find(const SoImage *so, const char *name) {
    if (!so->active && so->rw == NULL) return NULL;
    const uint8_t *img = so->active ? (const uint8_t *)(uintptr_t)so->base : so->rw;
    const E64_Sym *s = (const E64_Sym *)(img + so->symtab);
    for (size_t i = 1; i < so->nsyms; i++)
        if (s[i].st_shndx != 0 && s[i].st_name < so->strsz && !strcmp((const char *)(img + so->strtab) + s[i].st_name, name))
            return (void *)(uintptr_t)(so->base + s[i].st_value);
    return NULL;
}
