# The Forest NX nativo - avance

Credito: Ascencion H.O y su equipo (NxMastersTeam). Base: loader de Payback 3, NVK de FH2 / Ocarina NX.
El juego es el mod de Android (`libmain.so`: traductor x86-64 -> ARM64 + Mono + D3D11 por DXVK 1.9.2).

## Archivos en la SD (`sdmc:/switch/theforest-native/`)
`TheForest-NX-native.nro`, `libmain.so`, `libhp_dxvk_192.so`, `game/` (datos del juego), `user/` (partidas y configuracion).
Obligatorio: `user/mono_bcl/*.dll` (librerias de Mono 4.5; en Android las saca el APK). Opcional: `user/C/Windows/Fonts/arial.ttf` y `arialbd.ttf`.
El log queda en `log.txt`.

## Historial (lo mas nuevo arriba)

| Fecha | Commit | Que salio en la prueba | Causa | Arreglo |
|---|---|---|---|---|
| 2027-01-02 | (este) | Pregunta del usuario: las fotos que toma el NRO, gastan? | Si: la primera apartaba 56 MB de GPU y no los devolvia | Capturas apagadas de fabrica; `CAPTURAS=si` en opciones.txt las prende |
| 2027-01-02 | 242f249 | 34fbde3: se cerro solo al activar la partida (200 s), con ~640 MB libres. Memoria en ese punto: 2542 MB contra 2760 de antes | El cierre fue del medidor de pilas mio: leyo un hilo que ya no existia. Raiz: `pthread_exit` solo paraba el hilo; seguia en `g_live`, sin destructores y sin devolver su pila (asi terminan los hilos de Windows con ExitThread). Dato util antes de caer: la pila mas llena usaba el 2 % | `pthread_exit` da de baja al hilo y devuelve su memoria; medidor quitado; pilas de 1 MB (principal 8, DXVK 2) |
| 2027-01-02 | 34fbde3 | 70b665f: **la partida arranca completa** ("Game Activation Sequence step 7") y se ve la cinematica del avion a 8-10 FPS. Al saltarla el juego truena: `DynamicHeapAllocator out of memory` (pedia 481 KB; 3092 de 3189 MB en uso). Palanca derecha confirmada: descansa en y=5197 (16 %) | Sin memoria. En Switchroot el juego usaba ~1875 MB entre RAM y swap; aqui unos 2000 mas 1000 de GPU y no hay swap. Aparte: los ajustes nunca se guardaban, `rename` en la Switch no pisa un archivo existente (`registry.dat.tmp` -> `registry.dat`) | Pilas de los hilos del juego de 4 a 2 MB (principal de 32 a 16); bloques de DXVK de 32 a 16 MB; `rename` reemplaza como en Linux; el log dice cuanto se usan las pilas. Falta: que el usuario baje texturas en el menu |
| 2027-01-02 | 70b665f | 4c62a3b: la fecha quedo arreglada (`LoadSave Awake` bien, "Game Activation Sequence"), pero el juego se congelo en la pantalla de carga a los 218 s. En el menu se suelta lo marcado 1 s despues. El juego sigue sin poder escribir `lang/русский (Russian).json` | **Congelamiento mio**: `gc_quien` llamaba a `mono_pmip` con el candado del GC tomado; al arrancar los 4 hilos de A* hubo abrazo mortal (la lista del log se corta ahi). Menu: el raton del mod lo mueve la palanca derecha y esta corrida hacia arriba (de y=175 a 157 sola, `vcur=1`); no era por los cambios de 4c62a3b | Diagnostico quitado; zona muerta del 20 % en las palancas y aviso en el log si no vuelven al centro; nombres con letras raras se guardan con %XX si la SD no los acepta; `C:` repetido en la ruta; el medidor ya muestra el hilo principal del juego |
| 2027-01-02 | 4c62a3b | dc519ce: **menu a 30 FPS con sonido, botones y toque; el mundo carga** (ForestMain_v08 en 51 s) y corre 11 min sin cerrarse a 10-12 FPS, pero en negro y sin sonido. Los botones a veces tardan. Memoria 3015 de 3189 MB; hilo principal al 97 % | `LoadSave.Awake`: `OverflowException` en `Convert.ToInt32`. El reloj de la consola dice 2053 y los segundos ya no caben en 32 bits (en Switchroot decia 2027 y no fallaba). Por confirmar que eso sea todo lo del negro. Aparte: rutas `files/game/C:/Game/lang/...` sin traducir rompian los idiomas | Hora del juego menos 28 anios si pasa de 2037; rutas con `C:` a la mitad; hilo del control con prioridad 0x2C y toques de 120 ms como minimo |
| 2027-01-02 | dc519ce | 6a6d746: el sonido ya manda muestras. Se cerro a los 118 s, antes del menu: otra vez dos instrucciones en blanco en codigo de C# (`f2a19bf0 f2c00270 [0] 0`); con la memoria sucia era un `6` | El hueco es justo `ldr x16,[x16]; br x16`, que Mono escribe junto desde un registro d (constante en 0x1117f0). Si otro hilo esta en una excepcion, el kernel hace esperar al segundo y pierde q0-q7/q16-q31 ANTES de que corra `excp.s`: no se puede reponer | `jitpatch.c`: las escrituras de las partes de libmain que generan codigo van directo a la cara B sin excepcion (888 formas comprobadas contra Unicorn). El log dice que lugares siguen pasando por el emulador |
| 2027-01-02 | 6a6d746 | 196e926: menu, el toque funciona; sin sonido, sin botones y se cierra a los ~50 s del menu. Los botones llegan al mod (`sdl-pad`), pero Rewired se rompio al iniciar (`[segv 1]`, salto a 0xf2b3e670d295b410 desde `Convert.ToInt32`): 1498 `NullReferenceException` en `Input.GetAxis/GetButtonDown`, 10 FPS, y el GC lee una ranura vieja (+0x9787e8). En 1f74980 no paso: es intermitente | Sospecha (sin confirmar): diferencias con Android que esconden errores: malloc en ceros, `memcpy` con zonas encimadas, pilas limpias, destructores de `pthread_key` que no se corrian, `fputs` a un stdout falso | Todo igualado a Android. Si vuelve, `[segv N]` ahora anota registros, codigo y objeto |
| 2027-01-02 | 6a6d746 | (mismo log) sin sonido: `audio opened` pero nunca llega una muestra | `clock_nanosleep` ignoraba `TIMER_ABSTIME`: el mezclador dormia minutos | Hora absoluta bien calculada |
| 2027-01-02 | 6a6d746 | (mismo log) basura binaria a la mitad del log | stdout de DXVK (FILE) y plog (descriptor) escribian a la vez | stdout/stderr pasan por plog; el log trae la fecha de compilacion |
| 2027-01-02 | 196e926 | 3725249: botones y toque registrados; se cerro a los 115 s con `codigo viejo 0`: el refresco entre nucleos NO era la causa. Instruccion `00000006` escrita encima de un `movk` en codigo de C# recien hecho | Mono parcha direcciones con `stp w9,w8` y luego `str d0,[x2,#8]` (+0x36b640): cada escritura pasa por el emulador y `svcReturnFromException` no conserva q0-q7/q16-q31 si entra otro hilo ahi; d0 salia con basura | La excepcion regresa a `fx_resume` en modo normal, que repone todos los registros desde la pila y salta por x18 (reservado en Android, 0 usos en libmain). Probado en Unicorn borrando los vectoriales: 900 escrituras y SIGSEGV ida y vuelta |
| 2027-01-02 | 3725249 | 79fe1d3: control reconocido y sonido abierto (`audio opened: driver=switch`). Se cerro a los 137 s, antes del menu: tipo 256 (instruccion invalida) en codigo de C# traducido; la vez anterior paso | Desde 7731e3b los hilos cambian de nucleo: si pasa entre `ic ivau` y `dsb`, el aviso de codigo nuevo se pierde. Horizon lo cubre solo si el hilo pone el byte +0x104 de su TLS de sistema, y el mod no lo hace | `so_patch_cache`: 33 lugares de libmain pasan por un trampolin que pone el aviso. Respaldo: instruccion invalida en el JIT -> refrescar y reintentar (contador `codigo viejo`). Tope del GC a 512 MB (en partida Switchroot llega a 229) |
| 2027-01-02 | 79fe1d3 | 1f74980 **LLEGO AL MENU PRINCIPAL** a 28-30 FPS (3022 cuadros, 0 errores de GPU, C# 40 MB, GPU 900 MB). Logo a los ~90 s y menu a los ~170 s. No respondian los botones ni habia sonido | `sdl_shim.c` era hueco | Eventos SDL3 del control (A=A; `BOTONES=posicion` para estilo Xbox), pantalla tactil como raton, sonido por audout (float a 16 bits). Probado con una Switch simulada. Foto extra en el cuadro 1260 |
| 2027-01-02 | 1f74980 | bef9c50 con fuentes: igual; **el medidor dio el nombre**: `UiTranslationDatabase.GetAvailableTranslations` -> `Directory.CreateDirectory` se llama a si misma sin fin (las fuentes NO eran) | `getcwd` devolvia `sdmc:/`, que no empieza con `/`: C# toma toda ruta por relativa y el padre de la carpeta nunca llega a la raiz. Ademas `mkdir/rmdir/chmod` no traducian rutas | Carpeta actual propia (`/`), `mkdir/rmdir/chmod` traducidos, rutas `C:/Game` -> `game/` y `C:/` -> `user/C/`, y se resuelven los `..` (18 casos probados) |
| 2027-01-02 | bef9c50 | 817ff1b arranque en ~1.5 min (antes 3 a 4); la cache de codigo de Switchroot carga 29614 funciones. Otra vez C# pide ~1 GB entre "No Work Scheduler" y donde Switchroot revisa idiomas y fuentes: la zona propia del GC NO era la causa (se queda, es correcta) | Probable: no hay fuentes (`[fonts] no system font found for Arial`); en Switchroot el mod copia Roboto de /system/fonts | Copiar `user/C/Windows/Fonts/arial.ttf` y `arialbd.ttf` (y `user/registry.dat`) del respaldo. Tope de 384 MB al GC y se anota el metodo de C# que pide |
| 2027-01-02 | 817ff1b | Arranque lento: 111 s hasta el primer cuadro (3 a 4 min segun el usuario), igual en cada vuelta | La cache de pipelines propia (6.7 MB) no se usaba si el mod traia la suya a medias (0.9 MB): 843 recompilaciones. La cache de codigo del mod salia en 0 en cada arranque (sin fsync se pierde al salir con HOME) | Se usa la mas grande; fsync cada 10 s de `user/jit_cache`. Se entrega la de Switchroot (35 MB, misma clave, sin instrucciones prohibidas) |
| 2027-01-02 | c15c62e | 0f74417 **PRIMERA IMAGEN: logo de Endnight a 30 FPS** (cuadro 60, 610 pipelines, sin errores de la GPU). Cargando el menu (`PlayerPreferences.Load`) el GC de Mono pidio 1 GB en 5 s, de 8 en 8 MB, y se acabo la RAM (abort) | Sus bloques salian del mismo heap que malloc: los punteros del juego caian entre ellos y el recolector los marcaba prohibidos (`GC_is_black_listed`, tabla de 256 MB); `GC_alloc_large` repite `GC_collect_or_expand` mientras falle | Zona propia y seguida de direcciones para el GC (`gc_nuevo` en `mapa.c`) |
| 2027-01-01 | 0f74417 | 7731e3b **paso la parte trabada**: audio de Windows a los 49 s, codigo C# del juego cargado (`Completed reload`), cargando datos. Se cerro a los 95 s: `DynamicHeapAllocator out of memory` (2865 de 3189 MB) | Memoria perezosa de Android que aqui se aparta completa: pila de 512 MB + 64 MB por hilo + 16 MB de pila x86 por hilo; `munmap` y los hilos terminados no devolvian nada | Pilas de 32/4/2 MB, `mapa.c` (munmap y madvise de verdad; probado con 6 hilos), se recogen los hilos terminados |
| 2027-01-01 | 7731e3b | 947dd91 paso lo de Vulkan (80 pipelines, sin errores de la GPU) pero **pantalla negra 6 min**: un nucleo al 100 %, los demas en 0. En Switchroot esa parte dura 31 s | Hilos clavados a un nucleo con prioridad 0x2C: el kernel no reparte el tiempo entre ellos y uno ocupado deja sin correr a los otros (causa probable; el medidor lo confirma) | Prioridad 0x3B (turno de 10 ms) y permiso para los 4 nucleos |
| 2027-01-01 | 7731e3b | (mismo log) | `pread` sin candado: dos hilos en el mismo archivo podian leer datos de otro lugar; cada lectura chica iba a la SD | `lector.c`: candado por archivo y buffer de 64 KB (probado: 6 hilos, 240 mil lecturas bien) |
| 2027-01-01 | 7731e3b | (ajuste) | Cada linea del log costaba unos 70 ms en la SD; opciones distintas a las de Switchroot | Log en memoria, a la SD cada 0.5 s y con tiempo; `opciones.txt` con lo de Switchroot (540p, shaders sincronos, 4 hilos, 30 FPS) |
| 2027-01-01 | 947dd91 | **Direct3D 11 creado sobre NVK**: `Initialize engine version 5.6.5p4`, DXVK 1.9.2, dispositivo nivel 11_1, primeras imagenes. Salto a 0 dentro de `vkAllocateMemory` | DXVK crea una 2a VkInstance y la cierra; el puente usaba siempre la ultima (`g_instance` cerrada) | Lista de instancias vivas, funciones de NVK guardadas (`real_c`) |
| 2027-01-01 | 947dd91 | (ajuste) | Los arreglos de Payback en el puente no hacen falta con DXVK y gastan RAM/CPU | `override_dx`: solo lo de NVK (superficie, SLM, candado de la GPU, cache de pipelines propia) |
| 2027-01-01 | (sin cambio de NRO) | Mono registra su hilo y carga librerias; `Runtime critical type System.RuntimeType not found` | Faltaba `user/mono_bcl/` en la SD: Mono uso el `mscorlib.dll` viejo del juego | Copiar `mono_bcl` de la carpeta `user` de Switchroot |
| 2027-01-01 | 1d0abe2 | El GC de Mono tantea la memoria (`[segv 0]`) y sigue; `mono_threads_platform_register: failed to create handle` | `getrlimit` respondia 0 sin llenar el dato: Mono usaba basura | Rellenan su respuesta: getrlimit, uname, statfs, statvfs, getrusage, getresuid, clock_getres, gethostname, sched param, poll, select |
| 2027-01-01 | 1d0abe2 | Sin probar aun: visto en el codigo | getpwuid/popen/getprotobyname devolvian -1 como puntero; `process_vm_readv` no leia; ftruncate fallaba | NULL / implementados |
| 2027-01-01 | 430dd2f | Mas de 2000 funciones traducidas, lee `globalgamemanagers`, llega a `mono_jit_init_version`; `Mono requires /proc to be mounted` y exit(1) | No existe `/proc` | Archivos de mentira en `fs/proc` y `fs/dev` (`compat_proc_files`) |
| 2027-01-01 | 430dd2f | Sin probar aun: visto en el codigo | El GC de Mono falla a proposito para tantear memoria y espera un SIGSEGV | `senales.c`: los fallos del juego se entregan a su manejador |
| 2027-01-01 | f3ea1eb | El JIT ya ejecuta; tipo 256 en +0x967400, esr 0x6234fa61 | `mrs cntvct_el0`: Horizon bloquea el reloj virtual | Se cambia por `cntpct_el0` al cargar (5 lugares en libmain) |
| 2027-01-01 | f3ea1eb | Sin probar aun: se vieron leyendo el codigo | `syscall(98)` futex, pila de los hilos, semaforos con tope y `pthread_kill` no hacian nada | Implementados (ver abajo) |
| 2027-01-01 | 48fc58c | tipo 256, far 0x35dc1ff000 al ejecutar la 1a funcion del JIT | mmap con PROT_EXEC daba memoria normal | Memoria doble con CodeMemory (`jitmem.c`, `jitstore.c`, `excp.s`) |
| 2027-01-01 | f9029fd | `FATAL: native_call: own image not found` | `dl_iterate_phdr` respondia 0 librerias | `dl_iterate_phdr` y `dladdr` reales (`dlopen_nx.c`) |
| 2027-01-01 | 16e748e | data abort en +0x95422c (TLSDESC) | Al cargar DXVK se pisaban los datos TLS de libmain | TLS propio por libreria (`tls_mod.c`) |

## Como funciona cada pieza
- **JIT** (`jitmem.c`): 512 MB de direcciones para ejecutar (A) y otros 512 para escribir (B = A + 0x20000000), misma memoria.
  Bloques de 32/64 MB porque el kernel solo permite unos 10 objetos CodeMemory. `memcpy/memset/memmove` del juego van a B.
  Una escritura suelta en A (Mono parcheando) falla, `excp.s` la emula en B y el hilo sigue.
- **GC de Mono** (`compat.c`, `compat_pthread_kill`): no hay senales; los hilos se pausan con `svcSetThreadActivity`, se copian
  sus registros debajo de su pila y se anota el sp en su `GC_Thread`. Con hilos pausados no usar `plog` ni `malloc`.
- **SIGSEGV** (`senales.c`, `excp.s`): el fallo se convierte en siginfo + ucontext de arm64 en la pila del hilo y sigue en el manejador
  del juego; al volver, `sig_tramp` repone los registros. En el log sale `[segv N]`: los primeros son normales (sondeo del GC).
- **futex**: `svcWaitForAddress` / `svcSignalToAddress`. Los errores usan numeros de Linux (ETIMEDOUT = 110).

- **Puente de Vulkan** (`vulkan_bridge.c`): con `TF_DXVK 1` se usa `override_dx`; lo demas es de Payback. Saca fotos a la SD en los
  cuadros 60 y 1200 (`captura_60.bmp`, `captura_1200.bmp`) y cada 10 s anota memoria, paradas del GC y cuadros por segundo.
  Cache de pipelines: `fs/cache/nvk_pipelines.bin` (ya no comparte la de Payback). Errores de Mesa: `mesa_log.txt` en la carpeta del juego.

- **Medidor** (`compat_cpu_report`): cada 10 s anota los 3 hilos que mas CPU gastan, lecturas a la SD, escrituras emuladas y muestras de
  donde van. `nro+X` se traduce con `simbolos.txt.zst` (rama `nro-native`), `mod+X` es libmain, `jit+X` codigo traducido.

## Referencia: el mismo juego en Android de Switchroot
DXVK 1.9.2, mediana 29 FPS (tope de 30), hasta 1.7 GB de RAM y 76 hilos. Orden al arrancar:
`Lazy JIT ready` -> `[mono] mono_jit_init_version` -> `GfxDevice: creating device client` -> `D3D11CreateDevice`.

## Pendiente
- `memfd_create` (arena de memoria grande del mod): no existe, el mod sigue sin ella.
- RAM: 2.1 GB al entrar al menu; el medidor dice cuanto es mmap, GC y GPU.
- Cache del JIT: la de Switchroot (`user/jit_cache/tfjit-v2-aarch64-b5c14ce346bb1983.bin`) es de la misma version; probarla cuando arranque.
- Rendimiento: `g_gpu_lock` hace esperar los envios mientras se compila un pipeline (heredado de Payback).
- Vibracion (`SDL_RumbleGamepad` no hace nada).
- Carga: 80 s del logo al menu; un hilo del juego al 90 % y 53 s acumulados leyendo la SD.
- Quitar logs temporales; menu de ajustes con + y -; overclock; FPS HUD.

## Memoria como en Android (estudio, sin codigo todavia)

- En Switchroot el mod pone todo lo de 64 KB o mas en una zona `memfd` de 48 GB (`[lowmem] big allocations`, libmain +0x96753c:
  `memfd_create` + `ftruncate` + `mmap`; libera con `fallocate(PUNCH_HOLE)` en +0x9677d8 y +0x9684d8). Solo ocupa lo que se toca.
  En la Switch `syscall(279)` no existe, sale `memfd arena unavailable` y todo cae en `malloc`, que lo ocupa completo.
- Se puede imitar: apartar direcciones y poner memoria con `svcMapProcessCodeMemory` cuando el juego toque cada pedazo.
- **Riesgo**: eso es una excepcion por pedazo, y si dos hilos fallan a la vez el kernel pierde q0-q7/q16-q31 del que espera
  (lo que ya corrompio codigo de C#). Un `memcpy` a medias quedaria con datos malos. No hacerlo sin resolver eso.
- Antes hay que medir cuanta memoria apartada nunca se toca. Switchroot: RAM + swap ~1875 MB; aqui ~2010 sin la GPU, de los
  que ~230 eran pilas (recortadas en 34fbde3). Tambien falta saber en que se van los ~970 MB de GPU con todo en low
  (DXVK trae `HP_TEXLOG`, `HP_RESLOG` y `HP_MEMLOG`).
