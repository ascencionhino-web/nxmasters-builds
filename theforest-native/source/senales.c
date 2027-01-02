/* SIGSEGV para el codigo del juego. Mono lo usa para las NullReferenceException y su GC para tantear la memoria.
   El fallo llega por excp.s; aqui se arma en la pila del hilo lo mismo que pondria Android (siginfo + ucontext de arm64)
   y el hilo sigue en el manejador. Si el manejador vuelve, sig_tramp repone los registros (con los cambios que hizo). */
#include <string.h>
#include "jitmem.h"
#include "tls_mod.h"
#define SIGSEGV_ 11
#define SIGRET_FAR 0x7f5f5f5f0000ull
typedef struct { int flags, pad; void *handler; uint64_t mask; void *restorer; } BSigaction;
typedef struct { uint32_t magic, size, fpsr, fpcr; __uint128_t v[32]; } FpCtx;
typedef struct {
    uint64_t uc_flags, uc_link, ss_sp; int ss_flags, pad0; uint64_t ss_size, sigmask; uint8_t pad1[120]; uint64_t pad2;
    uint64_t fault_address, regs[31], sp, pc, pstate, pad3;
    union { FpCtx fp; uint8_t reserved[4096]; } __attribute__((aligned(16)));
} BUcontext;
typedef struct { uint8_t info[128]; BUcontext uc; } SigFrame;
_Static_assert(offsetof(BUcontext, sigmask) == 40 && offsetof(BUcontext, fault_address) == 176 && offsetof(BUcontext, pc) == 440 &&
               offsetof(BUcontext, fp) == 464 && sizeof(FpCtx) == 528 && offsetof(SigFrame, uc) == 128, "ucontext de bionic arm64");
static BSigaction g_act[65];
extern char sig_tramp[], sig_tramp_trap[];
#ifdef __SWITCH__
#include <switch.h>
#include "log.h"
#include "loader.h"
extern SoImage g_so;
static int stack_ok(uint64_t lo, uint64_t hi) {
    MemoryInfo mi; u32 pi;
    return R_SUCCEEDED(svcQueryMemory(&mi, &pi, lo)) && (mi.perm & Perm_Rw) == Perm_Rw && mi.addr + mi.size >= hi;
}
static uint64_t cur_tp(void) { uint64_t t; __asm__ volatile("mrs %0, tpidr_el0" : "=r"(t)); return t; }
static void note(const BUcontext *u) {
    static int n; int k = __atomic_fetch_add(&n, 1, __ATOMIC_RELAXED);
    if (k >= 24 && (k & 1023)) return;
    uint64_t b = g_so.base;
    plog_crash("[segv %d] pc=0x%llx (libmain+0x%llx) lr=+0x%llx far=0x%llx jit=%d", k, (unsigned long long)u->pc, (unsigned long long)(u->pc - b),
               (unsigned long long)(u->regs[30] - b), (unsigned long long)u->fault_address, JIT_IN(u->pc));
    if (k >= 8) return;
    if (k) {   /* el 0 es la prueba del GC de Mono: normal */
        for (int i = 0; i < 31; i += 6) plog_crash("    x%-2d %llx %llx %llx %llx %llx %llx", i, (unsigned long long)u->regs[i], i + 1 < 31 ? (unsigned long long)u->regs[i + 1] : 0ull, i + 2 < 31 ? (unsigned long long)u->regs[i + 2] : 0ull,
            i + 3 < 31 ? (unsigned long long)u->regs[i + 3] : 0ull, i + 4 < 31 ? (unsigned long long)u->regs[i + 4] : 0ull, i + 5 < 31 ? (unsigned long long)u->regs[i + 5] : 0ull);
        uint64_t l = u->regs[30];
        if (JIT_IN(l) && !(l & 3)) { const uint32_t *w = (const uint32_t *)(l - 32); plog_crash("    codigo antes de lr: %08x %08x %08x %08x %08x %08x %08x %08x", w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]); }
        for (int i = 0; i < 2; i++) {   /* objeto (x0) y su tabla */
            uint64_t o = u->regs[0]; if (i) { if (!stack_ok(o, o + 8)) break; o = *(const uint64_t *)o; }
            if (o < 0x10000 || (o & 7) || !stack_ok(o - 64, o + 32)) break;
            const uint64_t *q = (const uint64_t *)(o - 64);
            plog_crash("    en %llx-40: %llx %llx %llx %llx %llx %llx %llx %llx | %llx %llx", (unsigned long long)o, (unsigned long long)q[0], (unsigned long long)q[1], (unsigned long long)q[2], (unsigned long long)q[3], (unsigned long long)q[4], (unsigned long long)q[5], (unsigned long long)q[6], (unsigned long long)q[7], (unsigned long long)q[8], (unsigned long long)q[9]);
        }
    }
    uint64_t fp = u->regs[29], sp = u->sp;
    for (int i = 0; i < 8 && fp && !(fp & 7) && fp >= sp && fp - sp < (4u << 20); i++) {
        const uint64_t *f = (const uint64_t *)fp;
        plog_crash("    desde 0x%llx (+0x%llx)", (unsigned long long)f[1], (unsigned long long)(f[1] - b));
        if (f[0] <= fp) break;
        fp = f[0];
    }
}
#else
int stack_ok(uint64_t lo, uint64_t hi); uint64_t cur_tp(void);
static void note(const BUcontext *u) { (void)u; }
#endif

int compat_sigaction(int sig, const BSigaction *a, BSigaction *old) {
    if (sig < 1 || sig > 64) return -1;
    BSigaction o = g_act[sig];
    if (a) g_act[sig] = *a;
    if (old) *old = o;
    return 0;
}
/* Corre en la pila del hilo, ya fuera de la excepcion */
void sig_enter(int sig, void *info, BUcontext *u) {
    note(u);
    void (*h)(int, void *, void *) = (void (*)(int, void *, void *))g_act[sig].handler;
    if ((uintptr_t)h > 1) h(sig, info, u);
}
volatile unsigned g_jit_stores, g_jit_viejo;
/* de donde salen las escrituras que todavia se emulan (las excepciones van de una en una: no hace falta candado) */
uint64_t g_emu_pc[48]; unsigned g_emu_n[48];
static void anotar(uint64_t pc) {
    for (int i = 0; i < 48; i++) { if (!g_emu_pc[i]) g_emu_pc[i] = pc; if (g_emu_pc[i] == pc) { g_emu_n[i]++; return; } }
}
int fault_fix(FaultRegs *r) {
    uint32_t ec = r->esr >> 26; uint64_t pc0 = r->pc;
    if (ec == 0) {                                  /* instruccion invalida en codigo traducido: puede ser una copia vieja en la cache de este nucleo */
        static uint64_t ult; static int veces;
        if (!JIT_IN(r->pc)) return 0;
        if (r->pc != ult) { ult = r->pc; veces = 0; }
        if (++veces > 64) return 0;
#ifdef __aarch64__
        for (uint64_t a = r->pc & ~63ull, i = 0; i < 2; i++, a += 64) __asm__ volatile("dc civac, %0" :: "r"(a));
        __asm__ volatile("dsb ish");
        for (uint64_t a = r->pc & ~63ull, i = 0; i < 2; i++, a += 64) __asm__ volatile("ic ivau, %0" :: "r"(a));
        __asm__ volatile("dsb ish; isb");
#endif
        g_jit_viejo++;
        return 1;
    }
    if (ec == 0x24 && (r->esr & 0x40) && JIT_IN(r->far) && jit_emulate_store(r)) { g_jit_stores++; anotar(pc0); return 1; }
    if (r->far == SIGRET_FAR && r->pc == (uint64_t)(uintptr_t)sig_tramp_trap) {
        const BUcontext *u = (const BUcontext *)(uintptr_t)r->x[0];
        memcpy(r->x, u->regs, sizeof u->regs);
        r->sp = u->sp; r->pc = u->pc; r->pstate = (uint32_t)u->pstate;
        memcpy(r->q, u->fp.v, sizeof u->fp.v);
        return 1;
    }
    if ((uintptr_t)g_act[SIGSEGV_].handler <= 1) return 0;
    uint64_t tp = cur_tp();
    if (!tp || ((const uint64_t *)tp)[2] != TLS_MAGIC) return 0;          /* hilo que no es del juego */
    uint64_t at = (r->sp - 256 - sizeof(SigFrame)) & ~15ull;
    if ((r->sp & 15) || !stack_ok(at - 4096, r->sp)) return 0;            /* pila agotada: error de verdad */
    SigFrame *f = (SigFrame *)(uintptr_t)at;
    memset(f, 0, offsetof(SigFrame, uc) + offsetof(BUcontext, fp));
    int *si = (int *)f->info; si[0] = SIGSEGV_; si[2] = 1; memcpy(f->info + 16, &r->far, 8);   /* SEGV_MAPERR, si_addr */
    BUcontext *u = &f->uc;
    u->fault_address = r->far; memcpy(u->regs, r->x, sizeof u->regs); u->sp = r->sp; u->pc = r->pc; u->pstate = r->pstate;
    u->fp.magic = 0x46508001; u->fp.size = sizeof(FpCtx); memcpy(u->fp.v, r->q, sizeof u->fp.v);
    memset((uint8_t *)u->reserved + sizeof(FpCtx), 0, 16);                 /* fin de la lista */
    r->x[0] = SIGSEGV_; r->x[1] = (uint64_t)(uintptr_t)f->info; r->x[2] = (uint64_t)(uintptr_t)u;
    r->x[30] = (uint64_t)(uintptr_t)sig_tramp; r->sp = at; r->pc = (uint64_t)(uintptr_t)sig_enter;
    return 1;
}

/* Lo llama excp.s. Si el fallo quedo resuelto, no se vuelve directo: ver fx_resume. */
extern char fx_resume[];
_Static_assert(sizeof(FaultRegs) == 800 && offsetof(FaultRegs, sp) == 248 && offsetof(FaultRegs, pc) == 256 && offsetof(FaultRegs, q) == 288, "fx_resume");
int fault_entry(FaultRegs *r) {
    if (!fault_fix(r)) return 0;
    if (r->sp & 15) return 1;
    uint64_t at = r->sp - sizeof(FaultRegs) - 16, *fin = (uint64_t *)(uintptr_t)(r->sp - 16);
    fin[0] = r->x[0]; fin[1] = r->x[1];
    memcpy((void *)(uintptr_t)at, r, sizeof *r);
    r->x[0] = at; r->sp = at; r->pc = (uint64_t)(uintptr_t)fx_resume;   /* las banderas (pstate) las repone el kernel */
    return 1;
}
