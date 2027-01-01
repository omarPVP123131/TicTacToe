# Guías del proyecto

## 1. Cómo compilarlo

### Consola (sin dependencias)

```bash
g++ -std=c++17 -O2 -Ilibs/domain/include -Ilibs/rng/include \
    -Ilibs/ai/include -Ilibs/game/include -Ilibs/record/include \
    apps/console/src/main.cpp \
    libs/domain/src/board.cpp libs/rng/src/random.cpp \
    libs/ai/src/engine.cpp libs/game/src/session.cpp libs/record/src/serializer.cpp \
    -o tresenraya
./tresenraya
```

### Con CMake (todas las librerías + apps + pruebas)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

### Windows (MSVC)

```powershell
# SDL2 estático desde fuente (o vcpkg install sdl2)
cmake -S SDL2 -B SDL2/build -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF
cmake --build SDL2/build --config Release
cmake --install SDL2/build --config Release --prefix "$env:TEMP/sdl2"

cmake -S . -B build -DSDL2_DIR="$env:TEMP/sdl2/cmake"   # en Windows SDL2 instala aquí su SDL2Config.cmake
cmake --build build --config Release
ctest --test-dir build -C Release
```

En Windows el job de CI hace exactamente esto. `libs/net` compila con Winsock2
(`#ifdef _WIN32`) y `test_netplay` salta la prueba con `fork()` (no existe en
Windows): el escenario determinista del mismo proceso cubre la misma lógica.

### Versión gráfica (SDL2)

```bash
sudo apt-get install -y libsdl2-dev   # Debian/Ubuntu/Codespaces
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/apps/sdl/tresenraya_sdl
```

> Si compilabas SDL2 desde fuente y no usas el paquete del sistema:
> `SDL2_STATIC_DIR=/ruta/al/build cmake -S . -B build`.

### Binarios ya compilados (CI)

`binarios.yml` deja paquetes listos para jugar **al etiquetar una versión**
(`git tag v2.7.0 && git push origin v2.7.0`) o lanzándolo a mano desde la
pestaña Actions (*Run workflow*). No corre en cada push: el binario ya se
compila y se prueba en `ci.yml`, y repetirlo era el mismo trabajo dos veces.

| Plataforma | Archivo | Uso |
|---|---|---|
| Linux x86_64 | `tresenraya-2.7.0-linux-x86_64.tar.gz` | `tar xzf … && ./instalar.sh` (o `./tresenraya_sdl`) |
| Windows x86_64 | `tresenraya-2.7.0-windows-x86_64.zip` | descomprimir y ejecutar `tresenraya_sdl.exe` |

- **Artefactos**: pestaña Actions → última ejecución → *Artifacts* →
  `binarios-linux-x86_64` / `binarios-windows-x86_64` (y `web-jugable`).
- **Release**: al subir una etiqueta `v*` (p. ej. `v2.7.0`) se publica una
  Release con los dos binarios y sus `*.sha256`:
  <https://github.com/omarPVP123131/TicTacToe/releases>.
- Verificar: `sha256sum -c *.sha256` (Linux) / `Get-FileHash … -Algorithm SHA256` (Windows).
- Contenido del paquete: `tresenraya_sdl` y `tresenraya_console`, más `doc/`
  con `README.md`, `PLAN.md`, `CHANGELOG.md`, `CONTRIBUTING.md`, `LICENSE` y
  los cuatro documentos (`ARQUITECTURA`, `GUIAS`, `REPRODUCIBILIDAD`,
  `DECISIONES`). El paquete Linux añade `share/applications/tresenraya.desktop`
  e `share/icons/hicolor/256x256/apps/tresenraya.png` (entrada del menú e
  icono), `instalar.sh` (instalación de usuario sin root: copia el binario a
  `~/.local/bin`, la entrada y el icono a `~/.local/share/...` y reescribe el
  `Exec` con la ruta absoluta) y `LEEME.txt` con los pasos. El script del
  paquete prueba el instalador en un `HOME` de juguete dentro del contenedor.
- SDL2 va **estático** (y en Linux `libstdc++`/`libgcc` también): no hace falta
  instalar nada.
- **Portabilidad del binario Linux**: se compila dentro de un contenedor
  `ubuntu:22.04` (glibc 2.35) con `scripts/build-linux-portable.sh`, que instala
  las cabeceras de X11/audio, compila SDL2 2.30.9 estático desde fuente, pasa
  las pruebas, empaqueta y prueba el binario empaquetado. El runner de GitHub
  es Ubuntu 26.04 (glibc 2.43): compilar ahí da un binario que no arranca en
  Ubuntu 22.04/24.04 ni Debian 12 (`GLIBC_2.43 not found`).

### Captura headless (para CI y pruebas visuales)

```bash
# Los 21 estados de la interfaz (+ tema opcional 0 oscuro, 1 claro, 2 retro,
# 3 alto contraste).
for state in menu continuar playing result stats stats2 stats3 settings online replay help paused spectator puzzle pista share attract; do
  SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
    ./build/apps/sdl/tresenraya_sdl --captura "captura_${state}.bmp" "$state"
done
# Otras opciones: --tema 1|2, --tablero 5 4, --puerto N, --unir IP[:P], --autopiloto,
# --espectador (IA vs IA), --diario (reto diario), --rondas N
# Ventana 16:9 (letterbox) y calidad ALTA (supersampling 2x):
./build/apps/sdl/tresenraya_sdl --captura captura_16x9.bmp menu 0 --ventana 1280 720
./build/apps/sdl/tresenraya_sdl --captura captura_alta.bmp playing 0 --calidad 1
# En inglés y en portugués (--idioma es|en|pt):
./build/apps/sdl/tresenraya_sdl --captura captura_menu_en.bmp menu 0 --idioma en
./build/apps/sdl/tresenraya_sdl --captura captura_settings_en.bmp settings 0 --idioma en
./build/apps/sdl/tresenraya_sdl --captura captura_settings_pt.bmp settings 0 --idioma pt
# Texto grande (accesibilidad):
./build/apps/sdl/tresenraya_sdl --captura captura_texto_grande.bmp menu 0 --texto grande
```

Cada opción tiene su alias en inglés: `--capture`, `--theme`, `--board`,
`--port`, `--join`, `--autopilot`, `--spectator`, `--daily`, `--rounds`,
`--language`, `--text`, `--quality`, `--window`, `--no-config`, `--export` y
`--help`.

`--exportar archivo.csv` escribe el historial en CSV sin abrir ventana (útil
para scripts y para archivar las partidas).

**Comparación con las referencias de escritorio.** El job `grafico` de CI,
después de capturar, ejecuta:

```bash
python3 tools/comparar_capturas.py --capturas . --referencias screenshots
```

Compara los 18 BMP que coinciden con un PNG de `screenshots/` (diferencia
media ≤ 1 sobre 255 y ≤ 0,2 % de píxeles a más de 32 niveles). Si una pantalla
sale en blanco, se descuadra o cambia sin querer, el run se pone rojo y el
script dice qué captura falló. Las referencias se regeneran con
`tools/capturas.py` en el mismo commit que el cambio de interfaz.

Las capturas del README (`screenshots/*.png`) se regeneran todas de una vez
con `python3 tools/capturas.py` (llama a `--captura` con los datos de ejemplo
fijos y pasa de BMP a PNG con Pillow).

### E2E visual de la web

`tools/web_smoke.py` hace dos cosas: la prueba de humo (canvas, PWA, partida,
reto diario, repetición, historial, idioma y consola) y, si se le pasa
`--compare`, una **comparación visual** contra las referencias de
`screenshots/web/`:

```bash
# En CI (web.yml):
pip install playwright==1.63.0 pillow && python3 -m playwright install chromium
python3 tools/web_smoke.py --web-dir build/web --screenshots capturas-e2e \
        --compare screenshots/web

# Tras cambiar la interfaz a propósito: regenerar las referencias
python3 tools/web_smoke.py --web-dir build/web --update-screenshots
```

La página se abre con `?e2e=1`: el frontend web activa `ui.anim_frozen`
(`anim_freeze_ms = 8000`), así que el dibujo no depende del instante y las
capturas salen idénticas en cualquier máquina (la lógica sigue con el reloj
real: la partida se juega normal). Son 7 capturas: menú, partida, resultado,
resultado en inglés, ayuda, estadísticas y repetición. La comparación es en
gris y a media resolución con umbral de tolerancia (ruido de antialiasing); si
una captura se sale del umbral, el script dice cuál y el workflow sube las
capturas nuevas como artefacto.

Tres detalles que hacen que la comparación sea estable (y que rompen el CI si
se tocan sin regenerar las referencias):

- **`?e2e=1` fija la calidad normal** (`ui.low_perf = true`) y deja el
  vigilante de rendimiento desactivado: si el vigilante cambia el
  supersampling 2×↔1× a mitad de la prueba, el suavizado de las letras cambia
  y todas las capturas difieren.
- **Se captura solo el canvas**, recortado de una captura de ventana con la
  página entera dentro del viewport (700×1100, sin scroll). Ni el screenshot
  del elemento ni la página completa: los dos recolocan el viewport y el
  compositor vuelve a componer el canvas WebGL con el buffer ya vacío (sale
  blanco).
- **Playwright va fijado** (`playwright==1.63.0`): la comparación depende del
  rasterizado de Chromium, así que las referencias y el CI usan la misma
  versión.

### Cambiar el idioma

Los textos viven en `libs/i18n/` y se cambian en caliente, sin reiniciar:

| Dónde | Cómo |
|---|---|
| Menú y partida | botón `ES` / `EN` / `PT` de la esquina superior derecha |
| Configuración | fila **IDIOMA** (ESPAÑOL / ENGLISH / PORTUGUÊS) |
| Teclado | tecla `L` en cualquier pantalla (es → en → pt → es) |
| Consola | opción `5` del menú (ESPAÑOL / ENGLISH / PORTUGUÊS) |
| Línea de comandos | `--idioma es`, `--idioma en` o `--idioma pt` |
| Web | el HTML (título, pista, pie y `lang`) sigue al canvas |

El idioma se guarda en `configuracion.txt` como `language=0|1|2` y se recarga al
arrancar. Para añadir un texto: una entrada `Entry{clave, español, inglés,
portugués}` en `libs/i18n/src/i18n.cpp` y `i18n::t("clave")` donde haga falta;
`test_i18n` avisa si falta la traducción en alguno de los tres idiomas.

### Jugar en red (LAN, dos instancias reales)

```bash
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software ./build/apps/sdl/tresenraya_sdl --puerto 37777 &
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software ./build/apps/sdl/tresenraya_sdl \
  --puerto 37778 --unir 127.0.0.1:37777 --autopiloto --rondas 3
```

Las dos terminan solas (3 rondas) y salen con código 0: es la prueba de
netplay de extremo a extremo que corre CI.

### Qué pasa si UDP pierde paquetes

El protocolo v2 manda cada jugada con su número de secuencia y la reenvía cada
400 ms hasta recibir `ACK` (máximo 5 reintentos). Una jugada duplicada no se
aplica dos veces (la celda ya está ocupada), pero sí se confirma. Si el rival
deja de contestar 3 s, la sesión lo da por perdido y **vuelve a buscar rival sin
cerrar el socket**: cuando el otro extremo reinicia, los dos se renegocian y
empiezan una partida nueva con el tablero limpio. Cada instancia lleva una
`session` aleatoria para detectar el reinicio.

- `tests/test_netplay.cpp` lo comprueba con un reloj falso: `debug_drop_acks(1)`
  simula la pérdida del ACK, `debug_mute(true)` congela al rival y
  `debug_restart_session()` simula un reinicio sin despedida.

## 2. Cómo probarlo

- **Pruebas automáticas**: `ctest --test-dir build --output-on-failure`.
  Hay una suite por librería: `test_domain`, `test_rng`, `test_ai`,
  `test_session`, `test_serializer`, `test_sound`, `test_stats`, `test_net`,
  `test_netplay` (dos procesos UDP), `test_i18n` (textos ES/EN/PT), `test_fuzz`
  (propiedades de los decodificadores `record` y `net` con bytes basura; sin
  ventana, pensada para correr también bajo ASan) y `test_flujo` (controlador
  UI, si hay SDL2).
- **Capturas visuales**: el modo `--captura` renderiza un fotograma sin pantalla.
- **Reproducibilidad**: `docs/REPRODUCIBILIDAD.md`.
- **Cobertura** (sin lcov): `python3 tools/cobertura.py build` tras compilar
  con `-DCMAKE_CXX_FLAGS="--coverage -O0"`.
- **Sanitizadores**: `cmake -S . -B build -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -g"`
  y `ASAN_OPTIONS=detect_leaks=1 ctest --test-dir build`.
- **Un solo comando**: `scripts/run.sh` (compila y abre), `scripts/run.sh test`,
  `scripts/run.sh console`, `scripts/run.sh web`.
- **Versión web (WebAssembly)**: con emsdk activado,

  ```bash
  emcmake cmake -S apps/web -B build/web -DCMAKE_BUILD_TYPE=Release
  emmake cmake --build build/web -j4
  python3 tools/web_smoke.py --web-dir build/web     # Chromium headless (opcional)
  ```

  SDL2 no se compila: entra el puerto de emscripten (`-sUSE_SDL=2`). El resultado
  son tres ficheros (`index.html`, `index.js`, `index.wasm`) que se sirven tal
  cual desde cualquier hosting estático.

  **Peso y arranque**: todo el proyecto web se compila con `-Oz` (también las
  librerías) y se enlaza con `-sENVIRONMENT=web`, así que el wasm pesa ~0,9 MB
  y lo que se descarga hasta el primer fotograma es ~1 MB. Para medirlo:
  `python3 tools/medir_web.py --web-dir build/web` (peso de `index.html`,
  `index.js` e `index.wasm`, y milisegundos hasta `window.TTT_first_frame_ms`,
  que el frontend pone tras el primer fotograma, con la caché vacía en cada
  pasada). Si el build falla con «SDL2 no
  encontrado», estás compilando fuera de Emscripten: entonces sí vale
  `SDL2_STATIC_DIR`.

  **Rendimiento en el navegador**: el frontend web pide el renderer acelerado
  (`SDL_RENDERER_ACCELERATED`, que en Emscripten es el backend `opengles2` de
  SDL2 = WebGL) y solo si falla cae al renderer `software`. El bucle usa
  `emscripten_set_main_loop(…, 0, 0)` → `requestAnimationFrame`. Con el
  renderer por software (o si pintar un frame pasa de ~28 ms de media) el juego
  activa solo `ui.low_perf`: sin supersampling 2×, y la fila CALIDAD de la
  configuración enseña «alta» deshabilitada. La consola del navegador dice
  `Renderer: opengles2` o `Renderer: software (sin GPU: calidad forzada a
  normal)` para saber en qué modo está.

## 3. Flujo de trabajo con ramas

```
main                   ← siempre compila y pasa las pruebas (verde en Actions)
└── feat/interfaz-menu
    └── fix/animacion-x
```

- Una rama por issue: `feat/…`, `fix/…`, `refactor/…`, `docs/…`, `test/…`.
- Commits pequeños y en presente: `feat: menu inicial con dos botones`.
- **Pull Request** incluso si trabajas solo: el diff te obliga a revisar tu propio
  código.

### Plantilla de Pull Request

```
## Qué hace
- [ ] Descripción de los cambios

## Cómo probarlo
- [ ] `cmake --build build -j4` compila sin warnings
- [ ] `ctest --test-dir build` pasa
- [ ] (si toca la interfaz) captura: `./build/apps/sdl/tresenraya_sdl --captura captura.bmp`

## Issue que cierra
Closes #N
```

## 4. Definición de "terminado" (DoD)

1. Compila **sin warnings** con `-Wall -Wextra -Wpedantic`.
2. Las pruebas pasan (`ctest`) y **hay una prueba nueva** si añadió lógica a
   una librería.
3. El CI está **verde**.
4. Si toca la interfaz: **captura de pantalla** en el PR.
5. Está documentado (¿por qué, no qué?).

## 5. Reglas de arquitectura (no romperlas)

1. **Ninguna librería tiene E/S.** Nada en `libs/` puede tener `cout`,
   `printf`, `SDL_*`, archivos, `rand()` o estado global.
2. **Dependencias mínimas y explícitas.** Cada librería enlaza solo lo que
   necesita. No hay ciclos.
3. **API pública en `include/`, implementación en `src/`.**
4. **El frontend no comprueba reglas.** En `apps/` no debe aparecer un `if`
   que compruebe si alguien ganó. Si aparece, esa lógica va al domain.
5. **Todo el estado del juego es serializable.**

## 6. Cómo añadir un nuevo módulo o frontend

**Nueva librería** (p. ej. sonido):
1. `libs/<nombre>/` con `CMakeLists.txt`, `include/<nombre>/*.hpp`, `src/*.cpp`.
2. Enlaza solo lo que necesite.
3. Raíz: `add_subdirectory(libs/<nombre>)`.

**Nuevo frontend** (p. ej. web):
1. `apps/<nombre>/` con `CMakeLists.txt` y `src/main.cpp`.
2. Enlaza las librerías de domain + tu librería gráfica.
3. Raíz: `add_subdirectory(apps/<nombre>)`.
4. Si necesita algo del domain que no existe, **añade la API al domain**, no
   lo computes en el frontend.

## 7. Cómo añadir una prueba

1. Crea `tests/test_<librería>.cpp` (sigue el patrón del resto).
2. En `tests/CMakeLists.txt`: `add_executable` + `target_link_libraries` +
   `add_test`.
3. Mini-framework propio (`CHECK`): cuenta fallos incluso en Release.
4. Si tocas una librería, **obligatorio** añadir su prueba.
