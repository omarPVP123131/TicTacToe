# Changelog

Formato basado en [Keep a Changelog](https://keepachangelog.com/es/1.1.0/) y
[SemVer](https://semver.org/lang/es/). El proyecto se empaqueta como
`tresenraya` (CPack) con versión **2.7.0**.

La idea de este proyecto salió de una versión de consola del mismo juego escrita
por Leonardo (`github.com/Leonardo-dev02`). Todo el código de este repositorio es
nuevo y propio: 9 librerías, 3 frontends, renderer vectorial propio, pruebas, CI
y documentación.

---

## [2.7.0] — 2026-12-30 — Tercer idioma (portugués), logros y texto grande

### Añadido

- **Portugués, tercer idioma.** La tabla de `i18n` pasa de tres a cuatro
  columnas (`Entry{clave, español, inglés, portugués}`, 293 claves) y
  `Language::Portuguese` se suma a `Spanish` e `English` (`kLanguageCount = 3`).
  Se cambia con el botón `ES/EN/PT` de la esquina, con la fila **IDIOMA** de la
  configuración (ahora tres píldoras) o con la tecla `L`, que **rota**
  español → inglés → portugués; la opción `5` de la consola rota igual y
  `--idioma pt` lo fija desde la línea de comandos. El ajuste se guarda como
  `language=0|1|2`, la página web cambia `lang`, título, pista, pie y botón de
  instalar, y `test_i18n` falla si alguna clave se queda sin traducir en alguno
  de los tres idiomas (y comprueba que los acentos y los saltos de línea son de
  verdad).
- **Logros.** `stats::evaluate_achievements(history, today)` —función pura, sin
  ficheros nuevos— decide qué trece metas están desbloqueadas a partir del
  historial: primera victoria, diez victorias, ganar en Normal, ganar en
  Invencible, empatar con la Invencible, resolver un reto diario, rachas de 3 y
  de 7 días, resolver 1 y 5 puzles, jugar en 5×5, probar los tres niveles y
  acumular 50 partidas. Cada una devuelve `{unlocked, progress, target}` con el
  progreso recortado a la cuota, y la **página 3 de `ESTADISTICAS`** las pinta
  con su marca, su descripción y el `3/10`. El paginador de la cabecera pasa a
  ser circular con tres páginas (flechas, o `<` `>` + `Enter`).
- **Texto grande (accesibilidad).** Nuevo ajuste **TEXTO: NORMAL / GRANDE** en
  la configuración (`texto=0|1` en `configuracion.txt`, `--texto grande` en la
  línea de comandos) que multiplica por 1,2 el tamaño de la fuente vectorial en
  botones, etiquetas y párrafos. Los titulares (`px ≥ 16`) no se escalan —ya
  ocupan casi todo el ancho— y los textos que no caben en su hueco se encogen lo
  justo o se parten en varias líneas, así que nada se recorta.

### Cambiado

- Las filas de la configuración pasan de 56 a 50 px de alto para que quepan las
  diez (la nueva es **TEXTO**), y la escena de estadísticas tiene tres páginas.
- `CÓMO JUGAR` y la tarjeta de **COMPARTIR** parten sus líneas cuando no caben a
  lo ancho: con texto grande, y también en inglés y portugués, que antes se
  salían de la tarjeta.
- `ESTADÍSTICAS` con texto grande: el subtítulo se encoge entre las flechas de
  página, la fila de reto/puzle/racha se queda con dos textos (el estado del
  puzle se ve en el menú y en su pantalla), las filas de la página 2 respiran
  más y la descripción de los logros se coloca detrás de la columna de nombres.
- El botón de idioma de la esquina y la fila **IDIOMA** muestran tres opciones;
  `docs/GUIAS.md`, `docs/ARQUITECTURA.md` y los README hablan de tres idiomas.

### Corregido

- En inglés y portugués las líneas de `CÓMO JUGAR` se salían de la tarjeta
  (varias pasaban de 444 px): ahora se parten y el interlineado se ajusta para
  que quepan.
- El titular del menú pisaba la línea «ELIGE UN MODO DE JUEGO»: con 46 px en
  `y=106` su sombra y su halo se metían en el subtítulo (`y=154`). Ahora el
  logotipo sube a `y=24`, el titular mide 42 px (38 con texto grande) en `y=96`
  y el subtítulo queda en `y=152`: 10 px de aire entre los dos y 8 hasta la
  primera tarjeta.

### Pruebas

- `test_i18n`: 187 comprobaciones (antes 120): portugués en las claves
  muestreadas, textos concretos con acentos, códigos `"pt"`/`"PT"`, `kLanguageCount`
  y saltos de línea reales en las traducciones.
- `test_stats`: 158 comprobaciones (antes 75): los trece logros, el recorte del
  progreso, la racha diaria (con y sin partida de hoy) y el caso «hoy se perdió
  el reto».
- `test_flujo`: 214 comprobaciones (antes 180): ciclo de idioma con portugués,
  fila de texto grande (escala, titulares intactos, persistencia y «por
  defecto»), paginador de tres páginas y logros rellenados por `refresh_stats`.
- En total **22 139 comprobaciones** en 12 suites (17 753 del fuzz).
- `tools/web_smoke.py`: 14 comprobaciones (antes 12), con el paso por portugués
  y la vuelta al español; las 7 referencias de `screenshots/web/` se han
  regenerado (ayuda, estadísticas y repetición salen ahora en español).
- `tools/capturas.py` y `tools/comparar_capturas.py`: 23 capturas y **21 pares**
  (se suman `stats3`, `settings_pt` y `texto_grande`).

---

## [2.6.0] — 2026-12-30 — Partida a medias, puzle libre y de ayer, más estadísticas y exportar

### Añadido

- **Partida a medias: guardar y reanudar.** La partida en curso se vuelca a
  `partida.txt` después de cada jugada (la del jugador y la de la máquina) y
  el menú ofrece un botón **CONTINUAR** (tecla `C`) para retomarla: mismo
  tablero, mismas jugadas, mismo marcador, modo, nivel, semilla del puzle y
  fecha del reto. Al leer, las jugadas se validan de verdad (se reproducen en
  un tablero nuevo: tienen que ser legales y dejar la partida sin terminar); un
  archivo corrupto se ignora sin romper el arranque. La partida a medias se
  borra al terminar, al empezar otra o al pedir revancha, y no se guarda en
  online, en modo espectador ni en las capturas. En la web vive en
  `localStorage['ttt_save']`, así que recargar la página no pierde la partida.
- **Puzle libre** (tecla `O` en el menú): el mismo generador con una semilla al
  azar; no cuenta para el puzle de hoy ni para la racha.
- **Puzle de ayer** (tecla `Y`): el puzle del día anterior (semilla de la fecha
  anterior); se juega igual que el diario y tampoco cuenta para el de hoy.
- **Pista del puzle**: botón `PISTA` en la barra superior o tecla `H` (en el
  puzle) dibuja un aro pulsante en la casilla de la solución; caduca al mover.
- **Segunda página de `ESTADISTICAS`** (flechas de la cabecera, o `Enter` sobre
  ellas): *resumen por modo* (contra la IA, reto diario y puzle: ganadas,
  perdidas, empates y barra de victorias) y *calendario de los últimos 28 días*
  (cuatro semanas de casillas: ganado, jugado o sin jugar).
- **Exportar el historial a CSV**: `--exportar <archivo.csv>` (o `--export`)
  escribe una fila por partida con fecha, resultado, nivel, ganador, modo y
  jugadas, sin abrir ventana.
- **Exportar el tablero a SVG**: tecla `E` en la pantalla de resultado escribe
  `tablero-AAAA-MM-DD.svg` junto al historial (vectorial, 480×560, con título y
  pie); lo genera `record::board_to_svg`, sin dependencias y determinista.
- **«POR DEFECTO» en `CONFIGURACION`**: restaura los ajustes de fábrica (tema,
  tablero, K, idioma…).
- **«BORRAR» en `ESTADISTICAS`**: vacía el historial con confirmación en dos
  clics (el botón pasa a `¿SEGURO?`; `ESC` lo desarma).
- **Compartir con el menú del sistema** en la web: `navigator.share` manda el
  texto del reto/puzle al menú del navegador o del móvil; si el usuario cierra
  ese menú o el navegador no lo soporta, se vuelve al portapapeles de siempre.

### Cambiado

- El subtítulo del menú sube 10 px y ya no lo tapa la primera tarjeta; la ayuda
  gana una cuarta línea por tarjeta con los atajos nuevos (`C` seguir, `O`
  libre, `Y` ayer, `H` pista) y el pie de `ESTADÍSTICAS` explica cómo cambiar
  de página.
- `--captura` estrena los estados `continuar` y `stats2`; `tools/capturas.py`
  genera **20** capturas y el job gráfico de CI prueba 20 estados.
- **CI**: el job gráfico ya no solo sube las capturas: las **compara** con las
  de `screenshots/` (`tools/comparar_capturas.py`, diferencia media ≤ 1 y
  ≤ 0,2 % de píxeles a más de 32 niveles), así una pantalla en blanco o
  descuadrada pone el run rojo. Además se cachean `ccache` (jobs de compilación)
  y `emsdk` (job web).
- `stats::prev_day` y `stats::next_day` pasan a ser API pública de `stats` (los
  usa el puzle de ayer y el calendario).

### Pruebas

- `test_flujo` llega a **180 comprobaciones**: partida a medias con reinicio
  real (otra instancia lee el archivo), archivo corrupto, puzle de ayer, página
  2 de estadísticas y exportación SVG.
- `test_serializer`: 13 comprobaciones nuevas del SVG (XML escapado, número de
  casillas y fichas, determinismo, 5×5).
- `test_stats`: CSV y borrado de historial (75 comprobaciones).
- En total **21 950 comprobaciones** en 12 suites (17 753 del fuzz).

---

## [2.5.0] — 2026-12-30 — Puzle diario, resultado compartible, modo demostración y más

### Añadido

- **Puzle diario**: un reto de ingenio, distinto del «reto diario»: una posición
  3×3 con victoria forzada en 1 o 2 jugadas, la misma para todo el mundo
  (semilla derivada de la fecha). Lo genera `ai::daily_puzzle`
  (`libs/ai/src/puzzle.cpp`): se juegan 4-6 jugadas al azar con el RNG propio y
  se busca, con búsqueda exhaustiva en un tablero diminuto, una posición en la
  que la X —que mueve— gana en dos jugadas (o en una, si no aparece ninguna de
  dos); `ai::has_forced_win` comprueba la victoria forzada. Se juega desde la
  sexta tarjeta del menú o con la tecla `P`, contra la IA Normal; la revancha
  repite la misma posición y el resultado descuenta las jugadas que ya trae el
  puzle. El historial marca estas partidas con `p` y `stats::History` dice si
  el puzle de hoy está resuelto, pendiente o fallado (se ve en el menú y en
  `ESTADÍSTICAS`).
- **Compartir resultado** (reto y puzle diario): botón `COMPARTIR` en el
  resultado o tecla `C`. Abre un panel con el texto listo para pegar —juego,
  tipo, fecha, resultado, jugadas, nivel y la secuencia de fichas— y lo copia
  al portapapeles (`SDL_SetClipboardText` en escritorio, `navigator.clipboard`
  en la web); si el navegador no deja, el texto se queda a la vista para
  copiarlo a mano.
- **Tema `CONTRASTE`**: negro y blanco con el par azul/ámbar, que se distingue
  incluso con daltonismo, y sin medios tonos; para baja visión o mucha luz.
  Está en la fila de tema del menú (cuatro píldoras) y en `CONFIGURACIÓN`.
- **Espejo accesible en la web**: un `aria-live` (`role=status`) recibe el
  estado de la partida (menú, turno, última jugada, pausa, resultado, modo
  demostración) para lectores de pantalla, en el idioma activo.
- **Botón «Instalar aplicación»** en la web: aparece cuando el navegador ofrece
  `beforeinstallprompt`, lanza el diálogo de instalación y se esconde al
  instalar.
- **Modo demostración**: si el menú pasa 12 s sin que nadie toque nada, la IA
  juega contra sí misma a pantalla completa (3×3, Normal, una partida nueva
  cada vez que acaba). Cualquier tecla, clic o toque lo cierra y se descarta
  (no se cuela al menú que hay debajo). En las pruebas E2E está desactivado.
- **Mini-gráfico de actividad** en `ESTADÍSTICAS`: siete barras vectoriales,
  una por día de la última semana (victorias en acento abajo, resto de
  partidas arriba, número del día debajo y un aro en el día de hoy). Lo
  alimenta `stats::History::last_days`.
- **Icono y entrada de menú en Linux**: `apps/sdl/tresenraya.desktop` y
  `apps/sdl/tresenraya.png` (lo genera `tools/make_icons.py`), que
  `cmake --install` copia a `share/applications` y
  `share/icons/hicolor/256x256/apps`. El paquete portable trae además
  `instalar.sh` (instalación de usuario sin root, con el `Exec` reescrito a la
  ruta absoluta) y `LEEME.txt`.
- **`tools/medir_web.py`**: peso de lo que se descarga para arrancar y
  milisegundos hasta el primer fotograma (`window.TTT_first_frame_ms`), con la
  caché vacía en cada pasada.

### Cambiado

- **La web pesa menos**: todo el proyecto web se compila con `-Oz` (también las
  librerías, no solo el ejecutable) y se enlaza con `-sENVIRONMENT=web` (fuera
  el código de worker y node). El wasm baja de 954 KB a 893 KB y lo que se
  descarga hasta el primer fotograma, de ~1,10 MB a ~1,01 MB.
- La fuente vectorial gana el punto medio `·`, que se usaba en varios textos y
  se dibujaba como un hueco.
- `--captura` estrena los estados `puzzle`, `share` y `attract`;
  `tools/capturas.py` genera 17 capturas y el job gráfico de CI prueba 13.

### Corregido

- `civil_from_days` (el cálculo de día anterior/siguiente del historial) se
  equivocaba en enero y febrero: la racha de retos diarios se rompía al cruzar
  el cambio de año. Arreglado, con prueba que cruza de diciembre a enero.

### Pruebas

- Suite nueva `fuzz` (`tests/test_fuzz.cpp`, ~17.700 comprobaciones
  deterministas y sin ventana: corre también bajo ASan/UBSan): los
  decodificadores que reciben bytes de fuera (`record::deserialize` y
  `net::decode`) con basura aleatoria, bloques con la suma de comprobación
  recalculada a propósito, prefijos truncados, bytes añadidos al final y bits
  cambiados de uno en uno. Lo que se acepta cumple las invariantes del formato
  y se vuelve a serializar exactamente igual.
- `test_stats`: ventana de 7 días, cruces de mes y de año, puzles que cuentan y
  racha diaria en enero.
- `test_ai`: generador de puzles (60 semillas, solución, determinismo).
- `test_flujo`: puzle completo + compartir + estadísticas, y modo demostración
  (arranque por inactividad, la IA mueve sola, la tecla cierra la demo sin
  abrir el reto diario). **12 suites** en total.

---

## [2.4.0] — 2026-12-31 — PWA, repetición de partidas, reto diario y más

### Añadido

- **La web es una PWA instalable y se juega sin conexión**: `manifest.webmanifest`
  (nombre, `standalone`, iconos 192/512 + maskable), `sw.js` (service worker:
  red primero para `index.html`/`index.js`/`index.wasm` y caché para el
  manifiesto y los iconos) e iconos generados desde el logotipo del juego con
  `tools/make_icons.py` (Pillow, determinista). El registro del service worker
  vive en `shell.html` y solo se hace en https/localhost. En el móvil aparece
  «Añadir a pantalla de inicio» y la demo arranca sin red.
- `tools/web_smoke.py` comprueba también la PWA: manifest enlazado con
  `standalone` y ≥2 iconos, y service worker registrado y activo.
- **Repetición de partidas**: el historial guarda ahora las jugadas, el tamaño
  del tablero y la marca de reto diario en el mismo fichero de texto (formato
  extendido y compatible hacia atrás: `2026-12-30 X I X d m=3x3:X0,O4,X8`).
  Pantalla nueva `REPETICIÓN` (se abre con `V` en el resultado o con un clic en
  una partida de `ESTADÍSTICAS`): tablero reconstruido jugada a jugada,
  progreso «JUGADA 3 DE 9», botones ◀ ▶ / reproducir-pausa / salir, avance
  automático cada 650 ms y atajos de flechas + `ESPACIO`.

- **Reto diario**: un único reto por día, idéntico para todo el mundo: tablero
  3×3 y IA Normal con semilla derivada de la fecha (`daily_seed_for`, FNV-1a de
  `YYYY-MM-DD`; `ai::Engine::set_seed`). Se juega desde la tarjeta `RETO DIARIO`
  del menú o con la tecla `D`. `stats::History` calcula la racha de días seguidos
  ganados (`daily_streak`) y si hoy ya se ha jugado (`daily_played`); la racha y
  el estado de hoy se ven en `ESTADISTICAS` y en la propia tarjeta del menú.
- **IA vs IA (modo espectador)**: las dos fichas las mueve la máquina, con la
  misma pausa de «pensando» que contra la IA. Se entra desde el menú (tarjeta
  `IA VS IA` o tecla `A`) o con `--espectador` en la versión de escritorio
  (`--espectador --rondas N` encadena N partidas y sale: lo usa el CI). No se
  registra en el historial.

- **Pantalla `CÓMO JUGAR`**: reglas, modos, atajos y notas de la versión web,
  en cuatro tarjetas. Se abre con el botón `?` del menú o con `H` (o `F1`).
- **Pausa**: tecla `P`, botón de pausa en la barra superior o `ESC` (que
  reanuda en vez de salir). Mientras está en pausa no se puede jugar y la
  máquina no mueve; la partida queda tapada por un velo con el aviso.
- **Movimiento reducido** (`prefers-reduced-motion`): la web lo detecta del
  sistema y apaga las animaciones decorativas (barridos de luz, confeti,
  rebotes, aparición escalonada, vaivén del título y halos en movimiento).
  Los cambios de estado siguen siendo instantáneos.
- **Vibración en móvil**: `navigator.vibrate` al colocar una ficha y al ganar
  (solo en dispositivos táctiles, con el sonido activado y si el navegador
  lo soporta; en escritorio no hace nada).
- **Más atajos**: `D` reto diario, `A` IA vs IA, `H`/`F1` ayuda, `P` pausa,
  `R` revancha, `V` repetición, `T` tema, `N` nueva, `Z` deshacer, `L` idioma.
- **E2E visual en CI**: `tools/web_smoke.py` abre la página con `?e2e=1` (el
  juego congela su reloj de animación con `ui.anim_frozen`), guarda 7 capturas
  en estados fijos y las compara contra `screenshots/web/` con umbral de
  tolerancia; `--update-screenshots` regenera las referencias tras un cambio
  intencionado. `tools/capturas.py` regenera las capturas de escritorio
  (`screenshots/*.png`) con `--captura`, que ahora tiene estados `replay`,
  `help`, `paused` y `spectator`. La captura es solo el canvas (recortada de
  una captura de ventana sin scroll), `?e2e=1` fija la calidad normal para que
  el vigilante no cambie el supersampling a mitad de la prueba y Playwright va
  fijado (`playwright==1.63.0`): las referencias salen idénticas en local y en
  el runner.

### Corregido

- Un empate se guardaba con el ganador en blanco y la línea **no se podía
  volver a leer**: la carga fallaba entera y el historial se perdía al
  arrancar. Ahora el empate se escribe como `-` y las líneas antiguas se
  aceptan como empate.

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
- **Capturas nuevas**: `screenshots/menu_en.png` y `screenshots/settings_en.png`
  (las 10 anteriores se regeneran con la interfaz nueva).
- **Pruebas**: `test_i18n` (idioma por defecto, cambio en caliente, códigos y
  claves completas en los dos idiomas) y 19 comprobaciones nuevas en
  `test_flujo` (botón ES/EN, fila IDIOMA, tecla `L`, geometría de la fila,
  persistencia y compatibilidad de claves antiguas).
- **`tools/web_smoke.py`**: prueba de humo del build web en Chromium headless
  (Playwright): canvas 560×780, una partida completa, historial en
  `localStorage`, cambio de idioma con `L` y consola sin errores. La misma que
  corre CI antes de publicar en Pages.

### Cambiado

- **El README principal está en español** (`README.md`) y la versión en inglés
  es `README.en.md` (antes era al revés: `README.md` en inglés y
  `README.es.md` en español).
- La carpeta de capturas se llama **`screenshots/`** (antes `capturas/`) y
  `tools/web_smoke.py` usa `--screenshots`.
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

- **La web iba a ~1 fps**: el frontend web creaba el renderer con
  `SDL_RENDERER_SOFTWARE`, que en Emscripten rasteriza cada frame en CPU con
  WebAssembly (varias capas translúcidas a pantalla completa y, con «calidad
  ALTA», 1120×1560 píxeles que luego se reducen). Ahora pide
  `SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC` —en Emscripten es el
  backend `opengles2` de SDL2, o sea WebGL— y solo si el navegador no da WebGL
  cae al renderer `software`. El bucle usa `requestAnimationFrame`
  (`emscripten_set_main_loop(…, 0, 0)`) y, si no hay GPU o pintar un frame
  los frames tardan más de ~45 ms de media durante 45 frames, se activa
  `ui.low_perf` (sin supersampling 2×; en Chromium headless se pasa de ~10 fps
  a ~30 fps). La consola del navegador
  enseña qué renderer está en uso. Ver **ADR-16**.
- **El configure fallaba sin SDL2** (`install(TARGETS … tresenraya_sdl …)` con
  el target inexistente): en el job de consola de CI, g++ y clang++ morían al
  configurar. Ahora el ejecutable SDL se instala solo si el target existe.
- **Windows no encontraba SDL2**: `SDL2_DIR` apuntaba a `<prefijo>\cmake` y la
  config de CMake queda en `<prefijo>\lib\cmake\SDL2` (`ci.yml` y
  `binarios.yml`).
- **El build web solo pasaba con la caché de Emscripten caliente**:
  `find_package(SDL2 REQUIRED)` necesita el `sdl2-config.cmake` que el port
  genera dentro del sysroot la primera vez que se compila con él; en un runner
  recién instalado (caché vacía) no existe y el configure abortaba. Ahora
  `apps/web/CMakeLists.txt` declara él mismo `SDL2::SDL2` y `SDL2::SDL2main`
  (interface con `-sUSE_SDL=2`) y Emscripten queda **fijado en 7.0.5**.
- **MSVC**: `tests/test_net.cpp` llamaba a `::usleep` sin guardar (no existe en
  Windows) y `libs/net` no enlazaba `ws2_32`
  (`LNK2019: __imp_bind / __imp_htons / __imp_closesocket…`).
- `binarios.yml`: la prueba del binario empaquetado buscaba `"Saliendo"`, texto
  que la consola no imprime al salir (la opción 4 termina con código 0); ahora
  comprueba que arranca y pinta `"TRES EN RAYA"`.
- `tests/test_stats.cpp` reventaba en Windows: escribía en `/tmp/...` (que allí
  es `D:\tmp`, carpeta inexistente) y luego indexaba `entries()[0]` sobre un
  vector vacío → `SEGFAULT`. Ahora usa rutas relativas y solo comprueba el
  contenido si la carga devolvió la entrada.
- **Windows se compilaba sin SDL2 sin que nadie se enterase**: con el
  generador de Visual Studio, SDL2 instala su `SDL2Config.cmake` en
  `<prefijo>\cmake` (no en `lib/cmake/SDL2`). El job encontraba «todo bien»
  pero no había frontend gráfico y ctest pasaba con 10 de las 11 suites. Ahora
  `SDL2_DIR` se localiza buscando el fichero y un paso exige que exista
  `tresenraya_sdl.exe`.
- **El binario de Linux no era portable**: se compilaba en el runner de
  GitHub (Ubuntu 26.04, glibc 2.43) y no arrancaba en Ubuntu 22.04/24.04 ni
  Debian 12 (`GLIBC_2.43 not found`). Ahora se compila dentro de un
  contenedor `ubuntu:22.04` (glibc 2.35) con `scripts/build-linux-portable.sh`,
  que instala las cabeceras de X11/audio, compila SDL2 estático, pasa las
  pruebas, empaqueta, prueba el binario y enseña `ldd` para comprobar que solo
  enlaza glibc y las X11/audio del sistema.
- El zip de Windows salía **sin la carpeta `doc/`**: `Rename-Item` es relativo
  al padre del elemento, así que creaba `share\doc` y el `Remove-Item` de
  después se lo llevaba. Ahora se mueve con ruta y se comprueba que el paquete
  lleva los .exe y los documentos antes de comprimir.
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
- **Sin ejecuciones duplicadas**: `ci.yml` corre en push a `main` y en PR;
  `binarios.yml` solo en etiquetas `v*` y a mano (el binario ya se compila y se
  prueba en `ci.yml`: repetirlo en cada push era el mismo trabajo dos veces);
  `web.yml` en push a `main`, PR y a mano (ya no en etiquetas, que además
  coincidían con el push a `main`). Los tres llevan `concurrency`, así que un
  push nuevo cancela el run anterior de la misma rama en vez de encolarlo.

---

## [2.2.0] — 2026-12-30

Rama `rewrite/modular-v2` · **8 commits** · 85 archivos tocados: 83 añadidos,
1 modificado, 1 eliminado (**+11 244 / −201**).

> Esta versión no es un feature: es una **reescritura modular** completa. Un
> proyecto CMake con **8 librerías**, **3 frontends** (consola, SDL2 y
> WebAssembly), pruebas, CI y documentación, escrito desde cero.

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
- **10 capturas** en `screenshots/` (menú, partida, resultado, estadísticas,
  configuración, online, 5×5, tema claro, tema retro, ventana 16:9).

#### Empaquetado y utilidades

- `scripts/run.sh [sdl|console|test|web]`.
- `install()` y **CPack** (`tresenraya` 2.2.0, ZIP + TGZ).
- `tools/cobertura.py` (cobertura con gcov sin depender de lcov).
- Paquetes de binarios listos para jugar (`paquete/` local o artefactos de
  `binarios.yml`): ejecutables + `README.md`, `LICENSE`, `CHANGELOG.md` y
  `doc/`.

#### Licencia

- `LICENSE`: **MIT** de **Omar Palomares Velasco** (`github.com/omarPVP123131`)
  con una línea de inspiración: la idea salió de una versión de consola de
  Leonardo (`github.com/Leonardo-dev02`). Todo el código es nuevo y propio.
- `README.md` (en español) y `README.en.md` (en inglés): el proyecto se publica
  con la presentación en inglés y la documentación técnica en español.

### Cambiado

- El punto de partida (un único `main.cpp` de 191 líneas, 3×3 fijo, solo
  consola) → arquitectura modular con N×N·K y 3 frontends.
- El README de partida (18 líneas, sin build ni pruebas) → documentación
  completa.
- Las reglas pasan de 3×3 fijo a **N×N con K en línea** configurable.
- El juego se juega ahora con ratón/teclado en SDL2 y en el navegador; la
  versión de consola mantiene el espíritu de la partida por turnos.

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

## Contexto — el punto de partida

- Un único `main.cpp` de **191 líneas** en consola: tablero 3×3, fichas X/O,
  ganador o empate; tres opciones (contra la computadora, dos jugadores en
  local, salir).
- Sin build system, sin pruebas, sin CI, sin licencia y sin dependencias.

Este proyecto lo sustituye por completo: 9 librerías, 3 frontends, renderer
vectorial propio, 12 suites, CI y documentación, todo escrito desde cero.

---

[2.5.0]: https://github.com/omarPVP123131/TicTacToe/releases/tag/v2.5.0
[2.4.0]: https://github.com/omarPVP123131/TicTacToe/releases/tag/v2.4.0
[2.3.0]: https://github.com/omarPVP123131/TicTacToe/releases/tag/v2.3.0
[2.2.0]: https://github.com/omarPVP123131/TicTacToe/releases/tag/v2.2.0