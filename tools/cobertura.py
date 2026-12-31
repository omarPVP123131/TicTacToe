#!/usr/bin/env python3
"""Mide la cobertura de pruebas con gcov (sin dependencias externas).

Uso:
    python3 tools/cobertura.py build

Recorre los `.gcno` que dejó la compilación con `--coverage`, ejecuta `gcov`
sobre cada uno y resume cuántas líneas ejecutables cubren las pruebas, por
módulo y en total. Solo cuenta código del proyecto (libs/ y apps/sdl/src):
los ficheros de tests y las cabeceras del sistema quedan fuera.
"""

from __future__ import annotations

import collections
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

# Directorios del proyecto que cuentan para la cobertura.
WANTED = ("libs/", "apps/sdl/src/", "apps/console/src/")


def project_root(build: pathlib.Path) -> pathlib.Path:
    """Directorio del proyecto según la caché de CMake (o el padre de build)."""
    cache = build / "CMakeCache.txt"
    if cache.exists():
        for line in cache.read_text(errors="replace").splitlines():
            if line.startswith("CMAKE_HOME_DIRECTORY:"):
                return pathlib.Path(line.split("=", 1)[1].strip())
    return build.parent


def source_of(gcno: pathlib.Path, build: pathlib.Path, root: pathlib.Path) -> pathlib.Path | None:
    """Deriva el .cpp original a partir de la ruta del .gcno que deja CMake.

    Ejemplo: build/libs/domain/CMakeFiles/domain.dir/src/board.cpp.gcno
             -> <raíz>/libs/domain/src/board.cpp
    """
    parts = gcno.parts
    prefix = parts[len(build.parts):]
    for i, part in enumerate(prefix):
        if part == "CMakeFiles" and i + 2 < len(prefix):
            target_dir = prefix[i + 1]
            if not target_dir.endswith(".dir"):
                continue
            tail = list(prefix[i + 2:])
            if tail and tail[0] == "__":
                # CMake marca con "__" los fuentes que están fuera del árbol de
                # compilación (p. ej. los que comparten un test y la aplicación):
                # la ruta empieza en la raíz del proyecto.
                return root / pathlib.Path(*tail[1:]).with_suffix("")
            rel = pathlib.Path(*prefix[:i]) / pathlib.Path(*tail).with_suffix("")
            return root / rel
    return None


def parse_gcov(path: pathlib.Path) -> tuple[str | None, int, int]:
    """Cuenta líneas ejecutadas y no ejecutadas de un fichero .gcov."""
    source: str | None = None
    covered = 0
    missed = 0
    for line in path.read_text(errors="replace").splitlines():
        if line.startswith("        -:") or line.startswith("        -:    0:Source:"):
            if "Source:" in line:
                source = line.split("Source:", 1)[1].strip()
            continue
        m = re.match(r"^\s*([0-9]+|#####|=====|-):\s*[0-9]+:", line)
        if not m:
            continue
        count = m.group(1)
        if count == "-":
            continue
        if count.isdigit():
            covered += 1
        else:
            missed += 1
    return source, covered, missed


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__)
        return 2
    build = pathlib.Path(sys.argv[1]).resolve()
    if not build.is_dir():
        print(f"no existe el directorio de compilación: {build}")
        return 2
    if shutil.which("gcov") is None:
        print("gcov no está instalado")
        return 2

    gcnos = sorted(build.rglob("*.gcno"))
    if not gcnos:
        print("no hay ficheros .gcno: compila con --coverage antes de medir")
        return 1

    root = project_root(build)
    per_file: dict[str, list[int]] = collections.defaultdict(lambda: [0, 0])
    measured = 0
    with tempfile.TemporaryDirectory() as tmp:
        for gcno in gcnos:
            src = source_of(gcno, build, root)
            if src is None or not src.exists():
                continue
            rel = str(src)
            if not any(part in rel for part in ("/libs/", "/apps/sdl/src/", "/apps/console/src/")):
                continue
            subprocess.run(["gcov", "-o", str(gcno), str(src)], cwd=tmp,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            measured += 1

        total_cov = total_missed = 0
        rows = []
        for gcov_file in sorted(pathlib.Path(tmp).glob("*.gcov")):
            source, covered, missed = parse_gcov(gcov_file)
            if not source:
                continue
            if not any(part in source for part in ("/libs/", "/apps/sdl/src/", "/apps/console/src/")):
                continue
            key = source.replace(str(root) + "/", "")
            per_file[key][0] += covered
            per_file[key][1] += missed
            total_cov += covered
            total_missed += missed

    # Resumen por módulo (los tres primeros segmentos de la ruta).
    per_module: dict[str, list[int]] = collections.defaultdict(lambda: [0, 0])
    for path, (cov, miss) in per_file.items():
        module = "/".join(path.split("/")[:2]) or path
        per_module[module][0] += cov
        per_module[module][1] += miss

    print(f"== Cobertura ({measured} ficheros .gcno medidos) ==")
    for module in sorted(per_module):
        cov, miss = per_module[module]
        total = cov + miss
        pct = 100.0 * cov / total if total else 0.0
        print(f"  {module:<28} {cov:>5} / {total:<5} {pct:5.1f}%")
    total = total_cov + total_missed
    pct = 100.0 * total_cov / total if total else 0.0
    print(f"  {'TOTAL':<28} {total_cov:>5} / {total:<5} {pct:5.1f}%")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())