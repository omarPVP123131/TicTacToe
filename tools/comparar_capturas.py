#!/usr/bin/env python3
"""Compara las capturas que genera CI con las referencias de `screenshots/`.

En CI el job `grafico` captura las pantallas en un Linux sin interfaz y las
sube como artefacto, pero nadie las miraba: si una pantalla salía en blanco o
se rompía la maquetación, el run seguía verde. Este script convierte esas
capturas (BMP) y las compara con los PNG de referencia que hay en el repo
(los mismos que enseña el README), con una tolerancia pequeña por si el
entorno cambia un píxel.

Uso:
    python3 tools/comparar_capturas.py [--capturas DIR] [--referencias DIR]
                                       [--tolerancia 1.0] [--ruido 0.002]

`--tolerancia` es la diferencia media máxima por canal (0-255) y `--ruido` la
fracción máxima de píxeles que pueden diferir en más de 32 niveles. Sale con
código 1 si alguna captura no coincide, y con 2 si falta Pillow.
"""

import argparse
import os
import sys

# (captura que hace CI, referencia en screenshots/)
PARES = [
    ("captura_menu.bmp", "menu.png"),
    ("captura_continuar.bmp", "menu_continuar.png"),
    ("captura_menu_en.bmp", "menu_en.png"),
    ("captura_playing.bmp", "playing.png"),
    ("captura_5x5.bmp", "playing_5x5.png"),
    ("captura_result.bmp", "result.png"),
    ("captura_stats.bmp", "stats.png"),
    ("captura_stats2.bmp", "stats2.png"),
    ("captura_stats3.bmp", "stats3.png"),
    ("captura_settings.bmp", "settings.png"),
    ("captura_settings_en.bmp", "settings_en.png"),
    ("captura_settings_pt.bmp", "settings_pt.png"),
    ("captura_online.bmp", "online.png"),
    ("captura_replay.bmp", "replay.png"),
    ("captura_help.bmp", "help.png"),
    ("captura_puzzle.bmp", "puzzle.png"),
    ("captura_pista.bmp", "pista.png"),
    ("captura_share.bmp", "share.png"),
    ("captura_attract.bmp", "attract.png"),
    ("captura_16x9.bmp", "ventana_16x9.png"),
    ("captura_texto_grande.bmp", "texto_grande.png"),
]

UMBRAL_PIXEL = 32  # a partir de esta diferencia un píxel cuenta como "distinto"


def comparar(ruta_bmp: str, ruta_png: str):
    """Devuelve (diferencia media, fracción de píxeles distintos) o None."""
    from PIL import Image, ImageChops

    a = Image.open(ruta_bmp).convert("RGB")
    b = Image.open(ruta_png).convert("RGB")
    if a.size != b.size:
        return None
    dif = ImageChops.difference(a, b).convert("L")
    plana = getattr(dif, "get_flattened_data", dif.getdata)
    datos = list(plana())
    if not datos:
        return None
    media = sum(datos) / len(datos)
    distintos = sum(1 for v in datos if v > UMBRAL_PIXEL) / len(datos)
    return media, distintos


def main() -> int:
    parser = argparse.ArgumentParser(description="Compara capturas de CI con screenshots/")
    parser.add_argument("--capturas", default=".", help="carpeta con los BMP de CI")
    parser.add_argument("--referencias", default="screenshots", help="carpeta con los PNG")
    parser.add_argument("--tolerancia", type=float, default=1.0, help="diferencia media máxima")
    parser.add_argument("--ruido", type=float, default=0.002, help="fracción de píxeles distintos")
    args = parser.parse_args()

    try:
        from PIL import Image  # noqa: F401
    except ImportError:
        print("Falta Pillow: pip install pillow")
        return 2

    fallos = 0
    for bmp, png in PARES:
        ruta_bmp = os.path.join(args.capturas, bmp)
        ruta_png = os.path.join(args.referencias, png)
        if not os.path.exists(ruta_bmp):
            print(f"FALTA  {bmp}")
            fallos += 1
            continue
        if not os.path.exists(ruta_png):
            print(f"FALTA  {png} (referencia)")
            fallos += 1
            continue
        res = comparar(ruta_bmp, ruta_png)
        if res is None:
            print(f"FALLO  {bmp}: tamaño distinto de {png}")
            fallos += 1
            continue
        media, distintos = res
        mal = media > args.tolerancia or distintos > args.ruido
        print(f"{'FALLO' if mal else 'OK   '}  {bmp:24s} dif={media:6.2f}  píxeles>{UMBRAL_PIXEL}: "
              f"{distintos * 100:5.2f}%")
        if mal:
            fallos += 1

    print(f"Comparadas {len(PARES)} capturas, {fallos} fallos "
          f"(tolerancia {args.tolerancia}, ruido {args.ruido * 100:.2f}%)")
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())