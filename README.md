# Tres en Raya (gato) — C++17 + SDL2

[![CI](https://github.com/omarPVP123131/TicTacToe/actions/workflows/ci.yml/badge.svg)](https://github.com/omarPVP123131/TicTacToe/actions/workflows/ci.yml)
[![Web](https://github.com/omarPVP123131/TicTacToe/actions/workflows/web.yml/badge.svg)](https://github.com/omarPVP123131/TicTacToe/actions/workflows/web.yml)
[![Licencia: MIT](https://img.shields.io/badge/Licencia-MIT-green.svg)](LICENSE)

Juego de **tres en raya (gato)** en **NxN con K en línea** con **arquitectura
modular por librerías** (equivalente a crates): cada módulo tiene una
responsabilidad única, sin estructura monolítica. IA con tres niveles
(incluida una **invencible** con minimax alpha-beta), **multijugador LAN sin
servidor** (dos instancias por UDP), **configuración gráfica** (temas, fondo,
animaciones, calidad, tablero N×N/K, sonido, **idioma español/inglés**) y tres
frontends: **consola**, **SDL2** y **WebAssembly**. La versión gráfica es jugable de principio a fin
con ratón o teclado: menú, partida con marcador, resultado con revancha,
estadísticas y animaciones.
Diseñado para **reproducibilidad byte a byte**: la misma semilla produce la
misma partida en cualquier máquina.

![Menú principal](screenshots/menu.png)

| | |
|---|---|
| ![Partida](screenshots/playing.png) | ![Resultado](screenshots/result.png) |
| ![Estadísticas](screenshots/stats.png) | ![Configuración](screenshots/settings.png) |
| ![Online LAN](screenshots/online.png) | ![5×5 con K=5](screenshots/playing_5x5.png) |
| ![Menú en inglés](screenshots/menu_en.png) | ![Configuración en inglés](screenshots/settings_en.png) |
| ![Repetición](screenshots/replay.png) | ![Cómo jugar](screenshots/help.png) |
| ![Puzle con pista](screenshots/pista.png) | ![Estadísticas: por modo y calendario](screenshots/stats2.png) |
| ![Menú con «continuar»](screenshots/menu_continuar.png) | ![Compartir resultado](screenshots/share.png) |
| ![Estadísticas: logros](screenshots/stats3.png) | ![Configuración en portugués](screenshots/settings_pt.png) |
| ![Texto grande](screenshots/texto_grande.png) | |

Ventana 16:9 (letterbox, escena 560×780 escalada sin deformar):

![Ventana 16:9](screenshots/ventana_16x9.png)

## Características

- **Tablero NxN con K en línea** (`3×3·K3`, `4×4·K4`, `5×5·K4`, `5×5·K5`): el
  dominio generaliza las reglas y la IA (minimax exacto en 3×3, búsqueda con
  profundidad + evaluación en tableros grandes).
- **IA de tres niveles**: Fácil, Normal (gana/bloquea) e **Invencible** (minimax
  con poda **alpha-beta**, con contador de nodos visible en pantalla).
- **Multijugador en red local (LAN)** sin servidor: dos instancias se
  descubren por UDP broadcast (o con `--unir IP`), juegan su partida y se
  despiden con `BYE`. El protocolo es fiable aunque UDP no lo sea: cada jugada
  lleva número de secuencia y se reenvía hasta recibir `ACK`; si el rival se
  cae o reinicia, la partida se **reconecta sola** (ver
  [Jugar en red](#jugar-en-red-lan)).
- **Selector de idioma (español / inglés / portugués)**: todos los textos
  viven en la librería `i18n` (tabla por claves, 293 entradas × 3 idiomas) y se
  cambian **en caliente** sin reiniciar: con el botón `ES/EN/PT` de la esquina,
  la fila **IDIOMA** de la configuración (tres píldoras) o la tecla `L`, que
  rota español → inglés → portugués. También cambia la página web (título,
  pista, pie y `lang`) y la consola (opción `5`). El idioma se guarda en
  `configuracion.txt` y se puede fijar desde la línea de comandos
  (`--idioma en`, `--idioma pt`).
- **Configuración gráfica** en la propia interfaz: tema (oscuro / claro / retro /
  **contraste**),
  fondo animado, animaciones, calidad (normal o **alta con supersampling 2×**),
  contador de nodos de la IA, sonido, tamaño del tablero, K, **idioma** y
  **texto** (normal o **grande**). Los cambios se aplican al instante y se
  guardan solos en `configuracion.txt`.
- **Interfaz 100 % vectorial** (ni un bitmap): fuente de trazo propia (sin
  SDL_ttf), iconos de trazo, botones y píldoras redondeados, halos neón,
  degradados, confeti y *shake* al ganar, más efectos animados nuevos — **barrido
  de luz** por los bordes de las tarjetas, **halos pulsantes** en hover, **aparición
  escalonada** de las celdas, **destellos** de cuatro puntas, órbitas punteadas,
  viñeta, y el destello que recorre la línea ganadora — dibujados en lotes con
  `SDL_RenderGeometry`.
- **Deshacer** jugada: botón `DESHACER` o tecla `Z` (usa `game::Session::undo()`).
- **Pausa**: tecla `P`, botón de pausa de la barra superior o `ESC` (que
  reanuda en vez de salir). Mientras está en pausa no se puede jugar y la
  máquina no mueve.
- **Cómo jugar**: pantalla con reglas, modos, atajos y notas de la versión web;
  se abre con el botón `?` del menú o con `H` (o `F1`).
- **Atajos de teclado**: `1-9` y flechas + `Enter` (jugar), `Z` deshacer, `N`
  nueva, `P` pausa, `V` repetición, `R` revancha, `L` idioma, `T` tema, `D` reto
  diario, `P` puzle diario, `A` IA vs IA, `C` compartir resultado (o **seguir**
  la partida a medias, en el menú), `O` puzle libre, `Y` puzle de ayer, `H`
  ayuda (o **pista** del puzle, en partida), `E` exportar el tablero a SVG,
  `ESC` menú.
- **Accesibilidad y movimiento reducido**: la interfaz respeta
  `prefers-reduced-motion` del sistema (se apagan barridos, confeti, rebotes y
  el vaivén del fondo; los cambios de estado siguen siendo instantáneos), tiene
  un ajuste de **texto grande** (escala la fuente vectorial ×1,2 en botones,
  etiquetas y párrafos; los titulares no crecen y los textos que no caben en su
  hueco se encogen o se parten en varias líneas, así que nada se recorta), vibra
  en móvil al colocar una ficha y al ganar (solo en dispositivos táctiles y con
  el sonido activado) y tiene un **tema de alto contraste** (negro y blanco con
  el par azul/ámbar, distinguible con daltonismo, sin medios tonos). En la web,
  un `aria-live` va contando el estado de la partida (turno, última jugada,
  pausa, resultado) para lectores de pantalla.
- **Historial y estadísticas** por nivel en `historial.txt` (librería `stats`),
  con pantalla `ESTADISTICAS` de **tres páginas** (las flechas de la cabecera o
  `<` `>` + `Enter` pasan de una a otra en círculo): la primera trae barras de
  victorias por nivel, totales, racha del reto diario, estado del puzle de hoy y
  un **mini-gráfico de actividad** con una barra por día de los últimos siete
  días; la segunda resume las partidas **por modo** (IA, reto diario, puzle) y
  dibuja un **calendario de 28 días**; la tercera son los **logros**: trece
  metas (primera victoria, diez victorias, ganar en Normal y en Invencible,
  empatar con la Invencible, reto diario, rachas de 3 y 7 días, puzles 1 y 5,
  tablero 5×5, los tres niveles y 50 partidas) con su marca, su descripción y
  el progreso `3/10`. Se calculan solos a partir del historial
  (`stats::evaluate_achievements`, función pura sin archivos nuevos). Ahí están
  también `BORRAR` (historial, con confirmación) y la lista de últimas partidas
  para verlas repetidas.
- **Reto diario**: cada día hay un único reto, **el mismo para todo el mundo**:
  tablero 3×3 y IA Normal con una semilla derivada de la fecha (FNV-1a), así que
  las respuestas de la IA también se repiten. Si se gana, se anota la **racha de
  días seguidos** en `ESTADISTICAS` (se juega desde el menú, la tarjeta `RETO
  DIARIO`, o con la tecla `D`).
- **IA vs IA (modo espectador)**: las dos fichas las mueve la máquina, para ver
  jugar a la IA o para pruebas automáticas (`--espectador --rondas N` en la
  versión de escritorio). Esas partidas no cuentan en las estadísticas.
- **Puzle diario**: un reto de ingenio distinto del «reto diario»: una posición
  3×3 con **victoria forzada en 1 o 2 jugadas**, la misma para todo el mundo
  (semilla derivada de la fecha). Lo genera `ai::daily_puzzle` con búsqueda
  exhaustiva; se juega desde la sexta tarjeta del menú o con `P`, contra la IA
  Normal, y la revancha repite la misma posición. `ESTADISTICAS` y el menú
  dicen si el puzle de hoy está resuelto, pendiente o fallado. El botón `PISTA`
  (o `H`) marca con un aro la casilla de la solución, `O` abre un **puzle
  libre** con semilla al azar e `Y` el **puzle de ayer**; esos dos no cuentan
  para el de hoy.
- **Compartir resultado**: en el resultado del reto o del puzle diario, el botón
  `COMPARTIR` (o `C`) abre un panel con el texto listo para pegar —juego, tipo,
  fecha, resultado, jugadas, nivel y la secuencia de fichas— y lo copia al
  portapapeles. En la web intenta antes el **menú del sistema**
  (`navigator.share`); si el navegador no lo tiene o se cancela, vuelve al
  portapapeles (y si tampoco, el texto se queda a la vista).
- **Partida a medias**: la partida en curso se guarda en `partida.txt` tras cada
  jugada y el menú ofrece **CONTINUAR** (tecla `C`) para retomarla con el mismo
  tablero, marcador, modo y semilla. Al leer se valida que las jugadas sean
  legales y que la partida no esté terminada; un archivo corrupto se ignora. En
  la web se guarda en `localStorage`, así que recargar no pierde la partida.
- **Modo demostración**: si el menú pasa 12 s sin que nadie toque nada, la IA
  juega contra sí misma a pantalla completa; cualquier tecla, clic o toque lo
  cierra y vuelve al menú tal cual estaba.
- **Repetición de partidas**: cada entrada del historial guarda también sus
  jugadas; desde `ESTADISTICAS` (clic en una partida) o con la tecla `V` en la
  pantalla de resultado se puede **volver a ver la partida jugada a jugada**
  (botones ◀ ▶, avance automático con `ESPACIO`).
- **Sonido** con sintetizador propio (`libs/sound/`): `tick`, `click`, `victory` y
  `draw`, sin SDL_mixer y sin archivos externos. Botón de silencio.
- **Accesibilidad** por teclado (flechas + Enter, atajos 1-9 / N / Z) y ratón.
- **Ventana redimensionable**: la escena se dibuja en un espacio lógico de
  560×780 y se escala con *letterbox* (bandas negras) a cualquier tamaño, sin
  deformarse; el ratón se traduce a coordenadas lógicas. También sirve para
  lienzos de navegador de cualquier proporción.
- **Persistencia en el navegador**: ajustes e historial se guardan en
  `localStorage` (mismos ficheros de texto que en escritorio).
- Reproducibilidad **byte a byte** (misma semilla = misma partida).

## Idioma (español / inglés)

Todos los textos de la interfaz salen de la librería `i18n` (una tabla de
claves con una entrada por idioma): `i18n::t("menu.level")` devuelve `NIVEL` o
`LEVEL` según el idioma activo. Se cambia **en caliente**, sin reiniciar:

- Botón `ES` / `EN` / `PT` de la esquina superior derecha (menú y partida).
- Fila **IDIOMA** de la configuración (tres píldoras).
- Tecla `L` en cualquier pantalla: rota español → inglés → portugués.
- En la consola, opción `5` del menú.

El idioma se guarda en `configuracion.txt` (`language=0|1|2`), se recarga al
arrancar y se puede fijar desde la línea de comandos (`--idioma es|en|pt`). La
página web (título, pista, pie y atributo `lang`) sigue el mismo idioma.

Añadir un texto nuevo es añadir una entrada `Entry{clave, español, inglés,
portugués}` en `libs/i18n/src/i18n.cpp` y usar la clave en `view.cpp`, `app.cpp`,
`netplay.cpp` o la consola; `test_i18n` falla si alguna clave no tiene texto en
alguno de los tres idiomas.

> Las claves de `configuracion.txt` están en inglés (`theme`, `background`,
> `animations`, `quality`, `nodes`, `sound`, `board`, `k`, `level`, `language`).
> Las antiguas en español (`tema`, `fondo`, `animaciones`, `calidad`, `nodos`,
> `sonido`, `tablero`, `nivel`, `idioma`) se siguen leyendo por compatibilidad.

## Estructura (organización por responsabilidades)

```
TicTacToe/
├── CMakeLists.txt              workspace raíz: reúne todas las librerías y apps
├── libs/                       LIBRERÍAS (módulos de dominio, sin E/S)
│   ├── domain/                reglas puras (tablero N×N con K) → no depende de nada
│   ├── rng/                   aleatoriedad determinista       → no depende de nada
│   ├── ai/                    IA / minimax                    → domain + rng
│   ├── game/                  sesión de juego                 → domain + ai
│   ├── record/                serialización binaria           → domain + ai + game
│   ├── sound/                 sintetizador de fx (WAV)        → no depende de nada
│   ├── stats/                 historial + estadísticas        → domain + ai
│   ├── net/                   red local UDP (descubrimiento)    → no depende de nada
│   └── i18n/                  textos ES/EN e idioma activo     → no depende de nada
│       Cada librería tiene:
│       ├── CMakeLists.txt
│       ├── include/<lib>/*.hpp   API pública (lo que ven los demás)
│       └── src/*.cpp             implementación (privada)
├── apps/                       FRONTENDS (ejecutables, consumen librerías)
│   ├── console/               interfaz de terminal  (tresenraya_console [N] [K])
│   ├── sdl/                   interfaz gráfica SDL2: ui.hpp (modelo), font/gfx
│   │                          (fuente + dibujo vectorial), view (escenas),
│   │                          app (controlador), netplay (red), viewport
│   │                          (escala/letterbox), main (armazón)
│   └── web/                   versión WebAssembly: mismo controlador y dibujo
├── tests/                      PRUEBAS por librería
├── docs/                       documentación
│   ├── ARQUITECTURA.md         arquitectura y dependencias
│   ├── DECISIONES.md           ADR: por qué está hecho así (+ diagramas mermaid)
│   ├── REPRODUCIBILIDAD.md     PRNG propio, huella, formato de registro
│   └── GUIAS.md                compilar, probar, flujo de ramas, DoD
├── scripts/run.sh              compilar y ejecutar en un comando (sdl|console|test|web)
├── tools/cobertura.py          cobertura con gcov (sin lcov)
├── .github/workflows/          ci.yml (gcc/clang, SDL2, netplay, ASan/UBSan, cobertura, Windows)
│                               binarios.yml (Linux + Windows → artefactos y Releases)
│                               web.yml (Emscripten → GitHub Pages + artefacto web)
├── PLAN.md                     hoja de ruta por hitos
├── CONTRIBUTING.md             cómo contribuir
├── LICENSE                     MIT
└── screenshots/                   capturas reales del juego (PNG)
```

La regla de oro: **ninguna librería tiene E/S** y cada módulo depende solo de lo
que necesita. Cambiar de interfaz gráfica no toca ni una línea de reglas. Ver
[`docs/ARQUITECTURA.md`](docs/ARQUITECTURA.md).

## Compilar

### Consola (lo más rápido, sin dependencias)

```bash
g++ -std=c++17 -O2 -Ilibs/domain/include -Ilibs/rng/include \
    -Ilibs/ai/include -Ilibs/game/include -Ilibs/record/include -Ilibs/i18n/include \
    apps/console/src/main.cpp \
    libs/domain/src/board.cpp libs/rng/src/random.cpp \
    libs/ai/src/engine.cpp libs/game/src/session.cpp libs/record/src/serializer.cpp \
    libs/i18n/src/i18n.cpp \
    -o tresenraya
./tresenraya
```

### Con CMake (todas las librerías + apps + pruebas)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

### Versión gráfica (SDL2)

```bash
sudo apt-get install -y libsdl2-dev   # Debian/Ubuntu/Codespaces
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/apps/sdl/tresenraya_sdl
```

> En entornos sin el paquete del sistema, si compilabas SDL2 desde fuente,
> indica su ruta: `SDL2_STATIC_DIR=/ruta/al/build cmake -S . -B build`.

### Instalar y ejecutar

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4
cmake --install build --prefix ~/.local   # ejecutables en ~/.local/bin + docs
cpack --config build/CPackConfig.cmake    # paquete fuente .zip/.tar.gz
```

O de un solo comando: `scripts/run.sh` (compila y abre el juego), `scripts/run.sh test`,
`scripts/run.sh console`, `scripts/run.sh web`.

### Captura headless (para CI y pruebas visuales)

```bash
# Estados: menu, continuar, playing, result, stats, stats2, settings, online,
#           replay, help, paused, spectator, puzzle, pista, share, attract
#           (+ tema 0|1|2|3)
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp menu
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp result 2   # tema retro
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp menu 0 --ventana 1280 720   # 16:9
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp playing 0 --calidad 1      # 2x
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp menu 0 --idioma en         # en inglés
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp menu 0 --texto grande      # texto grande
```

Las opciones aceptan su nombre en español **o en inglés** (`--captura|--capture`,
`--tema|--theme`, `--tablero|--board`, `--puerto|--port`, `--unir|--join`,
`--autopiloto|--autopilot`, `--rondas|--rounds`, `--idioma|--language`,
`--texto|--text`, `--calidad|--quality`, `--ventana|--window`,
`--sin-config|--no-config`, `--exportar|--export`).

`--exportar archivo.csv` vuelca el historial a CSV sin abrir ventana (una fila
por partida: fecha, resultado, nivel, ganador, modo y jugadas):

```bash
./build/apps/sdl/tresenraya_sdl --exportar historial.csv
```

### Jugar en red (LAN)

No hay servidor: cada instancia abre un socket UDP y las dos se encuentran por
broadcast (o una se une a la otra con `--unir`). El id mayor juega la **X** y
abre la ronda; las jugadas viajan como `MOVE` y al salir se manda `BYE`.

El protocolo (v2, 16 bytes) es **fiable aunque UDP no lo sea**: cada jugada lleva
número de secuencia y se reenvía cada 400 ms hasta recibir su `ACK` (máximo 5
reintentos); una jugada duplicada no se aplica dos veces; cada instancia lleva
una **sesión aleatoria** para detectar que el rival se reinició, y si el rival
deja de contestar 3 s la partida vuelve a buscar rival sin cerrar el socket
(la reconexión es automática). Ver `docs/DECISIONES.md` (ADR-08).

```bash
# Terminal 1 (anfitrión, escucha en el puerto 37777)
./build/apps/sdl/tresenraya_sdl

# Terminal 2 (se une a la IP de la terminal 1; en la misma máquina: 127.0.0.1)
./build/apps/sdl/tresenraya_sdl --unir 192.168.1.20 --puerto 37778
```

- En la misma máquina (o en CI) hace falta un **puerto distinto** por
  instancia: `--puerto 37777` y `--puerto 37778 --unir 127.0.0.1`.
- `--autopiloto` hace que una instancia juegue sola contra otra (prueba
  automática de extremo a extremo, ver `ci.yml`).
- Si el broadcast está bloqueado en la red, `--unir IP` envía el `HELLO`
  directo a esa dirección.
- En el **navegador** no hay sockets UDP: el modo online lo indica y no aplica.

## Binarios listos para jugar (sin compilar nada)

Cada ejecución de CI deja dos paquetes listos para usar, con su SHA-256:

| Plataforma | Archivo | Cómo se juega |
|---|---|---|
| Linux x86_64 | `tresenraya-2.7.0-linux-x86_64.tar.gz` | `tar xzf … && ./instalar.sh` (o `./tresenraya_sdl`) |
| Windows x86_64 | `tresenraya-2.7.0-windows-x86_64.zip` | descomprimir y ejecutar `tresenraya_sdl.exe` |

- **Descargar**: pestaña **Actions** → última ejecución → *Artifacts* →
  `binarios-linux-x86_64` / `binarios-windows-x86_64` (la web va en `web-jugable`).
- **Versiones**: al subir una etiqueta `v*` (p. ej. `v2.7.0`) el workflow
  `.github/workflows/binarios.yml` crea la **Release** con los dos binarios
  adjuntos: <https://github.com/omarPVP123131/TicTacToe/releases>.
- Cada paquete lleva `tresenraya_sdl`, `tresenraya_console` y `doc/` con
  `README.md`, `LICENSE`, `CHANGELOG.md`, `CONTRIBUTING.md`, `PLAN.md` y los
  cuatro documentos (arquitectura, guías, decisiones, reproducibilidad). El de
  Linux añade `instalar.sh` (instalación de usuario sin root: binario en
  `~/.local/bin`, entrada del menú y icono en `~/.local/share/...`), `LEEME.txt`
  y `share/` con el `.desktop` y el icono.
- Integridad: `sha256sum -c *.sha256` (Linux) o
  `Get-FileHash … -Algorithm SHA256` (Windows).
- Los ejecutables llevan SDL2 **estático** (y en Linux también `libstdc++` y
  `libgcc` estáticos): no hay que instalar SDL2 ni dependencias.
- El binario de Linux se compila **dentro de Ubuntu 22.04** (glibc 2.35) con
  `scripts/build-linux-portable.sh`, así que corre en Ubuntu 22.04+, Debian 12+,
  Fedora 36+… sin instalar nada (solo las librerías X11/audio del escritorio).
  Compilarlo en el runner de GitHub (Ubuntu 26.04, glibc 2.43) producía un
  binario que no arrancaba en Ubuntu 22.04/24.04.

## Pruebas

```bash
ctest --test-dir build --output-on-failure
```

12 suites: `domain` (reglas N×N-K), `rng` (determinismo), `ai` (invencibilidad +
alpha-beta y generador de puzles), `game` (turnos/deshacer), `record` (byte a
byte + suma), `stats` (historial, estadísticas y ventana de 7 días), `sound` (WAV
válido y determinista), `net` (empaquetado + loopback UDP), `netplay` (dos
procesos reales juegan una partida por UDP + escenario determinista con reloj
falso: ACK, reintento, deduplicado, timeout y reconexión), `i18n` (cambio de
idioma en caliente y claves completas en los tres idiomas), **`fuzz`** (propiedades
de los decodificadores `record` y `net` con bytes basura: aleatorios, truncados,
con la suma recalculada, con bytes de más y con un bit cambiado; sin ventana, corre
bajo ASan) y `flujo` (el controlador completo: partida contra la IA, deshacer,
revancha, estadísticas, configuración ida y vuelta, idioma, puzle, compartir, modo
demostración, ratón/teclado, geometría de ventana, texto grande y logros; solo
si hay SDL2).

En total son **22 139 comprobaciones** (17 753 de ellas del fuzz). La cobertura se
mide con `python3 tools/cobertura.py build` (gcov, sin lcov).

La versión web añade su propia prueba en Chromium headless
(`tools/web_smoke.py`): PWA (manifest y service worker), una partida completa,
el reto diario, la repetición y el cambio de idioma; y una **prueba E2E visual**
que compara 7 capturas deterministas (`?e2e=1` congela el reloj de animación)
contra `screenshots/web/` (ver [E2E visual](#e2e-visual)).

## CI

Seis trabajos en `.github/workflows/ci.yml`: `motor-y-consola` (g++ y clang++ con
`-Werror` + consola con idioma en caliente), `grafico` (Linux + SDL2: 23 capturas
en español, inglés y portugués, 16:9, calidad alta y texto grande, **21 de ellas
comparadas con las de `screenshots/`** para que una pantalla en blanco,
descuadrada o con el texto recortado ponga el run rojo, `ctest`, **netplay con
dos instancias reales** y reproducibilidad),
`windows` (**MSVC** + SDL2 estático, `libs/net` con Winsock2, captura headless),
`sanitizadores` (**ASan + UBSan**), `cobertura` (gcov) y `determinismo`
(objetos idénticos entre compilaciones). La web se compila y publica con
`web.yml`. Y `.github/workflows/binarios.yml` compila y empaqueta los
**binarios listos para jugar** de Linux y Windows (ver la sección anterior).

### Windows

El juego compila con **MSVC** (Visual Studio 2022, incluido en `windows-latest`):

```powershell
git clone --depth 1 --branch release-2.30.9 https://github.com/libsdl-org/SDL.git SDL2-2.30.9
cd SDL2-2.30.9; cmake -S . -B build -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF
cmake --build build --config Release; cmake --install build --config Release --prefix $env:TEMP\sdl2
cd ..
cmake -S . -B build -DSDL2_DIR="$env:TEMP\sdl2\cmake"
cmake --build build --config Release
ctest --test-dir build -C Release
```

`libs/net` usa **Winsock2** en Windows (`#ifdef _WIN32` en `libs/net/src/lan.cpp`)
y la prueba de netplay con dos procesos (`fork`) se sustituye por el escenario
determinista del mismo proceso.

## Reproducibilidad

La misma semilla produce la misma partida **byte a byte** en cualquier máquina.
Ver [`docs/REPRODUCIBILIDAD.md`](docs/REPRODUCIBILIDAD.md).

## Hoja de ruta

Ver [`PLAN.md`](PLAN.md): hitos, backlog de issues, flujo de trabajo y lo que
queda descartado a propósito.

## Demostración

<p align="center">
  <img src="assets/juego.gif" alt="Demostración: partida animada con aparición de fichas" width="360">
</p>

## Jugar en el navegador

La versión **WebAssembly** se compila con Emscripten y se publica en **GitHub Pages**:

**▶ [Jugar ahora](https://omarPVP123131.github.io/TicTacToe/)**

> Se genera automáticamente en CI (`.github/workflows/web.yml`): no necesitas
> instalar nada. El build web usa el mismo código de dibujo que la versión SDL.
> Dibuja por **WebGL** (el backend `opengles2` de SDL2 en Emscripten) y va a
> 60 fps; si el navegador no tiene WebGL cae al renderer por software y baja
> solo la calidad a normal (sin supersampling) para seguir siendo jugable. La
> consola del navegador enseña qué renderer se está usando (`Renderer: opengles2`
> o `Renderer: software`).
>
> Es una **PWA**: se instala como app (botón «Instalar aplicación», icono en la
> barra de direcciones o «Añadir a pantalla de inicio» en el móvil) y **funciona
> sin conexión** (service worker). Todo el proyecto web se compila con `-Oz`
> (también las librerías): el wasm pesa ~0,9 MB y lo que se descarga hasta el
> primer fotograma, ~1 MB; `python3 tools/medir_web.py --web-dir build/web` lo
> mide (peso y milisegundos hasta el primer fotograma).

### Compilar la versión web en local

Solo hace falta Emscripten (emsdk): SDL2 es el puerto oficial de emsdk
(`-sUSE_SDL=2`), así que no hay que compilar SDL2 a mano.

```bash
source ~/emsdk/emsdk_env.sh                      # emcc, emcmake y emmake en el PATH
emcmake cmake -S apps/web -B build/web -DCMAKE_BUILD_TYPE=Release
emmake cmake --build build/web -j4
# → build/web/index.html + index.js + index.wasm (se abre index.html y se juega)

# Comprobación automática en Chromium headless (opcional):
#   pip install playwright==1.63.0 pillow && python3 -m playwright install chromium
python3 tools/web_smoke.py --web-dir build/web
```

### E2E visual

La prueba web no solo comprueba que el juego funciona: también **compara
capturas** contra las de referencia de [`screenshots/web/`](screenshots/web).
La página se abre con `?e2e=1`, y con eso el juego congela su reloj de
animación (`ui.anim_frozen`): el dibujo deja de depender del instante, así que
las 7 capturas (menú, partida, resultado, resultado en inglés, ayuda,
estadísticas y repetición) salen **idénticas en cualquier máquina**. La
comparación se hace en gris y a media resolución con un umbral de tolerancia
(ruido de antialiasing); si la interfaz cambia a propósito, las referencias se
regeneran con `--update-screenshots`.

```bash
python3 tools/web_smoke.py --web-dir build/web --compare screenshots/web   # en CI
python3 tools/web_smoke.py --web-dir build/web --update-screenshots       # tras cambiar la interfaz
```

Las capturas de escritorio (`screenshots/*.png`, las del README) se regeneran
con `python3 tools/capturas.py`, que llama al frontend SDL en modo headless
(`--captura`) con datos de ejemplo fijos.

La prueba de humo juega una partida entera con el teclado, comprueba que el
historial llega a `localStorage` y que la tecla `L` cambia el idioma del canvas y
el del HTML. Es el mismo paso que corre `.github/workflows/web.yml` antes de
publicar en Pages.

## Changelog

Ver [`CHANGELOG.md`](CHANGELOG.md): todo lo que cambió hasta la v2.7.0 (9
librerías, 3 frontends, netplay fiable, ventana redimensionable, tres idiomas,
texto grande, PWA instalable, reto y puzle diario, repetición, resultado
compartible, estadísticas con logros, modo demostración, web verificada y CI
completo).

## Inspiración

La idea del tres en raya es de todos; la idea de este proyecto salió de una
versión de consola de **Leonardo**
([Leonardo-dev02/Tic-tac-toe-cpp](https://github.com/Leonardo-dev02/Tic-tac-toe-cpp)).
Todo lo que hay en este repositorio —librerías, frontends, renderer, pruebas,
CI y documentación— está escrito desde cero por **Omar Palomares Velasco**
([github.com/omarPVP123131](https://github.com/omarPVP123131)).

## Licencia

[MIT](LICENSE). Copyright © 2026 **Omar Palomares Velasco**
([github.com/omarPVP123131](https://github.com/omarPVP123131)).

> ¿Prefieres inglés? → [`README.en.md`](README.en.md)
