#!/usr/bin/env python3
"""Mide el arranque de la versión web: cuánto pesa lo que se descarga y
cuánto tarda en verse el primer fotograma.

Uso (después de compilar la web):

    python3 tools/medir_web.py [--web-dir build/web] [--veces 3]

Levanta un servidor local, abre la página en Chromium headless (SwiftShader,
igual que web_smoke.py) y espera a que el juego presente su primer fotograma:
apps/web/src/main.cpp guarda el instante en `window.TTT_first_frame_ms`
(performance.now() del primer frame dibujado).

Reporta dos cosas:
  · el tamaño de lo que se descarga para arrancar (index.html + index.js +
    index.wasm; los iconos de la PWA van aparte y solo los pide el navegador
    cuando se instala la aplicación);
  · los milisegundos que pasan desde que empieza la carga hasta ese primer
    fotograma, en varias pasadas (cada una con la caché vacía).

No compara contra ninguna referencia: es una medida para ver tendencias al
cambiar las opciones de compilación (-Oz, -sENVIRONMENT=web, ...).
"""

import argparse
import asyncio
import os
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import web_smoke  # noqa: E402  (servidor local y lanzamiento de Chromium)

# Lo que se descarga para enseñar el primer fotograma.
PESOS = ["index.html", "index.js", "index.wasm"]


def tamanos(web_dir: str) -> list[tuple[str, int]]:
    filas = []
    for nombre in PESOS:
        ruta = os.path.join(web_dir, nombre)
        if os.path.exists(ruta):
            filas.append((nombre, os.path.getsize(ruta)))
    return filas


async def medir(url: str, veces: int) -> list[float]:
    """Milisegundos hasta el primer fotograma de cada pasada."""
    from playwright.async_api import async_playwright

    valores = []
    async with async_playwright() as pw:
        navegador = await pw.chromium.launch(
            args=["--use-gl=swiftshader", "--enable-unsafe-swiftshader"]
        )
        for _ in range(veces):
            # Contexto nuevo en cada pasada: la caché no cuela.
            contexto = await navegador.new_context(viewport={"width": 700, "height": 1100})
            pagina = await contexto.new_page()
            await pagina.goto(url, wait_until="load")
            await pagina.wait_for_function("() => (window.TTT_first_frame_ms || 0) > 0",
                                           timeout=30000)
            valor = await pagina.evaluate("() => window.TTT_first_frame_ms")
            valores.append(float(valor))
            await contexto.close()
        await navegador.close()
    return valores


def main() -> int:
    parser = argparse.ArgumentParser(description="Mide peso y primer fotograma de la web")
    parser.add_argument("--web-dir", default=os.path.join("build", "web"),
                        help="carpeta con index.html + index.js + index.wasm")
    parser.add_argument("--veces", type=int, default=3, help="pasadas de medición (por defecto 3)")
    args = parser.parse_args()

    if not os.path.exists(os.path.join(args.web_dir, "index.html")):
        print(f"No existe {os.path.join(args.web_dir, 'index.html')}: compila primero la web")
        return 2

    filas = tamanos(args.web_dir)
    print(f"Peso de lo que se descarga ({args.web_dir}):")
    total = 0
    for nombre, tam in filas:
        total += tam
        print(f"  {nombre:12s} {tam:>8d} bytes  {tam / 1024:7.1f} KB")
    print(f"  {'TOTAL':12s} {total:>8d} bytes  {total / 1024:7.1f} KB")

    url, httpd = web_smoke.serve(args.web_dir)
    try:
        valores = asyncio.run(medir(url, max(1, args.veces)))
    finally:
        httpd.shutdown()

    print("Milisegundos hasta el primer fotograma (caché vacía en cada pasada):")
    for i, v in enumerate(valores, start=1):
        print(f"  pasada {i}: {v:7.1f} ms")
    if len(valores) > 1:
        print(f"  mediana: {statistics.median(valores):.1f} ms · mínimo: {min(valores):.1f} ms")
    return 0


if __name__ == "__main__":
    sys.exit(main())