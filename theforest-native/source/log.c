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
    mutexLock(&g_log_mtx);
    if (g_log) {
        fputs(buf, g_log); fputc('\n', g_log); fflush(g_log);
        /* fsync (que la SD guarde tambien el tamano del archivo) como mucho cada 300 ms: sin esto, si el proceso muere,
           se pierde el final del log */
        static u64 last;
        u64 now = armTicksToNs(armGetSystemTick());
        if (now - last > 300000000ull) { fsync(g_log_fd); last = now; }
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
    if (g_log_fd >= 0) { write(g_log_fd, buf, n); fsync(g_log_fd); }
    if (locked) mutexUnlock(&g_log_mtx);
}
