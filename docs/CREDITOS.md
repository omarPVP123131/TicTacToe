# Créditos y autoría

Este proyecto nace como **reescritura modular** del juego original de Leonardo.
Conviene que quede escrito con precisión: **quién escribió qué** y **bajo qué
licencia**.

## Personas

| Persona | Papel en este repositorio | Qué escribió |
|---|---|---|
| **Leonardo** · [github.com/Leonardo-dev02](https://github.com/Leonardo-dev02) | **Autor original del juego** (repositorio `Leonardo-dev02/Tic-tac-toe-cpp`) | El juego original de `main`: `main.cpp` (un solo archivo de ~250 líneas: reglas 3×3, turnos y dibujo en consola) y el `README.md` inicial. |
| **Omar Palomares Velasco** · [github.com/omarPVP123131](https://github.com/omarPVP123131) | **Autor de esta reescritura y de este repositorio** | Todo el contenido de este repositorio: 9 librerías (`domain`, `rng`, `ai`, `game`, `record`, `sound`, `stats`, `net`, `i18n`), los tres frontends (`console`, `sdl`, `web`), las 11 suites de pruebas, los tres workflows de CI, los paquetes (`CPack`/`install()`), las herramientas (`scripts/run.sh`, `tools/cobertura.py`, `tools/web_smoke.py`), la documentación (`README.md`, `README.es.md`, `PLAN`, `CHANGELOG`, `docs/*`, `CONTRIBUTING`) y las capturas. |

## Qué es de quién

- El **código original** (`main.cpp` de `Leonardo-dev02/Tic-tac-toe-cpp`) es de
  Leonardo y sigue siéndolo. **No se reutiliza ni una línea** en este
  repositorio: la reescritura es código nuevo, con otra arquitectura (9
  librerías, tres frontends, interfaz vectorial), y no copia el archivo original.
- Lo que se comparte es la **idea del juego** (tres en raya con N×N y K en línea)
  y el nombre del producto, «Tres en Raya»: las reglas de un juego no son de
  nadie en particular.
- Los **commits de este repositorio** están firmados por `omarPVP123131`
  (`119919033+omarPVP123131@users.noreply.github.com`): el histórico de git es la
  prueba de autoría de la reescritura.
- La **licencia es MIT** y es de Omar sobre su código; el juego original se
  menciona como origen y atribución. No hay licencia compartida porque no hay
  código compartido.

## La puerta abierta al proyecto original

La reescritura se hizo primero como **contribución** al repositorio original:
existe una rama con 12 commits sobre `main` (`rewrite/modular-v2`) que se puede
ofrecer como *pull request* a `Leonardo-dev02/Tic-tac-toe-cpp` si su autor la
quiere. Esa rama mantiene la licencia conjunta y el reparto «autor original /
autor de la reescritura»; este repositorio es la versión publicada como
proyecto propio.

## Cómo se reconoce en el trabajo diario

- En este repositorio: esta sección y el [README](README.md).
- En el **portafolio** de cada persona: se enlaza el repositorio y se indica el
  papel («reescritura modular» / «autor original»), sin apropiarse del trabajo
  del otro.
- En el **CV**: como *proyecto propio* con la atribución al original, o como
  *contribución open source* si se ofrece al repositorio original.

## Añadir un crédito nuevo

Cualquier persona que aporte código, documentación o diseño se añade aquí, con
su nombre, su enlace de GitHub y lo que aportó. No hace falta cambiar la
licencia: basta con nombrar la aportación.