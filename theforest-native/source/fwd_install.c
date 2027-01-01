/* Forwarder de Payback 3 en el menu HOME, instalado por el propio NRO la primera vez (igual que FH2).
   El instalador (forwarder/source/forwarder.c) es el del repo autorun de NXMASTER-Ascencion H.O, portado de sphaira
   (src/owo.cpp, ISC, TotalJustice); el cargador es nx-hbloader (ISC). Desde el icono el juego abre como aplicacion,
   con los 4 nucleos (main.npdm: highest_cpu_id 3) y toda la memoria.
   sdmc:/switch/payback3/opciones.ini con la linea forwarder=0 -> no se instala. */
#include <switch.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "forwarder.h"
#include "log.h"

extern const unsigned char payback_forwarder_icon[];
extern const size_t payback_forwarder_icon_size;
extern char **__system_argv;
extern int __system_argc;

static void linea(const char *l) { plog("forwarder: %s", l); }

static int apagado(void) {
    FILE *f = fopen("sdmc:/switch/theforest-native/opciones.ini", "rb");
    int off = 0;
    if (!f) return 0;
    char l[128];
    while (fgets(l, sizeof l, f)) if (!strncmp(l, "forwarder=", 10)) off = atoi(l + 10) == 0;
    fclose(f);
    return off;
}

static void aviso(const char *corto, const char *largo) {
    ErrorSystemConfig c;
    if (R_SUCCEEDED(errorSystemCreate(&c, corto, largo))) errorSystemShow(&c);
}

void fwd_revisar(void) {
    u64 mask = 0;
    svcGetInfo(&mask, InfoType_CoreMask, CUR_PROCESS_HANDLE, 0);
    plog("nucleos del proceso: 0x%llx (0xf = los 4)", (unsigned long long)mask);
    if (apagado()) { plog("forwarder: opciones.ini forwarder=0, no se revisa"); return; }
    char nro[512] = "sdmc:/switch/TheForest-NX-native.nro";
    if (__system_argc > 0 && __system_argv && __system_argv[0]) {
        const char *a = __system_argv[0];
        size_t n = strlen(a);
        if (n > 4 && n < sizeof nro - 8 && !strcmp(a + n - 4, ".nro")) {
            if (!strncmp(a, "sdmc:/", 6)) snprintf(nro, sizeof nro, "%s", a);
            else if (a[0] == '/') snprintf(nro, sizeof nro, "sdmc:%s", a);
        }
    }
    unsigned long long tid = wine_nx_forwarder_title_id(nro, NULL);
    bool inst = false;
    if (R_SUCCEEDED(nsInitialize())) {
        if (R_FAILED(nsIsAnyApplicationEntityInstalled(tid, &inst))) inst = false;
        nsExit();
    }
    plog("forwarder %016llx para %s: %s", tid, nro, inst ? "ya instalado" : "no instalado");
    if (inst) return;
    struct wine_nx_forwarder r;
    memset(&r, 0, sizeof r);
    r.nro_path = nro;
    r.name = "The Forest NX";
    r.author = "Ascencion H.O y su equipo";
    r.icon = payback_forwarder_icon;
    r.icon_size = payback_forwarder_icon_size;
    wine_nx_forwarder_report = linea;
    const char *paso = NULL;
    unsigned rc = wine_nx_forwarder_install(&r, &paso);
    plog("forwarder instalado: rc=0x%x %s", rc, rc && paso ? paso : "");
    if (rc == 0)
        aviso("The Forest NX se instalo en el menu HOME.",
              "The Forest NX ya tiene su icono en el menu HOME.\n\n"
              "Cierra y abrelo desde ese icono: asi usa los 4 nucleos del CPU y toda la memoria.\n\n"
              "(opciones.ini: forwarder=0 para no instalarlo)");
    else {
        char l[256];
        snprintf(l, sizeof l, "No se pudo instalar el icono en el menu HOME (rc=0x%x, paso: %s).\nSigue normal.", rc, paso ? paso : "?");
        aviso("The Forest NX: no se instalo el forwarder.", l);
    }
}
