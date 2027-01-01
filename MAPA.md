# MAPA — The Forest en Switch (dónde está cada cosa)

> Índice maestro. Si no recuerdas dónde está algo de este proyecto, **empieza aquí.**
> Última actualización: 2027-01-01.

Todo vive en el repo **público** `ascencionhino-web/nxmasters-builds`, en ramas separadas,
y **compila en la nube** (GitHub Actions, gratis, sin tu runner).

## Las dos versiones

| | **A) Android (YA FUNCIONA)** | **B) NRO nativo de Horizon (EN CURSO)** |
|---|---|---|
| Qué es | APK de Peninsula recompilada a ARMv8.0, sobre Switchroot Android | Port nativo de Horizon, sin Android |
| Estado | ✅ Jugable (menú, intro, gameplay) a 5-10 FPS | 🏗️ Hito 1 (arranque + Vulkan) |
| Rama | `peninsula` (código) + `apk` (la APK) | `theforest-nro` (código) + `nro` (el NRO) |

## A) Android — ramas `peninsula` y `apk`

- `peninsula`: Project Peninsula con los parches ARMv8.0 + `ESTADO_Y_ROADMAP.md` + workflow `peninsula-lazy.yml`.
- `apk`: la APK compilada `TheForest-Peninsula-ARMv8.0-Lazy.apk` (descarga por git).
- Releases `peninsula-armv8-<n>`.

## B) NRO nativo — ramas `theforest-nro` y `nro`

- `theforest-nro`: código del NRO (`switch/`), `README.md` (plan + hitos), workflow `theforest-nro.yml`.
- `nro`: el NRO compilado `TheForest-NX.nro` (descarga por git).
- **Compila en la nube** con la imagen `devkitpro/devkita64` (no usa tu runner, que daba
  problemas de red con git/curl). Baja el driver Vulkan del release de fh2-nvk.

## Piezas que se reutilizan

- **Driver Vulkan (NVK/mesa)** → `ascencionhino-web/fh2-nvk` (publica `mesa-sdk` con `libvulkan.a`).
- **Toolchain/scaffold de referencia** → `ascencionhino-web/fh2-nx-b` (de ahí salió el Makefile/main).
- **Tu Vulkan mesa** → `ascencionhino-web/mesa-switch`.

## Archivos del juego (The Forest de PC)

- **Nunca** en el repo (es público). En Android se importan en el dispositivo.
