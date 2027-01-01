# Arquitectura del proyecto

## Equivalente a los "crates" en C++

En Rust los **crates** son módulos con una responsabilidad única, con su propia
`Cargo.toml` y separación clara de API pública e implementación. En C++ el
equivalente directo es una **librería estática** con su propio `CMakeLists.txt`,
una carpeta `include/` (API pública) y una carpeta `src/` (implementación).
Cada librería es un **módulo independiente** que depende solo de lo que necesita.

El proyecto está dividido así, **estrictamente por responsabilidades**:

```
libs/  (librerías = módulos de dominio, sin E/S)
├── domain/   reglas puras del tablero (N×N con K en línea)
├── rng/      aleatoriedad determinista (generador propio)
├── ai/       inteligencia artificial (depende de domain + rng)
├── game/     sesión de juego (depende de domain + ai)
├── record/   serialización binaria (depende de domain + ai + game)
├── sound/    sintetizador de fx (no depende de nada)
├── stats/    historial + estadísticas (depende de domain + ai)
├── net/      red local UDP (descubrimiento + mensajes; no depende de nada)
└── i18n/     textos de interfaz ES/EN/PT e idioma activo (no depende de nada)

apps/  (frontends = ejecutables que consumen librerías, no entre sí)
├── console/  interfaz de terminal
├── sdl/      interfaz gráfica SDL2
└── web/      versión WebAssembly (Emscripten; reutiliza el dibujo de sdl)

tests/ (pruebas por librería)
```

Ninguna librería depende de otra salvo de las que realmente necesita. Los
frontends dependen de las librerías, pero **nunca entre sí**. Esto evita
cualquier estructura monolítica: cada módulo se compila, se prueba y se
reutiliza por separado.

## Diagrama de capas y dependencias

```
┌─────────────────────────────────────────────────────────┐
│  APPS (frontends, E/S)                                    │
│  console/  sdl/   (dependen de librerías, no entre sí)   │
└────────────────────────┬────────────────────────────────┘
                         │ usan la API pública de
┌────────────────────────▼────────────────────────────────┐
│  LIBS (módulos de dominio, sin E/S)                      │
│                                                          │
│  domain  (tablero)          ← no depende de nada         │
│    ▲                                                       │
│    │                                                       │
│  rng   (PRNG propio)        ← no depende de nada         │
│    ▲                                                       │
│    │                                                       │
│  ai     (IA/minimax)         ← domain + rng              │
│    ▲                                                       │
│    │                                                       │
│  game (sesión)           ← domain + ai                 │
│    ▲                                                       │
│    │                                                       │
│  record (serialización)    ← domain + ai + game      │
│  sound  (sintetizador fx)  ← no depende de nada      │
│  stats  (historial)        ← domain + ai             │
│  net    (red LAN/UDP)      ← no depende de nada      │
│  i18n   (textos ES/EN/PT)  ← no depende de nada      │
└─────────────────────────────────────────────────────────┘
```

## Cada librería: función y archivos

### `libs/domain/` — reglas puras
**Responsabilidad:** saber qué es una jugada legal, quién gana y cuándo hay
empate. Es la única fuente de verdad sobre el juego. No tiene E/S, no tiene
aleatoriedad, no tiene estado global.

El tablero es **general**: `Board(side, k)` es un N×N con K en línea
(3 ≤ side ≤ 15, 3 ≤ k ≤ min(side, 15)). El clásico 3×3-K3 es solo una
instancia. Las líneas ganadoras no son una constante: se **generan** con
`all_lines(side, k)` (filas, columnas y las dos diagonales) y se cachean.

- `include/domain/board.hpp` — API pública: `Board`, `Player`, `State`,
  `Line`, `all_lines`, `opposite`, `fnv1a`, `kMaxCells`…
- `src/board.cpp` — implementación: `play`, `state`, `winning_line`,
  `fingerprint`, `to_text`, `from_text`.

### `libs/rng/` — aleatoriedad determinista
**Responsabilidad:** generar aleatoriedad **determinista**. No usa
`std::mt19937` porque el estándar no fija `uniform_int_distribution`:
libstdc++, MSVC STL y libc++ pueden devolver secuencias distintas para la misma
semilla. Con este generador propio, la misma semilla da la misma partida en
cualquier máquina: base de la reproducibilidad byte a byte.

- `include/rng/random.hpp` — API pública: `RandomEngine`, `next`, `range`.
- `src/random.cpp` — implementación (muestreo con rechazo, sin sesgo).

### `libs/ai/` — inteligencia artificial
**Responsabilidad:** decidir la mejor jugada para un jugador. La IA es un objeto
con estado (su generador), no una función con `rand()` global.

- `include/ai/engine.hpp` — API pública: `Level`, `Engine`, `level_name`,
  `level_from_text`.
- `src/engine.cpp` — implementación: `random_move`, `win_or_block`, `minimax`,
  `minimax_value`. El minimax **separa valor de jugada** (negamax): confundir
  ambos fue el bug que dejaba que la IA perdiera.
- `include/ai/puzzle.hpp` / `src/puzzle.cpp` — **generador de puzles diarios**:
  `daily_puzzle(seed)` devuelve una posición 3×3 con victoria forzada en 1 o 2
  jugadas (semilla → mismas jugadas de partida, búsqueda exhaustiva) y
  `has_forced_win(board, player, depth)` comprueba si la hay. Sin E/S.

### `libs/game/` — sesión de juego
**Responsabilidad:** la sesión: tablero + turno + historial + estado. Valida
turnos, detecta el final y permite `undo()`. Todo su estado es
serializable, y por tanto reproducible.

- `include/game/session.hpp` — API pública: `Move`, `Session`.
- `src/session.cpp` — implementación.

### `libs/record/` — serialización binaria y SVG
**Responsabilidad:** grabar y reproducir partidas en un formato binario propio,
versionado, con suma de comprobación, y exportar un tablero como dibujo
vectorial. Trabaja sobre bloques de bytes; los frontends se encargan de
leer/escribir archivos.

- `include/record/serializer.hpp` — API pública: `Record`, `Bytes`,
  `serialize`, `deserialize`, `reproduce`, `read_file`, `write_file`.
- `src/serializer.cpp` — implementación del formato. Ver `REPRODUCIBILIDAD.md`.
- `include/record/svg.hpp` / `src/svg.cpp` — `board_to_svg(board, title,
  caption)`: un tablero N×N como SVG de 480×560 escrito a mano (sin librerías):
  casillas redondeadas, cruces y círculos de trazo, y pie con título y subtítulo
  escapados para XML. Determinista: el mismo tablero da siempre el mismo texto
  (lo usan la tecla `E` del resultado y `tests/test_serializer.cpp`).

### `libs/net/` — red local (LAN)
**Responsabilidad:** descubrimiento y comunicación entre dos instancias del
juego en la red local **sin servidor**. Encapsula un socket UDP. El protocolo
**v2** usa datagramas de **16 bytes**: tipo (1), celda (1), número de secuencia
(2), id del remitente (4), id del destinatario (4) y **sesión aleatoria** del
remitente (4), todo en big-endian. Hay cinco tipos: `HELLO` (anuncio
broadcast), `HELLO_ACK` (confirmación del handshake), `MOVE` (jugada con
secuencia), `ACK` (confirmación de recepción) y `BYE` (despedida). El puerto
por defecto es 37777. No sabe nada del juego: la fiabilidad (reenvíos, timeouts,
reconexión) es responsabilidad de `netplay`.

- `include/net/lan.hpp` — API pública: `MessageType`, `Message`, `encode`,
  `decode`, `generate_id`, `Lan` (`open`, `close`, `announce`, `send_to`,
  `send_move`, `receive`, `session`, `new_session`).
- `src/lan.cpp` — sockets: POSIX (`sys/socket.h`) y **Winsock2** en Windows
  (`#ifdef _WIN32`, `WSAStartup`/`closesocket`/`ioctlsocket`); `SO_REUSEADDR` y
  `SO_BROADCAST` en ambos.

### `libs/stats/` — historial, estadísticas y logros
**Responsabilidad:** registrar los resultados de las partidas terminadas,
calcular estadísticas por nivel de dificultad y decidir qué logros están
desbloqueados. Guarda el historial en
`historial.txt` (texto plano determinista: `<fecha> <X|O|D> <F|N|I> <ficha>`).
El jugador se considera la X: ganar la X es victoria, perder la O es derrota.

- `include/stats/history.hpp` / `src/history.cpp` — `History`, `GameResult`,
  `LevelStats`, `DayStat`; `save()`/`load()`, `stats_for(level)`,
  `daily_streak`/`daily_played`, `puzzle_solved`/`puzzle_played`,
  `last_days(today, days)` (actividad por día, para el mini-gráfico), `clear()`
  y `to_csv()` (historial a CSV, para `--exportar`), y los días de calendario
  `prev_day`/`next_day` (con el algoritmo de Hinnant, sin zona horaria).
- `include/stats/achievements.hpp` / `src/achievements.cpp` — los **trece
  logros** (`enum class Achievement`, `kAchievements`) y
  `evaluate_achievements(history, today)`: función **pura** del historial y de la
  fecha de hoy que devuelve `AchievementState{unlocked, progress, target}` para
  cada logro. No guarda nada ni añade ficheros: si mañana se cambia una regla,
  los logros se recalculan solos al arrancar. El frontend copia el resultado a
  `UiState::ach_unlocked/ach_progress/ach_target` en `refresh_stats()` y la
  página 3 de `ESTADISTICAS` lo dibuja. El
  formato de texto es versionado hacia atrás: `<fecha> <X|O|D> <F|N|I>
  <ficha> [d] [p] [m=<lado>x<k>:<jugadas>]` (`d` reto diario, `p` puzle).

### `libs/sound/` — sintetizador de efectos
**Responsabilidad:** generar efectos de sonido (tick, click, victory, draw) como
datos WAV en memoria, sin E/S ni dependencias. Se sintetiza en código (no se
usa SDL_mixer ni se descargan archivos) para mantener cero dependencias del
sistema y la reproducibilidad. El frontend reproduce los bytes con la API de
audio de SDL2.

- `include/sound/synth.hpp` — API pública: `tick`, `click`, `victory`, `draw`.
- `src/synth.cpp` — generación de ondas con envolvente + empaquetado WAV.

### `libs/i18n/` — textos de interfaz (español / inglés / portugués)
**Responsabilidad:** resolver los textos de la interfaz según el idioma activo.
Toda la tabla vive aquí (`Entry{clave, español, inglés, portugués}` en
`src/i18n.cpp`, 293 claves × 3 idiomas) y el resto del código pide por clave con
`i18n::t("menu.level")`. No tiene E/S ni dependencias: el idioma lo fija el
frontend (desde `configuracion.txt` o la línea de comandos) y se puede cambiar en
caliente con `set_language()`, así que el siguiente frame ya se dibuja en el
otro idioma. Las claves están en inglés y la prueba `test_i18n` falla si alguna
no tiene texto en alguno de los tres idiomas (y comprueba que las traducciones
llevan acentos y saltos de línea de verdad).

- `include/i18n/i18n.hpp` — API pública: `Language` (`Spanish` / `English` /
  `Portuguese`), `kLanguageCount`, `language_at(índice)`, `language()`,
  `set_language()`, `t(clave)`, `language_code()` (`"es"` / `"en"` / `"pt"`) y
  `language_from_code()`.
- `src/i18n.cpp` — la tabla completa de textos y el estado del idioma activo.

## Cada frontend

### `apps/console/`
**Responsabilidad:** leer teclado y mostrar texto. **No sabe las reglas**: todo
lo del juego vive en las librerías. Sabe grabar y reproducir partidas.

- `src/main.cpp` — bucle, menú, entrada a prueba de EOF, grabación/reproducción.

### `apps/sdl/`
**Responsabilidad:** dibujar y leer ratón/teclado. **No sabe las reglas**. Se
divide en capas para que cambiar la interfaz no toque la lógica:

- `src/ui.hpp` — **modelo y geometría** (sin dibujo): paletas de los tres
  temas, `Settings` (configuración gráfica), `Screen` (menú, partida, resultado,
  estadísticas, configuración, repetición y ayuda), geometría 560×780 (tablero
  N×N calculado, botones, píldoras) y helpers de animación (`appear_scale`,
  `shake_offset_y`, `screen_fade`, `is_pressed`, `motion_ok` para
  `prefers-reduced-motion` y el reloj congelado de las capturas E2E).
- `src/font.hpp/.cpp` — **fuente vectorial propia** (trazo simple, rejilla
  4×6 unidades, A–Z, 0–9, puntuación y acentos). No usa SDL_ttf ni `.ttf`:
  se dibuja con los mismos triángulos que el resto (ver `gfx`).
- `src/gfx.hpp/.cpp` — **caja de dibujo vectorial** sobre `SDL_RenderGeometry`:
  lotes de vértices (`Canvas`), rectángulos redondeados, degradados, círculos
  con halo radial, cápsulas, polilíneas, arcos, sombras, texto (con degradado y
  sombra), destellos de cuatro puntas (`sparkle`), estrellas (`star`), halos
  exteriores (`glow_round_rect`) e iconos vectoriales. Todo en coordenadas
  lógicas × `scale` (supersampling 2× en calidad alta).
- `src/view.hpp/.cpp` — **escenas**: fondo animado (halos, partículas, órbitas
  punteadas, estrellas que titilan y viñeta), botones con halo y barrido de luz,
  tablero con aparición escalonada de celdas, fichas X/O, línea ganadora con
  destello, confeti y una función de dibujo por pantalla. Los textos salen de
  `i18n` (español / inglés). Solo consume `ui.hpp` y `game::Session`.
- `src/app.hpp/.cpp` — **controlador**: máquina de pantallas, entrada
  (ratón/teclado/foco), turnos de la IA con pausa, revancha, deshacer,
  historial, configuración (`configuracion.txt`), **partida a medias**
  (`partida.txt`, ver ADR-26) y red. No dibuja ni abre ventanas: el mismo código
  lo usan el frontend SDL y el web.
- `src/netplay.hpp/.cpp` — **lógica del juego en red** sobre `libs/net`
  (protocolo v2): descubrimiento (HELLO broadcast o directo con `--unir`),
  handshake `HELLO`/`HELLO_ACK`, reparto de roles (el id mayor es la X),
  `MOVE` con número de secuencia **reenviado hasta recibir `ACK`**,
  deduplicado de jugadas repetidas, `session` aleatoria para detectar reinicios
  del rival, `BYE` → vuelta al menú y **reconexión automática** tras un
  silencio de 3 s (misma sesión, buscando rival otra vez).
- `src/viewport.hpp` — **geometría de ventana** (sin SDL): `letterbox()`
  calcula el rectángulo destino de la escena lógica 560×780 dentro de una
  ventana de cualquier tamaño y `to_logical()` traduce coordenadas de ratón.
  Es lo único que hay que probar para la ventana redimensionable
  (`tests/test_flujo.cpp`).
- `src/player.hpp/.cpp` — reproductor de efectos con la API de audio de SDL2
  (sin SDL_mixer).
- `src/main.cpp` — **armazón**: ventana redimensionable, renderer, cadena de
  presentaciones (`app.render → [ss 2×] → scene_tex → ventana`), bucle de
  eventos (con traducción de ratón) y modos de línea de comandos (`--captura`,
  `--gif`, `--puerto`, `--unir`, `--autopiloto`, `--tema`, `--tablero`,
  `--calidad`, `--ventana`, `--exportar`).

### `apps/web/`
**Responsabilidad:** la misma interfaz que SDL, compilada a **WebAssembly** con
Emscripten para jugar en el navegador sin instalar nada. Reutiliza **todo el
controlador** (`app.cpp`) y el dibujo (`view.cpp`, `gfx.cpp`, `font.cpp`,
`player.cpp`) del frontend SDL: solo cambia el bucle principal, que Emscripten
gestiona con `emscripten_set_main_loop`. El modo online no aplica en el
navegador (no hay sockets UDP) y lo avisa en el menú.

- `CMakeLists.txt` — build autocontenido para Emscripten (`emcmake cmake -S apps/web
  -B build/web`). En Emscripten no se compila SDL2: se usa el puerto oficial
  (`-sUSE_SDL=2`), que instala su `sdl2-config.cmake` en el sysroot y
  `find_package(SDL2)` lo encuentra en modo config. El ejecutable se nombra
  `index.html` (`OUTPUT_NAME index`) para que Pages sirva la raíz, y se exporta
  `FS` (`-sEXPORTED_RUNTIME_METHODS=FS`) porque el frontend lo usa desde
  `EM_ASM`. En escritorio queda el fallback de `SDL2_STATIC_DIR`, igual que en
  `apps/sdl`.
- `src/main.cpp` — bucle principal web (mismos `app`/`present` que SDL) más la
  **persistencia** en `localStorage` (`ttt_config`, `ttt_history` espejan
  `configuracion.txt` e `historial.txt` con `EM_ASM`) y el **táctil**
  (`SDL_HINT_TOUCH_MOUSE_EVENTS`).
- `shell.html` — plantilla HTML: canvas (`id="canvas"`), textos de la página
  (`window.TTT_setLang`), helpers de lectura/escritura del MEMFS
  (`window.TTT_fsRead` / `window.TTT_fsWrite`, con `FS.stat/open/read/write`
  porque Emscripten 7 ya no trae `FS.readFileSync`) y `{{{ SCRIPT }}}`, que
  Emscripten sustituye por el `<script>` del módulo.
- `.github/workflows/web.yml` — CI que instala emsdk, compila, pasa
  `tools/web_smoke.py` en Chromium headless y publica en Pages.

## Utilidades del repositorio (fuera de las librerías)

- `scripts/run.sh` — compila y ejecuta en un comando (`sdl`, `console`, `test`,
  `web`); respeta `SDL2_DIR` y `JOBS`.
- `tools/cobertura.py` — cobertura con `gcov` (sin `lcov`): recorre los
  `.gcno`, resuelve las fuentes con la caché de CMake y resume por módulo.
- `tools/web_smoke.py` — prueba de humo y E2E visual del build web: sirve
  `build/web` por HTTP, lo abre en Chromium headless (Playwright) con `?e2e=1`
  y comprueba canvas 560×780, PWA (manifest y service worker), una partida
  completa con el historial en `localStorage`, el reto diario, la repetición,
  el cambio de idioma con `L` y que la consola no tenga errores. Con
  `--compare screenshots/web` compara además 7 capturas deterministas contra
  sus referencias (`--update-screenshots` las regenera).
- `tools/capturas.py` — regenera las capturas de escritorio `screenshots/*.png`
  con el modo `--captura` del frontend SDL (datos de ejemplo fijos).
- `tools/make_icons.py` — genera los iconos de la PWA (`apps/web/pwa/`) y el
  icono de escritorio (`apps/sdl/tresenraya.png`) desde el logotipo del juego
  (Pillow, determinista).
- `tools/medir_web.py` — mide el arranque de la web: peso de `index.html`,
  `index.js` e `index.wasm` y milisegundos hasta el primer fotograma
  (`window.TTT_first_frame_ms`), con la caché vacía en cada pasada.
- `CMakeLists.txt` raíz — además de reunir librerías y apps, añade
  `install()` (`~/.local/bin`, `~/.local/share/tresenraya` y, si hay frontend
  SDL, la entrada `.desktop` y el icono en `share/applications` y
  `share/icons/hicolor/...`) y `CPack` (`cpack --config build/CPackConfig.cmake`
  → `.zip`/`.tar.gz`).
- `packaging/instalar.sh` + `packaging/LEEME.txt` — instalador de usuario del
  paquete Linux (sin root) y sus instrucciones; los copia
  `scripts/build-linux-portable.sh` dentro del tarball.
- `.github/workflows/` — `ci.yml` (5 trabajos) y `web.yml` (Emscripten → Pages).

## Reglas de arquitectura (no romperlas)

1. **Ninguna librería tiene E/S.** Nada en `libs/` puede tener `cout`,
   `printf`, `SDL_*`, archivos, `rand()` o estado global.
2. **Dependencias explícitas y mínimas.** Cada librería solo enlaza lo que
   necesita (`target_link_libraries`). No hay ciclos.
3. **La API pública vive en `include/`.** La implementación en `src/`. Lo
   externo solo ve `include/`.
4. **El frontend no comprueba reglas.** En `apps/` no debe aparecer un `if`
   que compruebe si alguien ganó. Si aparece, esa lógica va al domain.
5. **Todo el estado del juego es serializable.** Si un estado no se puede
   serializar, no se puede reproducir.

## Cómo añadir un nuevo módulo o frontend

**Nueva librería** (p. ej. sonido):
1. Crea `libs/<nombre>/` con `CMakeLists.txt`, `include/<nombre>/*.hpp`,
   `src/*.cpp`.
2. Enlaza solo las librerías que necesite.
3. En el `CMakeLists.txt` raíz: `add_subdirectory(libs/<nombre>)`.

**Nuevo frontend** (p. ej. web):
1. Crea `apps/<nombre>/` con `CMakeLists.txt` y `src/main.cpp`.
2. Enlaza las librerías de dominio que necesite + su librería gráfica.
3. En el raíz: `add_subdirectory(apps/<nombre>)`.
4. **No toques** `libs/` si el frontend no añade lógica nueva. Si necesita algo
   del dominio que no existe, **añade la API al dominio**, no lo computes en el
   frontend.
