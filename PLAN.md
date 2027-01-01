# Plan a futuro: Tres en Raya (C++17 + SDL2, arquitectura modular)

> Este documento describe la arquitectura actual (organización por librerías,
> equivalente a crates), las decisiones tomadas y la hoja de ruta por hitos. El
> proyecto ya tiene **arquitectura profesional por responsabilidades,
> reproducibilidad byte a byte y documentación**. Lo que sigue es qué añadir.

## 0. Estado actual

| Componente | Estado | Qué contiene |
|---|---|---|
| **Libs** (`libs/`) | ✅ 9 librerías | `domain` (reglas N×N-K), `rng` (PRNG propio), `ai` (minimax alpha-beta), `game` (sesión), `record` (serialización v2), `sound` (sintetizador de fx), `stats` (historial/estadísticas), `net` (red LAN/UDP), `i18n` (textos ES/EN con cambio de idioma en caliente). Sin dependencias monolíticas. |
| **Apps** (`apps/`) | ✅ completo | `console` (terminal, N×N-K), `sdl` (SDL2: interfaz vectorial, 6 estados, configuración, netplay fiable, ventana redimensionable), `web` (WebAssembly + Pages, mismo controlador, persistencia en `localStorage`). |
| **Pruebas** | ✅ 12 suites, todas pasan | Una por librería: domain, rng, ai, game, record, sound, stats, net, netplay (dos procesos reales + escenario determinista con reloj falso), i18n (idioma en caliente y claves completas), **fuzz** (decodificadores `record`/`net` con bytes basura) y flujo (controlador UI, 111 comprobaciones). |
| **Reproducibilidad** | ✅ verificada | Misma semilla = misma partida byte a byte. Formato de registro propio con suma. Compilación determinista. |
| **CI** | ✅ 6 jobs + web | gcc/clang con `-Werror` (y consola con idioma en caliente), SDL2 con capturas headless (6 estados en español e inglés, 16:9, ALTA), netplay de extremo a extremo (2 instancias), **ASan + UBSan**, **cobertura con gcov**, **Windows (MSVC + Winsock2)**, determinismo de compilación, build web (Emscripten). |
| **Documentación** | ✅ | `docs/ARQUITECTURA.md`, `docs/DECISIONES.md` (31 ADR + diagramas), `docs/REPRODUCIBILIDAD.md`, `docs/GUIAS.md`, `README.md`, `CONTRIBUTING.md`, `LICENSE`. |

## 1. Decisiones arquitectónicas (ya cerradas)

1. **Organización por librerías estáticas** (equivalente a los crates de Rust):
   cada módulo tiene su propio `CMakeLists.txt`, `include/` (API pública) y
   `src/` (implementación). **No hay monolito**: cada librería depende solo de
   lo que necesita.
2. **Generador PRNG propio** (`libs/rng/`), no `std::mt19937`, para garantizar
   reproducibilidad byte a byte entre compiladores.
3. **Formato de registro binario propio** (`libs/record/`), versionado, con
   suma FNV-1a.
4. **Fuente vectorial propia** (trazo, sin SDL_ttf, sin FreeType, sin `.ttf`) y
   **caja de dibujo vectorial** propia sobre `SDL_RenderGeometry`: cero
   dependencias externas y bordes suaves con supersampling 2×.
5. **SDL2** como librería gráfica, con **Emscripten** como camino a web.

### Dependencias entre librerías

```
domain   ← no depende de nada
rng      ← no depende de nada
ai        ← domain + rng
game   ← domain + ia
record  ← domain + ai + game
apps/*    ← las librerías que necesiten + E/S
```

## 2. Hoja de ruta por hitos

### Hito A — Cimientos (✅ hecho)
Librerías modulares, IA, consola, SDL2, pruebas por librería, CI,
reproducibilidad, documentación.

### Hito B — Gráfico jugable (v0.3) · 8–12 h

Objetivo: la versión SDL se puede jugar de principio a fin con ratón, sin
consola.

- [x] Dividir `apps/sdl/src/` en `ui.hpp` (modelo de estado), `view.hpp/.cpp`
      (dibujo) y `main.cpp` (bucle de eventos).
- [x] Menú inicial con `1 JUGADOR (elegir nivel)` / `2 JUGADORES`.
- [x] Pantalla de resultado con botón `REVANCHA` y `MENÚ`.
- [x] Marcador persistente en la sesión (X / O / empates).
- [x] Insinuación de celda al pasar el ratón (ya esbozada).
- [x] Ventana redimensionable sin romperse: `viewport.hpp` (letterbox), ver hito G.
- [x] Captura automática en CI de 3 estados: menú, partida, victoria.

**Criterio de "terminado"**: alguien que no sabe nada del proyecto abre el
juego y puede jugar una partida completa sin leer instrucciones ni tocar la
terminal.

### Hito C — Que se sienta bien (v1.0) · 10–14 h

- [x] **Animaciones**: X y O aparecen con escala ease-out (SDL_GetTicks), y el
      tablero hace *shake* al ganar.
- [x] **Resaltado de línea ganadora** (ya había base: `winning_line()`).
- [x] **Sonido** con sintetizador propio (`libs/sound/`): `tic`, `victoria`,
      `empate`, `clic`, sin SDL_mixer y sin archivos externos. Botón de silencio.
      *Generado en código para mantener cero dependencias del sistema.*
- [x] **Turno de la máquina con pausa** de ~300 ms y texto "pensando...".
- [x] **Marcador en texto grande**.
- [x] **Accesibilidad mínima**: jugar también con teclado (flechas + Enter).
- [x] README con GIF de 5 segundos jugando (`assets/juego.gif`, generado con `--gif`).

### Hito D — En el navegador (v1.1) · 6–10 h

- [x] Compilar con Emscripten (`apps/web/CMakeLists.txt` autocontenido).
- [x] Cambiar el bucle principal a `emscripten_set_main_loop` (`apps/web/src/main.cpp`).
- [x] Publicar en **GitHub Pages** con un workflow de Actions (`web.yml`).
- [x] Enlace en el README: "jugar ahora".
- [x] Cuidado con el tamaño: `-O2` y `-sASSERTIONS=0`.

### Hito E — Extras con criterio (v2.0) · cuando apetezca

Elegir **una o dos**, no todas. Se eligieron cinco que encajan sin romper la
arquitectura: N×N-K, deshacer, alpha-beta con contador, historial/estadísticas
y temas.

- [x] Board **NxN con K en línea**: `Board(side, k)` generaliza las reglas y
      `all_lines(side, k)` genera las líneas ganadoras; la IA usa minimax exacto
      en 3×3-K3 y búsqueda con profundidad + evaluación en tableros grandes.
      Consola, SDL y web usan el mismo tablero.
- [x] **Historial de partidas** en `historial.txt` (librería `stats`).
- [x] **Deshacer** jugada (botón DESHACER + tecla Z; base `game::Session::undo()`).
- [x] **Estadísticas** por nivel de dificultad (pantalla ESTADISTICAS).
- [x] IA **alpha-beta** con contador de nodos visible en pantalla.
- [x] Menú de **temas** (oscuro / claro / retro).

### Hito F — Red local y nueva interfaz (v2.1) ✅ hecho

Dos encargos pendientes del informe de estado: el **netplay** completo y una
**interfaz moderna** con **configuración gráfica**.

- [x] **`libs/net`**: socket UDP, `encode`/`decode` (6 bytes), `HELLO` broadcast,
      `MOVE`, `BYE`, `generate_id`, puerto 37777, `SO_REUSEADDR`/`SO_BROADCAST`.
- [x] **`apps/sdl/src/netplay.{hpp,cpp}`**: descubrimiento, handshake, reparto
      de roles (id mayor = X), jugadas, `BYE` → menú, `restart_round` para la
      revancha. Probado con dos procesos reales (`tests/test_netplay.cpp`).
- [x] **Netplay en la interfaz**: botón `ONLINE (LAN)` en el menú, píldora de
      conexión (rol + rival), estado «buscando rival…», deshabilitado en el
      navegador, `--puerto`, `--unir IP[:P]` y `--autopiloto` para CI.
- [x] **Configuración gráfica** (pantalla `CONFIGURACION`): tema, fondo animado,
      animaciones, calidad (1× / supersampling 2×), nodos de la IA, sonido,
      tablero N y K. Se guarda en `configuracion.txt` y se aplica al instante.
- [x] **Interfaz vectorial**: fuente de trazo propia, `gfx` (lotes
      `SDL_RenderGeometry`, degradados, halos, cápsulas, iconos), escenas nuevas
      (fondo animado, confeti, línea ganadora con pulso) y **cinco pantallas**:
      menú, partida, resultado, estadísticas y configuración. Sin textos
      encimados (revisado con capturas headless de las 5 pantallas y 3 temas).
- [x] **Controlador único** `apps/sdl/src/app.{hpp,cpp}` compartido por SDL y
      web; `main.cpp` queda como armazón (ventana, renderer, CLI).
- [x] **CI**: job de netplay (dos instancias reales) + capturas de las 5 pantallas.
- [x] **Documentación**: `libs/net` y `netplay` en `ARQUITECTURA.md`, uso LAN en
      el README, `game.ttt` regenerado en formato v2.

### Hito G — Red fiable, ventana flexible y remates de portafolio (v2.2) ✅ hecho

Lo que faltaba para cerrar el proyecto: que el **netplay no se cuelgue si UDP
pierde paquetes**, que la **ventana se pueda redimensionar**, que el **navegador
recuerde los datos**, que el CI sea más duro y que el repo quede listo para un PR.

- [x] **Protocolo net v2 (16 bytes)**: `HELLO`, `HELLO_ACK`, `MOVE` (con número de
      secuencia), `ACK` y `BYE`; campo `session` aleatorio por instancia para
      detectar reinicios del rival.
- [x] **Netplay fiable**: reenvío de la jugada cada 400 ms hasta recibir `ACK`
      (máx. 5), deduplicado (una jugada duplicada no se aplica dos veces pero sí
      se confirma), *timeout* de 3 s por silencio y **reconexión automática**
      (misma sesión buscando rival; si el rival vuelve, se renegocia y la
      partida empieza de cero con el tablero limpio).
- [x] **Pruebas de red**: `tests/test_netplay.cpp` añade un escenario
      determinista con reloj falso (un proceso): handshake, ACK, pérdida de ACK
      con reintento, deduplicado, timeout, reconexión y jugada posterior. Se
      mantiene la prueba con dos procesos reales.
- [x] **Ventana redimensionable**: `apps/sdl/src/viewport.hpp`
      (`letterbox` + `to_logical`), escena lógica 560×780 escalada con bandas
      negras, eventos de ratón traducidos; `--ventana W H`. Probado en
      `tests/test_flujo.cpp`.
- [x] **Calidad ALTA corregida**: el supersampling 2× se dibuja en la textura
      1120×1560 y se reduce a 560×780 con filtrado lineal (cadena
      `app.render → [ss 2x] → scene_tex → ventana`). `--calidad 0|1`.
- [x] **Persistencia en el navegador**: `apps/web/src/main.cpp` espeja
      `configuracion.txt` e `historial.txt` en `localStorage` (`ttt_config`,
      `ttt_history`) y los restaura al arrancar; táctil vía
      `SDL_HINT_TOUCH_MOUSE_EVENTS`.
- [x] **CI más duro**: trabajos `sanitizadores` (ASan + UBSan, verificado en
      local: 10/10) y `cobertura` (gcov con `tools/cobertura.py`, sin lcov);
      capturas de 16:9 y de calidad ALTA en el job gráfico; `web.yml` con
      `paths` bien declarados.
- [x] **Remates de portafolio**: `LICENSE` (MIT), `CONTRIBUTING.md`,
      `docs/DECISIONES.md` (12 ADR + diagramas mermaid), badge de CI en el
      README, capturas nuevas (`ventana_16x9.png`), `scripts/run.sh`,
      `install()` + `CPack` en el CMake raíz y `.gitignore` con los datos de
      usuario.
- [x] **Documentación al día**: README (ADR, ventana, red fiable, instalación,
      CI), `PLAN.md` (hito G), `docs/ARQUITECTURA.md` (`viewport`, `tools/`,
      protocolo v2), `docs/GUIAS.md` (capturas 16:9, cobertura, `run.sh`).

### Hito I — PWA, repetición, reto diario, accesibilidad y E2E visual (v2.4) ✅ hecho

Lo que se pidió después de publicar: que la demo **se pueda instalar y jugar sin
conexión**, que se pueda **repetir una partida guardada**, un **reto diario**
idéntico para todo el mundo, **IA vs IA**, una interfaz más accesible y que el
**CI detecte cambios visuales**.

- [x] **PWA**: `apps/web/pwa/` con `manifest.webmanifest` (standalone, rutas
      relativas), `sw.js` (red primero para html/js/wasm, caché para manifest e
      iconos) e iconos generados desde el logotipo (`tools/make_icons.py`);
      `shell.html` registra el service worker en https/localhost y CMake copia
      la carpeta junto al `index.html`. `web_smoke.py` y `web.yml` lo comprueban.
- [x] **Repetición de partidas**: `stats::GameResult` guarda tablero, jugadas y
      marca de reto diario en `historial.txt` (formato extendido compatible
      hacia atrás); pantalla `REPETICIÓN` con tablero reconstruido, progreso,
      botones ◀ ▶ / reproducir-pausa / salir y avance automático. Se abre con
      `V` en el resultado o con un clic en una partida de `ESTADÍSTICAS`.
- [x] **Reto diario**: tablero 3×3 e IA Normal con semilla FNV-1a de la fecha;
      `stats` calcula `daily_streak` y `daily_played`, que se ven en
      `ESTADÍSTICAS` y en la tarjeta `RETO DIARIO` del menú.
- [x] **IA vs IA (espectador)**: modo 4 de `start_game`, tarjeta en el menú,
      tecla `A` y `--espectador [--rondas N]` en la versión de escritorio.
      No cuenta para las estadísticas.
- [x] **Accesibilidad y UX**: pantalla `CÓMO JUGAR` (`?`, `H`, `F1`), pausa
      (`P`, botón, `ESC`), `prefers-reduced-motion`, vibración táctil
      (`navigator.vibrate`), y más atajos (`D`, `A`, `R`, `V`, `H`, `P`).
- [x] **E2E visual**: `?e2e=1` congela el reloj de animación
      (`ui.anim_frozen`); `tools/web_smoke.py` compara 7 capturas contra
      `screenshots/web/` (umbral de tolerancia) y `--update-screenshots` las
      regenera; `tools/capturas.py` regenera las de escritorio.
- [x] **Documentación**: CHANGELOG 2.4.0, README es/en (PWA, repetición, reto
      diario, espectador, ayuda, pausa, E2E visual), `docs/GUIAS.md`,
      `docs/ARQUITECTURA.md`, ADR-17 (PWA) y ADR-18 (E2E visual).

### Hito J — Puzle diario, compartir, demostración y remates (v2.5) ✅ hecho

Lo que se pidió después de v2.4: **todas** las ideas de la lista a la vez.

- [x] **Tema `CONTRASTE`** (negro/blanco + azul/ámbar, sin medios tonos) en la
      fila de tema del menú (4 píldoras) y en `CONFIGURACIÓN`.
- [x] **Espejo accesible** en la web: `aria-live` con el estado de la partida
      (menú, turno, última jugada, pausa, resultado, modo demostración).
- [x] **Botón «Instalar aplicación»** en la web (`beforeinstallprompt`).
- [x] **Puzle diario**: `ai::daily_puzzle` / `ai::has_forced_win`, sexta
      tarjeta del menú (tecla `P`), marca `p` en el historial y estado del puzle
      de hoy en menú y estadísticas.
- [x] **Compartir resultado** (botón y tecla `C`): panel con el texto y la
      secuencia de jugadas, copia al portapapeles con reserva manual.
- [x] **Mini-gráfico de actividad** de 7 días en `ESTADÍSTICAS`
      (`stats::History::last_days`).
- [x] **Modo demostración**: IA contra IA tras 12 s de menú sin tocar nada.
- [x] **Fuzz/propiedades** de los decodificadores `record` y `net`
      (`tests/test_fuzz.cpp`, ~17.700 comprobaciones, también bajo ASan).
- [x] **Web más ligera**: `-Oz` en todo + `-sENVIRONMENT=web` y
      `tools/medir_web.py` (peso y milisegundos hasta el primer fotograma).
- [x] **Paquete Linux**: `.desktop` + icono + `instalar.sh` de usuario y
      `LEEME.txt` dentro del tarball.
- [x] **Documentación**: CHANGELOG 2.5.0, README es/en, `docs/GUIAS.md`,
      `docs/ARQUITECTURA.md`, ADR-19 a ADR-25 y backlog.

### Hito K — Baratas y medianas (v2.6) ✅ hecho

Lo que se pidió después de v2.5: **todas las baratas y tantas medianas como se
puedan**.

- [x] **Partida a medias**: `partida.txt` (y `ttt_save` en la web), botón
      `CONTINUAR` y tecla `C`, validación de las jugadas al leer.
- [x] **Puzle libre** (`O`) y **puzle de ayer** (`Y`), con la misma máquina de
      siempre y otra semilla; no cuentan para el de hoy.
- [x] **Pista del puzle**: botón `PISTA` y tecla `H`, aro en la casilla solución.
- [x] **Estadísticas, página 2**: resumen por modo y calendario de 28 días.
- [x] **Exportar**: `--exportar` CSV del historial y tecla `E` para el tablero
      en SVG (`record::board_to_svg`).
- [x] **Ajustes**: `POR DEFECTO` y `BORRAR` historial con confirmación.
- [x] **Web**: compartir con el menú del sistema (`navigator.share`) y
      portapapeles de reserva.
- [x] **CI**: comparación de capturas con `screenshots/`
      (`tools/comparar_capturas.py`) y caché de `ccache` y `emsdk`.
- [x] **Documentación**: CHANGELOG 2.6.0, README es/en, `docs/GUIAS.md`,
      `docs/ARQUITECTURA.md`, ADR-26 a ADR-31 y backlog.

### Hito L — Las tres medianas que quedaban (v2.7) ✅ hecho

Lo que se pidió después de v2.6: **terminar todas las medianas**.

- [x] **Tercer idioma (portugués)**: cuarta columna en la tabla de `i18n`
      (293 claves × 3 idiomas), `Language::Portuguese`, `--idioma pt`, botón
      `ES/EN/PT`, fila **IDIOMA** con tres píldoras, `L` y la opción `5` de la
      consola rotan es → en → pt, y la página web cambia `lang`, título, pista,
      pie y botón de instalar (`shell.html`).
- [x] **Logros**: `stats::evaluate_achievements(history, today)` (función pura,
      trece metas con progreso `n/m`) y página 3 de `ESTADISTICAS` con su marca,
      descripción y cuota; sin ficheros nuevos.
- [x] **Texto grande**: ajuste **TEXTO: NORMAL / GRANDE** que escala la fuente
      vectorial ×1,2 (`font::set_scale`), con titulares sin escalar,
      `fit_px`/`wrap_text` para que nada se recorte y arreglo de paso de las
      líneas de `CÓMO JUGAR` que se salían de la tarjeta en inglés/portugués.
- [x] **Pruebas**: `test_i18n` con portugués, `test_stats` con los trece logros
      y `test_flujo` con el texto grande y el paginador de tres páginas
      (22 139 comprobaciones).
- [x] **Capturas y web**: `stats3`, `settings_pt` y `texto_grande` en
      `screenshots/` (21 pares en `comparar_capturas.py`), las 7 referencias de
      `screenshots/web/` regeneradas y `web_smoke.py` con dos comprobaciones
      nuevas (portugués y vuelta al español).
- [x] **Documentación**: CHANGELOG 2.7.0, README es/en, `docs/GUIAS.md`,
      `docs/ARQUITECTURA.md`, ADR-32 a ADR-34 y backlog.

## 3. Backlog listo para copiar como Issues

| # | Título | Etiqueta | Hito |
|---|---|---|---|
| 1 | Librería domain: reglas puras | `arquitectura` | A ✅ |
| 2 | Librería rng: PRNG propio | `arquitectura` | A ✅ |
| 3 | Librería record: formato propio + suma | `arquitectura` | A ✅ |
| 4 | Librería ia: minimax con 3 niveles | `feature` | A ✅ |
| 5 | Librería game: sesión + deshacer | `feature` | A ✅ |
| 6 | Pruebas por librería (7 suites) | `tests` | A ✅ |
| 7 | CI gcc/clang con `-Werror` | `infra` | A ✅ |
| 8 | CI determinismo de compilación | `infra` | A ✅ |
| 9 | Frontend SDL2 (ratón, teclado, marcador) | `feature` | A ✅ |
| 10 | Documentación (arquitectura, reproducibilidad, guías) | `docs` | A ✅ |
| 11 | Dividir `apps/sdl/src` en bucle/vista/modelo | `refactor` | B ✅ |
| 12 | Menú inicial y pantalla de resultado | `feature` | B ✅ |
| 13 | Marcador persistente en sesión | `feature` | B ✅ |
| 14 | Redimensionamiento de ventana | `feature` | G ✅ |
| 15 | Animación de aparición de X y O + shake al ganar | `feature` | C ✅ |
| 16 | Librería sonido propio (sintetizador) + botón de silencio | `feature` | C ✅ |
| 17 | Pausa y "pensando..." en turno de la máquina | `ux` | C ✅ |
| 18 | Control por teclado (flechas + Enter) y foco visible | `accesibilidad` | C ✅ |
| 19 | GIF de demostración en el README | `docs` | C ✅ |
| 20 | Compilar a WebAssembly con Emscripten | `feature` | D ✅ |
| 21 | Bucle principal con `emscripten_set_main_loop` | `refactor` | D ✅ |
| 22 | Publicar en GitHub Pages desde Actions | `infra` | D ✅ |
| 23 | Generalizar el domain a NxN con K en línea | `feature` | E ✅ |
| 24 | Librería stats: historial + estadísticas | `feature` | E ✅ |
| 25 | Deshacer jugada en el frontend SDL | `feature` | E ✅ |
| 26 | IA alpha-beta con contador de nodos | `feature` | E ✅ |
| 27 | Menú de temas (oscuro/claro/retro) | `ux` | E ✅ |
| 28 | Librería net: UDP, HELLO/MOVE/BYE, encode/decode | `feature` | F ✅ |
| 29 | Netplay completo en el frontend (roles, jugadas, BYE) | `feature` | F ✅ |
| 30 | Jugar en red LAN: dos instancias reales + pruebas | `feature` | F ✅ |
| 31 | Menú de configuración gráfica (tema, calidad, tablero, K…) | `ux` | F ✅ |
| 32 | Interfaz vectorial (fuente de trazo, gfx, 5 pantallas) | `ux` | F ✅ |
| 33 | Controlador compartido SDL/web (`app.cpp`) | `refactor` | F ✅ |
| 34 | Job de CI de netplay + capturas de 5 pantallas | `infra` | F ✅ |
| 35 | Documentar `net`/`netplay` y el modo LAN | `docs` | F ✅ |
| 36 | Protocolo net v2: secuencia, ACK y sesión | `feature` | G ✅ |
| 37 | Netplay fiable: reenvío, deduplicado, timeout y reconexión | `feature` | G ✅ |
| 38 | Pruebas deterministas de red (reloj falso: ACK/reintento/timeout) | `tests` | G ✅ |
| 39 | Ventana redimensionable con letterbox (`viewport.hpp`) | `feature` | G ✅ |
| 40 | Supersampling 2× corregido (cadena de texturas) | `ux` | G ✅ |
| 41 | Persistencia web en `localStorage` + táctil | `feature` | G ✅ |
| 42 | CI: ASan/UBSan, cobertura con gcov, capturas 16:9 y ALTA | `infra` | G ✅ |
| 43 | LICENSE, CONTRIBUTING, ADR y diagramas mermaid | `docs` | G ✅ |
| 44 | `scripts/run.sh`, `install()` y `CPack` | `infra` | G ✅ |
| 45 | Job de CI de Windows (MSVC + Winsock2 en `libs/net`) | `infra` | G ✅ |
| 46 | Workflow de binarios listos para jugar (Linux + Windows, artefactos y Releases) | `infra` | G ✅ |
| 47 | Licencia MIT propia con mención de inspiración en el juego original | `docs` | G ✅ |
| 48 | Librería `i18n`: textos ES/EN por clave, idioma activo y `test_i18n` | `feature` | H ✅ |
| 49 | Selector de idioma en el juego: botón ES/EN, fila IDIOMA, tecla `L`, consola opción 5, `--idioma` | `ux` | H ✅ |
| 50 | Auditoría de nombres: identificadores en inglés (sound `tick/click/victory/draw`), claves de configuración en inglés con compatibilidad | `refactor` | H ✅ |
| 51 | Más efectos vectoriales: destellos, estrellas, halos, barrido de luz, aparición escalonada, viñeta y órbitas | `ux` | H ✅ |
| 52 | Compilar la web de verdad: Emscripten 7.0.5, puerto SDL2 (`-sUSE_SDL=2`), `index.html`, shell con canvas y `{{{ SCRIPT }}}`, `EXPORTED_RUNTIME_METHODS=FS` | `fix` | H ✅ |
| 53 | Verificación del build web en Chromium headless (`tools/web_smoke.py`): partida, historial en `localStorage`, idioma y consola | `infra` | H ✅ |
| 54 | PWA instalable y sin conexión: manifest, service worker, iconos generados desde el logotipo | `feature` | I ✅ |
| 55 | Repetición de partidas: jugadas en el historial + pantalla `REPETICIÓN` con avance automático | `feature` | I ✅ |
| 56 | Reto diario: semilla por fecha, misma IA para todos, racha en estadísticas | `feature` | I ✅ |
| 57 | IA vs IA (modo espectador) desde el menú y `--espectador` en consola | `feature` | I ✅ |
| 58 | Accesibilidad y UX: pantalla `CÓMO JUGAR`, pausa, `prefers-reduced-motion`, vibración táctil, más atajos | `ux` | I ✅ |
| 59 | E2E visual en CI: capturas deterministas (`?e2e=1`) comparadas contra `screenshots/web/` | `infra` | I ✅ |
| 60 | Tema `CONTRASTE` (daltonismo / baja visión) en menú y configuración | `ux` | J ✅ |
| 61 | Espejo accesible en la web (`aria-live`) y botón «Instalar aplicación» | `a11y` | J ✅ |
| 62 | Puzle diario con victoria forzada generada por semilla (`ai::daily_puzzle`) | `feature` | J ✅ |
| 63 | Compartir resultado del reto/puzle como texto (portapapeles con reserva) | `feature` | J ✅ |
| 64 | Mini-gráfico de actividad de 7 días en `ESTADÍSTICAS` | `ux` | J ✅ |
| 65 | Modo demostración: IA contra IA si el menú se queda solo 12 s | `ux` | J ✅ |
| 66 | Fuzz determinista de los decodificadores `record` y `net` | `test` | J ✅ |
| 67 | Web más ligera: `-Oz` + `-sENVIRONMENT=web` y `tools/medir_web.py` | `perf` | J ✅ |
| 68 | Paquete Linux con `.desktop`, icono e instalador de usuario | `infra` | J ✅ |

### Backlog de mejoras (v2.6): qué entró y qué queda

| # | Mejora | Estado |
|---|---|---|
| 1 | Diagrama de pantallas de `DECISIONES.md` al día | ✅ v2.6 |
| 2 | Botón «por defecto» en configuración | ✅ v2.6 |
| 3 | `navigator.share` en la web | ✅ v2.6 |
| 4 | Borrar el historial con confirmación | ✅ v2.6 |
| 5 | Pista del puzle | ✅ v2.6 |
| 6 | Puzle libre y puzle de ayer | ✅ v2.6 |
| 7 | Exportar el historial a CSV | ✅ v2.6 |
| 8 | Caché de CI (ccache, emsdk) | ✅ v2.6 |
| 9 | Comparar capturas de escritorio en CI | ✅ v2.6 |
| 10 | Guardar y reanudar la partida | ✅ v2.6 |
| 11 | Calendario de racha de 28 días | ✅ v2.6 (página 2 de estadísticas) |
| 12 | Estadísticas por modo | ✅ v2.6 (página 2 de estadísticas) |
| 13 | Tercer idioma (portugués) | ✅ v2.7 (293 claves × 3 idiomas, `--idioma pt`) |
| 14 | Logros | ✅ v2.7 (`stats::evaluate_achievements`, página 3 de estadísticas) |
| 15 | Escala de interfaz / texto grande | ✅ v2.7 (texto grande ×1,2 en la fuente vectorial) |
| 16 | Exportar el tablero a SVG | ✅ v2.6 |

## 4. Lo que **no** vamos a hacer (a propósito)

- ❌ Multijugador por internet (servidores, NAT, matchmaking... otro proyecto).
  **Sí** hay juego en red local (LAN, UDP, sin servidor): es `netplay` y está
  terminado y probado.
- ❌ 3D o motor propio (aquí no aporta nada).
- ❌ Cuentas de usuario / base de datos.
- ❌ Publicar en Steam/tiendas.
- ❌ Reescribir en otro lenguaje "porque sí".

El objetivo es **un proyecto pequeño, terminado, bonito y muy bien contado**.
Eso vale más en un portafolio que un proyecto grande a medias.

## 5. Calendario sugerido (≈10 h/semana)

| Semana | Foco | Entregable |
|---|---|---|
| 1 | Subir a GitHub, cerrar hito A, primer PR | Repo con CI verde |
| 2 | Menú + pantalla de resultado (hito B) | Se juega completo con ratón |
| 3 | Marcador, ordenar archivos, pulir estados | v0.3 con capturas en README |
| 4 | Animaciones y sonido (hito C) | Se siente como un juego |
| 5 | Accesibilidad, teclado, GIF, README final | v1.0 |
| 6 | WebAssembly + GitHub Pages (hito D) | Enlace jugable público |

Si una semana se cae, no pasa nada: **el plan se retrasa, no se abandona**.
