# Changelog

Formato basado en [Keep a Changelog](https://keepachangelog.com/es/1.1.0/) y
[SemVer](https://semver.org/lang/es/). El proyecto se empaqueta como
`tresenraya` (CPack) con versión **2.3.0**.

De dónde viene este repositorio: es la **reescritura modular** del juego
original de Leonardo (`Leonardo-dev02/Tic-tac-toe-cpp`, `main` @ `59cbae7`), que
solo tenía un `README.md` y un `main.cpp` de 191 líneas. El código original no se
reutiliza; el reparto de autoría está en `docs/CREDITOS.md`.

---

## [2.3.0] — 2026-12-31 — selector de idioma, auditoría de nombres, más efectos vectoriales y web verificada

Versión publicada como proyecto propio (antes era «Sin publicar»).

### Añadido

- **Librería `i18n`** (`libs/i18n/`, novena librería): tabla de textos en español
  e inglés por clave (`Entry{clave, español, inglés}`), idioma activo del proceso,
  `i18n::t("menu.level")`, `set_language()` y códigos `es`/`en`. Sin E/S y sin
  dependencias; el idioma lo fija el frontend (configuración o línea de
  comandos).
- **Selector de idioma en el juego**, con cambio **en caliente** (sin reiniciar):
  botón `ES` / `EN` de la esquina (menú y partida), fila **IDIOMA** de la
  configuración, tecla `L` en cualquier pantalla, opción `5` en la consola y
  `--idioma es|en` en la línea de comandos. En la web, el HTML (título, pista,
  pie y atributo `lang`) sigue al canvas con `window.TTT_setLang`.
- **Más efectos vectoriales** (100 % primitivas, sin bitmaps): destellos de cuatro
  puntas (`sparkle`), estrellas (`star`), halos exteriores (`glow_round_rect`),
  **barrido de luz** por los bordes de tarjetas y botones, **halos pulsantes** en
  hover, **aparición escalonada** de las celdas al entrar en la partida, estrellas
  que titilan, órbitas punteadas, viñeta en las esquinas, destello que recorre la
  línea ganadora y barra de acento que crece al abrir el resultado.
- **Capturas nuevas**: `capturas/menu_en.png` y `capturas/settings_en.png`
  (las 10 anteriores se regeneran con la interfaz nueva).
- **Pruebas**: `test_i18n` (idioma por defecto, cambio en caliente, códigos y
  claves completas en los dos idiomas) y 19 comprobaciones nuevas en
  `test_flujo` (botón ES/EN, fila IDIOMA, tecla `L`, geometría de la fila,
  persistencia y compatibilidad de claves antiguas).
- **`docs/CREDITOS.md`** (enlazado desde el README): quién es el autor original
  y quién el autor de la reescritura, qué escribió cada uno, qué es de quién y
  cómo se reconoce una aportación nueva. La licencia sigue siendo MIT conjunta.
- **`tools/web_smoke.py`**: prueba de humo del build web en Chromium headless
  (Playwright): canvas 560×780, una partida completa, historial en
  `localStorage`, cambio de idioma con `L` y consola sin errores. La misma que
  corre CI antes de publicar en Pages.

### Cambiado

- Todos los textos de la interfaz salen de `i18n` (menú, partida, resultado,
  estadísticas, configuración, netplay, consola y la página web): `view.cpp`,
  `app.cpp`, `netplay.cpp` y la consola ya no tienen cadenas literales.
- **Nombres de código en inglés** en toda la rama: la API de `libs/sound` pasa de
  `tic`/`clic`/`victoria`/`empate` a `tick`/`click`/`victory`/`draw`.
- `configuracion.txt` se **escribe con claves en inglés** (`theme`, `background`,
  `animations`, `quality`, `nodes`, `sound`, `board`, `k`, `level`, `language`);
  las claves antiguas en español (`tema`, `fondo`, `animaciones`, `calidad`,
  `nodos`, `sonido`, `tablero`, `nivel`, `idioma`) se siguen **leyendo** por
  compatibilidad.
- Las opciones de línea de comandos aceptan **alias en inglés** además de las
  españolas (`--capture`, `--theme`, `--board`, `--port`, `--join`,
  `--autopilot`, `--rounds`, `--language`, `--quality`, `--window`,
  `--no-config`, `--help`).
- El producto se nombra **Tres en Raya** también en el README (ya no se usa
  «Tic Tac Toe» en el texto; el repositorio se llama `TicTacToe`).
- La interfaz de configuración pasa de 8 a **9 filas** (se añade IDIOMA) y las
  filas se compactan para que quepan en 560×780; las etiquetas de las píldoras se
  encogen si no caben (p. ej. «UNBEATABLE» o «SPANISH» en inglés).
- El HTML de la web (`shell.html`) tiene `id` en el título, la pista y el pie para
  que el frontend pueda cambiarlos de idioma.

### Corregido

- **El build web no compilaba** (nunca se había ejecutado con Emscripten de
  verdad): `apps/web/CMakeLists.txt` apuntaba a `../libs/…` (rutas de
  `apps/libs`), pedía una librería CMake `emscripten` que no existe y no
  generaba HTML. Ahora usa `../../libs/…`, el puerto oficial de SDL2
  (`-sUSE_SDL=2`, con `find_package(SDL2)` en modo config) y nombra la salida
  `index.html` (`OUTPUT_NAME index`).
- `shell.html` no podía funcionar: usaba el marcador `{{{ Canvas }}}` (no existe;
  Emscripten solo sustituye `{{{ SCRIPT }}}`, `{{{ EXPORT_NAME }}}`,
  `{{{ SHELL_CSS }}}` y `{{{ SHELL_LOGO }}}`) y **no incluía `{{{ SCRIPT }}}`**,
  que es obligatorio. Ahora el canvas es un `<canvas id="canvas">` real, el
  módulo entra por `{{{ SCRIPT }}}` y se le pasa `Module.canvas`.
- **La persistencia en `localStorage` no guardaba nada**: el código llamaba a
  `FS.readFileSync`, que **Emscripten 7 ya no expone**, y `Module.FS` ni siquiera
  estaba exportado. Ahora `CMakeLists` añade `-sEXPORTED_RUNTIME_METHODS=FS` y
  el frontend lee/escribe con las primitivas síncronas (`FS.stat/open/read/write`)
  desde `window.TTT_fsRead` / `window.TTT_fsWrite` (definidos en `shell.html`).
- `web.yml` ya no compila SDL2 desde fuente ni fija la ruta de node a mano
  (`emsdk activate` deja las rutas absolutas): solo instala emsdk, compila,
  comprueba el paquete y pasa la prueba de humo.
- Consola: `choose_level()` leía dos líneas por elección (la primera se
  descartaba); ahora lee una sola línea y acepta Enter como «nivel por defecto».
- `docs/DECISIONES.md`: dos ADR nuevos (**ADR-13** `i18n` y cambio en caliente,
  **ADR-14** interfaz 100 % vectorial con efectos procedurales).

### CI

- `motor-y-consola`: comprueba que la consola cambia de idioma con la opción `5`
  (ES → EN → ES) sin salir del programa.
- `grafico`: capturas headless en inglés (`--idioma en`) para el menú y la
  configuración.
- `web.yml`: añade `tools/web_smoke.py` (Chromium headless) como paso obligatorio
  antes de publicar en Pages y vuelve a dispararse si cambia `apps/sdl/src`.

---

## [2.2.0] — 2026-12-30

Rama `rewrite/modular-v2` · **8 commits** sobre `main` (`59cbae7`) · 85 archivos
tocados: 83 añadidos, 1 modificado, 1 eliminado (**+11 244 / −201**).

> Esta versión no es un feature: es una **reescritura modular** del
> repositorio. Sustituye el `main.cpp` de la versión original por un proyecto
> CMake con **8 librerías**, **3 frontends** (consola, SDL2 y WebAssembly),
> pruebas, CI y documentación. El `main.cpp` original se elimina del árbol
> (queda en el histórico de git).

### Añadido

#### Arquitectura

- Proyecto **CMake modular** (`CMakeLists.txt` raíz, C++17, CMake ≥ 3.16): 8
  librerías estáticas con `include/` + `src/` y su propio `CMakeLists.txt`, 3
  aplicaciones y 10 suites de pruebas.
- Dependencias limpias entre librerías: `domain` y `rng` no dependen de nada;
  `ai` de `domain + rng`; `game` de `domain + ai`; `record` de
  `domain + ai + game`; `sound`, `stats` y `net` independientes. **Sin
  monolito**.
- `.gitignore` (los datos del jugador quedan fuera del repo).

#### Motor de juego (`libs/`)

- `domain`: reglas **N×N con K en línea** (3×3·K3, 4×4·K4, 5×5·K5), líneas
  ganadoras, empate, hash FNV-1a del tablero.
- `rng`: PRNG propio (no `std::mt19937`) para **reproducibilidad byte a
  byte** entre compiladores.
- `ai`: **minimax con poda alfa-beta**, 3 niveles de dificultad, profundidad +
  evaluación en tableros grandes, contador de nodos visible y semilla
  reproducible.
- `game`: sesión de partida (turnos, **deshacer**, marcador X / O / empates).
- `record`: formato binario propio **versionado (v2)** con suma FNV-1a;
  `game.ttt` de ejemplo en ese formato.
- `sound`: sintetizador de efectos propio (`tic`, `victoria`, `empate`, `clic`)
  sin archivos externos ni SDL_mixer.
- `stats`: historial de partidas (`historial.txt`) y **estadísticas por nivel**
  de dificultad.
- `net`: socket UDP + **protocolo v2 de 16 bytes** (ver *Netplay*).

#### Frontend de consola (`apps/console`)

- Mismo motor N×N·K que el resto de frontends, con menú de modos y entrada
  validada; compilación sin dependencias (g++ directo o CMake).

#### Frontend SDL2 (`apps/sdl`)

- **Interfaz vectorial**: fuente de trazo propia (sin SDL_ttf ni FreeType),
  `gfx` sobre `SDL_RenderGeometry` (degradados, halos, cápsulas, iconos),
  fondo animado y confeti.
- **6 pantallas**: menú, partida, resultado, estadísticas, configuración y
  online (LAN).
- **Configuración gráfica**: tema (oscuro / claro / retro), fondo animado,
  animaciones, calidad (1× / supersampling 2×), nodos de la IA, sonido,
  tablero N y K. Se guarda en `configuracion.txt` y se aplica al instante.
- **Controlador único** `app.{hpp,cpp}` compartido con el frontend web.
- **Ratón y teclado** (flechas + Enter, foco visible) y **deshacer** (botón
  DESHACER + tecla Z).
- **Animaciones**: aparición de X y O con ease-out, *shake* al ganar y línea
  ganadora con pulso; marcador en texto grande.
- **Ventana redimensionable**: `viewport.hpp` (letterbox), escena lógica de
  560×780 escalada con bandas negras, ratón traducido a coordenadas lógicas,
  `--ventana W H`.
- **Calidad ALTA real**: supersampling 2× en textura 1120×1560 reducida a
  560×780 con filtrado lineal (`--calidad 0|1`).
- **Capturas headless** (`--captura`) de los estados `menu`, `playing`,
  `result`, `stats`, `settings`, `online` con temas 0|1|2, y GIF (`--gif`).
- **Multijugador LAN** desde la interfaz: botón `ONLINE (LAN)`, píldora de
  conexión (rol + rival), estado «buscando rival…», `--puerto`,
  `--unir IP[:P]`, `--autopiloto` y `--rondas`.

#### Netplay fiable (protocolo v2)

- **Protocolo de 16 bytes** (big-endian): `0 tipo`, `1 celda`, `2-3 seq` (u16),
  `4-7 id` (u32), `8-11 peer_id` (u32), `12-15 session` (u32).
- Tipos: `HELLO` (1), `HELLO_ACK` (2), `MOVE` (3), `ACK` (4), `BYE` (5).
- **Numeración de secuencia + ACK** (el ACK lleva la secuencia confirmada),
  **reenvío cada 400 ms** hasta confirmar (máx. 5), **deduplicado** de
  jugadas repetidas, *timeout* de 3 s por silencio y **reconexión
  automática**: cada instancia lleva una `session` aleatoria para detectar
  que el rival se reinició, renegociar y empezar de cero con el tablero
  limpio.
- Reparto de roles: id mayor = `PLAYER_X`. Puerto por defecto **37777**,
  anuncios cada 400 ms.
- **Rematch** con tablero distinto y revancha tras empate/victoria.

#### Frontend web (`apps/web`)

- Compilación a **WebAssembly con Emscripten**: bucle con
  `emscripten_set_main_loop`, mismo controlador que SDL, táctil vía
  `SDL_HINT_TOUCH_MOUSE_EVENTS`.
- **Persistencia en `localStorage`** (`ttt_config`, `ttt_history`) que espeja
  `configuracion.txt` e `historial.txt` y los restaura al arrancar (guardado
  con *throttling* de 400 ms).
- `web.yml`: publicar en **GitHub Pages**.

#### Pruebas y calidad

- **10 suites** con `ctest` (**10/10**): `test_domain`, `test_rng`,
  `test_ai`, `test_session`, `test_serializer`, `test_sound`, `test_stats`,
  `test_net`, `test_netplay`, `test_flujo`.
- `test_flujo`: 62 comprobaciones (controlador, ratón/teclado,
  configuración ida y vuelta, geometría de ventana).
- `test_net`: 73 comprobaciones; `test_netplay`: 34 comprobaciones (dos
  procesos reales + escenario determinista con reloj falso: handshake, ACK,
  pérdida de ACK con reintento, deduplicado, timeout, reconexión y jugada
  posterior).
- **ASan + UBSan** con `detect_leaks=1`: 10/10 sin hallazgos.
- **Cobertura** con gcov (`tools/cobertura.py`, sin lcov): 38,8 % global;
  librerías al ~90–96 %.
- Compilación **sin warnings** con `-Wall -Wextra -Wpedantic` (y con `-Werror`).

#### CI (`.github/workflows/`)

- `ci.yml`: **6 jobs** — `motor-y-consola` (g++ y clang++ con `-Werror`),
  `grafico` (Linux + SDL2: capturas de las 6 pantallas, 16:9 y calidad ALTA,
  `ctest`, netplay de extremo a extremo con dos instancias reales y
  reproducibilidad), `windows` (MSVC + SDL2 estático: compila, `ctest` y
  captura headless; artefacto `captura-windows`), `sanitizadores` (ASan +
  UBSan), `cobertura` (gcov) y `determinismo` (objetos idénticos entre dos
  compilaciones).
- `web.yml`: Emscripten → Pages, con filtros de rutas.
- **`binarios.yml`**: compila y empaqueta los **binarios listos para jugar**:
  `tresenraya-2.2.0-linux-x86_64.tar.gz` (g++ + SDL2 estático, `libstdc++` y
  `libgcc` estáticos) y `tresenraya-2.2.0-windows-x86_64.zip` (MSVC + SDL2
  estático), cada uno con su `*.sha256`; se suben como artefactos en cada
  ejecución (`binarios-linux-x86_64`, `binarios-windows-x86_64`) y, al subir
  una etiqueta `v*`, se publica una **GitHub Release** con ambos adjuntos.
  `web.yml` también deja la versión web como artefacto (`web-jugable`).

#### Documentación y remates de portafolio

- `README.md` reescrito (características, estructura, compilar, pruebas, CI,
  Windows, reproducibilidad, hoja de ruta, demostración, navegador, licencia)
  + badge de CI + GIF de demo (`assets/juego.gif`).
- `PLAN.md` (hitos A–G, backlog 1–47, lo que no se hace a propósito).
- `docs/ARQUITECTURA.md`, `docs/DECISIONES.md` (**12 ADR** + diagramas
  mermaid), `docs/REPRODUCIBILIDAD.md`, `docs/GUIAS.md`.
- `CONTRIBUTING.md`, `LICENSE` (**MIT**) y este `CHANGELOG.md`.
- **10 capturas** en `capturas/` (menú, partida, resultado, estadísticas,
  configuración, online, 5×5, tema claro, tema retro, ventana 16:9).

#### Empaquetado y utilidades

- `scripts/run.sh [sdl|console|test|web]`.
- `install()` y **CPack** (`tresenraya` 2.2.0, ZIP + TGZ).
- `tools/cobertura.py` (cobertura con gcov sin depender de lcov).
- Paquetes de binarios listos para jugar (`paquete/` local o artefactos de
  `binarios.yml`): ejecutables + `README.md`, `LICENSE`, `CHANGELOG.md` y
  `doc/`.

#### Licencia y propiedad intelectual

- `LICENSE`: **MIT** con copyright de **Omar Palomares Velasco**
  (`github.com/omarPVP123131`) y nota de atribución al autor original del juego,
  Leonardo (`github.com/Leonardo-dev02`). Al publicarse como proyecto propio no
  se comparte código con el repositorio original, así que la licencia es de Omar
  sobre su código y el original se menciona como origen.
- `docs/CREDITOS.md` y el README documentan el reparto (autor original /
  autor de la reescritura) y que la rama de 12 commits se puede ofrecer como PR
  al repositorio original si su autor la quiere.
- `README.md` (en inglés) y `README.es.md` (en español): el proyecto se publica
  con la presentación en inglés y la documentación técnica en español.

### Cambiado

- `main.cpp` (191 líneas, 3×3 fijo, solo consola) → arquitectura modular con
  N×N·K y 3 frontends.
- El `README.md` original (18 líneas, sin build ni pruebas) se sustituye por
  documentación completa.
- Las reglas pasan de 3×3 fijo a **N×N con K en línea** configurable.
- El juego original se juega ahora también con ratón/teclado en SDL2 y en el
  navegador; la versión de consola mantiene el espíritu original.

### Eliminado

- **`main.cpp`** del árbol de `main` (queda en el histórico de git; el commit
  `refactor!` lo marca como cambio incompatibilizador).

### Portabilidad

- **Linux** (GCC / Clang), **Windows** (MSVC; `libs/net` con rama Winsock2:
  `WSAStartup`, `closesocket`, `ioctlsocket`, `inet_pton/ntop`) y
  **WebAssembly** (Emscripten).
- El motor, la consola y las pruebas no necesitan dependencias externas; SDL2
  solo para el frontend gráfico.

### Seguridad

- No hay cambios de seguridad: es un juego local/LAN sin cifrado ni entrada de
  red hostil (ver limitaciones).

### Limitaciones conocidas

- El build web **no se compiló con Emscripten** en el entorno donde se preparó
  la rama (solo `-fsyntax-only` con un stub de `emscripten.h`); lo valida
  `web.yml` en el primer push.
- El job de **Windows no se ejecutó en Windows** (no había MSVC en ese
  entorno); la rama Winsock2 se revisó contra la API.
- El modo online no aplica en el navegador (no hay UDP).
- Sin NAT traversal ni multijugador por internet: es LAN por diseño.

### Cómo probarlo

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j 4
ctest --test-dir build --output-on-failure        # 10/10
./build/apps/sdl/tresenraya_sdl                   # jugar
./build/apps/sdl/tresenraya_sdl --unir IP --puerto 37778
python3 tools/cobertura.py build                  # cobertura
```

---

## [Versión original] — `main` @ `59cbae7` (2026-02-05)

- Un único `main.cpp` (**191 líneas**) en consola: tablero 3×3, fichas X/O,
  ganador o empate.
- Tres opciones: jugar contra la computadora, jugar contra otra persona en
  local, salir.
- **Sin** build system, sin pruebas, sin CI, sin licencia y sin dependencias.
- `README.md` de 18 líneas con la historia del proyecto.

### Comparativa

| | Versión original (`main`) | v2.2.0 (`rewrite/modular-v2`) |
|---|---|---|
| Archivos rastreados | 2 (`README.md`, `main.cpp`) | 82 |
| Código C++ | 191 líneas, 1 archivo | ~8 200 líneas (1 857 libs · 4 823 apps · 1 558 tests) |
| Reglas | 3×3 fijo | N×N con K en línea (3×3·K3 … 5×5·K5) |
| Frontends | consola | consola, SDL2, WebAssembly |
| Build | ninguno | CMake + `scripts/run.sh` + `install()` + CPack |
| Pruebas | — | 10 suites, `ctest` 10/10, ASan+UBSan, cobertura |
| CI | — | 6 jobs + `web.yml` |
| Documentación | 1 README | 8 documentos + 12 ADR + CHANGELOG |
| Licencia | — | MIT |
| Multijugador | 2 jugadores en el mismo teclado | LAN por UDP con protocolo fiable (secuencia, ACK, reintentos, reconexión) |
| Empaquetado | — | `tresenraya 2.3.0` (ZIP + TGZ) |

---

[Versión original]: https://github.com/Leonardo-dev02/Tic-tac-toe-cpp/tree/59cbae7
[2.3.0]: https://github.com/omarPVP123131/TicTacToe/releases/tag/v2.3.0
[2.2.0]: https://github.com/omarPVP123131/TicTacToe/releases/tag/v2.2.0