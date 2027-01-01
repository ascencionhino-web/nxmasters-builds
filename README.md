# The Forest — NRO nativo de Horizon (rama peninsula)

**Hecho por Ascencion H.O y su equipo (NxMastersTeam)**

Port nativo de **The Forest** a Nintendo Switch (Horizon, homebrew NRO), reutilizando
el motor de **Project Peninsula** (The Forest recompilado de PC) pero corriendo directo
sobre Horizon en vez de Android. Ver `MAPA.md` para la ubicación de todas las piezas.

> La versión de Android (que ya funciona) vive en el repo `nxmasters-builds`. Esta es la
> versión nativa, que debería ir mejor por overclock (sys-clk) y sin overhead de Android.

## Por qué esto puede funcionar

La prueba en Switchroot Android ya demostró lo difícil: el motor x86 recompilado corre en
el Cortex-A57 (ARMv8.0), DXVK dibuja por Vulkan en el Maxwell, y la BCL de Mono funciona.
Para el NRO nativo es más ingeniería que investigación.

## Estructura

```
MAPA.md                         índice maestro (dónde está todo)
README.md                       este archivo
switch/
  source/main.c                 código del NRO (por ahora: init Vulkan + log)
  cmake/switch-devkitA64.cmake   toolchain devkitA64 + libnx + NVK (de fh2-nx-b)
  Makefile                      build del NRO (libnx + mesa Vulkan)
.github/workflows/peninsula-nro.yml   compila en tu runner [self-hosted, fh2]
```

## Hitos (la escalera)

1. **NRO arranca + init Vulkan** (AQUÍ) — el NRO enlaza el driver mesa (de fh2-nvk) e
   inicializa Vulkan (instancia + dispositivo), loguea el GPU. Prueba toolchain + driver.
2. **Swapchain + triángulo** — dibujar en la pantalla de la Switch (NWindow).
3. **DXVK sobre mesa** — levantar un dispositivo D3D11 de DXVK sobre el Vulkan de mesa.
4. **Motor AOT de Peninsula** — traer el motor recompilado (AOT, usa TheForest.exe, en runner).
5. **Mono** — intérprete primero (Horizon restringe JIT), luego AOT si hace falta.
6. **Capa de plataforma libnx** — portar el Android/SDL de Peninsula (input HID, audio, archivos).
7. **Juego** — integrar, cargar los datos de The Forest, optimizar.

## Cómo se compila

En **tu runner** (`[self-hosted, fh2]`), con devkitPro (devkitA64 + libnx) ya instalado y el
`mesa-sdk` de fh2-nvk (trae `libvulkan.a`). El workflow lo descarga del release de fh2-nvk.
NRO solo se compila en el runner (no en la nube), como tus otros ports.

## Créditos / licencias

Project Peninsula (XHYN-PH), runtime de zwaetschge; NVK/Mesa (danfromtico/mesa-switch, GPL);
libnx/devkitPro; DXVK (zlib); Mono (MIT/LGPL). Sin archivos del juego en el repo.
