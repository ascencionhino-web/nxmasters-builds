/* Prueba en la PC (no ejecuta nada del juego): carga el .so, aplica todas las relocaciones y vuelca la imagen
   para compararla con tools/crosscheck.py. Uso: host_test libpayback3.so imagen.bin */
#include "../source/loader.h"
#include "../source/imports.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void trap(uint64_t i) { (void)i; }
static void *null_res(const char *n) { (void)n; return NULL; }  /* modo "stubs": todo import es stub (para tools/emu_init.py) */

int main(int argc, char **argv) {
    if (argc < 3) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 2;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *buf = malloc(n);
    if (fread(buf, 1, n, f) != (size_t)n) return 2;
    fclose(f);
    SoImage so; char err[256] = "";
    int all = argc > 3 && !strcmp(argv[3], "stubs");
    if (so_begin(&so, buf, n, all ? null_res : imports_resolve, all ? (void *)0xDEAD0000ul : (void *)trap, err, sizeof err)) { printf("ERROR: %s\n", err); return 1; }
    printf("base=0x%llx span=0x%zx stub_off=0x%zx total=0x%zx nsyms=%zu\n", (unsigned long long)so.base, so.span, so.stub_off, so.total, so.nsyms);
    printf("rela=%zu (abs64 %zu, glob_dat %zu, jump_slot %zu, relative %zu) relr=%zu\n", so.n_rela, so.n_abs64, so.n_glob, so.n_jump, so.n_rel, so.n_relr);
    printf("simbolos: propios=%zu importados=%zu stubs=%zu debiles=%zu | init_array=%zu fini_array=%zu\n",
           so.n_local, so.n_import_real, so.n_import_stub, so.n_weak0, so.init_n, so.fini_n);
    printf("segmentos:\n");
    for (int i = 0; i < so.nsegs; i++) printf("  +0x%llx 0x%llx prot=%d\n", (unsigned long long)so.segs[i].off, (unsigned long long)so.segs[i].size, so.segs[i].prot);
    printf("svc redirigidos: %d\n", so_patch_svc(&so, (void *)0x5EC0000ul));
    FILE *o = fopen(argv[2], "wb"); fwrite(so.rw, 1, so.total, o); fclose(o);
    FILE *nm = fopen("/tmp/stubs.txt", "w");
    for (int i = 0; i < so.nstub; i++) fprintf(nm, "%d %s\n", i, so.stub_name[i]);
    fclose(nm);
    printf("init_array=0x%llx init_n=%zu stub_off=0x%zx\n", (unsigned long long)so.init_array, so.init_n, so.stub_off);
    printf("base de la prueba: %llu\n", (unsigned long long)so.base);
    return 0;
}
