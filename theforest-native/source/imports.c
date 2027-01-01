/* Tabla de imports del juego. La lista sale de import_list.inc (generado). Solo se usan DIRECCIONES: por eso las funciones
   se declaran como void f(void), sin incluir cabeceras de libc. */
#include "imports.h"
#include <string.h>


#ifdef HOST_TEST
#define PASS(n) { #n, (void *)1 },
#define COMPAT(n) { #n, (void *)1 },
#define ALIAS(n, t) { #n, (void *)1 },
#define DATA(n, s) { #n, (void *)1 },
#else
#define PASS(n) extern char imp_##n[] __asm__(#n);
#define COMPAT(n) extern char imp_##n[] __asm__("compat_" #n);
#define ALIAS(n, t) extern char imp_##n[] __asm__(#t);
#define DATA(n, s) extern char imp_##n[] __asm__(#s);
#include "import_list.inc"
#undef PASS
#undef COMPAT
#undef ALIAS
#undef DATA
#define PASS(n) { #n, (void *)imp_##n },
#define COMPAT(n) { #n, (void *)imp_##n },
#define ALIAS(n, t) { #n, (void *)imp_##n },
#define DATA(n, s) { #n, (void *)imp_##n },
#endif

typedef struct { const char *name; void *addr; } Imp;
static const Imp k_imps[] = {
#include "import_list.inc"
};

void *imports_resolve(const char *name) {
    for (unsigned i = 0; i < sizeof k_imps / sizeof k_imps[0]; i++)
        if (!strcmp(k_imps[i].name, name)) return k_imps[i].addr;
    return NULL;
}
int imports_count(void) { return (int)(sizeof k_imps / sizeof k_imps[0]); }
