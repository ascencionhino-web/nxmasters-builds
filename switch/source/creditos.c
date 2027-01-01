/*
 * Pantalla de creditos de The Forest NX (imagen 1280x720 RGBA incrustada con .incbin).
 * Adaptado a C del fh2_creditos.h de FH2 (Ascencion H.O y su equipo / NxMastersTeam).
 *
 * Se muestra al abrir el NRO, antes de la consola de texto y de cualquier cosa de
 * Vulkan (un solo dueno de la ventana). opciones.ini en sdmc:/switch/theforest-nx/:
 *   creditos=0  -> la apaga ; creditos=N -> la deja N segundos (por defecto 6).
 */
#include <switch.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifndef TFNX_CREDITOS_RGBA
#error "TFNX_CREDITOS_RGBA debe apuntar a extras/creditos.rgba (lo define el Makefile)"
#endif

__asm__(".section .rodata\n.balign 16\n"
        ".global tfnx_creditos_rgba\ntfnx_creditos_rgba:\n"
        ".incbin \"" TFNX_CREDITOS_RGBA "\"\n"
        ".global tfnx_creditos_rgba_end\ntfnx_creditos_rgba_end:\n.previous\n");
extern const unsigned char tfnx_creditos_rgba[];
extern const unsigned char tfnx_creditos_rgba_end[];

void tfnx_mostrar_creditos(int segundos) {
    const u32 W = 1280, H = 720;
    if ((size_t)(tfnx_creditos_rgba_end - tfnx_creditos_rgba) != (size_t)W * H * 4) return;

    FILE *f = fopen("sdmc:/switch/theforest-nx/opciones.ini", "rb");
    if (f) {
        char l[128];
        while (fgets(l, sizeof l, f))
            if (!strncmp(l, "creditos=", 9)) segundos = atoi(l + 9);
        fclose(f);
    }
    if (segundos <= 0) return;
    if (segundos > 30) segundos = 30;

    NWindow *win = nwindowGetDefault();
    if (!win) return;
    Framebuffer fb;
    if (R_FAILED(framebufferCreate(&fb, win, W, H, PIXEL_FORMAT_RGBA_8888, 2))) return;
    framebufferMakeLinear(&fb);

    for (int i = 0; i < 2; ++i) {           /* los dos buffers con la imagen */
        u32 stride = 0;
        u8 *dst = (u8 *)framebufferBegin(&fb, &stride);
        for (u32 y = 0; y < H; ++y)
            memcpy(dst + (size_t)y * stride, tfnx_creditos_rgba + (size_t)y * W * 4, (size_t)W * 4);
        framebufferEnd(&fb);
    }

    u64 t0 = armGetSystemTick();
    u64 lim = (u64)segundos * armGetSystemTickFreq();
    while (armGetSystemTick() - t0 < lim && appletMainLoop())
        svcSleepThread(50000000ULL);
    framebufferClose(&fb);
}
