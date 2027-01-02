/* Resolver de TLSDESC (AArch64). El codigo del juego llama:
     blr x_desc   ; x0 = &descriptor
   y debe devolver en x0 el desplazamiento desde TPIDR_EL0 hasta la variable, tocando SOLO x0
   (y preservando los flags y el resto de registros, como pide la ABI de TLSDESC).

   Antes devolviamos descriptor[1] directo (offset desde tp), lo que exige que el hilo tenga su
   bloque TLS en TPIDR_EL0 + tls_boff. Los hilos creados por NVK/libnx no pasan por
   compat_tls_setup y no tienen ese bloque, asi que el acceso se salia y crasheaba. Ahora el
   calculo real lo hace tlsdesc_resolve() en C (maneja hilos ajenos con un bloque de respaldo).
   Guardamos x1-x18, x30 y NZCV porque la llamada en C puede tocarlos. */
.text
.balign 4
.global tlsdesc_resolver
.type tlsdesc_resolver, %function
tlsdesc_resolver:
    stp x29, x30, [sp, #-0xb0]!
    mov x29, sp
    stp x1,  x2,  [sp, #0x10]
    stp x3,  x4,  [sp, #0x20]
    stp x5,  x6,  [sp, #0x30]
    stp x7,  x8,  [sp, #0x40]
    stp x9,  x10, [sp, #0x50]
    stp x11, x12, [sp, #0x60]
    stp x13, x14, [sp, #0x70]
    stp x15, x16, [sp, #0x80]
    stp x17, x18, [sp, #0x90]
    mrs x1, nzcv
    str x1, [sp, #0xa0]
    bl tlsdesc_resolve            /* x0 = &descriptor (argumento); devuelve el offset en x0 */
    ldr x1, [sp, #0xa0]
    msr nzcv, x1
    ldp x1,  x2,  [sp, #0x10]
    ldp x3,  x4,  [sp, #0x20]
    ldp x5,  x6,  [sp, #0x30]
    ldp x7,  x8,  [sp, #0x40]
    ldp x9,  x10, [sp, #0x50]
    ldp x11, x12, [sp, #0x60]
    ldp x13, x14, [sp, #0x70]
    ldp x15, x16, [sp, #0x80]
    ldp x17, x18, [sp, #0x90]
    ldp x29, x30, [sp], #0xb0
    ret
.size tlsdesc_resolver, .-tlsdesc_resolver
