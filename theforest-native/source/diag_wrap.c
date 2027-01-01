/* Si newlib o libnx terminan el proceso por su cuenta (abort interno, error fatal), se anota antes. */
#include <switch.h>
#include "log.h"
void __real___syscall_exit(int rc) __attribute__((noreturn));
void __wrap___syscall_exit(int rc) {
    plog_crash("!!! salida del proceso por newlib/libnx: codigo %d (lr=%p)", rc, __builtin_return_address(0));
    __real___syscall_exit(rc);
}
void __real_diagAbortWithResult(Result rc) __attribute__((noreturn));
void __wrap_diagAbortWithResult(Result rc) {
    plog_crash("!!! error fatal de libnx: 0x%x (modulo %u, codigo %u) lr=%p", rc, R_MODULE(rc), R_DESCRIPTION(rc), __builtin_return_address(0));
    __real_diagAbortWithResult(rc);
}
