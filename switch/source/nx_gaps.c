/*
 * Huecos de newlib que el driver NVK de mesa espera y libnx no trae.
 * (Ver NX_NOTES de nxvk: sysconf/getrandom/posix_memalign.)
 * posix_memalign y sysconf ya los trae newlib/libnx; aqui solo getrandom/getentropy.
 */
#include <stddef.h>
#include <errno.h>
#include <sys/types.h>
#include <switch.h>

ssize_t getrandom(void *buf, size_t buflen, unsigned int flags) {
    (void)flags;
    randomGet(buf, buflen);   /* CSPRNG de libnx */
    return (ssize_t)buflen;
}

int getentropy(void *buf, size_t buflen) {
    if (buflen > 256) { errno = EIO; return -1; }
    randomGet(buf, buflen);
    return 0;
}
