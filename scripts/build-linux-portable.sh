#!/usr/bin/env bash
# ============================================================================
#  Compila y empaqueta el binario Linux portable DENTRO de un Ubuntu 22.04.
#
#  Por qué un contenedor: el runner de GitHub Actions es Ubuntu 26.04 (glibc
#  2.43). Un binario compilado ahí no arranca en Ubuntu 22.04/24.04 ni en
#  Debian 12 ("GLIBC_2.43 not found"), aunque se enlacen libstdc++ y libgcc
#  de forma estática. Aquí se compila con la glibc 2.35 de Ubuntu 22.04, así
#  que el resultado corre en Ubuntu 22.04+, Debian 12+, Fedora 36+, etc.
#
#  Uso (lo lanza .github/workflows/binarios.yml):
#      docker run --rm -v "$PWD:/src" -w /src -e VERSION=2.4.0 \
#             ubuntu:22.04 bash scripts/build-linux-portable.sh
#
#  También se puede lanzar a mano en cualquier máquina con Docker.
# ============================================================================
set -euo pipefail

ROOT="$PWD"
VERSION="${VERSION:-2.4.0}"
DIR="tresenraya-${VERSION}-linux-x86_64"
SDL2_VERSION="release-2.30.9"
JOBS="$(nproc)"

echo "== Ubuntu: $(cat /etc/os-release | grep PRETTY_NAME) =="
ldd --version | sed -n 1p   # sed lee toda la entrada: `head` cerraría la tubería y ldd moriría con SIGPIPE

# --- Dependencias: compilador, cmake y cabeceras de X11/audio para SDL2 -----
export DEBIAN_FRONTEND=noninteractive
apt-get update
apt-get install -y --no-install-recommends \
    g++ make cmake git ca-certificates file \
    libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev \
    libxi-dev libxss-dev libasound2-dev libpulse-dev libudev-dev

# --- SDL2 estático desde fuente ---------------------------------------------
# Estático para que el ejecutable no dependa de la SDL2 instalada en la
# máquina (solo de las librerías X11/audio del sistema, que tiene cualquier
# escritorio Linux).
rm -rf /tmp/SDL2 /tmp/sdl2
git clone --depth 1 --branch "$SDL2_VERSION" https://github.com/libsdl-org/SDL.git /tmp/SDL2
cmake -S /tmp/SDL2 -B /tmp/SDL2/build -DCMAKE_BUILD_TYPE=Release \
      -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF
cmake --build /tmp/SDL2/build -j "$JOBS"
cmake --install /tmp/SDL2/build --prefix /tmp/sdl2

# --- Proyecto ---------------------------------------------------------------
# -static-libgcc -static-libstdc++: el binario no arrastra la libstdc++ del
# sistema (la de Ubuntu 22.04 tampoco existe en una Debian 12, y al revés).
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
      -DSDL2_DIR=/tmp/sdl2/lib/cmake/SDL2 \
      -DCMAKE_EXE_LINKER_FLAGS="-static-libgcc -static-libstdc++"
cmake --build build -j "$JOBS"

# Las pruebas necesitan pantalla y sonido: se simulan (igual que en CI).
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy \
    ctest --test-dir build --output-on-failure

# --- Empaquetar: binarios + documentación + entrada de escritorio -----------
rm -rf "paquete/$DIR"
cmake --install build --prefix "paquete/$DIR"
cd "paquete/$DIR"
mv bin/tresenraya_sdl bin/tresenraya_console .
rmdir bin
mv share/tresenraya doc
# share/ se queda con applications/tresenraya.desktop e icons/hicolor/...:
# la entrada del menú y el icono viajan dentro del paquete.
cp "$ROOT/packaging/instalar.sh" .
cp "$ROOT/packaging/LEEME.txt" .
chmod +x instalar.sh
strip --strip-all tresenraya_sdl tresenraya_console
cd ../..

# Probar el instalador de usuario (sin root) en un HOME de juguete: tiene que
# copiar el binario, la entrada y el icono, y reescribir el Exec con la ruta
# absoluta del binario instalado.
rm -rf /tmp/home-falso
mkdir -p /tmp/home-falso
HOME=/tmp/home-falso "paquete/$DIR/instalar.sh" > /tmp/instalar.log
test -x /tmp/home-falso/.local/bin/tresenraya_sdl
test -s /tmp/home-falso/.local/share/icons/hicolor/256x256/apps/tresenraya.png
grep -q "^Exec=/tmp/home-falso/.local/bin/tresenraya_sdl$" \
    /tmp/home-falso/.local/share/applications/tresenraya.desktop
grep -q "^Icon=tresenraya$" /tmp/home-falso/.local/share/applications/tresenraya.desktop
echo "Instalador de usuario: OK"
tar czf "${DIR}.tar.gz" -C paquete "$DIR"
sha256sum "${DIR}.tar.gz" > "${DIR}.tar.gz.sha256"
ls -la "${DIR}.tar.gz"*

# --- Probar el binario empaquetado, sin pantalla ----------------------------
export SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software SDL_AUDIODRIVER=dummy
"paquete/$DIR/tresenraya_sdl" --captura /tmp/captura.bmp menu
test -s /tmp/captura.bmp
echo 4 | "paquete/$DIR/tresenraya_console" > /tmp/consola.log
grep -q "TRES EN RAYA" /tmp/consola.log

echo "== Binario =="
file "paquete/$DIR/tresenraya_sdl"
# Lo que se enlaza en tiempo de ejecución: solo glibc y las X11/audio del
# sistema. Si aquí apareciera libstdc++ o libSDL2, el binario no sería portable.
ldd "paquete/$DIR/tresenraya_sdl"