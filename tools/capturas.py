#!/usr/bin/env python3
"""Regenera las capturas de `screenshots/` a partir del frontend SDL.

Cada captura es un fotograma del juego dibujado en headless (`--captura`):
el estado se prepara con datos de ejemplo fijos, así que la imagen no depende
del historial ni de la configuración de quien la genera.

Uso (después de compilar):
    python3 tools/capturas.py [--bin build/apps/sdl/tresenraya_sdl] [--out screenshots]

Requiere Pillow para pasar de BMP a PNG (`pip install pillow`). En Linux sin
entorno gráfico hace falta `xvfb-run` o el driver `dummy` de SDL (el script lo
usa por defecto).
"""

import argparse
import os
import subprocess
import sys
import tempfile

# (archivo de salida, argumentos del juego)
SHOTS = [
    ("menu.png", ["menu", "0"]),
    ("menu_continuar.png", ["continuar", "0"]),
    ("menu_claro.png", ["menu", "1"]),
    ("menu_en.png", ["menu", "0", "--idioma", "en"]),
    ("playing.png", ["playing", "0"]),
    ("playing_5x5.png", ["playing", "0", "--tablero", "5", "4"]),
    ("playing_retro.png", ["playing", "2"]),
    ("result.png", ["result", "0"]),
    ("stats.png", ["stats", "0"]),
    ("stats2.png", ["stats2", "0"]),
    ("stats3.png", ["stats3", "0"]),
    ("settings.png", ["settings", "0"]),
    ("settings_en.png", ["settings", "0", "--idioma", "en"]),
    ("settings_pt.png", ["settings", "0", "--idioma", "pt"]),
    ("online.png", ["online", "0"]),
    ("replay.png", ["replay", "0"]),
    ("help.png", ["help", "0"]),
    ("puzzle.png", ["puzzle", "0"]),
    ("pista.png", ["pista", "0"]),
    ("share.png", ["share", "0"]),
    ("attract.png", ["attract", "0"]),
    ("texto_grande.png", ["menu", "0", "--texto", "grande"]),
    ("ventana_16x9.png", ["menu", "0", "--ventana", "1280", "720"]),
]


def main() -> int:
    parser = argparse.ArgumentParser(description="Regenera las capturas de screenshots/")
    parser.add_argument("--bin", default=os.path.join("build", "apps", "sdl", "tresenraya_sdl"))
    parser.add_argument("--out", default="screenshots")
    args = parser.parse_args()

    if not os.path.exists(args.bin):
        print(f"No existe el binario {args.bin}: compila primero (cmake --build build)")
        return 2
    try:
        from PIL import Image
    except ImportError:
        print("Falta Pillow: pip install pillow")
        return 2

    os.makedirs(args.out, exist_ok=True)
    env = dict(os.environ)
    env.setdefault("SDL_VIDEODRIVER", "dummy")
    env.setdefault("SDL_RENDER_DRIVER", "software")
    env.setdefault("SDL_AUDIODRIVER", "dummy")

    tmp = tempfile.mkdtemp(prefix="capturas-")
    for name, extra in SHOTS:
        bmp = os.path.join(tmp, name.replace(".png", ".bmp"))
        cmd = [os.path.abspath(args.bin), "--captura", bmp, *extra]
        res = subprocess.run(cmd, env=env, capture_output=True, text=True)
        if res.returncode != 0 or not os.path.exists(bmp):
            print(f"FALLO {name}: {res.stdout.strip()} {res.stderr.strip()}")
            return 1
        Image.open(bmp).convert("RGB").save(os.path.join(args.out, name), optimize=True)
        print(f"  {name}")
    print(f"OK: {len(SHOTS)} capturas en {args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())