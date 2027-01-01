/* Entrada desde los trampolines de so_patch_svc: x8 = numero de syscall de Linux, x0..x5 = argumentos.
   Como el kernel, conserva todos los registros (y banderas) salvo x0. */
    .text
    .global linux_svc_entry
    .type linux_svc_entry, %function
    .balign 4
linux_svc_entry:
    sub  sp, sp, #560
    stp  x1, x2, [sp, #0]
    stp  x3, x4, [sp, #16]
    stp  x5, x6, [sp, #32]
    stp  x7, x8, [sp, #48]
    stp  x9, x10, [sp, #64]
    stp  x11, x12, [sp, #80]
    stp  x13, x14, [sp, #96]
    stp  x15, x16, [sp, #112]
    stp  x17, x18, [sp, #128]
    mrs  x9, nzcv
    stp  x30, x9, [sp, #144]
    stp  q0, q1, [sp, #160]
    stp  q2, q3, [sp, #192]
    stp  q4, q5, [sp, #224]
    stp  q6, q7, [sp, #256]
    stp  q16, q17, [sp, #288]
    stp  q18, q19, [sp, #320]
    stp  q20, q21, [sp, #352]
    stp  q22, q23, [sp, #384]
    stp  q24, q25, [sp, #416]
    stp  q26, q27, [sp, #448]
    stp  q28, q29, [sp, #480]
    stp  q30, q31, [sp, #512]
    mov  x6, x8
    bl   compat_linux_svc
    ldp  q30, q31, [sp, #512]
    ldp  q28, q29, [sp, #480]
    ldp  q26, q27, [sp, #448]
    ldp  q24, q25, [sp, #416]
    ldp  q22, q23, [sp, #384]
    ldp  q20, q21, [sp, #352]
    ldp  q18, q19, [sp, #320]
    ldp  q16, q17, [sp, #288]
    ldp  q6, q7, [sp, #256]
    ldp  q4, q5, [sp, #224]
    ldp  q2, q3, [sp, #192]
    ldp  q0, q1, [sp, #160]
    ldp  x30, x9, [sp, #144]
    msr  nzcv, x9
    ldp  x17, x18, [sp, #128]
    ldp  x15, x16, [sp, #112]
    ldp  x13, x14, [sp, #96]
    ldp  x11, x12, [sp, #80]
    ldp  x9, x10, [sp, #64]
    ldp  x7, x8, [sp, #48]
    ldp  x5, x6, [sp, #32]
    ldp  x3, x4, [sp, #16]
    ldp  x1, x2, [sp, #0]
    add  sp, sp, #560
    ret
    .size linux_svc_entry, .-linux_svc_entry
