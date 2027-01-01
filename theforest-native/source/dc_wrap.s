/* Envoltura de DisplayControls (+0x20bf7c, los controles tactiles en pantalla) y del primitivo de cuadros del HUD
   (+0x24ce30, w0 = color ARGB). Mientras DisplayControls dibuja (g_in_dc = 1), cada cuadro que manda baja su alfa
   segun g_opac_mul (0..256). Ademas se baja la transparencia global del HUD (+0x5db900) en pb_dc_before. */
    .text
    .global pb_dc_wrap
    .type pb_dc_wrap, %function
    .balign 4
pb_dc_wrap:
    stp  x29, x30, [sp, #-32]!
    mov  x29, sp
    stp  x0, x1, [sp, #16]
    bl   pb_dc_before
    adrp x16, g_in_dc
    mov  w17, #1
    str  w17, [x16, :lo12:g_in_dc]
    ldp  x0, x1, [sp, #16]
    adrp x16, g_dc_orig
    ldr  x16, [x16, :lo12:g_dc_orig]
    blr  x16
    adrp x16, g_in_dc
    str  wzr, [x16, :lo12:g_in_dc]
    bl   pb_dc_after
    ldp  x29, x30, [sp], #32
    ret

    .global pb_quad_hook
    .type pb_quad_hook, %function
    .balign 4
pb_quad_hook:
    adrp x16, g_in_dc
    ldr  w16, [x16, :lo12:g_in_dc]
    cbz  w16, 1f
    sub  sp, sp, #224
    stp  x1, x2, [sp, #0]
    stp  x3, x4, [sp, #16]
    stp  x5, x6, [sp, #32]
    stp  x7, x8, [sp, #48]
    stp  x30, x9, [sp, #64]
    stp  q0, q1, [sp, #80]
    stp  q2, q3, [sp, #112]
    stp  q4, q5, [sp, #144]
    stp  q6, q7, [sp, #176]
    bl   pb_dc_vertex             /* (color w0, x s0, y s1) -> color nuevo en w0 */
    ldp  q6, q7, [sp, #176]
    ldp  q4, q5, [sp, #144]
    ldp  q2, q3, [sp, #112]
    ldp  q0, q1, [sp, #80]
    ldp  x30, x9, [sp, #64]
    ldp  x7, x8, [sp, #48]
    ldp  x5, x6, [sp, #32]
    ldp  x3, x4, [sp, #16]
    ldp  x1, x2, [sp, #0]
    add  sp, sp, #224
1:  stp  d11, d10, [sp, #-0x40]!        /* la instruccion original de +0x24ce30 */
    adrp x16, g_quad_back
    ldr  x16, [x16, :lo12:g_quad_back]
    br   x16

/* Entrada de la funcion de sprites del HUD (+0x24d374: w0 = numero de sprite, w1 = color ARGB, s0/s1 = x/y).
   pb_sprite(id, color, x, y) devuelve el color (con el alfa bajado si es un control tactil). */
    .global pb_sprite_hook
    .type pb_sprite_hook, %function
    .balign 4
pb_sprite_hook:
    sub  sp, sp, #224
    stp  x0, x2, [sp, #0]
    stp  x3, x4, [sp, #16]
    stp  x5, x6, [sp, #32]
    stp  x7, x8, [sp, #48]
    stp  x30, x9, [sp, #64]
    stp  q0, q1, [sp, #80]
    stp  q2, q3, [sp, #112]
    stp  q4, q5, [sp, #144]
    stp  q6, q7, [sp, #176]
    bl   pb_sprite
    mov  w1, w0
    ldp  q6, q7, [sp, #176]
    ldp  q4, q5, [sp, #144]
    ldp  q2, q3, [sp, #112]
    ldp  q0, q1, [sp, #80]
    ldp  x30, x9, [sp, #64]
    ldp  x7, x8, [sp, #48]
    ldp  x5, x6, [sp, #32]
    ldp  x3, x4, [sp, #16]
    ldp  x0, x2, [sp, #0]
    add  sp, sp, #224
    str  d14, [sp, #-0x70]!         /* la instruccion original de +0x24d374 */
    adrp x16, g_sprite_back
    ldr  x16, [x16, :lo12:g_sprite_back]
    br   x16
