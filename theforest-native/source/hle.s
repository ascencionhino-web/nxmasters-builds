/* Llamadas del juego a Windows (ReadFile, TlsGetValue, D3D11...). Cada una llega a la funcion del mod que busca o traduce
   codigo (+0x4c26c0); como no es codigo x86, esa funcion toma un candado compartido, recorre una lista entera y contesta "2".
   La lista solo crece (+0x4f5450 agrega y nunca quita), asi que lo que ya dio "2" se recuerda aqui y se contesta sin candado. */
    .text
    .global hle_hook
    .type hle_hook, %function
    .balign 16
hle_hook:                               /* x0 = direccion x86; reemplaza la 1a instruccion de +0x4c26c0 */
    adrp x9, g_hle
    add  x9, x9, :lo12:g_hle
    ubfx x10, x0, #3, #12
    ldr  x11, [x9, x10, lsl #3]
    cbz  x0, 1f
    cmp  x11, x0
    b.ne 1f
    mov  w1, #2
    ret
1:  stp  x29, x30, [sp, #-0x60]!
    adrp x16, g_hle_back
    ldr  x16, [x16, :lo12:g_hle_back]
    br   x16

    .global hle_store
    .type hle_store, %function
    .balign 16
hle_store:                              /* reemplaza "mov w20, #2" de +0x4c2c90: la direccion esta en [sp, #0xa8] */
    ldr  x10, [sp, #0xa8]
    adrp x9, g_hle
    add  x9, x9, :lo12:g_hle
    ubfx x11, x10, #3, #12
    str  x10, [x9, x11, lsl #3]
    mov  w20, #2
    adrp x16, g_hle_back2
    ldr  x16, [x16, :lo12:g_hle_back2]
    br   x16

/* funciones originales de DXVK enganchadas en d3dtex.c: su 1a instruccion y de vuelta a la 2a */
    .macro ORIG n, ins:vararg
    .global dx_orig_\n
    .type dx_orig_\n, %function
    .balign 16
dx_orig_\n:
    \ins
    adrp x16, g_dx_back+8*\n
    ldr  x16, [x16, :lo12:g_dx_back+8*\n]
    br   x16
    .endm
    ORIG 0, sub sp, sp, #0x70
    ORIG 1, sub sp, sp, #0x70
    ORIG 2, sub sp, sp, #0x20
    ORIG 3, stp x29, x30, [sp, #-0x50]!
