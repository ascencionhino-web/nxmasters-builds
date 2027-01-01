# payback3-nx

Port de Payback (Android) a Nintendo Switch, con un cargador de `.so`.
Rama propia (`payback3`), sin historia ni archivos de Ocarina: no toca nada de ocarina-nx.

## Idea
El juego de Android ya es código ARM. En vez de emular, un `.nro` carga el `.so` del juego tal cual,
resuelve sus imports con funciones propias (libc, archivos, OpenGL ES, sonido, controles, JNI falso)
y llama a sus funciones de arranque, dibujo y entrada.

## Pasos
1. Revisar el APK: arquitectura de `lib/` (arm64-v8a ideal), motor, imports del `.so`, datos (`assets`/`obb`).
2. Cargador: ELF loader + relocaciones + tabla de imports.
3. JNI/Activity falsos con lo que el juego pida.
4. Gráficos: OpenGL ES sobre Mesa/EGL de libnx (o deko3d después).
5. Controles, sonido, guardado.

## Reglas
- No subir datos del juego (`.apk`, `.so`, `.obb`, `assets`). Ver `.gitignore`.
- En la SD: `switch/payback3/` (el `.nro` y los datos del juego del usuario).

## Estado (v0.1)
Código en `source/`:
- `loader.c`: cargador ELF64 AArch64 (segmentos, RELR/RELA/JMPREL, stubs que avisan de lo que falta). Probado en PC contra el `libpayback3.so` real: `tools/host_test.c` + `tools/crosscheck.py` (otro programa que recalcula las 7496 relocaciones y las compara).
- `plat_switch.c`: reserva la imagen (~89 MB) y la mapea con `svcMapProcessCodeMemory` (hace falta lanzar como titulo/override, no como applet).
- `compat.c`: adaptadores bionic -> newlib/libnx (pthread, stat, fopen en `sdmc:/switch/payback3/fs`, tiempo...).
- `jni_fake.c`: JavaVM/JNIEnv falsos (las funciones sin hacer aparecen en el log con su nombre).
- `imports.c` + `import_list.inc` (generado por `tools/gen_imports.py`, que detecta solo los `compat_*`): 261 de 354 imports resueltos; faltan los 93 de Vulkan.
- `android.c`: pipe, ALooper, AConfiguration, AAssetManager (lee `sdmc:/switch/payback3/assets/`), sensores, ventana 1280x720, OpenSL (aun devuelve error).
- `main.c` arranca el juego como Android: GameActivity falso -> `GameActivity_onCreate` -> onStart, onResume, ventana, foco.
- `tools/emu_init.py`: emula en la PC (unicorn) init_array y JNI_OnLoad para encontrar fallos sin gastar pruebas.

En la SD:
- `sdmc:/switch/payback3/payback3.nro`
- `sdmc:/switch/payback3/libpayback3.so` (el de `lib/arm64-v8a` del APK)
- el log sale en `sdmc:/switch/payback3/log.txt`

Botones: **A** = init_array, **X** = JNI_OnLoad, **+** = salir.

## Forwarder (menu HOME)
La primera vez que se abre, el NRO instala un icono "Payback 3" en el menu HOME (instalador del repo autorun /
sphaira, cargador nx-hbloader, como FH2). Desde ese icono abre como aplicacion con los 4 nucleos; los hilos del
juego se reparten en ellos. `sdmc:/switch/payback3/opciones.ini` con `forwarder=0` lo desactiva.
Compilar: `sh payback3/forwarder/build.sh && make -C payback3`.
