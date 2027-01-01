#!/usr/bin/env python3
"""Genera los iconos de la PWA (apps/web/pwa/) a partir del logotipo del juego.

El logotipo de Tres en Raya es un cuadrado redondeado con degradado
acento→acento2 (tema oscuro: #a78bfa → #38bdf8), un anillo blanco fino y las
fichas X (blanca) y O (blanca) dentro. Este script lo dibuja a 4× y reduce
con LANCZOS para que los bordes queden suaves a cualquier tamaño.

Salidas (en apps/web/pwa/):
  icon-192.png            icono "any" 192×192 (requisito de instalabilidad)
  icon-512.png            icono "any" 512×512
  icon-maskable-512.png   icono "maskable" 512×512 (fondo a sangre, logo al
                          60 % para que quepa en la zona segura del círculo)
  apple-touch-icon.png    180×180 a sangre (iOS pone su propia máscara)
y en apps/sdl/:
  tresenraya.png          256×256 para el .desktop de Linux (Icon=tresenraya;
                          se instala en share/icons/hicolor/256x256/apps)

Uso:  python3 tools/make_icons.py
Solo depende de Pillow (pip install pillow). Es determinista: mismos bytes
siempre, así que no hace falta regenerarlo salvo que cambie el logotipo.
"""

from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

OUT = Path(__file__).resolve().parent.parent / "apps" / "web" / "pwa"
OUT_SDL = Path(__file__).resolve().parent.parent / "apps" / "sdl"
SS = 4  # supermuestreo: se dibuja a 4× y se reduce

# Paleta del tema oscuro (apps/sdl/src/ui.hpp, kPaletteDark).
ACCENT = (167, 139, 250)    # #a78bfa
ACCENT2 = (56, 189, 248)    # #38bdf8
BG_TOP = (13, 16, 22)       # #0d1016
BG_BOTTOM = (21, 17, 48)    # #151130
WHITE = (255, 255, 255)


def lerp(a, b, t):
    return tuple(int(round(a[i] + (b[i] - a[i]) * t)) for i in range(3))


def gradient(size, c0, c1, diagonal=True):
    """Degradado lineal c0→c1 (diagonal si se pide)."""
    w, h = size
    img = Image.new("RGB", (w, h))
    px = img.load()
    for y in range(h):
        for x in range(w):
            t = ((x / max(1, w - 1)) + (y / max(1, h - 1))) / 2 if diagonal else y / max(1, h - 1)
            px[x, y] = lerp(c0, c1, max(0.0, min(1.0, t)))
    return img


def rounded_mask(size, radius):
    m = Image.new("L", size, 0)
    ImageDraw.Draw(m).rounded_rectangle([0, 0, size[0] - 1, size[1] - 1], radius=radius, fill=255)
    return m


def logo(size, bg=None, tile_frac=0.62, ring=True):
    """Logotipo: ficha redondeada con degradado y las fichas X y O dentro.

    `bg` (color o None) rellena el fondo a sangre (maskable / iOS); con None
    el fondo queda transparente fuera de la ficha redondeada.
    """
    n = size * SS
    img = Image.new("RGBA", (n, n), (0, 0, 0, 0))

    if bg is not None:
        fondo = gradient((n, n), bg[0], bg[1])
        img.paste(fondo, (0, 0))

    # Ficha redondeada centrada.
    t = int(n * tile_frac)
    x0 = (n - t) // 2
    y0 = (n - t) // 2
    radius = int(t * 0.235)

    ficha = gradient((t, t), ACCENT, ACCENT2).convert("RGBA")
    mask = rounded_mask((t, t), radius)
    img.paste(ficha, (x0, y0), mask)

    d = ImageDraw.Draw(img)
    lw = max(2, int(t * 0.028))
    if ring:
        d.rounded_rectangle([x0 + lw, y0 + lw, x0 + t - lw, y0 + t - lw],
                            radius=radius - lw, outline=(255, 255, 255, 90), width=lw)

    # X y O dentro (mismo trazo que draw_x/draw_o del juego, que las dibuja
    # descentradas: la X arriba a la izquierda y la O abajo a la derecha).
    cx, cy = n / 2, n / 2
    s = t * 0.155                 # radio de las fichas
    sw = max(3, int(t * 0.075))   # grosor del trazo
    x_cx, x_cy = cx - s * 0.95, cy - s * 0.35
    o_cx, o_cy = cx + s * 0.95, cy + s * 0.45
    dx = s * 0.62
    for a, b in (((x_cx - dx, x_cy - dx), (x_cx + dx, x_cy + dx)),
                 ((x_cx + dx, x_cy - dx), (x_cx - dx, x_cy + dx))):
        d.line([a, b], fill=WHITE + (255,), width=sw)
        r = sw / 2
        for p in (a, b):
            d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=WHITE + (255,))
    rr = s * 0.80
    ow = sw
    d.ellipse([o_cx - rr, o_cy - rr, o_cx + rr, o_cy + rr], outline=WHITE + (255,), width=ow)

    return img.resize((size, size), Image.LANCZOS)


def main():
    OUT.mkdir(parents=True, exist_ok=True)

    # Iconos "any": ficha redondeada con esquinas transparentes.
    logo(192).save(OUT / "icon-192.png", optimize=True)
    logo(512).save(OUT / "icon-512.png", optimize=True)

    # Maskable: fondo a sangre y logo más pequeño (zona segura).
    logo(512, bg=(BG_TOP, BG_BOTTOM), tile_frac=0.60, ring=False).save(
        OUT / "icon-maskable-512.png", optimize=True)

    # iOS: a sangre (iOS aplica su propia máscara redondeada).
    logo(180, bg=(BG_TOP, BG_BOTTOM), tile_frac=0.72, ring=False).save(
        OUT / "apple-touch-icon.png", optimize=True)

    # Icono de escritorio Linux: el .desktop lo pide como «tresenraya» y se
    # instala en share/icons/hicolor/256x256/apps/tresenraya.png.
    OUT_SDL.mkdir(parents=True, exist_ok=True)
    logo(256, bg=(BG_TOP, BG_BOTTOM), tile_frac=0.72, ring=False).save(
        OUT_SDL / "tresenraya.png", optimize=True)

    for p in sorted(list(OUT.glob("*.png")) + list(OUT_SDL.glob("tresenraya.png"))):
        print(f"{p.name:24s} {p.stat().st_size:6d} bytes")


if __name__ == "__main__":
    main()