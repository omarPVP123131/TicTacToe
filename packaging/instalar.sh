#!/bin/sh
# ============================================================================
#  Instala «Tres en Raya» para el usuario que lo ejecuta (sin root).
#
#  Uso, desde la carpeta descomprimida del paquete:
#      ./instalar.sh [destino]
#  `destino` es la raíz donde se copia todo (por defecto $HOME/.local, que es
#  donde los escritorios Linux buscan los programas de usuario).
#
#  Qué hace:
#    bin/tresenraya_sdl                              → <destino>/bin/
#    share/applications/tresenraya.desktop           → <destino>/share/applications/
#        (con Exec= reescrito a la ruta absoluta del binario instalado)
#    share/icons/hicolor/256x256/apps/tresenraya.png → <destino>/share/icons/hicolor/256x256/apps/
#  Después refresca las cachés del escritorio si están disponibles.
#  No pide root ni toca nada fuera de `destino`.
# ============================================================================
set -e

DEST="${1:-$HOME/.local}"
HERE="$(cd "$(dirname "$0")" && pwd)"
BIN="$HERE/tresenraya_sdl"

if [ ! -x "$BIN" ]; then
    echo "No encuentro el binario $BIN." >&2
    echo "Ejecuta este script desde la carpeta descomprimida del paquete." >&2
    exit 1
fi

APPS="$DEST/share/applications"
ICONS="$DEST/share/icons/hicolor/256x256/apps"
mkdir -p "$DEST/bin" "$APPS" "$ICONS"

cp "$BIN" "$DEST/bin/tresenraya_sdl"
chmod +x "$DEST/bin/tresenraya_sdl"

cp "$HERE/share/applications/tresenraya.desktop" "$APPS/tresenraya.desktop"
# El .desktop del paquete trae «Exec=tresenraya_sdl» (para quien lo instala en
# el sistema); aquí se apunta al binario recién copiado.
sed "s|^Exec=tresenraya_sdl\$|Exec=$DEST/bin/tresenraya_sdl|" \
    "$APPS/tresenraya.desktop" > "$APPS/tresenraya.desktop.tmp"
mv "$APPS/tresenraya.desktop.tmp" "$APPS/tresenraya.desktop"

cp "$HERE/share/icons/hicolor/256x256/apps/tresenraya.png" "$ICONS/tresenraya.png"

# Refrescar las cachés del escritorio (si existen; si no, no pasa nada).
if command -v update-desktop-database >/dev/null 2>&1; then
    update-desktop-database "$APPS" >/dev/null 2>&1 || true
fi
if command -v gtk-update-icon-cache >/dev/null 2>&1; then
    gtk-update-icon-cache "$DEST/share/icons/hicolor" >/dev/null 2>&1 || true
fi

echo "Listo: «Tres en Raya» ya aparece en el menú de aplicaciones."
echo "  binario:  $DEST/bin/tresenraya_sdl"
echo "  entrada:  $APPS/tresenraya.desktop"
echo "  icono:    $ICONS/tresenraya.png"
echo "Para desinstalar, borra esos tres archivos."
