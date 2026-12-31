#!/usr/bin/env python3
"""Prueba de humo del frontend web (WebAssembly) en un Chromium headless.

Sirve build/web por HTTP, abre la página en Chromium (Playwright), juega una
partida con el teclado, cambia el idioma con «L» y comprueba que el juego y el
HTML de la página están vivos:

  · el canvas tiene el tamaño lógico del juego (560x780),
  · una partida completa deja su entrada en localStorage (ttt_history),
  · la tecla «L» cambia el idioma del canvas y el texto de la página.

Uso:
    python3 tools/web_smoke.py [--web-dir build/web] [--screenshots DIR]

Requiere: pip install playwright && python3 -m playwright install chromium
(Si no está instalado, el script lo explica y termina con código 2.)
"""

import argparse
import asyncio
import functools
import http.server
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


async def run(url: str, captures: str | None) -> int:
    """Recorre la página en Chromium y devuelve 0 si todo cuadra."""
    checks = 0
    errors = []
    async with async_playwright() as pw:
        browser = await pw.chromium.launch(args=["--use-gl=swiftshader", "--enable-unsafe-swiftshader"])
        page = await browser.new_page(viewport={"width": 700, "height": 900})
        page.on("pageerror", lambda e: errors.append(f"pageerror: {e}"))
        page.on("console", lambda m: errors.append(f"console: {m.text}") if m.type == "error" and "audio" not in m.text.lower() else None)

        await page.goto(url, wait_until="load")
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
            await page.screenshot(path=f"{captures}/web-menu-es.png")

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

        # Nueve jugadas de teclado (1..9): la partida termina y queda en historial.
        for digit in "123456789":
            await page.keyboard.press(digit)
            await page.wait_for_timeout(900)
        await page.wait_for_timeout(1500)
        if captures:
            await page.screenshot(path=f"{captures}/web-result-es.png")

        hist = await page.evaluate("() => localStorage.getItem('ttt_history')")
        assert hist and len(hist.strip().splitlines()) >= 1, f"historial vacío en localStorage: {hist!r}"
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
        if captures:
            await page.screenshot(path=f"{captures}/web-result-en.png")

        await browser.close()

    if errors:
        print("Errores de consola:", *errors[:10], sep="\n  ")
    assert not errors, "la consola del navegador reportó errores"
    checks += 1
    print(f"WEB OK: {checks} comprobaciones (canvas, PWA, partida, historial, idioma, consola)")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Prueba de humo del build web (WebAssembly)")
    parser.add_argument("--web-dir", default="build/web", help="carpeta con index.html + index.js + index.wasm")
    parser.add_argument("--screenshots", default=None, help="carpeta donde guardar capturas (opcional)")
    args = parser.parse_args()

    url, httpd = serve(args.web_dir)
    try:
        return asyncio.run(run(url, args.screenshots))
    finally:
        httpd.shutdown()


if __name__ == "__main__":
    sys.exit(main())