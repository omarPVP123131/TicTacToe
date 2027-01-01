#!/usr/bin/env python3
"""Prueba de humo y prueba E2E visual del frontend web (WebAssembly).

Sirve build/web por HTTP, abre la página en Chromium (Playwright) y comprueba:

  1. Humo funcional
     · el canvas tiene el tamaño lógico del juego (560x780),
     · PWA: manifest enlazado con `standalone` e iconos, y service worker
       registrado y activo,
     · una partida completa (teclado 1-9) deja su entrada en localStorage,
     · el reto diario (`D`) se juega y queda marcado como diario en el
       historial,
     · la tecla `L` cambia el idioma del canvas y el texto de la página.

  2. E2E visual (opcional con `--compare DIR`)
     La página se abre con `?e2e=1`: el juego congela su reloj de animación
     (ui.anim_frozen), así que el dibujo no depende del instante y las capturas
     son deterministas. Se guardan 7 capturas en estados fijos (menú, partida,
     resultado, resultado en inglés, ayuda, estadísticas y repetición) y se
     comparan contra las de referencia de `screenshots/web/` con un umbral de
     tolerancia (una diferencia de dibujo pequeño no rompe el CI; un cambio de
     interfaz sí).

     · `--update-screenshots`: (re)genera las referencias en `screenshots/web/`
       y no compara nada. Se usa cuando la interfaz cambia a propósito.

Uso:
    python3 tools/web_smoke.py [--web-dir build/web] [--screenshots DIR]
                               [--compare DIR] [--update-screenshots]

Requiere: pip install playwright pillow && python3 -m playwright install chromium
(Si no está instalado, el script lo explica y termina con código 2.)
"""

import argparse
import asyncio
import functools
import http.server
import os
import socketserver
import sys
import threading

try:
    from playwright.async_api import async_playwright
except ImportError:  # pragma: no cover - depende del entorno
    print("Falta Playwright: pip install playwright && python3 -m playwright install chromium")
    sys.exit(2)

GAME_W = 560
GAME_H = 780

# Carpetas y ficheros de la prueba E2E visual.
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
REF_DIR = os.path.join(ROOT, "screenshots", "web")

# Capturas E2E: (nombre, cómo llegar a ese estado).
SHOTS = [
    "web-menu-es.png",
    "web-playing.png",
    "web-result-es.png",
    "web-result-en.png",
    "web-help.png",
    "web-stats.png",
    "web-replay.png",
]

# Tolerancia de la comparación visual (imagen reducida a la mitad, en gris).
MAX_MEAN_DIFF = 3.5   # diferencia media permitida (0..255)
MAX_BAD_FRAC = 0.004  # fracción de píxeles que pueden pasarse de 32/255


class _Handler(http.server.SimpleHTTPRequestHandler):
    """Sirve ficheros estáticos sin dejar rastro en la salida estándar."""

    def log_message(self, *args):  # noqa: D401 - interfaz de http.server
        pass


def serve(directory: str, port: int = 0):
    """Levanta un servidor HTTP en un hilo y devuelve (url, servidor)."""
    handler = functools.partial(_Handler, directory=directory)
    socketserver.TCPServer.allow_reuse_address = True
    httpd = socketserver.TCPServer(("127.0.0.1", port), handler)
    threading.Thread(target=httpd.serve_forever, daemon=True).start()
    return f"http://127.0.0.1:{httpd.server_address[1]}/index.html", httpd


def compare_images(ref_path: str, got_path: str):
    """Compara dos capturas. Devuelve (diferencia media, fracción de píxeles
    que se pasan del umbral)."""
    from PIL import Image, ImageChops

    a = Image.open(ref_path).convert("L").resize((GAME_W // 2, GAME_H // 2))
    b = Image.open(got_path).convert("L").resize((GAME_W // 2, GAME_H // 2))
    diff = ImageChops.difference(a, b)
    hist = diff.histogram()
    total = sum(hist) or 1
    mean = sum(i * c for i, c in enumerate(hist)) / total
    bad = sum(hist[33:]) / total
    return mean, bad


async def canvas_point(page, lx: float, ly: float):
    """Convierte coordenadas lógicas del juego (560x780) en coordenadas de la
    página (el canvas puede estar escalado)."""
    box = await page.locator("#canvas").bounding_box()
    sx = box["width"] / GAME_W
    sy = box["height"] / GAME_H
    return box["x"] + lx * sx, box["y"] + ly * sy


async def click_logical(page, lx: float, ly: float):
    x, y = await canvas_point(page, lx, ly)
    await page.mouse.move(x, y)
    await page.mouse.down()
    await page.mouse.up()


async def canvas_box(page) -> dict:
    """Caja del canvas en coordenadas de documento (CSS px)."""
    return await page.evaluate(
        """() => {
            const c = document.getElementById("canvas");
            const r = c.getBoundingClientRect();
            return { x: r.x + window.scrollX, y: r.y + window.scrollY,
                     w: r.width, h: r.height };
        }"""
    )


async def shot(page, out_dir: str, name: str):
    """Captura SOLO el canvas (560x780), recortada de una captura de ventana.

    No se usa el screenshot del elemento ni la página completa: los dos
    recolocan el viewport (scroll o cambio de tamaño), el compositor vuelve a
    componer el canvas WebGL y, como el buffer no se conserva entre frames
    (preserveDrawingBuffer=false), a veces sale en blanco. Con la página
    entera dentro del viewport (700x1100) y sin scroll, la captura de ventana
    es estable; después se recorta el rectángulo del canvas.
    """
    from PIL import Image
    import io as _io

    await page.evaluate("() => window.scrollTo(0, 0)")
    await page.evaluate(
        "() => new Promise((r) => requestAnimationFrame(() => requestAnimationFrame(r)))"
    )
    box = await canvas_box(page)
    png = await page.screenshot()
    im = Image.open(_io.BytesIO(png)).convert("RGB")
    l, t = round(box["x"]), round(box["y"])
    r, b = round(box["x"] + box["w"]), round(box["y"] + box["h"])
    im = im.crop((l, t, r, b))
    assert im.size == (GAME_W, GAME_H), f"recorte del canvas {im.size} != {(GAME_W, GAME_H)}"
    path = os.path.join(out_dir, name)
    im.save(path)
    return path


async def run(url: str, captures: str | None, compare: str | None, update: bool) -> int:
    """Recorre la página en Chromium y devuelve 0 si todo cuadra."""
    checks = 0
    errors = []
    e2e_url = url + "?e2e=1"  # reloj de animación congelado: capturas deterministas
    async with async_playwright() as pw:
        browser = await pw.chromium.launch(args=["--use-gl=swiftshader", "--enable-unsafe-swiftshader"])
        # Viewport más alto que la página (canvas 560x780 + cabecera y pie):
        # así nunca hay scroll y las capturas de ventana no recolocan el
        # canvas WebGL (ver shot()).
        page = await browser.new_page(viewport={"width": 700, "height": 1100})
        page.on("pageerror", lambda e: errors.append(f"pageerror: {e}"))
        page.on("console", lambda m: errors.append(f"console: {m.text}") if m.type == "error" and "audio" not in m.text.lower() else None)

        await page.goto(e2e_url, wait_until="load")
        await page.wait_for_timeout(4000)

        info = await page.evaluate(
            """() => {
                const c = document.getElementById('canvas');
                return { w: c ? c.width : 0, h: c ? c.height : 0 };
            }"""
        )
        assert info["w"] == GAME_W and info["h"] == GAME_H, f"canvas {info['w']}x{info['h']} != {GAME_W}x{GAME_H}"
        checks += 1
        if captures:
            await shot(page, captures, "web-menu-es.png")

        # PWA: el manifest está enlazado, se sirve y declara iconos y modo
        # standalone (sin eso el navegador no ofrece «instalar»).
        manifest = await page.evaluate(
            """async () => {
                const link = document.querySelector('link[rel=manifest]');
                if (!link) return null;
                const res = await fetch(link.href);
                if (!res.ok) return null;
                const j = await res.json();
                return { name: j.name, display: j.display, icons: (j.icons || []).length };
            }"""
        )
        assert manifest, "falta el <link rel=manifest> o no se sirve"
        assert manifest["icons"] >= 2, f"el manifest declara {manifest['icons']} iconos (mínimo 2)"
        assert manifest["display"] == "standalone", f"display del manifest: {manifest['display']!r}"
        checks += 1

        # PWA: el botón «Instalar app» existe en la página (se muestra cuando
        # el navegador ofrece beforeinstallprompt; si no, queda oculto).
        install_btn = await page.evaluate(
            "() => { const b = document.getElementById('ttt-install'); return b ? b.tagName : null; }"
        )
        assert install_btn == "BUTTON", f"falta el botón Instalar de la PWA: {install_btn!r}"
        checks += 1

        # PWA: service worker registrado y activo (es lo que da el modo sin
        # conexión y la instalación en el móvil).
        sw = await page.evaluate(
            """async () => {
                if (!('serviceWorker' in navigator)) return null;
                return await Promise.race([
                    navigator.serviceWorker.ready.then((r) => ({ active: !!r.active })),
                    new Promise((res) => setTimeout(() => res(null), 5000)),
                ]);
            }"""
        )
        assert sw and sw["active"], f"service worker no registrado: {sw!r}"
        checks += 1

        # Flecha abajo (foco en «1 jugador») + Enter: empieza la partida.
        await page.keyboard.press("ArrowDown")
        await page.wait_for_timeout(250)
        await page.keyboard.press("Enter")
        await page.wait_for_timeout(900)

        # Una jugada al centro y la respuesta de la IA: captura de «partida».
        await page.keyboard.press("5")
        await page.wait_for_timeout(1200)
        if captures:
            await shot(page, captures, "web-playing.png")

        # Nueve jugadas de teclado (1..9): la partida termina y queda en historial.
        for digit in "123456789":
            await page.keyboard.press(digit)
            await page.wait_for_timeout(900)
        await page.wait_for_timeout(1500)
        if captures:
            await shot(page, captures, "web-result-es.png")

        hist = await page.evaluate("() => localStorage.getItem('ttt_history')")
        assert hist and len(hist.strip().splitlines()) >= 1, f"historial vacío en localStorage: {hist!r}"
        checks += 1
        # La partida guardada lleva jugadas (formato extendido) para poder
        # repetirla.
        assert " m=" in hist, f"la entrada del historial no guarda jugadas: {hist!r}"
        checks += 1

        # Espejo accesible: el aria-live del HTML anuncia el resultado.
        live = await page.evaluate("() => document.getElementById('ttt-live').textContent")
        assert live.startswith("Resultado:"), f"espejo accesible en español: {live!r}"
        checks += 1

        # «L» cambia el idioma en caliente y el HTML acompaña al canvas.
        await page.keyboard.press("l")
        await page.wait_for_timeout(900)
        lang = await page.evaluate(
            "() => ({ lang: document.documentElement.lang, hint: document.getElementById('ttt-hint').textContent })"
        )
        assert lang["lang"] == "en", f"idioma del HTML: {lang['lang']}"
        assert lang["hint"].startswith("Click"), f"pista en inglés: {lang['hint']!r}"
        checks += 1
        live_en = await page.evaluate("() => document.getElementById('ttt-live').textContent")
        assert live_en.startswith("Result:"), f"espejo accesible en inglés: {live_en!r}"
        checks += 1
        if captures:
            await shot(page, captures, "web-result-en.png")

        # «L» otra vez: portugués (tercer idioma) y de vuelta al español.
        await page.keyboard.press("l")
        await page.wait_for_timeout(900)
        lang_pt = await page.evaluate(
            "() => ({ lang: document.documentElement.lang, hint: document.getElementById('ttt-hint').textContent })"
        )
        assert lang_pt["lang"] == "pt", f"idioma del HTML en portugués: {lang_pt['lang']}"
        assert lang_pt["hint"].startswith("Clica"), f"pista en portugués: {lang_pt['hint']!r}"
        checks += 1
        await page.keyboard.press("l")
        await page.wait_for_timeout(900)
        lang_es = await page.evaluate("() => document.documentElement.lang")
        assert lang_es == "es", f"el ciclo de idioma vuelve al español: {lang_es}"
        checks += 1

        # «V» repite la partida recién terminada; ESC vuelve al resultado.
        await page.keyboard.press("v")
        await page.wait_for_timeout(700)
        await page.keyboard.press("ArrowRight")
        await page.wait_for_timeout(300)
        await page.keyboard.press("Escape")
        await page.wait_for_timeout(500)

        # Al menú (ESC) y a CÓMO JUGAR con «H»; ESC vuelve.
        await page.keyboard.press("Escape")
        await page.wait_for_timeout(600)
        await page.keyboard.press("h")
        await page.wait_for_timeout(700)
        if captures:
            await shot(page, captures, "web-help.png")
        await page.keyboard.press("Escape")
        await page.wait_for_timeout(600)

        # Estadísticas con un clic en el botón inferior derecho (403, 651) y
        # repetición con un clic en la primera fila de últimas partidas.
        await click_logical(page, 403, 651)
        await page.wait_for_timeout(800)
        if captures:
            await shot(page, captures, "web-stats.png")
        await click_logical(page, 280, 527)
        await page.wait_for_timeout(800)
        await page.keyboard.press("ArrowRight")
        await page.keyboard.press("ArrowRight")
        await page.keyboard.press("ArrowRight")
        await page.wait_for_timeout(600)
        if captures:
            await shot(page, captures, "web-replay.png")
        await page.keyboard.press("Escape")
        await page.wait_for_timeout(400)
        await page.keyboard.press("Escape")
        await page.wait_for_timeout(600)

        # Reto diario: tecla «D» en el menú. Se juega hasta llenar el tablero
        # (1-9 dos veces: cada celda libre acaba jugada) y la entrada del
        # historial tiene que llevar la marca de diario.
        await page.keyboard.press("d")
        await page.wait_for_timeout(900)
        for _ in range(2):
            for digit in "123456789":
                await page.keyboard.press(digit)
                await page.wait_for_timeout(650)
        await page.wait_for_timeout(1500)
        hist = await page.evaluate("() => localStorage.getItem('ttt_history')")
        assert hist, "sin historial tras el reto diario"
        lines = [ln for ln in hist.strip().splitlines() if ln.strip()]
        assert any(" d" in ln for ln in lines), f"ninguna entrada marcada como reto diario: {lines[-1]!r}"
        checks += 1

        await browser.close()

    if errors:
        print("Errores de consola:", *errors[:10], sep="\n  ")
    assert not errors, "la consola del navegador reportó errores"
    checks += 1

    # --- E2E visual: comparar las capturas contra las de referencia -----------
    out_dir = captures
    assert out_dir, "sin carpeta de capturas no se puede comparar"
    if update:
        print(f"Referencias guardadas en {out_dir}")
        return 0

    if compare:
        print(f"Comparación visual contra {compare}:")
        worst = 0.0
        changed = []
        for name in SHOTS:
            ref = os.path.join(compare, name)
            got = os.path.join(out_dir, name)
            if not os.path.exists(ref):
                print(f"  Falta la referencia {ref}")
                return 1
            if not os.path.exists(got):
                print(f"  Falta la captura {got}")
                return 1
            mean, bad = compare_images(ref, got)
            worst = max(worst, mean)
            ok = mean <= MAX_MEAN_DIFF and bad <= MAX_BAD_FRAC
            flag = "OK" if ok else "DISTINTA"
            print(f"  {name:22s} dif={mean:5.2f}  píxeles>32: {bad*100:5.2f}%  {flag}")
            if not ok:
                changed.append(name)
                print(f"    la captura nueva está en {got}")
        assert not changed, (
            f"la interfaz cambió en {', '.join(changed)} (diferencia media {worst:.2f}). "
            "Si el cambio es intencionado, regenera las referencias: "
            "python3 tools/web_smoke.py --update-screenshots"
        )
        checks += 1

    print(f"WEB OK: {checks} comprobaciones (canvas, PWA, partida, diario, repetición, "
          f"historial, idioma, consola)")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Prueba de humo y E2E visual del build web (WebAssembly)")
    parser.add_argument("--web-dir", default="build/web", help="carpeta con index.html + index.js + index.wasm")
    parser.add_argument("--screenshots", default=None, help="carpeta donde guardar capturas (opcional)")
    parser.add_argument("--compare", default=None,
                        help="carpeta con las capturas de referencia (por defecto screenshots/web)")
    parser.add_argument("--update-screenshots", action="store_true",
                        help="(re)genera las referencias en --screenshots o screenshots/web y no compara")
    args = parser.parse_args()

    import tempfile

    url, httpd = serve(args.web_dir)
    tmp_dir = None
    try:
        if args.update_screenshots:
            out = args.screenshots or REF_DIR
            os.makedirs(out, exist_ok=True)
            return asyncio.run(run(url, out, None, True))
        # En modo comparación las capturas van a una carpeta temporal (salvo
        # que se pida --screenshots para guardarlas a la vista).
        out = args.screenshots
        if out is None:
            tmp_dir = tempfile.mkdtemp(prefix="ttt-e2e-")
            out = tmp_dir
        else:
            os.makedirs(out, exist_ok=True)
        return asyncio.run(run(url, out, args.compare or REF_DIR, False))
    finally:
        httpd.shutdown()
        if tmp_dir:
            import shutil
            shutil.rmtree(tmp_dir, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())