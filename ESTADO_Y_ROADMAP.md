# The Forest en Nintendo Switch — vía Project Peninsula (ARMv8.0)

**Hecho por Ascencion H.O y su equipo (NxMastersTeam)**
Base: Project Peninsula (The Forest para Android) de XHYN-PH · runtime de zwaetschge.

Última actualización: 2027-01-01.

---

## 1. Qué es esto

Port de **The Forest** (PC, Unity 5.6.5 x64, D3D11) a la **Switch**, reutilizando
**Project Peninsula** (que ya recompila el motor x86-64 a C con pcrecomp y traduce
D3D11→Vulkan con DXVK), y **recompilando la APK para el ARMv8.0** del Cortex-A57 de
la Switch (Peninsula venía compilado para armv8.2, que el A57 no soporta → SIGILL).

Por ahora corre sobre **Switchroot Android** (Android real en la Switch). El objetivo
final es un **NRO nativo de Horizon** (ver Roadmap).

La APK **no lleva archivos del juego**: se importan los archivos de PC de The Forest
en el dispositivo (`TheForest.exe` + `TheForest_Data`).

---

## 2. Logrado (hito) ✅

- El motor x86 recompilado **corre nativo** en el A57 (ARMv8.0).
- **DXVK 1.9.2 → Vulkan** dibuja en el GPU Maxwell (System Vulkan / NVIDIA Tegra).
- La **BCL de Mono** (mscorlib + 16 ensamblados) se compila desde cero.
- **Arranca hasta el menú (~48 FPS), la intro del avión y el gameplay real.**
- **Input:** los botones de la Switch se detectan como mando.
- Carga de mundo sorprendentemente rápida.

Estado: **jugable pero a 5-10 FPS en gameplay** (el Tegra X1 de 2015 es débil para
este juego; que corra ya es notable). Optimización pendiente (sección 6).

---

## 3. Hardware objetivo

- **CPU:** Tegra X1, 4× Cortex-A57 = **ARMv8.0-A** (sin LSE atomics de v8.1, sin FP16/dotprod de v8.2).
- **GPU:** NVIDIA Maxwell (GM20B), vía Vulkan.
- **RAM:** 4 GB compartida.

Por eso todo se compila con `-march=armv8-a+crc` (el A57 sí tiene CRC32).

---

## 4. Dónde está / cómo recompilar

- **Repo:** `ascencionhino-web/nxmasters-builds` (público).
- **Rama:** `peninsula` — Peninsula completo con los parches.
- **Rama:** `apk` — solo la APK compilada (descarga por git).
- **Workflow:** `.github/workflows/peninsula-lazy.yml` — compila la **APK Lazy ARMv8.0**
  en GitHub Actions (repo público, sin archivos del juego → minutos gratis) y publica:
  - artifact `TheForest-Peninsula-ARMv8.0-Lazy`
  - release `peninsula-armv8-<run>`
  - la APK en la rama `apk` (canal de descarga por git).

Para recompilar: push a la rama `peninsula` (o disparar el workflow a mano). Tarda
~15-20 min en un runner de 2 núcleos.

---

## 5. Arreglos aplicados al build (para que compile en CI)

Foundacional — **ARMv8.0**: bajar `-march` de `armv8.2-a(+dotprod+fp16)` a
`armv8-a+crc` en `android/native/CMakeLists.txt`, `gfx/dxvk/CMakeLists.txt` y
`CMakeLists_269.txt`, `tools/build_mono_android.sh` y `GUEST_OPT`. El JIT (Cranelift)
ya generaba ARMv8.0 por defecto.

Luego, para que el build completara en GitHub Actions:

1. **DXVK 2.6.9 omitido** — el tag `v2.6.9` de `Digger1955/dxvk-gplall` ya no existe y
   tumbaba `fetch_deps`. Ese backend ya es opcional en CMake y el runtime cae de vuelta
   a DXVK 1.9.2, así que se omite limpio (`fetch_deps.sh`, `build.sh`, `build_android_so.sh`).
2. **Bucle infinito de la BCL** — faltaba `mcs/build/deps`; se crea antes de compilar.
3. **BCL sin firmar** (`NO_SIGN_ASSEMBLY=yes`) — pedía `class/lib/build/sn.exe` (perfil
   build no construido). Mono no verifica strong-names por defecto y mscorlib es caso especial.
4. **`Consts.cs` generado** — el runtime corre `./configure` fuera del árbol, así que
   `mcs/build/common/Consts.cs` no existía; se genera de `Consts.cs.in` (versión 4.8.0).
5. **BCL con el `mcs` del sistema** — `MCS=mcs BOOTSTRAP_MCS=mcs INTERNAL_GMCS=mcs`
   (paquete `mono-mcs` de la imagen) en vez del `mcs.exe` interno del perfil build.
6. **`STRING_REPLACER=true`** — el nombre real del stub del `cil-stringreplacer.exe`
   (los autores usaban `CIL_STRINGREPLACER`, que no existe).
7. **BCL en multi-pasada** — resuelve el orden de dependencias entre ensamblados sin
   fijarlo a mano (p.ej. System.Core necesita Mono.Posix).
8. **Cierre de dependencias** — agregar `System.Runtime.Serialization`,
   `System.ServiceModel.Internals`, `SMDiagnostics` y `System.Data` (los pedía System.Xml.Linq).
9. **`work/` para keytool** — en modo Lazy no se creaba (solo en AOT) y `keytool` fallaba
   en silencio al firmar → exit 1. Además gradle pasó a `--stacktrace` (sin `-q`).
10. **Entrega** — `permissions: contents: write` (el release daba 403) + empujar la APK
    a la rama `apk` por git (github.com permitido; el artifact sale por Azure blob, bloqueado).

Todos los archivos del juego quedan fuera del repo (público).

---

## 6. Optimización en Android (sin recompilar / recompilando)

El Tegra X1 es débil para The Forest. Meta realista: **20-30 FPS jugable**, no paridad con PC.

**Gratis (probar primero):**
- **Ajustes internos de The Forest** (menú → OPTIONS): calidad en Lowest, draw distance
  al mínimo, sombras off, hierba/agua al mínimo. Suele ser el mayor salto gratis.
- En Peninsula: **FP16 Fragment Shaders = ON**. **Async Shaders = Off** (el GPL no lo
  soporta el NVK Tegra). **System Vulkan (NVIDIA Tegra)**. 540p Ultra Fast.
- 2ª corrida: el caché de shaders ya queda caliente → menos stutter.
- **Overclock en Switchroot Android:** actualmente no disponible en este setup. (Se podría
  vía kernel L4T; pendiente.)

**Recompilando — la palanca grande:**
- **Build AOT** (`./build.sh "/ruta/The Forest"` en vez de `--lazy`): pre-traduce todo el
  motor x86→ARM en vez de hacerlo en vivo (Lazy JIT) → menos carga de CPU, más FPS.
  OJO: el AOT **usa `TheForest.exe` al compilar**, así que **no puede ir en repo público**;
  hay que compilarlo en el **runner propio** (con Docker) o repo privado. Lib resultante ~167 MB.

---

## 7. Roadmap — NRO nativo de Horizon (el port "de verdad")

La prueba en Android ya demostró lo difícil (motor recompilado en A57, DXVK→Vulkan en
Maxwell, BCL de Mono). El NRO nativo debería ir **mejor**: overclock (sys-clk / Horizon-OC)
y sin el overhead de Android encima. Es más ingeniería que investigación.

Tareas:

1. **Mono sin JIT en vivo.** Horizon restringe la generación de código en runtime mucho
   más que Android → el Lazy (Cranelift JIT) probablemente no jala tal cual. Camino limpio:
   **AOT** para el motor + Mono en **AOT completo o intérprete** para el C#. (Es la parte clave.)
2. **Capa de plataforma con libnx** — reemplazar el Android/SDL/Java de Peninsula por
   Horizon: NWindow (pantalla), input (HID), audio; y **enlazar DXVK al `mesa-switch`**
   (el Vulkan que ya compiló el usuario: `ascencionhino-web/mesa-switch`, NVK loaderless).
3. **Toolchain devkitA64 + libnx** en vez del NDK de Android.
4. **Memoria:** modelo de memoria de Horizon vs las VAs fijas del motor recompilado
   (0x140000000…); puede necesitar ajuste de mapeo.

**Primer hito sugerido:** un NRO que arranque a log usando `mesa-switch`, luego ir subiendo
la escalera (triángulo → swapchain → motor → juego). Iría en su propia rama.

---

## 8. Créditos y licencias

- Adaptación a Switch (recompilación ARMv8.0, build CI): **Ascencion H.O y su equipo (NxMastersTeam)**.
- Project Peninsula (The Forest para Android): **XHYN-PH**. Runtime original: **zwaetschge**.
- pcrecomp (MIT), DXVK Native (zlib), Unity-Technologies/mono (MIT/LGPL), SDL3 (zlib), Cranelift.
- La APK **no contiene archivos del juego**; requiere copia propia de The Forest de PC.
- Ver `LICENSE` y `THIRD_PARTY_NOTICES.md` del proyecto.
