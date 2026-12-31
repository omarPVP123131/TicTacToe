#!/usr/bin/env bash
# ----------------------------------------------------------------------------
#  Compila y ejecuta el juego en un solo comando.
#
#    scripts/run.sh              compila (si hace falta) y abre el juego SDL2
#    scripts/run.sh console      compila y ejecuta la versión de consola
#    scripts/run.sh test         compila y ejecuta las pruebas (ctest)
#    scripts/run.sh web          compila la versión WebAssembly (necesita emsdk)
#
#  Variables útiles:
#    SDL2_DIR   carpeta de instalación de SDL2 (si no está en el sistema)
#    JOBS       número de procesos de compilación (por defecto, la mitad de los núcleos)
# ----------------------------------------------------------------------------
set -euo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
BUILD="$ROOT/build"
JOBS="${JOBS:-$(nproc 2>/dev/null || echo 2)}"
TARGET="${1:-sdl}"

cmake_args=(-S "$ROOT" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release)
if [[ -n "${SDL2_DIR:-}" ]]; then
    cmake_args+=("-DSDL2_DIR=$SDL2_DIR")
fi

# 1. Configurar (solo la primera vez).
if [[ ! -f "$BUILD/CMakeCache.txt" ]]; then
    echo "== Configurando CMake en build/ =="
    cmake "${cmake_args[@]}"
fi

# 2. Compilar.
echo "== Compilando ($JOBS procesos) =="
cmake --build "$BUILD" -j "$JOBS"

case "$TARGET" in
    test)
        echo "== Pruebas =="
        ctest --test-dir "$BUILD" --output-on-failure
        ;;
    console)
        echo "== Consola =="
        exec "$BUILD/apps/console/tresenraya_console"
        ;;
    web)
        echo "== Web (WebAssembly) =="
        if ! command -v emcmake >/dev/null 2>&1; then
            echo "emcmake no está en el PATH: activa emsdk (source ./emsdk_env.sh)" >&2
            exit 1
        fi
        emcmake cmake -S apps/web -B "$ROOT/build-web" -DCMAKE_BUILD_TYPE=Release
        emmake cmake --build "$ROOT/build-web" -j "$JOBS"
        echo "Listo: build-web/tresenraya_web.html"
        ;;
    sdl|"")
        echo "== Tres en Raya (SDL2) =="
        exec "$BUILD/apps/sdl/tresenraya_sdl"
        ;;
    *)
        echo "Uso: scripts/run.sh [sdl|console|test|web]" >&2
        exit 2
        ;;
esac