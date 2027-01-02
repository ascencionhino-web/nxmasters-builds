/* Entrada de excepciones. Una escritura en la cara ejecutable del JIT se emula y el hilo sigue;
   un fallo de memoria del juego se le entrega como SIGSEGV (senales.c);
   cualquier otra cosa va al camino normal de libnx (copiado abajo), que escribe el error en el log.
   El kernel atiende una excepcion a la vez por proceso: g_fx y su pila no necesitan candado. */
.section .bss.jit_fx, "aw", %nobits
.balign 16
g_fx:       .skip 800
g_fx_stack: .skip 0x2000
g_fx_top:
.global g_fx_busy
.balign 4
g_fx_busy:  .skip 4
.section .text.__libnx_exception_entry, "ax", %progbits
.global __libnx_exception_entry
.type __libnx_exception_entry, %function
.align 2
__libnx_exception_entry:
    cbz x1, orig_exception_entry
    ldr w2, [x1, #108]              /* esr */
    lsr w3, w2, #26
    cmp w3, #0x24                   /* data abort de usuario */
    b.eq 2f
    cmp w3, #0x20                   /* instruction abort de usuario */
    b.eq 2f
    cbnz w3, orig_exception_entry   /* 0 = instruccion invalida */
2:
    adrp x2, g_fx_busy
    mov w3, #1
    str w3, [x2, #:lo12:g_fx_busy]   /* el GC no debe parar este hilo a medias */
    adrp x2, g_fx
    add x2, x2, #:lo12:g_fx
    ldp x3, x4, [x1, #0]
    stp x3, x4, [x2, #0]
    ldp x3, x4, [x1, #16]
    stp x3, x4, [x2, #16]
    ldp x3, x4, [x1, #32]
    stp x3, x4, [x2, #32]
    ldp x3, x4, [x1, #48]
    stp x3, x4, [x2, #48]
    ldr x3, [x1, #64]
    stp x3, x9, [x2, #64]
    stp x10, x11, [x2, #80]
    stp x12, x13, [x2, #96]
    stp x14, x15, [x2, #112]
    stp x16, x17, [x2, #128]
    stp x18, x19, [x2, #144]
    stp x20, x21, [x2, #160]
    stp x22, x23, [x2, #176]
    stp x24, x25, [x2, #192]
    stp x26, x27, [x2, #208]
    stp x28, x29, [x2, #224]
    ldr x3, [x1, #72]               /* lr */
    str x3, [x2, #240]
    ldp x3, x4, [x1, #80]           /* sp, pc */
    stp x3, x4, [x2, #248]
    ldr x3, [x1, #112]
    str x3, [x2, #264]
    ldr w3, [x1, #108]
    str w3, [x2, #272]
    str w0, [x2, #276]
    ldr w3, [x1, #96]
    str w3, [x2, #280]              /* pstate */
    add x3, x2, #288
    stp q0, q1, [x3, #0]
    stp q2, q3, [x3, #32]
    stp q4, q5, [x3, #64]
    stp q6, q7, [x3, #96]
    stp q8, q9, [x3, #128]
    stp q10, q11, [x3, #160]
    stp q12, q13, [x3, #192]
    stp q14, q15, [x3, #224]
    stp q16, q17, [x3, #256]
    stp q18, q19, [x3, #288]
    stp q20, q21, [x3, #320]
    stp q22, q23, [x3, #352]
    stp q24, q25, [x3, #384]
    stp q26, q27, [x3, #416]
    stp q28, q29, [x3, #448]
    stp q30, q31, [x3, #480]
    mov x19, x1
    mov x20, x0
    mov x21, sp
    mov x23, x2
    adrp x3, g_fx_top
    add x3, x3, #:lo12:g_fx_top
    mov sp, x3
    mov x0, x2
    bl fault_entry
    mov w22, w0
    mov sp, x21
    mov x2, x23
    add x3, x2, #288
    ldp q0, q1, [x3, #0]
    ldp q2, q3, [x3, #32]
    ldp q4, q5, [x3, #64]
    ldp q6, q7, [x3, #96]
    ldp q8, q9, [x3, #128]
    ldp q10, q11, [x3, #160]
    ldp q12, q13, [x3, #192]
    ldp q14, q15, [x3, #224]
    ldp q16, q17, [x3, #256]
    ldp q18, q19, [x3, #288]
    ldp q20, q21, [x3, #320]
    ldp q22, q23, [x3, #352]
    ldp q24, q25, [x3, #384]
    ldp q26, q27, [x3, #416]
    ldp q28, q29, [x3, #448]
    ldp q30, q31, [x3, #480]
    mov x1, x19
    mov x0, x20
    mov w5, w22
    adrp x3, g_fx_busy
    str wzr, [x3, #:lo12:g_fx_busy]
    cbz w5, 1f
    ldp x3, x4, [x2, #0]
    stp x3, x4, [x1, #0]
    ldp x3, x4, [x2, #16]
    stp x3, x4, [x1, #16]
    ldp x3, x4, [x2, #32]
    stp x3, x4, [x1, #32]
    ldp x3, x4, [x2, #48]
    stp x3, x4, [x1, #48]
    ldr x3, [x2, #64]
    str x3, [x1, #64]
    ldr x3, [x2, #240]
    str x3, [x1, #72]
    ldp x3, x4, [x2, #248]
    stp x3, x4, [x1, #80]
    ldr w3, [x2, #280]
    str w3, [x1, #96]
1:
    ldr x9, [x2, #72]
    ldp x10, x11, [x2, #80]
    ldp x12, x13, [x2, #96]
    ldp x14, x15, [x2, #112]
    ldp x16, x17, [x2, #128]
    ldp x18, x19, [x2, #144]
    ldp x20, x21, [x2, #160]
    ldp x22, x23, [x2, #176]
    ldp x24, x25, [x2, #192]
    ldp x26, x27, [x2, #208]
    ldp x28, x29, [x2, #224]
    cbz w5, orig_exception_entry
    mov w0, wzr
    svc 0x28                        /* svcReturnFromException(0): el hilo sigue */
    b .
.global g_fx_code_end
g_fx_code_end:
.size __libnx_exception_entry, .-__libnx_exception_entry

/* Vuelta al programa con TODOS los registros. El kernel no conserva q0-q7 y q16-q31 si hay cambio de hilo dentro de
   svcReturnFromException (para el es una llamada normal), y Mono lleva media direccion en d0 entre dos escrituras: salia
   codigo con basura. Por eso la excepcion regresa aqui, ya en modo normal, con sp = x0 = copia de los registros en la pila
   del hilo (fault_entry), y el salto final usa x18, que en Android esta reservado y libmain no usa. Sin tocar banderas. */
.global fx_resume
fx_resume:
    add x1, x0, #288
    ldp q0, q1, [x1, #0]
    ldp q2, q3, [x1, #32]
    ldp q4, q5, [x1, #64]
    ldp q6, q7, [x1, #96]
    ldp q8, q9, [x1, #128]
    ldp q10, q11, [x1, #160]
    ldp q12, q13, [x1, #192]
    ldp q14, q15, [x1, #224]
    ldp q16, q17, [x1, #256]
    ldp q18, q19, [x1, #288]
    ldp q20, q21, [x1, #320]
    ldp q22, q23, [x1, #352]
    ldp q24, q25, [x1, #384]
    ldp q26, q27, [x1, #416]
    ldp q28, q29, [x1, #448]
    ldp q30, q31, [x1, #480]
    ldp x2, x3, [x0, #16]
    ldp x4, x5, [x0, #32]
    ldp x6, x7, [x0, #48]
    ldp x8, x9, [x0, #64]
    ldp x10, x11, [x0, #80]
    ldp x12, x13, [x0, #96]
    ldp x14, x15, [x0, #112]
    ldp x16, x17, [x0, #128]
    ldr x19, [x0, #152]
    ldp x20, x21, [x0, #160]
    ldp x22, x23, [x0, #176]
    ldp x24, x25, [x0, #192]
    ldp x26, x27, [x0, #208]
    ldp x28, x29, [x0, #224]
    ldr x30, [x0, #240]
    ldr x18, [x0, #256]             /* pc */
    add sp, sp, #800
    ldp x0, x1, [sp], #16
    br x18

/* Vuelta de un manejador de senal: una escritura a una direccion imposible entra otra vez por arriba y fault_fix
   repone todos los registros guardados (x0 = ucontext, que quedo en la pila). */
.global sig_tramp
sig_tramp:
    add x0, sp, #128
    mov x1, #0x5f5f0000
    movk x1, #0x7f5f, lsl #32
.global sig_tramp_trap
sig_tramp_trap:
    str xzr, [x1]
    b .

/* ---- de aqui abajo: exception.s de libnx (licencia ISC, (c) libnx Authors), con la entrada renombrada ---- */
.macro CODE_BEGIN name
    .section .text.\name, "ax", %progbits
    .global \name
    .type \name, %function
    .align 2
    .cfi_startproc
\name:
.endm

.macro CODE_END
    .cfi_endproc
.endm

// Called by crt0 when the args at the time of entry indicate an exception occured.

.weak __libnx_exception_handler

CODE_BEGIN orig_exception_entry
    cmp x1, #0
    beq orig_exception_entry_abort

    // Abort exception handling when __libnx_exception_handler is not defined.
    adrp x5, :got:__libnx_exception_handler
    ldr x5, [x5, #:got_lo12:__libnx_exception_handler]
    cmp x5, #0
    beq orig_exception_entry_abort

    // Load IsCurrentProcessBeingDebugged.

    stp x9, x10, [sp, #-16]!
    stp x11, x12, [sp, #-16]!
    stp x13, x14, [sp, #-16]!
    stp x15, x16, [sp, #-16]!
    stp x17, x18, [sp, #-16]!
    stp x19, x20, [sp, #-16]!
    str x21, [sp, #-16]!

    stp x0, x1, [sp, #-16]!
    sub sp, sp, #16

    mov x0, sp
    mov x1, #8
    mov w2, wzr
    mov x3, #0
    bl svcGetInfo
    mov w6, w0
    ldr x7, [sp], #16

    ldp x0, x1, [sp], #16

    ldr x21, [sp], #16
    ldp x19, x20, [sp], #16
    ldp x17, x18, [sp], #16
    ldp x15, x16, [sp], #16
    ldp x13, x14, [sp], #16
    ldp x11, x12, [sp], #16
    ldp x9, x10, [sp], #16

    // Abort when svcGetInfo failed.
    cbnz w6, orig_exception_entry_abort

    // Abort when IsCurrentProcessBeingDebugged is set where __nx_exception_ignoredebug==0.
    adrp x6, __nx_exception_ignoredebug
    ldr  w5, [x6, #:lo12:__nx_exception_ignoredebug]

    cbnz w5, orig_exception_entry_start
    cbnz x7, orig_exception_entry_abort

orig_exception_entry_start:
    adrp x2, __nx_exceptiondump
    add  x2, x2, #:lo12:__nx_exceptiondump
    mov x5, x2

    // error_desc
    str w0, [x2], #4
    // pad
    str wzr, [x2], #4
    str wzr, [x2], #4
    str wzr, [x2], #4

    // GPRs 0..8
    ldp x3, x4, [x1]
    str x5, [x1], #16 // x0 = __nx_exceptiondump
    stp x3, x4, [x2], #16
    ldp x3, x4, [x1], #16
    stp x3, x4, [x2], #16
    ldp x3, x4, [x1], #16
    stp x3, x4, [x2], #16
    ldp x3, x4, [x1], #16
    stp x3, x4, [x2], #16
    ldr x3, [x1], #8
    str x3, [x2], #8

    // GPRs 9..28
    str x9, [x2], #8
    stp x10, x11, [x2], #16
    stp x12, x13, [x2], #16
    stp x14, x15, [x2], #16
    stp x16, x17, [x2], #16
    stp x18, x19, [x2], #16
    stp x20, x21, [x2], #16
    stp x22, x23, [x2], #16
    stp x24, x25, [x2], #16
    stp x26, x27, [x2], #16
    str x28, [x2], #8

    // fp
    str x29, [x2], #8

    // lr
    ldr x3, [x1], #8
    str x3, [x2], #8

    // sp
    adrp x4, __nx_exception_stack
    add  x4, x4, #:lo12:__nx_exception_stack

    adrp x5, __nx_exception_stack_size
    ldr  x5, [x5, #:lo12:__nx_exception_stack_size]
    add x4, x4, x5

    ldr x3, [x1]
    str x4, [x1], #8 // sp = __nx_exception_stack + __nx_exception_stack_size
    str x3, [x2], #8

    // elr_el1 (pc)
    adrp x4, __libnx_exception_returnentry
    add  x4, x4, #:lo12:__libnx_exception_returnentry

    ldr x3, [x1]
    str x4, [x1], #8 // elr_el1 = __libnx_exception_returnentry
    str x3, [x2], #8

    // padding
    str xzr, [x2], #8

    // fpu_gprs
    stp q0, q1, [x2], #32
    stp q2, q3, [x2], #32
    stp q4, q5, [x2], #32
    stp q6, q7, [x2], #32
    stp q8, q9, [x2], #32
    stp q10, q11, [x2], #32
    stp q12, q13, [x2], #32
    stp q14, q15, [x2], #32
    stp q16, q17, [x2], #32
    stp q18, q19, [x2], #32
    stp q20, q21, [x2], #32
    stp q22, q23, [x2], #32
    stp q24, q25, [x2], #32
    stp q26, q27, [x2], #32
    stp q28, q29, [x2], #32
    stp q30, q31, [x2], #32

    // 4 u32s: pstate, afsr0, afsr1, and esr.
    ldr w3, [x1], #4
    str w3, [x2], #4
    ldr w3, [x1], #4
    str w3, [x2], #4
    ldr w3, [x1], #4
    str w3, [x2], #4
    ldr w3, [x1], #4
    str w3, [x2], #4

    //far
    ldr x3, [x1], #8
    str x3, [x2], #8

    mov w0, wzr
    b orig_exception_entry_end

orig_exception_entry_abort:
    mov w0, #0xf801
orig_exception_entry_end:
    bl svcReturnFromException
    b .
CODE_END

// Jumped to by kernel in svcReturnFromException via the overridden elr_el1, with x0 set to __nx_exceptiondump.
CODE_BEGIN __libnx_exception_returnentry
    bl __libnx_exception_handler

    mov w0, wzr
    mov x1, #0
    mov x2, #0
    bl svcBreak
    b .
CODE_END

