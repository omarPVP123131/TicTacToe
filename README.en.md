# Tres en Raya (Tic-Tac-Toe) — C++17 + SDL2

[![CI](https://github.com/omarPVP123131/TicTacToe/actions/workflows/ci.yml/badge.svg)](https://github.com/omarPVP123131/TicTacToe/actions/workflows/ci.yml)
[![Web](https://github.com/omarPVP123131/TicTacToe/actions/workflows/web.yml/badge.svg)](https://github.com/omarPVP123131/TicTacToe/actions/workflows/web.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](LICENSE)

A tic-tac-toe game on an **N×N board with K in a row**, built with a **modular
per-library architecture** (like Rust crates): every module has a single
responsibility, nothing is monolithic. Three AI levels (including an
**unbeatable** alpha-beta minimax), **serverless LAN multiplayer** (two
instances over UDP), a full **settings screen** (theme, background, animations,
quality, board N×N/K, sound, **Spanish/English language**) and three frontends:
**console**, **SDL2** and **WebAssembly**. The graphical version is playable end
to end with mouse or keyboard: menu, game with scoreboard, result screen with
rematch, statistics and animations.
Designed for **byte-for-byte reproducibility**: the same seed produces the same
game on any machine.

![Main menu](screenshots/menu.png)

| | |
|---|---|
| ![Game](screenshots/playing.png) | ![Result](screenshots/result.png) |
| ![Statistics](screenshots/stats.png) | ![Settings](screenshots/settings.png) |
| ![LAN online](screenshots/online.png) | ![5×5 with K=5](screenshots/playing_5x5.png) |
| ![Menu in English](screenshots/menu_en.png) | ![Settings in English](screenshots/settings_en.png) |
| ![Replay](screenshots/replay.png) | ![How to play](screenshots/help.png) |
| ![Puzzle with hint](screenshots/pista.png) | ![Stats: by mode and calendar](screenshots/stats2.png) |
| ![Menu with "resume"](screenshots/menu_continuar.png) | ![Share result](screenshots/share.png) |
| ![Statistics: achievements](screenshots/stats3.png) | ![Settings in Portuguese](screenshots/settings_pt.png) |
| ![Large text](screenshots/texto_grande.png) | |

16:9 window (letterbox, 560×780 scene scaled without distortion):

![16:9 window](screenshots/ventana_16x9.png)

> Español → [`README.md`](README.md)

## Features

- **N×N board with K in a row** (`3×3·K3`, `4×4·K4`, `5×5·K4`, `5×5·K5`): the
  domain generalises the rules and the AI (exact minimax on 3×3, depth-limited
  search + evaluation on larger boards).
- **Three AI levels**: Easy, Normal (wins/blocks) and **Unbeatable** (minimax
  with **alpha-beta** pruning, node counter visible on screen).
- **LAN multiplayer without a server**: two instances find each other over UDP
  broadcast (or join directly with `--join IP`), play their game and say goodbye
  with `BYE`. The protocol is reliable even though UDP is not: every move
  carries a sequence number and is retransmitted until its `ACK` arrives; if the
  peer drops or restarts, the game **reconnects automatically** (see
  [Playing over LAN](#playing-over-lan)).
- **Language switch (Spanish / English / Portuguese)**: every UI string lives
  in the `i18n` library (a key table, 293 entries × 3 languages) and changes
  **at runtime** without restarting: with the `ES/EN/PT` corner button, the
  **LANGUAGE** row in settings (three pills) or the `L` key, which cycles
  Spanish → English → Portuguese. The web page (title, hint, footer and `lang`)
  follows too, and so does the console (option `5`). The language is saved in
  `configuracion.txt` and can be set from the command line
  (`--language en`, `--language pt`).
- **Graphics settings** inside the UI: theme (dark / light / retro /
  **contrast**), animated
  background, animations, quality (normal or **high with 2× supersampling**), AI
  node counter, sound, board size, K, **language** and **text size** (normal or
  **large**). Changes apply instantly and are saved to `configuracion.txt`.
- **100% vector UI** (not a single bitmap): own stroke font (no SDL_ttf), stroke
  icons, rounded buttons and pills, neon glows, gradients, confetti and shake on
  win, plus new animated effects — **light sweep** along card edges, **pulsing
  hover halos**, **staggered cell reveal**, four-point **sparkles**, dotted
  orbits, vignette and a spark running along the winning line — drawn in batches
  with `SDL_RenderGeometry`.
- **Undo** a move: `DESHACER` button or the `Z` key (`game::Session::undo()`).
- **Pause**: `P` key, the pause button in the top bar or `ESC` (which resumes
  instead of leaving). While paused you cannot play and the machine does not
  move.
- **How to play**: screen with rules, modes, shortcuts and web notes; open it
  with the `?` button in the menu or with `H` (or `F1`).
- **Keyboard shortcuts**: `1-9` and arrows + `Enter` (play), `Z` undo, `N` new,
  `P` pause, `V` replay, `R` rematch, `L` language, `T` theme, `D` daily
  challenge, `P` daily puzzle, `A` AI vs AI, `C` share result (or **resume** the
  saved game, in the menu), `O` free puzzle, `Y` yesterday's puzzle, `H` help
  (or the puzzle **hint**, in a game), `E` export the board as SVG, `ESC` menu.
- **Accessibility and reduced motion**: the UI honours the system's
  `prefers-reduced-motion` (sweeps, confetti, bounce and the drifting
  background are switched off; state changes stay instant), vibrates on mobile
  when placing a mark and on winning (touch devices only, with sound enabled)
  and has a **high-contrast theme** (black and white with the blue/amber pair,
  distinguishable with colour blindness, no mid tones). A **large text** setting
  scales the vector font ×1.2 in buttons, labels and paragraphs (headlines do not
  grow, and text that no longer fits its slot shrinks or wraps onto more lines,
  so nothing is clipped). On the web, an
  `aria-live` region narrates the game state (turn, last move, pause, result)
  for screen readers.
- **History and statistics** per level in `historial.txt` (`stats` library),
  shown on the **three-page** `ESTADISTICAS` screen (header arrows, or `<` `>` +
  `Enter`, cycle through the pages): page one has win bars per level, totals,
  daily streak, today's puzzle status and a **7-day activity mini-chart** with
  one bar per day; page two summarises games **by mode** (AI, daily challenge,
  puzzle) and draws a **28-day calendar**; page three lists the **achievements**:
  thirteen goals (first win, ten wins, win on Normal and on Invincible, draw with
  the Invincible, daily challenge, 3- and 7-day streaks, 1 and 5 puzzles, a 5×5
  board, all three levels and 50 games) with their tick, description and
  progress `3/10`. They are derived from the history alone
  (`stats::evaluate_achievements`, a pure function, no new files). The same
  screen holds `BORRAR` (clear history, with confirmation) and the recent-games
  list you can replay.
- **Daily challenge**: one puzzle per day, **the same for everyone**: 3×3
  board and Normal AI seeded from the date (FNV-1a), so the AI's replies repeat
  too. Winning it extends the **daily streak** shown on the `ESTADISTICAS`
  screen (menu card `RETO DIARIO`, or the `D` key).
- **AI vs AI (spectator mode)**: both marks are played by the machine, to watch
  the AI play or for automated tests (`--espectador --rondas N` on desktop).
  Those games do not count towards the statistics.
- **Daily puzzle**: a different kind of challenge: a 3×3 position with a
  **forced win in 1 or 2 moves**, the same for everyone (seed derived from the
  date). `ai::daily_puzzle` finds it with exhaustive search; you play it from
  the sixth menu card or with `P` against the Normal AI, and the rematch
  repeats the same position. The menu and `ESTADISTICAS` say whether today's
  puzzle is solved, open or failed. The `PISTA` button (or `H`) rings the
  solution cell, `O` opens a **free puzzle** with a random seed and `Y`
  **yesterday's puzzle**; neither counts for today's.
- **Shareable result**: on the result screen of the daily challenge or puzzle,
  the `COMPARTIR` button (or `C`) opens a panel with the text ready to paste —
  game, kind, date, result, moves, level and the mark sequence — and copies it
  to the clipboard. On the web it first tries the **system share sheet**
  (`navigator.share`); if the browser lacks it or the sheet is cancelled, it
  falls back to the clipboard (and if that fails too, the text stays on screen).
- **Save & resume**: the game in progress is written to `partida.txt` after
  every move and the menu offers **CONTINUAR** (key `C`) to pick it up again
  with the same board, score, mode and seed. On load the moves are replayed on
  a fresh board to check they are legal and that the game is not over; a corrupt
  file is ignored. On the web it lives in `localStorage`, so a reload does not
  lose the game.
- **Demo mode**: if the menu is left untouched for 12 s, the AI plays against
  itself full screen; any key, click or tap closes it and returns to the menu
  exactly as it was.
- **Game replay**: every history entry also stores its moves; from the
  `ESTADISTICAS` screen (click a game) or with the `V` key on the result screen
  you can **watch the game again move by move** (◀ ▶ buttons, auto-play with
  `SPACE`).
- **Sound** with a built-in synthesiser (`libs/sound/`): `tick`, `click`,
  `victory` and `draw`, no SDL_mixer and no external files. Mute button.
- **Keyboard accessibility** (arrows + Enter, shortcuts 1-9 / N / Z) and mouse.
- **Resizable window**: the scene is drawn in a logical 560×780 space and scaled
  with letterbox (black bars) to any size without distortion; the mouse is mapped
  back to logical coordinates. It also works on browser canvases of any aspect
  ratio.
- **Browser persistence**: settings and history are saved in `localStorage`
  (same text files as on desktop).
- **Byte-for-byte reproducibility** (same seed = same game).

## Language (Spanish / English / Portuguese)

Every UI string comes from the `i18n` library (one key table, one entry per
language): `i18n::t("menu.level")` returns `NIVEL`, `LEVEL` or `NÍVEL` depending
on the active language. It changes **at runtime**:

- `ES` / `EN` / `PT` corner button (menu and game).
- **IDIOMA** row in settings (three pills).
- `L` key on any screen: cycles Spanish → English → Portuguese.
- Console: menu option `5`.

The language is saved in `configuracion.txt` (`language=0|1|2`), reloaded at
startup and can be set from the command line (`--idioma es|en|pt`). The web page
(title, hint, footer and `lang` attribute) follows the same language.

Adding a new string means adding one `Entry{key, spanish, english, portuguese}`
row in `libs/i18n/src/i18n.cpp` and using the key in `view.cpp`, `app.cpp`,
`netplay.cpp` or the console; `test_i18n` fails if any key lacks text in any of
the three languages.

> `configuracion.txt` keys are in English (`theme`, `background`, `animations`,
> `quality`, `nodes`, `sound`, `board`, `k`, `level`, `language`, `texto`). The old
> Spanish keys (`tema`, `fondo`, `animaciones`, `calidad`, `nodos`, `sonido`,
> `tablero`, `nivel`, `idioma`) are still read for compatibility.

## Project layout (organised by responsibility)

```
TicTacToe/
├── CMakeLists.txt              root workspace: pulls every library and app together
├── libs/                       LIBRARIES (domain modules, no I/O)
│   ├── domain/                pure rules (N×N board with K) → depends on nothing
│   ├── rng/                   deterministic randomness      → depends on nothing
│   ├── ai/                    AI / minimax                 → domain + rng
│   ├── game/                  game session                 → domain + ai
│   ├── record/                binary serialisation         → domain + ai + game
│   ├── sound/                 fx synthesiser (WAV)         → depends on nothing
│   ├── stats/                 history + statistics         → domain + ai
│   ├── net/                   LAN UDP (discovery)          → depends on nothing
│   └── i18n/                  ES/EN strings + active locale → depends on nothing
│       Each library has:
│       ├── CMakeLists.txt
│       ├── include/<lib>/*.hpp   public API (what others see)
│       └── src/*.cpp             implementation (private)
├── apps/                       FRONTENDS (executables, consume libraries)
│   ├── console/               terminal UI  (tresenraya_console [N] [K])
│   ├── sdl/                   SDL2 graphical UI: ui.hpp (model), font/gfx
│   │                          (stroke font + vector drawing), view (scenes),
│   │                          app (controller), netplay (network), viewport
│   │                          (scale/letterbox), main (shell)
│   └── web/                   WebAssembly build: same controller and drawing
├── tests/                      one test suite per library
├── docs/                       documentation (in Spanish)
│   ├── ARQUITECTURA.md        architecture and dependencies
│   ├── DECISIONES.md          ADRs: why it is built this way (+ mermaid diagrams)
│   ├── REPRODUCIBILIDAD.md    own PRNG, fingerprint, record format
│   ├── GUIAS.md               build, test, branch workflow, definition of done
├── scripts/run.sh             build and run in one command (sdl|console|test|web)
├── tools/cobertura.py         gcov coverage (no lcov)
├── tools/web_smoke.py         headless Chromium smoke test for the web build
├── .github/workflows/         ci.yml (gcc/clang, SDL2, netplay, ASan/UBSan, coverage, Windows)
│                              binarios.yml (Linux + Windows → artefacts and Releases)
│                              web.yml (Emscripten → GitHub Pages + web artefact)
├── PLAN.md                    roadmap by milestones (Spanish)
├── CONTRIBUTING.md            how to contribute (Spanish)
├── LICENSE                    MIT
└── screenshots/                  real screenshots of the game (PNG)
```

The golden rule: **no library performs I/O** and each module depends only on what
it needs. Changing the graphics frontend does not touch a single line of rules.
See [`docs/ARQUITECTURA.md`](docs/ARQUITECTURA.md) (Spanish).

## Building

### Console (fastest, no dependencies)

```bash
g++ -std=c++17 -O2 -Ilibs/domain/include -Ilibs/rng/include \
    -Ilibs/ai/include -Ilibs/game/include -Ilibs/record/include -Ilibs/i18n/include \
    apps/console/src/main.cpp \
    libs/domain/src/board.cpp libs/rng/src/random.cpp \
    libs/ai/src/engine.cpp libs/game/src/session.cpp libs/record/src/serializer.cpp \
    libs/i18n/src/i18n.cpp \
    -o tresenraya
./tresenraya
```

### With CMake (every library + apps + tests)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

### Graphical version (SDL2)

```bash
sudo apt-get install -y libsdl2-dev   # Debian/Ubuntu/Codespaces
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/apps/sdl/tresenraya_sdl
```

> On machines without the system package, if you built SDL2 from source, point
> at its path: `SDL2_STATIC_DIR=/path/to/build cmake -S . -B build`.

### Install and run

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j4
cmake --install build --prefix ~/.local   # binaries in ~/.local/bin + docs
cpack --config build/CPackConfig.cmake    # source package .zip/.tar.gz
```

Or in a single command: `scripts/run.sh` (builds and opens the game),
`scripts/run.sh test`, `scripts/run.sh console`, `scripts/run.sh web`.

### Headless capture (for CI and visual tests)

```bash
# States: menu, resume, playing, result, stats, stats2, settings, online,
#           replay, help, paused, spectator, puzzle, hint, share, attract
#           (+ theme 0|1|2|3)
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp menu
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp result 2   # retro theme
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp menu 0 --ventana 1280 720   # 16:9
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp playing 0 --calidad 1      # 2x
SDL_VIDEODRIVER=dummy SDL_RENDER_DRIVER=software \
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp menu 0 --idioma en         # in English
  ./build/apps/sdl/tresenraya_sdl --captura captura.bmp menu 0 --texto grande      # large text
```

Options accept their Spanish **or English** names (`--captura|--capture`,
`--tema|--theme`, `--tablero|--board`, `--puerto|--port`, `--unir|--join`,
`--autopiloto|--autopilot`, `--rondas|--rounds`, `--idioma|--language`,
`--calidad|--quality`, `--ventana|--window`, `--sin-config|--no-config`,
`--exportar|--export`).

`--exportar file.csv` dumps the history as CSV without opening a window (one row
per game: date, result, level, winner, mode and moves):

```bash
./build/apps/sdl/tresenraya_sdl --exportar history.csv
```

### Playing over LAN

No server: each instance opens a UDP socket and the two find each other by
broadcast (or one joins the other with `--join`). The higher id plays **X** and
opens the round; moves travel as `MOVE` and `BYE` is sent on exit.

The protocol (v2, 16 bytes) is **reliable even though UDP is not**: every move
carries a sequence number and is retransmitted every 400 ms until its `ACK`
arrives (max 5 retries); a duplicated move is not applied twice; each instance
carries a **random session** to detect that the peer restarted, and if the peer
stops answering for 3 s the game looks for a new opponent without closing the
socket (reconnection is automatic). See `docs/DECISIONES.md` (ADR-08).

```bash
# Terminal 1 (host, listening on port 37777)
./build/apps/sdl/tresenraya_sdl

# Terminal 2 (joins terminal 1's IP; on the same machine: 127.0.0.1)
./build/apps/sdl/tresenraya_sdl --unir 192.168.1.20 --puerto 37778
```

- On the same machine (or in CI) each instance needs a **different port**:
  `--puerto 37777` and `--puerto 37778 --unir 127.0.0.1`.
- `--autopiloto` makes an instance play by itself against another (end-to-end
  automated test, see `ci.yml`).
- If broadcast is blocked on your network, `--unir IP` sends the `HELLO` packet
  straight to that address.
- In the **browser** there are no UDP sockets: online mode says so and does not
  apply.

## Ready-to-play binaries (no build needed)

Every CI run leaves two ready-to-use packages, each with its SHA-256:

| Platform | File | How to play |
|---|---|---|
| Linux x86_64 | `tresenraya-2.7.0-linux-x86_64.tar.gz` | `tar xzf … && ./instalar.sh` (or `./tresenraya_sdl`) |
| Windows x86_64 | `tresenraya-2.7.0-windows-x86_64.zip` | unzip and run `tresenraya_sdl.exe` |

- **Download**: **Actions** tab → latest run → *Artifacts* →
  `binarios-linux-x86_64` / `binarios-windows-x86_64` (the web build is
  `web-jugable`).
- **Releases**: pushing a `v*` tag (e.g. `v2.7.0`) makes
  `.github/workflows/binarios.yml` create a **Release** with both binaries
  attached: <https://github.com/omarPVP123131/TicTacToe/releases>.
- Each package carries `tresenraya_sdl`, `tresenraya_console` and `doc/` with
  `README.md`, `LICENSE`, `CHANGELOG.md`, `CONTRIBUTING.md`, `PLAN.md` and the
  four documents (architecture, guides, decisions, reproducibility). The Linux
  one adds `instalar.sh` (per-user install, no root: binary in `~/.local/bin`,
  menu entry and icon in `~/.local/share/...`), `LEEME.txt` and `share/` with the
  `.desktop` file and the icon.
- Integrity: `sha256sum -c *.sha256` (Linux) or
  `Get-FileHash … -Algorithm SHA256` (Windows).
- The binaries embed **static** SDL2 (and on Linux also static `libstdc++` and
  `libgcc`): no SDL2 install and no dependencies to fetch.
- The Linux binary is built **inside Ubuntu 22.04** (glibc 2.35) by
  `scripts/build-linux-portable.sh`, so it runs on Ubuntu 22.04+, Debian 12+,
  Fedora 36+… with nothing to install (just the desktop's X11/audio libraries).
  Building it on the GitHub runner (Ubuntu 26.04, glibc 2.43) produced a
  binary that would not start on Ubuntu 22.04/24.04.

## Tests

```bash
ctest --test-dir build --output-on-failure
```

12 suites: `domain` (N×N-K rules), `rng` (determinism), `ai` (unbeatable +
alpha-beta and puzzle generator), `game` (turns/undo), `record` (byte for byte +
checksum), `stats` (history, statistics and the 7-day window), `sound` (valid
and deterministic WAV), `net` (packets + UDP loopback), `netplay` (two real
processes play a game over UDP + deterministic fake-clock scenario: ACK, retry,
dedup, timeout and reconnect), `i18n` (runtime language switch and complete keys
in all three languages), **`fuzz`** (properties of the `record` and `net` decoders
with junk bytes: random, truncated, with a recomputed checksum, with extra bytes
and with single bits flipped; no window, runs under ASan) and `flujo` (the whole
controller: game against the AI, undo, rematch, statistics, settings round trip,
language, puzzle, share, demo mode, mouse/keyboard, window geometry, large text
and achievements; only when SDL2 is available). **22 139 checks** in total
(17 753 of them from the fuzz suite).

The web build adds its own headless Chromium test (`tools/web_smoke.py`): PWA
(manifest and service worker), a full game, the daily challenge, the replay and
the language switch; plus a **visual E2E test** that compares 7 deterministic
captures (`?e2e=1` freezes the animation clock) against `screenshots/web/`.

Coverage is measured with `python3 tools/cobertura.py build` (gcov, no lcov).

## CI

Six jobs in `.github/workflows/ci.yml`: `motor-y-consola` (g++ and clang++ with
`-Werror` + console with runtime language switch), `grafico` (Linux + SDL2: 23
capture states in Spanish, English and Portuguese, 16:9, high quality and large
text, **21 of them compared against `screenshots/`** so a blank, misaligned or
clipped screen turns the run red, `ctest`,
**netplay with two real instances** and reproducibility), `windows` (**MSVC** +
static SDL2, `libs/net` with Winsock2, headless capture), `sanitizadores`
(**ASan + UBSan**), `cobertura` (gcov) and `determinismo` (identical object
files across builds). The web is built and deployed by `web.yml`. And
`.github/workflows/binarios.yml` builds and packages the **ready-to-play
binaries** for Linux and Windows (see the section above).

### Windows

The game builds with **MSVC** (Visual Studio 2022, available on
`windows-latest`):

```powershell
git clone --depth 1 --branch release-2.30.9 https://github.com/libsdl-org/SDL.git SDL2-2.30.9
cd SDL2-2.30.9; cmake -S . -B build -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF
cmake --build build --config Release; cmake --install build --config Release --prefix $env:TEMP\sdl2
cd ..
cmake -S . -B build -DSDL2_DIR="$env:TEMP\sdl2\cmake"
cmake --build build --config Release
ctest --test-dir build -C Release
```

`libs/net` uses **Winsock2** on Windows (`#ifdef _WIN32` in
`libs/net/src/lan.cpp`) and the two-process netplay test (`fork`) is replaced by
the deterministic single-process scenario.

## Reproducibility

The same seed produces the same game **byte for byte** on any machine. See
[`docs/REPRODUCIBILIDAD.md`](docs/REPRODUCIBILIDAD.md).

## Roadmap

See [`PLAN.md`](PLAN.md): milestones, issue backlog, workflow and what is
deliberately out of scope (in Spanish).

## Demo

<p align="center">
  <img src="assets/juego.gif" alt="Demo: animated game with piece reveal" width="360">
</p>

## Play in the browser

The **WebAssembly** build is compiled with Emscripten and published on
**GitHub Pages**:

**▶ [Play now](https://omarPVP123131.github.io/TicTacToe/)**

> It is generated automatically in CI (`.github/workflows/web.yml`): nothing to
> install. The web build uses the same drawing code as the SDL version.
> It draws with **WebGL** (SDL2's `opengles2` backend on Emscripten) and runs at
> 60 fps; if the browser has no WebGL it falls back to the software renderer and
> drops the quality to normal (no supersampling) on its own so it stays
> playable. The browser console shows which renderer is in use
> (`Renderer: opengles2` or `Renderer: software`).
>
> It is a **PWA**: it installs as an app ("Install app" button, address-bar icon
> or "Add to Home Screen" on mobile) and **works offline** (service worker). The
> whole web project compiles with `-Oz` (libraries included): the wasm is ~0.9 MB
> and everything downloaded up to the first frame is ~1 MB;
> `python3 tools/medir_web.py --web-dir build/web` measures it (size and
> milliseconds to the first frame).

### Building the web version locally

All you need is Emscripten (emsdk): SDL2 is emsdk's official port
(`-sUSE_SDL=2`), so SDL2 is not built by hand.

```bash
source ~/emsdk/emsdk_env.sh                      # emcc, emcmake and emmake on PATH
emcmake cmake -S apps/web -B build/web -DCMAKE_BUILD_TYPE=Release
emmake cmake --build build/web -j4
# → build/web/index.html + index.js + index.wasm (open index.html and play)

# Automatic check in headless Chromium (optional):
#   pip install playwright==1.63.0 pillow && python3 -m playwright install chromium
python3 tools/web_smoke.py --web-dir build/web
```

The smoke test plays a full game with the keyboard, checks that the history
reaches `localStorage`, the daily challenge, the replay, the PWA (manifest and
service worker) and that the `L` key switches the language on both the canvas
and the HTML. It is the same step `.github/workflows/web.yml` runs before
publishing to Pages.

### Visual E2E

The web test does not only check that the game works: it also **compares
captures** against the references in [`screenshots/web/`](screenshots/web).
The page is opened with `?e2e=1`, which freezes the game's animation clock
(`ui.anim_frozen`): drawing no longer depends on the instant, so the 7
captures (menu, playing, result, result in English, help, statistics and
replay) come out **identical on any machine**. The comparison runs on grayscale
at half resolution with a tolerance threshold (antialiasing noise); when the
UI changes on purpose the references are regenerated with `--update-screenshots`.

```bash
python3 tools/web_smoke.py --web-dir build/web --compare screenshots/web   # in CI
python3 tools/web_smoke.py --web-dir build/web --update-screenshots       # after a UI change
```

The desktop captures (`screenshots/*.png`, the ones in the README) are
regenerated with `python3 tools/capturas.py`, which runs the SDL frontend
headless (`--captura`) with fixed sample data.

## Changelog

See [`CHANGELOG.md`](CHANGELOG.md): everything that changed up to v2.7.0
(9 libraries, 3 frontends, reliable netplay, resizable window, three languages,
large text, PWA, daily challenge and puzzle, replay, shareable result,
statistics with achievements, demo mode, verified
web build and full CI).

## Inspiration

Tic-tac-toe as an idea belongs to everyone; the idea for this project came from
a small console version by **Leonardo**
([Leonardo-dev02/Tic-tac-toe-cpp](https://github.com/Leonardo-dev02/Tic-tac-toe-cpp)).
Everything in this repository — libraries, frontends, renderer, tests, CI and
documentation — was written from scratch by **Omar Palomares Velasco**
([github.com/omarPVP123131](https://github.com/omarPVP123131)).

## License

[MIT](LICENSE). Copyright © 2026 **Omar Palomares Velasco**
([github.com/omarPVP123131](https://github.com/omarPVP123131)).