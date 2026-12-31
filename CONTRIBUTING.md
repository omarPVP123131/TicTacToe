# Cómo contribuir

Gracias por querer echar una mano. El proyecto es pequeño y modular, así que
contribuir debería ser sencillo.

## Antes de empezar

- **Compilar**: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j 4`.
  En Linux hace falta `libsdl2-dev` (en Windows, vcpkg o los binarios de SDL2 en
  `SDL2_DIR`). El script `scripts/run.sh` hace las dos cosas de un tirón.
- **Probar**: `ctest --test-dir build --output-on-failure`. Las pruebas no abren
  ventanas: usan el driver `dummy` de SDL.
- **Formato**: C++17, sin excepciones ni RTTI en el código de juego, 4 espacios
  de sangría, llaves en la misma línea. Nada de `using namespace std;` en
  cabeceras.

## Estructura

Cada responsabilidad vive en su propia librería (`libs/*`) con su `include/`
público y su `src/` privado. Las reglas del juego no saben que existe la red,
ni la interfaz; los frontends (`apps/*`) solo traducen entre el sistema y el
controlador `app::App`. Si un cambio no encaja en un módulo existente, casi
seguro es señal de que hace falta otro módulo pequeño.

## Reglas de la casa

1. **Un cambio, un commit.** Los commits van en presente: `feat: ACK y reenvío en netplay`.
2. **Sin avisos del compilador.** CI compila con `-Werror` y `-Wall -Wextra -Wpedantic`.
3. **Pruebas primero.** Todo comportamiento nuevo lleva su comprobación en
   `tests/`. Si es difícil de probar, probablemente el diseño se puede
   simplificar.
4. **Documenta la decisión.** Si el cambio responde a un «¿por qué está así?»,
   añade una entrada corta en `docs/DECISIONES.md`.
5. **No rompas la reproducibilidad.** Mismo seed ⇒ misma partida. Si tocas
   `libs/rng`, `libs/ai` o `libs/record`, la suite de reproducibilidad y la de
   serialización deben seguir en verde.

## Añadir una pantalla o un ajuste

- La interfaz se describe con datos en `apps/sdl/src/ui.hpp` (paletas, ajustes,
  rectángulos, ids de hover) y se dibuja en `apps/sdl/src/view.cpp`.
- Los botones nuevos necesitan un id en la lista `kHover*` y un caso en
  `App::activate_hover()`.
- Los ajustes nuevos: campo en `ui::Settings`, clave en `load_settings()` /
  `save_settings()`, fila en `apply_setting_row()` y una prueba en
  `tests/test_flujo.cpp`.

## Añadir un mensaje de red

El protocolo vive en `libs/net` (`MessageType`, `encode`, `decode`) y su lógica
en `apps/sdl/src/netplay.cpp`. Si cambias el tamaño o los campos del mensaje,
actualiza `kMessageSize`, `tests/test_net.cpp` y la tabla de `docs/DECISIONES.md`.

## Pull requests

1. Crea una rama desde `main`.
2. `ctest` en verde y `cmake --build` sin avisos.
3. Describe en el PR **qué** cambia y **por qué**; si toca reglas, red o formato
   de archivo, dilo explícitamente.
4. Los PR se revisan con la matriz de CI (g++/clang++, SDL2, sanitizadores,
   cobertura, web).

## Código de conducta

Trato respetuoso, críticas al código y no a las personas. Este es un proyecto
de aprendizaje: las preguntas bien hechas son bienvenidas.