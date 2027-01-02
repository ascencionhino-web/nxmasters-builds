# The Forest NX nativo - avance

Credito: Ascencion H.O y su equipo (NxMastersTeam). Base: loader de Payback 3, NVK de FH2 / Ocarina NX.
El juego es el mod de Android (`libmain.so`: traductor x86-64 -> ARM64 + Mono + D3D11 por DXVK 1.9.2).

## Archivos en la SD (`sdmc:/switch/theforest-native/`)
`TheForest-NX-native.nro`, `libmain.so`, `libhp_dxvk_192.so`, `game/` (datos del juego), `user/` (partidas y configuracion).
El log queda en `log.txt`.

## Historial (lo mas nuevo arriba)

| Fecha | Commit | Que salio en la prueba | Causa | Arreglo |
|---|---|---|---|---|
| 2027-01-01 | (este) | El JIT ya ejecuta; tipo 256 en +0x967400, esr 0x6234fa61 | `mrs cntvct_el0`: Horizon bloquea el reloj virtual | Se cambia por `cntpct_el0` al cargar (5 lugares en libmain) |
| 2027-01-01 | (este) | Sin probar aun: se vieron leyendo el codigo | `syscall(98)` futex, pila de los hilos, semaforos con tope y `pthread_kill` no hacian nada | Implementados (ver abajo) |
| 2027-01-01 | 48fc58c | tipo 256, far 0x35dc1ff000 al ejecutar la 1a funcion del JIT | mmap con PROT_EXEC daba memoria normal | Memoria doble con CodeMemory (`jitmem.c`, `jitstore.c`, `excp.s`) |
| 2027-01-01 | f9029fd | `FATAL: native_call: own image not found` | `dl_iterate_phdr` respondia 0 librerias | `dl_iterate_phdr` y `dladdr` reales (`dlopen_nx.c`) |
| 2027-01-01 | 16e748e | data abort en +0x95422c (TLSDESC) | Al cargar DXVK se pisaban los datos TLS de libmain | TLS propio por libreria (`tls_mod.c`) |

## Como funciona cada pieza
- **JIT** (`jitmem.c`): 512 MB de direcciones para ejecutar (A) y otros 512 para escribir (B = A + 0x20000000), misma memoria.
  Bloques de 32/64 MB porque el kernel solo permite unos 10 objetos CodeMemory. `memcpy/memset/memmove` del juego van a B.
  Una escritura suelta en A (Mono parcheando) falla, `excp.s` la emula en B y el hilo sigue.
- **GC de Mono** (`compat.c`, `compat_pthread_kill`): no hay senales; los hilos se pausan con `svcSetThreadActivity`, se copian
  sus registros debajo de su pila y se anota el sp en su `GC_Thread`. Con hilos pausados no usar `plog` ni `malloc`.
- **futex**: `svcWaitForAddress` / `svcSignalToAddress`. Los errores usan numeros de Linux (ETIMEDOUT = 110).

## Referencia: el mismo juego en Android de Switchroot
DXVK 1.9.2, mediana 29 FPS (tope de 30), hasta 1.7 GB de RAM y 76 hilos. Orden al arrancar:
`Lazy JIT ready` -> `[mono] mono_jit_init_version` -> `GfxDevice: creating device client` -> `D3D11CreateDevice`.

## Pendiente
- Entregar los fallos de memoria a Mono como SIGSEGV (las `NullReferenceException` de los scripts dependen de eso).
- `munmap` no libera nada: vigilar la RAM.
- Cache del JIT: la de Switchroot (`user/jit_cache/tfjit-v2-aarch64-b5c14ce346bb1983.bin`) es de la misma version; probarla cuando arranque.
- Quitar logs temporales; menu de ajustes con + y -; overclock; FPS HUD.
