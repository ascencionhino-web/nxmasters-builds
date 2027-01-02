/* Registro a sdmc:/switch/payback3/log.txt (se vacia a la SD en cada linea: sirve aunque la consola se cuelgue)
   y a la pantalla. La consola de libnx NO se puede tocar desde otros hilos mientras el principal hace
   consoleUpdate (cambia de framebuffer): los hilos del juego solo dejan sus lineas en una cola y el hilo
   principal las pinta (plog_pump). plog_crash escribe sin esperar candados, para el manejador de errores. */
#include "log.h"
#include <fcntl.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>
#include <switch.h>

FILE *g_log;
static int g_log_fd = -1;
static Mutex g_log_mtx;
/* Cada escritura en la SD cuesta decenas de ms: las lineas se juntan en memoria y el hilo principal las guarda cada medio
   segundo (plog_flush). plog_crash guarda primero lo pendiente. */
#define LOGB (256 * 1024)
static char g_b[LOGB]; static size_t g_bn; static int g_async; static unsigned g_lost;
static void volcar(void) {   /* con g_log_mtx */
    if (g_log_fd >= 0 && g_bn) { write(g_log_fd, g_b, g_bn); fsync(g_log_fd); }
    g_bn = 0;
}
static Mutex g_wr_mtx; static char g_b2[LOGB];
void plog_flush(void) {
    mutexLock(&g_wr_mtx);
    mutexLock(&g_log_mtx);
    g_async = 1; size_t n = g_bn; memcpy(g_b2, g_b, n); g_bn = 0;
    unsigned l = g_lost; g_lost = 0;
    mutexUnlock(&g_log_mtx);
    if (n && g_log_fd >= 0) { write(g_log_fd, g_b2, n); fsync(g_log_fd); }
    mutexUnlock(&g_wr_mtx);
    if (l) plog("(se perdieron %u lineas del log)", l);
}
#define QN 64
static char g_q[QN][160];
static unsigned g_qw, g_qr;

void plog_open(const char *path) {
    g_log = fopen(path, "w");
    /* (un segundo open() del mismo archivo para escribir lo rechaza el sistema de archivos: por eso plog_crash no
       escribia nada desde la 0.8. Se usa el mismo descriptor del FILE; plog vacia su buffer en cada linea) */
    if (g_log) g_log_fd = fileno(g_log);
}

static void put_screen(const char *s) {
    snprintf(g_q[g_qw % QN], sizeof g_q[0], "%s", s);
    g_qw++;
    if (g_qw - g_qr > QN) g_qr = g_qw - QN;
}

void plog(const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    static u64 t0; u64 now = armTicksToNs(armGetSystemTick());
    mutexLock(&g_log_mtx);
    if (!t0) t0 = now;
    if (g_log) {
        int lleno = 0;
        for (const char *p = buf; *p || p == buf; ) {      /* sin la linea vacia que dejan los mensajes del mod */
            size_t n = strcspn(p, "\n");
            if (n || p == buf) {
                if (g_bn + n + 16 > LOGB) { lleno = 1; break; }
                g_bn += (size_t)snprintf(g_b + g_bn, 16, "[%6.1f] ", (double)(now - t0) / 1e9);
                memcpy(g_b + g_bn, p, n); g_bn += n; g_b[g_bn++] = '\n';
            }
            p += n; if (*p) p++; else break;
        }
        if (lleno) g_lost++;
        if (!g_async) volcar();
    }
    put_screen(buf);
    mutexUnlock(&g_log_mtx);
}

/* Solo desde el hilo principal, antes de consoleUpdate. */
void plog_pump(void) {
    mutexLock(&g_log_mtx);
    while (g_qr != g_qw) { fputs(g_q[g_qr % QN], stdout); fputc('\n', stdout); g_qr++; }
    mutexUnlock(&g_log_mtx);
}

/* Para el manejador de errores: intenta el candado 300 ms y si no, escribe igual por el descriptor crudo. */
void plog_crash(const char *fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf - 1, fmt, ap);
    va_end(ap);
    if (n < 0) return;
    if (n > (int)sizeof buf - 2) n = sizeof buf - 2;
    buf[n++] = '\n';
    int locked = 0;
    for (int i = 0; i < 30 && !(locked = mutexTryLock(&g_log_mtx)); i++) svcSleepThread(10000000);
    int w = 0;
    for (int i = 0; i < 30 && !(w = mutexTryLock(&g_wr_mtx)); i++) svcSleepThread(10000000);   /* que no se encime con plog_flush */
    if (locked) volcar();
    if (w) mutexUnlock(&g_wr_mtx);
    if (g_log_fd >= 0) { write(g_log_fd, buf, n); fsync(g_log_fd); }
    if (locked) mutexUnlock(&g_log_mtx);
}
