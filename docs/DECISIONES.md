# Decisiones de diseño (ADR)

Decisiones que costaron tomar y que conviene recordar cuando alguien pregunte
«¿por qué está hecho así?». Cada una tiene contexto, decisión y coste.

Formato corto (ADR): **Contexto → Decisión → Coste → Estado**.

---

## ADR-01 · Un archivo por responsabilidad (estilo «crates»)

**Contexto.** El punto de partida era un único `main.cpp` con todo: reglas,
dibujo, turnos, entrada. Crecer dentro de ese archivo se vuelve imposible de
mantener y de probar.

**Decisión.** Ocho librerías estáticas (`domain`, `rng`, `ai`, `game`, `record`,
`sound`, `stats`, `net`), cada una con su `include/` público y su `src/`, y tres
frontends finos (`apps/console`, `apps/sdl`, `apps/web`). Las dependencias van
en una sola dirección y están escritas en la cabecera de `CMakeLists.txt`.

**Coste.** Más archivos y algo de ceremonia de CMake. A cambio, cada módulo se
prueba aislado y el frontend SDL y el web comparten la misma lógica.

**Estado.** Aceptada. Ver `docs/ARQUITECTURA.md`.

---

## ADR-02 · Dominio N×N con K en línea (no un 3×3 fijo)

**Contexto.** El 3×3 clásico es trivial; el interés está en que las reglas
generales sean correctas y que la IA no se rompa al crecer el tablero.

**Decisión.** `domain::Board(side, k)` con `3 ≤ side ≤ 15` y `3 ≤ k ≤ side`.
Las líneas ganadoras se generan con `all_lines(n, k)` (filas, columnas y las
dos diagonales de todas las ventanas posibles). El juego guarda `side` y `k` en
el registro binario (formato v2) para que una partida se pueda reproducir tal
cual.

**Coste.** La IA necesita poda y profundidad adaptativa; el minimax exacto solo
es viable en 3×3.

**Estado.** Aceptada.

---

## ADR-03 · IA de tres niveles con minimax alfa-beta

**Contexto.** Un rival invencible aburre; un rival aleatorio es fácil de
ganar. Hace falta una escalera de dificultad.

**Decisión.** `ai::Engine` con tres niveles: **Fácil** (aleatorio con el PRNG
propio), **Normal** (gana si puede, bloquea si toca) e **Invencible**
(minimax con poda alfa-beta, profundidad según tamaño del tablero, con
contador de nodos visible). El motor recibe siempre una semilla explícita.

**Coste.** El nivel invencible es costoso en tableros grandes: se limita la
profundidad y se muestra el número de nodos para que el coste sea visible.

**Estado.** Aceptada.

---

## ADR-04 · PRNG propio, sin `std::mt19937`

**Contexto.** La promesa del proyecto es **reproducibilidad byte a byte**:
misma semilla, misma partida, en cualquier máquina. `std::mt19937` y
`std::uniform_int_distribution` no están garantizados entre implementaciones de
la biblioteca estándar.

**Decisión.** `libs/rng` implementa un PRNG propio (xorshift/PCG simplificado)
con semilla de 64 bits, determinista y portable. Nada de `std::random_device`
en las partidas (solo se usa para el id de red, que no afecta al juego).

**Coste.** Hay que mantenerlo y probarlo (hay una suite dedicada).

**Estado.** Aceptada. Ver `docs/REPRODUCIBILIDAD.md`.

---

## ADR-05 · Registro binario versionado con suma FNV-1a

**Contexto.** El juego guarda y reproduce partidas. El formato debe ser
determinista, compacto y a prueba de corrupción.

**Decisión.** `libs/record`: magia `TTT1`, versión `uint16`, semilla, nivel,
jugador inicial, `side`, `k`, número de jugadas, jugadas y suma FNV-1a de 64
bits. Formato v2 (19 bytes de cabecera); los ficheros v1 se rechazan.

**Coste.** No es legible a simple vista (se documenta el layout en
`docs/REPRODUCIBILIDAD.md`) y hay que subir la versión si cambia.

**Estado.** Aceptada.

---

## ADR-06 · Fuente vectorial por trazos y dibujo por triángulos

**Contexto.** Un proyecto sin dependencias externas es fácil de compilar en
cualquier sitio (Linux, Windows, WebAssembly). Usar `SDL_ttf` o imágenes
requeriría fuentes y assets externos.

**Decisión.** `apps/sdl/src/font.{hpp,cpp}`: glifos definidos como trazos
poligonales y un motor de trazado que convierte texto en triángulos.
`gfx::Canvas` acumula vértices y los dibuja de una vez con
`SDL_RenderGeometry`. Todo el arte (iconos, fichas, confeti, fondos) son
primitivas vectoriales.

**Coste.** Hay que dibujar los glifos a mano y el texto es más lento que con
una fuente rasterizada (irrelevante a esta escala). A cambio: cero assets y
cero dependencias de fuentes.

**Estado.** Aceptada.

---

## ADR-07 · Supersampling 2× en vez de MSAA

**Contexto.** Los bordes de los polígonos se ven dentados; el renderizador
software (WebAssembly, CI headless) no tiene MSAA.

**Decisión.** Con «calidad ALTA» la escena se dibuja al doble de tamaño
(`Canvas::scale = 2`) en una textura 1120×1560 y se reduce a 560×780 con
filtrado lineal. El coste es el de dibujar cuatro veces más píxeles, no de
configurar el driver.

**Coste.** Funciona igual en todos los renderizadores, pero duplica el trabajo
gráfico. Se puede apagar en configuración.

**Estado.** Aceptada. (Ojo: el escalado lo hace el `Canvas`, no
`SDL_RenderSetScale`: si se usan los dos se dibuja a 4× y se corta la escena.)

---

## ADR-08 · Red LAN sin servidor, sobre UDP con ACK y sesión

**Contexto.** Dos personas en la misma red quieren jugar sin instalar un
servidor, sin cuentas y sin depender de un tercero. UDP no garantiza entrega ni
orden.

**Decisión.** `libs/net` (protocolo v2 de 16 bytes: tipo, celda, secuencia, id,
peer, sesión) + `apps/sdl/src/netplay.{hpp,cpp}`:
- Descubrimiento por `HELLO` broadcast (o directo con `--unir IP`).
- Handshake `HELLO` + `HELLO_ACK`; rol = id mayor → X (ambos lados calculan lo mismo).
- Cada `MOVE` lleva número de secuencia y se reenvía cada 400 ms hasta recibir
  `ACK` (máximo 5 reintentos). Una jugada duplicada no se aplica dos veces.
- Cada instancia tiene una `session` aleatoria: si el rival la cambia, el otro
  lo detecta, se reinicia la partida y ambos renegocian. Así se reconecta solo.
- Si el rival deja de contestar 3 s o manda `BYE`, la sesión se pierde y se
  vuelve a buscar rival (sin cerrar el socket).

**Coste.** Más estados y pruebas que con «UDP y ya». Sin cifrado (la red local
se asume de confianza): es un juego, no un banco.

**Estado.** Aceptada. Diagrama abajo.

---

## ADR-09 · Un solo controlador para SDL y Web

**Contexto.** El juego tiene dos frontends (escritorio y navegador) y la
tentación de duplicar la lógica es grande.

**Decisión.** `apps/sdl/src/app.{hpp,cpp}` es el controlador: máquina de
pantallas, entrada, turnos de la IA, red, historial, ajustes. El frontend SDL
(`main.cpp`) y el web (`apps/web/src/main.cpp`) solo abren ventana, reparten
eventos y presentan. `apps/web/CMakeLists.txt` compila los mismos `.cpp`.

**Coste.** El controlador depende de SDL (tipos de eventos y `SDL_Renderer`).
Para el web eso es natural; para pruebas sin pantalla se usa el driver `dummy`.

**Estado.** Aceptada.

---

## ADR-10 · Escena lógica de 560×780 y ventana redimensionable

**Contexto.** La interfaz está diseñada a un tamaño fijo; impedir redimensionar
es incómodo y el mismo código debe servir para el lienzo del navegador, que se
escala con CSS.

**Decisión.** La escena se dibuja siempre en un espacio lógico de 560×780. La
ventana puede tener cualquier tamaño: `viewport::letterbox()` calcula el
rectángulo destino (centrado, sin deformar) y `viewport::to_logical()` traduce
las coordenadas del ratón. Las bandas negras se recortan al borde.

**Coste.** Un paso extra de copiado por frame y dos funciones que probar
(están en `tests/test_flujo.cpp`).

**Estado.** Aceptada.

---

## ADR-11 · CI en cuatro trabajos + web en Pages

**Contexto.** El autor no tiene PC; la nube es su banco de pruebas. Todo lo que
se pueda verificar automáticamente debe verificarse solo.

**Decisión.** `.github/workflows/ci.yml`: `motor-y-consola` (g++ y clang++ con
`-Werror`), `grafico` (SDL2: capturas de las 6 pantallas, 16:9, calidad alta,
ctest, netplay con dos instancias reales, reproducibilidad), `sanitizadores`
(ASan + UBSan) y `cobertura` (gcov con `tools/cobertura.py`), más
`determinismo` (objetos idénticos entre compilaciones). `web.yml` compila con
Emscripten y publica en GitHub Pages.

**Coste.** Los trabajos tardan unos minutos. A cambio, un push rojo dice
exactamente qué se rompió.

**Estado.** Aceptada.

---

## ADR-12 · Persistencia en el navegador con `localStorage`

**Contexto.** El MEMFS de Emscripten es volátil: al recargar se pierden los
ajustes y el historial. El juego de escritorio ya guarda dos ficheros de texto
(`configuracion.txt`, `historial.txt`).

**Decisión.** El frontend web espeja esos dos ficheros en `localStorage`
(`ttt_config`, `ttt_history`) con `EM_ASM`: los restaura al arrancar y los
vuelve a guardar cuando la huella del estado cambia. El formato no cambia: es
el mismo texto que usa el escritorio.

**Coste.** Unas líneas de JavaScript dentro de C++ (`EM_ASM`). Si el navegador
no tiene `localStorage` (modo privado), se juega igual, sin persistencia.

**Estado.** Aceptada.

---

## ADR-13 · Textos de interfaz en una librería `i18n` con cambio de idioma en caliente

**Contexto.** El juego es «Tres en Raya» y se juega en español, pero la interfaz
se comparte entre escritorio, consola y navegador, y el mismo código se usa en
capturas de CI y en la demo web. Meter los textos en `view.cpp` (como cadenas
sueltas) obliga a tocar el dibujo para traducir cualquier cosa y rompe la
separación de capas.

**Decisión.** Una librería nueva, `libs/i18n/`, con una **tabla de claves**
(`Entry{clave, español, inglés}`) y un único estado global: el idioma activo.
El código pide textos por clave (`i18n::t("menu.level")`), nunca por cadena
literal, y el cambio de idioma es `i18n::set_language()`, así que el siguiente
frame ya se dibuja en el otro idioma (sin reiniciar ni recargar nada). Las
claves están en inglés; los textos, en español y en inglés. La librería no tiene
E/S ni dependencias: el idioma lo fija el frontend desde `configuracion.txt`
(`language=0|1`) o la línea de comandos (`--idioma es|en`), y la interfaz lo
cambia con el botón `ES/EN/PT`, la fila IDIOMA de la configuración, la tecla `L` o
la opción `5` de la consola. La página web sincroniza su HTML con el mismo
idioma (`window.TTT_setLang`).

**Alternativas descartadas.** Guardar los textos en un JSON/csv y leerlos en
tiempo de ejecución (añade E/S y un fichero que hay que empaquetar; además el
juego ya es autocontenido); usar `gettext` (dependencia externa y `msgfmt`, que
rompe la regla de cero dependencias); traducir en el dibujo con `if (idioma)`
(ensucia cada escena).

**Coste.** Una búsqueda lineal en una tabla de ~110 entradas por texto pedido
(unas pocas llamadas por frame: despreciable frente al dibujo) y la disciplina
de no escribir literales en la interfaz; `test_i18n` vigila que ninguna clave
quede sin traducción.

**Estado.** Aceptada.

---

## ADR-14 · La interfaz es 100 % vectorial (sin bitmaps) y con efectos procedurales

**Contexto.** Ya no se usaban bitmaps para las fichas ni para el texto, pero los
botones y las tarjetas seguían siendo rectángulos planos, y los efectos se
limitaban a confeti y *shake*.

**Decisión.** Todo lo que se ve son primitivas geométricas dibujadas en un único
lote de triángulos (`SDL_RenderGeometry`): rectángulos redondeados, cápsulas,
arcos, círculos con halo radial, destellos de cuatro puntas (`sparkle`),
estrellas (`star`), halos exteriores por capas (`glow_round_rect`) y la fuente de
trazos. Los efectos nuevos son **procedurales y deterministas** (senos y
módulo sobre `ui.anim_now`): barrido de luz por el borde de las tarjetas, halos
pulsantes en hover, aparición escalonada de las celdas al entrar en la partida,
estrellas que titilan, órbitas punteadas, viñeta y destello que recorre la línea
ganadora. No hay texturas ni `SDL_gfx`; el resultado es idéntico en cada
captura (CI) y en cada máquina.

**Alternativas descartadas.** `SDL_gfx` o imágenes PNG (rompen la regla de cero
dependencias y el autocontenido del juego); shaders (no existen en el renderer
software ni en Emscripten sin GL); animaciones con números aleatorios (rompen
la reproducibilidad de las capturas).

**Coste.** Más vértices por frame (sigue siendo un solo lote por escena, con
supersampling 2× incluido) y más código de dibujo; el reloj de animación debe
seguir siendo `ui.anim_now` (monótono, fijado por el controlador) para que las
capturas sean reproducibles.

**Estado.** Aceptada.

---

## ADR-15 · La web se compila con el puerto SDL2 de Emscripten y se verifica en Chromium

**Contexto.** El frontend web estaba escrito pero **nunca se había compilado**:
no había `emcc` en la máquina del autor y el CI no se había ejecutado. Al
compilarlo de verdad (Emscripten 7.0.5) aparecieron cinco fallos que solo se
ven al enlazar: rutas `../libs/…` equivocadas en `apps/web/CMakeLists.txt`, una
librería CMake `emscripten` que no existe, un `shell.html` con un marcador
`{{{ Canvas }}}` inexistente y sin `{{{ SCRIPT }}}`, `-sEXPORTED_RUNTIME_METHODS`
pasado con comillas literales y una persistencia que llamaba a
`FS.readFileSync` (eliminado en Emscripten 7) sobre un `Module.FS` no exportado.

**Decisión.** (1) En Emscripten **no se compila SDL2**: se usa el puerto oficial
de emsdk (`-sUSE_SDL=2`), que instala su `sdl2-config.cmake` en el sysroot;
`find_package(SDL2)` lo localiza en modo config (`CMAKE_FIND_PACKAGE_PREFER_CONFIG`).
(2) La salida se llama `index.html` (`OUTPUT_NAME index`) para que GitHub Pages
sirva la raíz. (3) El `shell.html` lleva un `<canvas id="canvas">` real, pasa
`Module.canvas` y termina con `{{{ SCRIPT }}}`. (4) El MEMFS se lee y escribe con
las primitivas síncronas (`FS.stat/open/read/write/close`) desde dos helpers del
shell (`window.TTT_fsRead`, `window.TTT_fsWrite`) y `FS` se exporta con
`-sEXPORTED_RUNTIME_METHODS=FS`. (5) El build se verifica en un Chromium
headless con `tools/web_smoke.py` (partida completa, historial en `localStorage`,
idioma con `L` y consola limpia) antes de publicar en Pages.

**Alternativas descartadas.** Compilar SDL2 desde fuente con Emscripten en CI
(más lento y frágil, y el puerto ya lo trae emsdk); `FS.readFileSync` o
`-sFORCE_FILESYSTEM` (no existen en Emscripten 7); pasar las cadenas por
`ccall`/`UTF8ToString` (obliga a exportar más métodos de runtime y no aporta
nada); dejar la verificación solo en CI sin probarla en local.

**Coste.** Dependemos del puerto SDL2 de emsdk (versión 2.32.10, licencia zlib,
la misma que SDL2); el shell HTML tiene que mantener los helpers `TTT_fs*`, y la
prueba de humo añade ~1 minuto al job de web (instala Playwright y Chromium).

**Estado.** Aceptada.

---

## ADR-16 · En la web se dibuja con WebGL (renderer acelerado), no por software

**Contexto.** El frontend web creaba el renderer con `SDL_RENDERER_SOFTWARE`.
SDL2 en Emscripten trae dos backends: `software`, que rasteriza cada frame en
CPU dentro de WebAssembly, y `opengles2`, que dibuja con WebGL. La escena
vectorial lleva varias capas translúcidas a pantalla completa (degradado,
halos, viñeta, scanlines) y con «calidad ALTA» se pinta a 1120×1560 y se
reduce a 560×780. Por software eso son ~4× píxeles mezclados en CPU por
frame: en un portátil normal, ~1 fps (medido en Chromium headless con
SwiftShader: ~10 fps con calidad alta, ~30 fps con calidad normal).

**Decisión.** `apps/web/src/main.cpp` pide
`SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC` (lo mismo que el
frontend de escritorio) y solo si el navegador no da WebGL cae al renderer
`software`. El bucle usa `emscripten_set_main_loop(…, 0, 0)`, es decir
`requestAnimationFrame` en vez de `setTimeout` a 60 fps. Y hay una red de
seguridad para el caso sin GPU: si el renderer es `software`, `ui.low_perf`
fuerza la calidad normal (sin supersampling 2×) desde el arranque; y un
vigilante de 45 frames (descartando los 15 primeros) baja la calidad sola si
los frames tardan más de ~45 ms de media (menos de ~22 fps). La fila CALIDAD
de la configuración muestra «alta» deshabilitada en ese modo.

**Alternativas descartadas.** Bajar la resolución lógica del juego (afecta al
texto y a la geometría de todas las pantallas); dibujar con el canvas 2D de
JavaScript (rompe la regla de «todo el dibujo es C++ vectorial» y obliga a
duplicar `view.cpp`); quitar el supersampling en la web (se pierde la calidad
justo donde hay GPU de sobra); dejar el `setTimeout` de 60 fps (no va
sincronizado con el refresco del navegador y gasta más batería).

**Coste.** La web depende de WebGL: si el navegador lo bloquea (o va por
emulación) el juego sigue, pero más lento y sin supersampling. El resto de la
arquitectura no cambia: mismo `view.cpp`, mismo lote de triángulos, mismos
tests; solo cambia qué backend elige SDL.

**Estado.** Aceptada.

---

## ADR-17 · La demo web es una PWA: manifest, service worker y caché por tipo de fichero

**Contexto.** La demo publicada en Pages se juega, pero no se puede instalar
como app ni abrir sin conexión, y en el móvil se ve como una página más. Los
ajustes y el historial ya viven en `localStorage`, pero el motor (`index.wasm`,
~900 kB) y el código (`index.js`) hay que descargarlos cada vez.

**Decisión.** `apps/web/pwa/` añade `manifest.webmanifest` (`standalone`,
`start_url`/`scope` relativos: Pages sirve la demo bajo `/TicTacToe/`, así que
nada de rutas absolutas), `sw.js` e iconos generados desde el logotipo con
`tools/make_icons.py` (Pillow, 4× supersample, determinista: 192, 512, 512
maskable y 180 de iOS). El CMake del frontend web copia esa carpeta junto al
`index.html` (`POST_BUILD`), de modo que `build/web` se publica tal cual. El
service worker usa **red primero** para la navegación, `.html`, `.js` y `.wasm`
(los cambios publicados llegan en cuanto hay conexión) y **caché primero**
para el manifest y los iconos; solo atiende GET del mismo origen, con
`skipWaiting` + `clients.claim` y limpieza de cachés antiguas por nombre de
versión. El registro vive en `shell.html` y solo se hace en https/localhost:
si el navegador no lo soporta, el juego funciona igual.

**Alternativas descartadas.** Caché solo para todo (los cambios tardarían en
llegar y un build roto se quedaría pegado); Workbox (dependencia externa para
cuatro líneas de estrategia); `vite-plugin-pwa` (obliga a cambiar el build);
service worker con rutas absolutas (en Pages la demo no está en la raíz).

**Coste.** Hay que acordarse de subir `CACHE` cuando cambie la lista de
ficheros cacheados, y la primera visita necesita red. `web_smoke.py` comprueba
que el manifest está enlazado y el service worker activo, y `web.yml` verifica
que los ficheros nuevos están en el paquete.

**Estado.** Aceptada.

---

## ADR-18 · E2E visual con reloj de animación congelado

**Contexto.** La interfaz se anima con `ui.anim_now` (milisegundos desde el
arranque), así que dos capturas de la misma pantalla nunca son idénticas:
cambian el vaivén del título, los halos, el barrido de luz de las tarjetas, el
pulso del marco y el confeti. Comparar capturas en CI parecía condenado a
fallar.

**Decisión.** La página acepta `?e2e=1` y con eso el frontend web activa
`ui.anim_frozen` con un instante fijo (`anim_freeze_ms = 8000`). El dibujo usa
ese reloj congelado; la lógica (turnos, pausa de «pensando», avance automático
de la repetición) sigue usando el reloj real, así que la partida se juega
normal. `on_round_over` fija el instante del triunfo en `anim_freeze_ms - 400`
para que el confeti salga siempre en el mismo punto. Con eso, `web_smoke.py`
guarda 7 capturas en estados fijos (menú, partida, resultado, resultado en
inglés, ayuda, estadísticas y repetición) y las compara contra
`screenshots/web/`: en gris, a media resolución, con umbral de diferencia
media y de píxeles que se pasan de 32/255 (tolera ruido de antialiasing, no un
cambio de interfaz). Si el cambio es intencionado, `--update-screenshots`
regenera las referencias. Las capturas de escritorio se generan aparte con
`tools/capturas.py` (`--captura` con datos de ejemplo fijos).

**Alternativas descartadas.** Desactivar las animaciones en la prueba (no
probaría lo que se ve y las capturas perderían el confeti y los barridos);
comparar a tamaño completo sin tolerancia (el antialiasing y la versión de
Chromium del runner romperían el CI); comparar a mano en cada PR (no escala).

**Coste.** Las referencias hay que regenerarlas cuando la interfaz cambia a
propósito; el modo `?e2e=1` es código de prueba que vive en el frontend. A
cambio, cualquier regresión visual (un botón descolocado, un texto que se
sale, un color cambiado) se detecta en el CI del PR.

**Estado.** Aceptada.

---

## ADR-19 · Puzle diario: posición con victoria forzada, generada por semilla

**Contexto.** El «reto diario» es una partida normal con semilla por fecha: se
juega igual para todos, pero no tiene «solución» y depende de lo que haga la
IA. Para tener un reto de ingenio (una posición que hay que resolver) hacía
falta un generador que garantizara que la posición tiene victoria forzada.

**Decisión.** `ai::daily_puzzle(seed)` juega 4-6 jugadas al azar (con el RNG
propio del proyecto, a partir de la semilla de la fecha) y busca, con búsqueda
exhaustiva en un 3×3 (diminuto), una posición en la que la X —que mueve— gana
en dos jugadas; si no aparece ninguna, vale una de «gana en una».
`ai::has_forced_win(board, player, depth)` es la misma búsqueda hecha función
pública, y la usa el propio generador y los tests. La solución se guarda en el
puzle (`Puzzle::solution`, `depth`) y el frontend reconstruye la posición
aplicando las jugadas que la generaron, así que la revancha repite la misma
posición exacta.

**Alternativas descartadas.** Un banco de puzles escritos a mano (no escala y
se acaba); generar la posición y confiar en que «más o menos» se pueda ganar
(sin garantía, y un puzle sin solución es un bug); resolverlo con el minimax de
la IA (misma idea, pero el generador necesita la búsqueda de todos modos).

**Coste.** Unas 200 líneas en `libs/ai` y una suite de 60 semillas en `test_ai`.
A cambio, el puzle es determinista, idéntico para todo el mundo y comprobable.

**Estado.** Aceptada.

---

## ADR-20 · Resultado compartible como texto, no como imagen

**Contexto.** Tras el reto o el puzle diario apetece presumir de resultado. La
opción «de siempre» es una tarjeta con la partida dibujada; aquí no hay
canvas 2D ni Bitmap: todo se dibuja con triángulos en WebGL/SDL.

**Decisión.** El botón `COMPARTIR` (tecla `C`) abre un panel con el texto listo
para pegar —juego, tipo, fecha, resultado, jugadas, nivel y la secuencia de
fichas— y lo copia al portapapeles (`SDL_SetClipboardText` en escritorio,
`navigator.clipboard` en la web, que es asíncrono y puede pedir permiso). Si no
se puede copiar, el texto se queda a la vista para copiarlo a mano. La secuencia
lleva emojis (🟥/🟦) en el texto que se copia y una versión ASCII en el panel,
porque la fuente vectorial no tiene esos glifos.

**Alternativas descartadas.** Dibujar una tarjeta PNG (necesitaría un backend
de render a bitmap y un exportador, y no se podría pegar en un chat como
texto); usar la API Web Share (solo existe en algunos navegadores y móviles, y
no cubre el escritorio).

**Coste.** Un panel, dos funciones y una clave por texto. A cambio, el
resultado se puede pegar en cualquier sitio sin generar imágenes.

**Estado.** Aceptada.

---

## ADR-21 · Modo demostración: la IA contra sí misma si el menú se queda solo

**Contexto.** Menús de juegos que se quedan con la pantalla quieta parecen
rotos; las recreativas enseñaban una partida de la máquina contra sí misma.

**Decisión.** Si el menú pasa 12 s sin eventos, el frontend arranca una partida
IA contra IA (3×3, Normal) que se dibuja a pantalla completa con la misma
interfaz vectorial (píldora «MODO DEMO», tablero, estado y aviso). La IA mueve
cada 700 ms y, al acabar, espera 2,6 s y empieza otra. Cualquier tecla, clic o
toque cierra la demo **y se descarta**: no se cuela al menú que hay debajo. El
tiempo se reinicia con cada evento, así que basta mover el ratón para que no
arranque. En las pruebas E2E (`?e2e=1`) está desactivado para no comerse la
primera tecla.

**Alternativas descartadas.** Dibujar la partida detrás del menú (el menú tapa
casi todo el tablero y quedaría ilegible); usar el modo espectador existente
(está pensado para jugar y para CI, con su propia tarjeta y su marcador); no
hacer nada (la opción por defecto hasta ahora).

**Coste.** Un estado más en `UiState`, una sesión y un motor aparte en `App`, y
una pantalla de dibujo. A cambio, el menú nunca está muerto.

**Estado.** Aceptada.

---

## ADR-22 · Mini-gráfico de actividad con barras vectoriales

**Contexto.** `ESTADÍSTICAS` tenía barras de victorias por nivel, totales, racha
del reto y estado del puzle, pero nada decía «cuánto he jugado últimamente».

**Decisión.** `stats::History::last_days(today, 7)` devuelve la actividad de los
últimos siete días (partidas y victorias por día) y la tarjeta de estadísticas
dibuja siete carriles con barras vectoriales: la parte de abajo, en acento, son
victorias; la de arriba, tenue, el resto de partidas; debajo va el número del
día y el carril de hoy lleva un aro. Para que quepa, las tres filas de nivel se
compactan un poco. No se añade ninguna librería de dibujo: son `round_rect` y
`text` de siempre.

**Alternativas descartadas.** Una gráfica de líneas (más eje, más números, y
con siete puntos se lee peor); ponerlo en otra pantalla (más navegación para un
dato que se consulta de un vistazo); calcularlo en el frontend (la ventana de
fechas es lógica de `stats`, y así se prueba).

**Coste.** Una función en `stats`, un bloque de dibujo y un arreglo en
`UiState`. A cambio, la pantalla responde a «¿he jugado esta semana?».

**Estado.** Aceptada.

---

## ADR-23 · Fuzz determinista de los decodificadores que reciben bytes de fuera

**Contexto.** `record::deserialize` y `net::decode` parsean bytes que vienen de
un fichero o de la red: cualquier cosa puede llegar ahí. Las pruebas de unidad
cubren lo correcto y unos cuantos casos inválidos, pero no el espacio de
entradas.

**Decisión.** Una suite nueva, `test_fuzz`, les tira basura **determinista**
(generador con semilla fija): bytes aleatorios de cualquier longitud, bloques
con la suma de comprobación recalculada a propósito (para ejercitar la
validación de campos), prefijos truncados, bytes añadidos al final y todos los
bits cambiados de uno en uno. Las propiedades que se comprueban: nunca se
salta ni se cuelga; lo que se acepta cumple las invariantes del formato; lo que
se acepta se vuelve a serializar exactamente igual; un registro válido con un
solo bit cambiado se rechaza siempre. No usa ventana ni sockets, así que corre
también en el trabajo de ASan/UBSan.

**Alternativas descartadas.** Un fuzzing con libFuzzer/AFL (no está en el
entorno de CI y no es determinista); corpus de casos inválidos escrito a mano
(no cubre el espacio de entradas y se queda viejo).

**Coste.** 17 753 comprobaciones y ~0,5 s de CPU. A cambio, un parser que se
rompe con un fichero corrupto se detecta en el CI del PR.

**Estado.** Aceptada.

---

## ADR-24 · La web se compila para tamaño y se mide el primer fotograma

**Contexto.** El wasm se descarga entero antes del primer fotograma: en la web,
el tamaño es tiempo de espera. El proyecto se compilaba con `-O2` en el
ejecutable y `-O3` (Release) en las librerías.

**Decisión.** Todo el proyecto web se compila con `-Oz` (la última opción `-O`
de la línea manda sobre la de `CMAKE_BUILD_TYPE`) y se enlaza con
`-sENVIRONMENT=web`, que deja fuera el código de worker y node. El wasm baja de
954 KB a 893 KB y lo que se descarga hasta el primer fotograma, de ~1,10 MB a
~1,01 MB. `apps/web/src/main.cpp` guarda `window.TTT_first_frame_ms`
(`performance.now()` del primer frame presentado) y `tools/medir_web.py` lo
mide con la caché vacía en cada pasada, junto al peso de los ficheros.

**Alternativas descartadas.** `--closure 1` para minificar el JavaScript: el
compilador de Closure de Emscripten falla con este código; `-O2` (lo que había:
el doble de wasm para un juego al que le sobran milisegundos de CPU).

**Coste.** Compilar un poco más lento y una herramienta de medida más. A cambio,
la demo arranca antes en el móvil.

**Estado.** Aceptada.

---

## ADR-25 · Paquete Linux con entrada .desktop, icono e instalador de usuario

**Contexto.** El tarball Linux traía los binarios y la documentación, pero
nada que hiciera aparecer el juego en el menú del escritorio: había que lanzar
el binario a mano desde la terminal.

**Decisión.** `apps/sdl/tresenraya.desktop` (entrada freedesktop con
`Exec=tresenraya_sdl`, `Icon=tresenraya`, `Categories=Game;BoardGame;`) y
`apps/sdl/tresenraya.png` (256×256, el mismo logotipo vectorial que la PWA, lo
genera `tools/make_icons.py`). `cmake --install` los copia a
`share/applications` y `share/icons/hicolor/256x256/apps`. El tarball añade
`packaging/instalar.sh` y `LEEME.txt`: el instalador copia el binario a
`~/.local/bin`, la entrada y el icono a `~/.local/share/...`, reescribe el
`Exec` con la ruta absoluta y refresca las cachés del escritorio si existen.
No pide root. El script del paquete lo prueba en un `HOME` de juguete dentro del
contenedor.

**Alternativas descartadas.** Un `.deb`/Flatpak (necesita más infraestructura
y firma para algo que se instala con tres archivos); pedir que el usuario
escriba el `.desktop` a mano (por qué el paquete iba a traerlo si no lo usa
nadie).

**Coste.** Un archivo de escritorio, un icono y un script corto. A cambio, el
paquete se comporta como cualquier programa de escritorio.

**Estado.** Aceptada.

---

## ADR-26 · Partida a medias: un archivo de texto que se valida al leer

**Contexto.** Cerrar el juego a mitad de una partida (o recargar la página en
la web) la perdía. Guardar el estado completo de `game::Session` + motor + modo
pedía un formato nuevo, y un archivo mal escrito no podía tumbar el arranque.

**Decisión.** Un texto de una línea, `partida1 <modo> <lado> <k> <nivel>
<x> <o> <empates> <preset> <fecha diaria|-> <fecha puzle|-> <libre> <ayer>
<semilla> <X0,O4,…>`, en `partida.txt` (junto al historial; en la web,
`localStorage['ttt_save']`). Se escribe tras cada jugada (humana y de la
máquina) y se borra al terminar la partida, al empezar otra o al pedir
revancha; no se guarda en online, en modo espectador ni en las capturas. Al
leer no se confía en nada: las jugadas se **reproducen en un tablero nuevo**
(comprobando turno y casilla libre) y la partida tiene que quedar sin terminar;
si algo falla, el archivo se ignora y el juego arranca igual. El menú solo
ofrece `CONTINUAR` (botón y tecla `C`) si esa validación salió bien.

**Alternativas descartadas.** Serializar el binario de `record` (depende de
`ai`/`game` y no es legible ni editable a mano); guardar solo el tablero (se
perdían marcador, modo, semilla del puzle y fecha del reto); un autoguardado
que restaurase solo, sin preguntar (el jugador quiere elegir).

**Coste.** Unas 150 líneas en el controlador y una suite de pruebas con
«reinicio real» (otra instancia lee el archivo) y archivo corrupto. A cambio,
cerrar el juego deja de ser perder la partida, también en la web.

**Estado.** Aceptada.

---

## ADR-27 · Puzle libre y puzle de ayer: la misma máquina, otra semilla

**Contexto.** El puzle diario es uno por día y se agota en un minuto; quien
se queda con ganas no tiene nada más que hacer, y quien se lo pierde no puede
recuperarlo.

**Decisión.** No se escribe un generador nuevo: `ai::daily_puzzle(seed)` ya
depende solo de la semilla, así que el **puzle libre** usa una semilla al azar
(tecla `O`) y el **puzle de ayer** la de la fecha anterior (tecla `Y`,
`stats::prev_day`). Los dos se juegan contra la IA Normal y se marcan aparte
(`puzzle_free`, `puzzle_yesterday`): no cuentan para el puzle de hoy ni para la
racha, y el texto para compartir lo dice (`PUZLE LIBRE`, `PUZLE DE AYER`). La
pista del puzle (botón `PISTA` o tecla `H`) dibuja un aro en la casilla de la
solución y caduca al mover.

**Alternativas descartadas.** Un generador de puzles «infinitos» con dificultad
variable (más código y más superficie de error para el mismo juego); dejar que
el puzle libre contase para el de hoy (rompería la gracia del reto diario).

**Coste.** Dos funciones cortas en el controlador, dos claves de texto y
pruebas de fecha y de semilla.

**Estado.** Aceptada.

---

## ADR-28 · Estadísticas en dos páginas: por modo y calendario de 28 días

**Contexto.** `ESTADISTICAS` ya era densa (niveles, totales, reto, puzle,
mini-gráfico y últimas partidas) y se pedía ver el panorama: cuánto se juega a
cada cosa y qué días se ha jugado.

**Decisión.** Segunda página dentro de la misma tarjeta, con dos flechas en la
cabecera (también alcanzables con `Enter`, como cualquier botón): *por modo*
(contra la IA, reto diario y puzle: ganadas/perdidas/empates y barra de
victorias, calculado de las entradas del historial) y *calendario de 28 días*
(cuatro semanas de casillas: ganado, jugado, sin jugar; hoy con aro). Los datos
se calculan en `App::refresh_stats`, no en la vista: `view.cpp` solo dibuja.

**Alternativas descartadas.** Meterlo todo en la página 1 (no cabía sin
quitar el mini-gráfico o las últimas partidas); una pantalla nueva con su
propio botón en el menú (más navegación para algo que se mira de vez en
cuando).

**Coste.** Una función de dibujo nueva, dos rects y dos ids de foco, y un
puñado de comprobaciones en `test_flujo`.

**Estado.** Aceptada.

---

## ADR-29 · Exportar: CSV para el historial, SVG para el tablero

**Contexto.** El historial solo se podía leer dentro del juego y el tablero no
se podía sacar de la pantalla. Las dos cosas se resuelven con texto, sin
dependencias nuevas.

**Decisión.** `--exportar archivo.csv` escribe el historial con
`stats::History::to_csv()` (cabecera `fecha,resultado,nivel,ganador,modo,jugadas`,
columnas fijas y sin depender del idioma) sin abrir ventana. El tablero se
exporta con `record::board_to_svg(board, title, caption)`, un SVG de 480×560
escrito a mano (casillas, cruces y círculos de trazo, pie escapado para XML) al
que se llega con la tecla `E` en la pantalla de resultado; el archivo queda
junto al historial (`tablero-AAAA-MM-DD.svg`).

**Alternativas descartadas.** Un PNG del tablero (se perdería lo vectorial, que
es la seña del proyecto); exportar la pantalla entera (depende del renderer y
de la fuente, y no sería reproducible); una librería de SVG (para cuatro
formas y dos textos no hace falta).

**Coste.** ~120 líneas en `libs/record` y 13 comprobaciones nuevas; el CSV son
unas pocas líneas más en `stats`.

**Estado.** Aceptada.

---

## ADR-30 · CI: las capturas se comparan y las compilaciones se cachean

**Contexto.** CI generaba las capturas y las subía como artefacto, pero nadie
las miraba: una pantalla en blanco o descuadrada pasaba el run en verde. Y
cada push volvía a instalar emsdk y a compilar todo desde cero.

**Decisión.** `tools/comparar_capturas.py` compara los BMP del job `grafico`
con los PNG de `screenshots/` (18 pares; diferencia media ≤ 1 sobre 255 y
≤ 0,2 % de píxeles a más de 32 niveles, para absorber el ruido del renderer).
Si algo se sale del umbral, el script lo dice y el run se pone rojo; las
referencias se regeneran con `tools/capturas.py` en el mismo commit que el
cambio de interfaz. Además, `actions/cache` guarda `~/.cache/ccache` en los
jobs que compilan y `/tmp/emsdk` en el job web (clave con la versión fijada y
la propia workflow).

**Alternativas descartadas.** Comparar con el renderer por software de otra
versión de SDL sin tolerancia (frágil); guardar las referencias como BMP en el
repo (25 MB); no comparar y fiarse del artefacto (el problema de partida).

**Coste.** Un script de ~100 líneas, un paso de CI y dos cachés. A cambio, el
run avisa de regresiones visuales y los builds con caché bajan de varios
minutos a ~2.

**Estado.** Aceptada.

---

## ADR-31 · Compartir en la web: primero el menú del sistema, luego el portapapeles

**Contexto.** En el navegador, «compartir» era copiar al portapapeles y que el
usuario lo pegase donde quisiera. En móvil, el menú del sistema
(`navigator.share`) es lo esperado.

**Decisión.** `share_result` intenta `navigator.share({text})` si existe
`navigator.canShare`; si el navegador lo rechaza, no existe, o el usuario
cierra el menú, se cae al portapapeles de siempre (`navigator.clipboard` con
`execCommand` de reserva). El pie del panel dice `ENVIADO AL SISTEMA` cuando
el menú llegó a abrirse y `COMPARTIR` cuando quedó en el portapapeles.

**Alternativas descartadas.** Quitar el portapapeles (no todos los navegadores
de escritorio tienen `navigator.share`); abrir una ventana con el texto
(se pierde la opción de elegir app).

**Coste.** Un `EM_ASM_INT` con dos promesas y una tecla de texto. El resto del
flujo no cambia.

**Estado.** Aceptada.

---

## ADR-32 · Tercer idioma: portugués en la misma tabla, sin infraestructura nueva

**Contexto.** El juego tenía dos idiomas y la tabla de `i18n` era
`Entry{clave, español, inglés}`. Añadir portugués pedía decidir si se guardaba
en un fichero aparte, en un mapa o en la misma tabla, y cómo se guardaba el
ajuste y se rotaba el selector.

**Decisión.** Una cuarta columna en la misma tabla
(`Entry{clave, es, en, pt}`), `Language::Portuguese = 2` y `kLanguageCount = 3`.
El código de idioma pasa a ser `"pt"` (`language_code`/`language_from_code`, que
aceptan `"pt"`, `"PT"` y `"portuguese"`), el ajuste se guarda como
`language=0|1|2`, el botón de la esquina y la fila **IDIOMA** de la
configuración muestran tres píldoras, la tecla `L` y la opción `5` de la
consola **rotan** (es → en → pt → es) y `--idioma pt` fija el idioma. La página
web recibe el índice y cambia `lang`, título, pista, pie y botón de instalar.
`test_i18n` comprueba que las 293 claves tienen texto en los tres idiomas y que
las traducciones llevan acentos y `
` reales.

**Alternativas descartadas.** Un archivo de traducciones por idioma (más E/S y
más piezas que sincronizar para 293 claves); un mapa en tiempo de ejecución
(la tabla actual es una búsqueda lineal sin asignar memoria, más barata y
determinista); traducir solo la interfaz gráfica y dejar la consola en dos
idiomas (la consola comparte la misma tabla: sale gratis).

**Coste.** Una columna más en la tabla, un `case` en cada sitio que elegía
idioma y tres píldoras en la fila de configuración (las filas de ajustes pasan
de 56 a 50 px para que quepan las diez).

**Estado.** Aceptada.

---

## ADR-33 · Logros derivados del historial, sin tabla ni archivo nuevo

**Contexto.** Se querían logros («primera victoria», «diez victorias»…) y había
dos caminos: guardarlos en un fichero propio (con su formato y su migración) o
derivarlos del historial que ya existe.

**Decisión.** Derivarlos. `stats::evaluate_achievements(history, today)` es una
función pura que recorre `history.entries()` y devuelve, para cada uno de los
trece logros, `{unlocked, progress, target}`; el progreso se recorta a la cuota.
No hay fichero nuevo, ni formato que versionar, ni manera de que un logro se
desincronice del historial: si se borra el historial, los logros vuelven a
cero solos. La racha usa `History::daily_streak(today)` (que ya existía para el
reto diario) y las reglas de «todos los niveles» y «50 partidas» cuentan sobre
las entradas. El frontend copia el resultado a `UiState` en `refresh_stats()` y
la página 3 de `ESTADISTICAS` lo pinta; las pruebas de `test_stats` cubren cada
regla, el recorte del progreso y el caso «hoy se perdió el reto».

**Alternativas descartadas.** Un `logros.txt` con marcas (habría que
sincronizarlo con el historial y con `--exportar`/`BORRAR`); calcular los
logros en la vista (rompería la separación: la vista no sabe de reglas y no se
podría probar sin SDL).

**Coste.** Un módulo pequeño en `libs/stats` (~120 líneas), tres arrays en
`UiState`, una página más en `ESTADISTICAS` y 30 comprobaciones nuevas.

**Estado.** Aceptada.

---

## ADR-34 · Texto grande: escala en la fuente, no en la maquetación

**Contexto.** La interfaz está maquetada con coordenadas fijas en una escena
lógica de 560×780, así que «escala de interfaz» no podía ser un multiplicador
global de la maquetación sin rehacer todas las medidas. Lo que sí se podía
escalar era lo que se dibuja: la fuente vectorial.

**Decisión.** Un ajuste **TEXTO: NORMAL / GRANDE** que multiplica por 1,2 el
`px` de todos los textos en un único punto (`font::set_scale`, aplicado en
`Canvas::text`, `Canvas::text_gradient` y `font::text_width`). Dos reglas lo
hacen viable sin tocar la maquetación: (1) los textos de titular (`px ≥ 16`) no
se escalan, porque ya ocupan casi todo el ancho — el titular del menú cede de 46
a 41 px para dejar sitio al subtítulo, que sí crece; (2) cuando un texto no cabe
en su hueco, se encoge lo justo (`fit_px`, con el hueco nunca menor que el ancho
que ya tenía a escala 1.0, así que con el ajuste apagado nada cambia) o se parte
en varias líneas (`wrap_text`, con interlineado mínimo de 1,4 veces el alto
real). Los botones ya tenían auto-ajuste y lo heredan. En la fila de
reto/puzle/racha de `ESTADISTICAS` y en la pista de «últimas partidas» el hueco
es tan justo que con texto grande se omiten los textos secundarios (el estado
del puzle se ve en el menú y en su pantalla).

**Alternativas descartadas.** Escalar la escena lógica (obligaría a reescribir
`ui.hpp` y todas las medidas de `view.cpp`, y el resultado sería un zoom con
recortes); un «modo texto» con otra fuente (rompería la identidad vectorial y
duplicaría la maquetación); dejar que el texto se recortara (exactamente lo que
había que evitar).

**Coste.** Un ajuste más (fila 10 de configuración, `texto=0|1` en
`configuracion.txt`, `--texto grande`), dos utilidades de maquetación en
`view.cpp` y retoques en las pantallas con texto denso. Arregla de paso un
defecto que ya existía: en inglés y portugués las líneas de `CÓMO JUGAR` se
salían de la tarjeta; ahora se parten.

**Estado.** Aceptada.

---

## Diagramas

### Módulos y dependencias

```mermaid
graph TD
    domain[domain · reglas N×N·K] --> ai[ai · IA minimax]
    rng[rng · PRNG propio] --> ai
    ai --> game[game · sesión y turnos]
    domain --> game
    domain --> record[record · binario v2 + SVG]
    ai --> record
    game --> record
    domain --> stats[stats · historial]
    ai --> stats
    net[net · UDP LAN] --> netplay[netplay · ACK y reconexión]
    netplay --> app[app · controlador único]
    game --> app
    stats --> app
    sound[sound · sintetizador] --> app
    view[view + gfx + font · dibujo] --> app
    app --> sdl[apps/sdl · ventana SDL2]
    app --> web[apps/web · WebAssembly]
```

### Protocolo de red (netplay v2)

```mermaid
sequenceDiagram
    participant A as Instancia A (X)
    participant B as Instancia B (O)
    A->>B: HELLO (id, sesión)
    B->>A: HELLO_ACK (id, peer)
    A->>B: HELLO_ACK (id, peer)
    Note over A,B: ambos listos: rol = id mayor → X
    A->>B: MOVE celda=4 seq=1
    B-->>A: ACK seq=1
    B->>A: MOVE celda=0 seq=1
    Note over A,B: si el ACK se pierde, B reenvía a los 400 ms (máx. 5)
    A-->>B: ACK seq=1
    Note over A,B: si el rival reinicia, cambia su `session`: se avisa y ambos renegocian
    B->>A: BYE (al salir al menú)
    Note over A: vuelve al menú con el tablero limpio
```

### Máquina de pantallas de la interfaz

```mermaid
stateDiagram-v2
    [*] --> Menu
    Menu --> Playing: 1 jugador, 2 jugadores, online, reto diario, IA vs IA, puzle
    Menu --> Playing: CONTINUAR con una partida a medias guardada, tecla C
    Menu --> Configuracion: boton CONFIGURACION
    Menu --> Estadisticas: boton ESTADISTICAS
    Menu --> Ayuda: boton ? o tecla H
    Menu --> Menu: D reto, P puzle, O puzle libre, Y puzle de ayer, A IA vs IA
    Menu --> Menu: reposo 12 s, modo demostracion IA vs IA
    Configuracion --> Menu: VOLVER o ESC; POR DEFECTO restaura los ajustes
    Estadisticas --> Menu: VOLVER o ESC; BORRAR pide un segundo clic
    Ayuda --> Menu: VOLVER o ESC
    Estadisticas --> Repeticion: clic en una partida con jugadas
    Repeticion --> Estadisticas: ESC o SALIR
    Resultado --> Repeticion: tecla V
    Repeticion --> Resultado: ESC o SALIR
    Playing --> Playing: P pausa, H pista del puzle, Z deshacer, N nueva ronda
    Playing --> Resultado: fin de ronda
    Resultado --> Playing: REVANCHA
    Resultado --> Resultado: C tarjeta para compartir, solo reto diario y puzle
    Resultado --> Menu: MENU
    Playing --> Menu: ESC, en online envia BYE; la partida queda a medias
    Playing --> Playing: rival perdido, busca de nuevo con la misma sesion
    Playing --> Resultado: reconexion, partida nueva
```

### Supersampling y ventana (cadena de presentación)

```mermaid
graph LR
    A[app.render 560×780] --> B{calidad ALTA}
    B -- sí --> C[Canvas::scale=2 → textura 1120×1560]
    B -- no --> D[textura 560×780]
    C --> E[reducción lineal a 560×780]
    D --> F[scene_tex 560×780]
    E --> F
    F --> G[SDL_RenderCopy a la ventana]
    G --> H[letterbox centrado + bandas negras]
```