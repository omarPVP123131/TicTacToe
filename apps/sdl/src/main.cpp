// ============================================================================
//  Frontend SDL2: ventana, bucle de eventos y presentación.
//
//  Este archivo es SOLO el armazón gráfico: abre la ventana, reparte los
//  eventos al controlador (app.hpp), llama a update/render y presenta el
//  frame. Toda la lógica (reglas, IA, red, ajustes, pantallas) vive en
//  app.cpp + libs/*, que también usa el frontend web: cambiar de plataforma
//  no toca el juego.
//
//  Modos de línea de comandos:
//    (sin opciones)            juego normal con ventana
//    --captura <archivo> [menu|playing|result|stats|settings] [tema]
//                              dibuja ese estado y lo guarda en BMP (CI)
//    --gif <prefijo>           genera frames BMP de una jugada animada
//    --puerto N                puerto UDP local para el modo online
//    --unir IP[:P]             buscar rival en esa IP (o IP:puerto)
//    --autopiloto [--rondas N] juega solo contra otra instancia (CI)
//    --tema 0|1|2              tema visual (0 oscuro, 1 claro, 2 retro)
//    --idioma es|en|pt        idioma de la interfaz (se puede cambiar en el juego)
//    --texto grande|normal    tamaño del texto (accesibilidad)
//    --tablero N K             tablero N×N con K en línea
//    --sin-config              no leer/guardar configuracion.txt
//    --exportar <archivo.csv>  vuelca el historial en CSV y sale (sin ventana)
// ============================================================================
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "app.hpp"
#include "domain/board.hpp"
#include "i18n/i18n.hpp"
#include "game/session.hpp"
#include "net/lan.hpp"
#include "ui.hpp"
#include "view.hpp"
#include "viewport.hpp"

namespace {

// ----------------------------------------------------------------------------
//  Utilidades de captura
// ----------------------------------------------------------------------------
void save_capture(SDL_Renderer* r, SDL_Window* window, const char* path) {
    int w = ui::kScreenWidth, h = ui::kScreenHeight;
    if (window) SDL_GetWindowSize(window, &w, &h);
    if (w <= 0 || h <= 0) {
        w = ui::kScreenWidth;
        h = ui::kScreenHeight;
    }
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) return;
    const bool ok = SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, surface->pixels,
                                         surface->pitch) == 0 &&
                    SDL_SaveBMP(surface, path) == 0;
    if (!ok) std::fprintf(stderr, "No se pudo guardar la captura: %s\n", SDL_GetError());
    else std::printf("captura: %s\n", path);
    SDL_FreeSurface(surface);
}

// Presenta un frame. La cadena es siempre la misma:
//   app.render -> [textura 2x si calidad ALTA] -> scene_tex (560x780) -> ventana
// El supersampling se dibuja con SDL_RenderSetScale(2,2) y se reduce con
// filtrado lineal (bordes suavizados). La ventana puede tener cualquier
// tamaño: la escena se escala manteniendo la proporción (letterbox).
void present_frame(SDL_Renderer* r, app::App& app, SDL_Texture* ss_tex, int ss,
                   SDL_Texture* scene_tex, const SDL_Rect& dst) {
    if (!scene_tex) return;
    const bool use_ss = (ss_tex && ss > 1);

    // 1) Escena lógica (560x780), con o sin supersampling. El escalado 2x lo
    //    hace el propio Canvas (gfx.hpp: `cv.scale`), así que aquí no se toca
    //    el render scale: con calidad ALTA la escena se dibuja al doble de
    //    tamaño dentro de ss_tex y se reduce en el paso 2.
    SDL_SetRenderTarget(r, use_ss ? ss_tex : scene_tex);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    app.render(r);

    // 2) Reducción 2x -> 1x (si toca): la textura grande se copia completa en
    //    el rectángulo lógico (560x780), con filtrado lineal.
    if (use_ss) {
        SDL_SetRenderTarget(r, scene_tex);
        SDL_RenderClear(r);
        const SDL_Rect full{0, 0, ui::kScreenWidth, ui::kScreenHeight};
        SDL_RenderCopy(r, ss_tex, nullptr, &full);
    }

    // 3) Escena -> ventana, con bandas negras si no coincide la proporción.
    SDL_SetRenderTarget(r, nullptr);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    SDL_RenderCopy(r, scene_tex, nullptr, &dst);
}

// Rectángulo destino (letterbox) para una ventana de `win_w x win_h` (ver
// viewport.hpp, que es lo que se prueba en test_flujo).
SDL_Rect letterbox_rect(int win_w, int win_h) {
    const viewport::Rect r = viewport::letterbox(win_w, win_h);
    return {r.x, r.y, r.w, r.h};
}

// Coordenadas de ventana -> coordenadas lógicas (560x780) de la escena.
void to_logical(int win_x, int win_y, const SDL_Rect& dst, int& lx, int& ly) {
    viewport::to_logical(win_x, win_y, viewport::Rect{dst.x, dst.y, dst.w, dst.h}, lx, ly);
}

// Traduce los eventos de ratón de la ventana a coordenadas de la escena.
void translate_mouse_event(SDL_Event& ev, const SDL_Rect& dst) {
    int lx = 0, ly = 0;
    if (ev.type == SDL_MOUSEBUTTONDOWN || ev.type == SDL_MOUSEBUTTONUP) {
        to_logical(ev.button.x, ev.button.y, dst, lx, ly);
        ev.button.x = static_cast<Sint16>(lx);
        ev.button.y = static_cast<Sint16>(ly);
    } else if (ev.type == SDL_MOUSEMOTION) {
        to_logical(ev.motion.x, ev.motion.y, dst, lx, ly);
        ev.motion.x = static_cast<Sint32>(lx);
        ev.motion.y = static_cast<Sint32>(ly);
    }
}

// Orden centro-fuera (determinista) para llenar los tableros de ejemplo.
std::vector<int> center_out(int n) {
    std::vector<int> order(static_cast<std::size_t>(n * n));
    for (int i = 0; i < n * n; ++i) order[static_cast<std::size_t>(i)] = i;
    const double c = (n - 1) * 0.5;
    std::sort(order.begin(), order.end(), [n, c](int a, int b) {
        const double da = std::pow(a % n - c, 2) + std::pow(a / n - c, 2) + 0.001 * a;
        const double db = std::pow(b % n - c, 2) + std::pow(b / n - c, 2) + 0.001 * b;
        return da < db;
    });
    return order;
}

// Llena una partida de ejemplo SIN terminarla (pantalla "playing").
void fill_partial_game(game::Session& g, int max_moves) {
    for (const int cell : center_out(g.board().side())) {
        if (static_cast<int>(g.history().size()) >= max_moves) break;
        game::Session probe = g;
        if (probe.play(cell) && probe.is_over()) continue;  // no terminar la partida
        (void)g.play(cell);
    }
}

// Llena una partida de ejemplo hasta que la X gana (pantalla "result").
void fill_winning_game(game::Session& g) {
    const int n = g.board().side();
    const int k = g.board().win_length();
    const auto& lines = domain::all_lines(n, k);
    if (lines.empty()) return;
    const domain::Line& line = lines[0];  // primera línea ganadora (fila superior)
    const auto in_line = [&](int cell) {
        for (int i = 0; i < k; ++i) {
            if (line[i] == cell) return true;
        }
        return false;
    };
    for (int i = 0; i < k; ++i) {
        if (!g.play(line[i])) break;  // X completa la línea
        if (g.is_over()) break;
        for (int cell = 0; cell < n * n; ++cell) {  // la O ocupa otra celda
            if (!in_line(cell) && g.board().is_free(cell)) {
                (void)g.play(cell);
                break;
            }
        }
    }
}

// Deja el controlador en el estado pedido para la captura headless. Los datos
// son de ejemplo (fijos): la captura no depende del historial ni del archivo
// de configuración del usuario, así que es reproducible en CI.
void prepare_capture(app::App& app, const std::string& state, std::uint32_t now) {
    app.game = game::Session(domain::PLAYER_X, app.ui.settings.side, app.ui.settings.k);
    app.ui.anim_now = now;
    app.ui.screen_time = now - 1000;  // sin fundido de entrada
    app.ui.hover = ui::kHoverNone;
    app.ui.score_x = app.ui.score_o = app.ui.draws = 0;
    app.ui.win_time = -1;
    app.ui.last_move_cell = -1;

    if (state == "menu") {
        app.ui.screen = ui::Screen::Menu;
    } else if (state == "continuar") {
        // Menú con una partida a medias guardada: aparece el botón CONTINUAR.
        app.saved.valid = true;
        app.ui.can_continue = true;
        app.ui.screen = ui::Screen::Menu;
    } else if (state == "playing") {
        fill_partial_game(app.game, 5);
        if (!app.game.history().empty()) {
            app.ui.last_move_cell = app.game.history().back().cell;
            app.ui.last_move_player = static_cast<int>(app.game.history().back().player);
        }
        app.ui.last_move_time = now - 1000;  // animación terminada
        app.ui.can_undo = true;
        app.ui.score_x = 2;
        app.ui.score_o = 1;
        app.ui.draws = 1;
        app.ui.screen = ui::Screen::Playing;
    } else if (state == "result") {
        fill_winning_game(app.game);
        app.ui.score_x = 3;
        app.ui.score_o = 1;
        app.ui.draws = 1;
        app.ui.last_move_time = now - 1000;
        if (!app.game.history().empty()) {
            app.ui.last_move_cell = app.game.history().back().cell;
            app.ui.last_move_player = static_cast<int>(app.game.history().back().player);
        }
        app.ui.win_time = static_cast<int>(now) - 260;  // confeti a media altura
        app.ui.screen = ui::Screen::Result;
    } else if (state == "stats" || state == "stats2" || state == "stats3") {
        app.ui.stats_easy_w = 7;
        app.ui.stats_easy_l = 2;
        app.ui.stats_easy_d = 1;
        app.ui.stats_normal_w = 4;
        app.ui.stats_normal_l = 3;
        app.ui.stats_normal_d = 2;
        app.ui.stats_inv_w = 1;
        app.ui.stats_inv_l = 5;
        app.ui.stats_inv_d = 3;
        app.ui.recent = {
            std::string("2026-12-29  ") + i18n::t("stats.result_win") + "  " + i18n::t("level.normal"),
            std::string("2026-12-29  ") + i18n::t("stats.result_loss") + "  " +
                i18n::t("level.invincible"),
            std::string("2026-12-28  ") + i18n::t("stats.result_draw") + "  " + i18n::t("level.normal"),
            std::string("2026-12-28  ") + i18n::t("stats.result_win") + "  " + i18n::t("level.easy")};
        // Las cuatro tienen jugadas guardadas: se pueden repetir.
        app.ui.recent_can_replay = {'1', '1', '1', '1'};
        app.ui.recent_index = {0, 1, 2, 3};
        app.ui.daily_today_done = true;
        app.ui.daily_streak = 4;
        app.ui.puzzle_today_state = 1;
        app.ui.puzzle_today_done = true;
        // Mini-gráfico de ejemplo: 7 días con altibajos (el último es hoy).
        const int games[7] = {2, 0, 3, 1, 4, 2, 1};
        const int wins[7] = {1, 0, 2, 1, 3, 1, 1};
        for (int i = 0; i < 7; ++i) {
            app.ui.week_games[i] = games[i];
            app.ui.week_wins[i] = wins[i];
            app.ui.week_day[i] = 24 + i;
        }
        app.ui.screen = ui::Screen::Stats;
        // «stats2» es la misma pantalla en la página 2 (por modo y
        // calendario), con datos de ejemplo para que la captura no salga vacía.
        if (state == "stats2") {
            app.ui.stats_page = 1;
            const int mt[3] = {12, 3, 5};
            const int mw[3] = {7, 2, 4};
            const int ml[3] = {3, 1, 1};
            const int md[3] = {2, 0, 0};
            for (int i = 0; i < 3; ++i) {
                app.ui.mode_total[i] = mt[i];
                app.ui.mode_won[i] = mw[i];
                app.ui.mode_lost[i] = ml[i];
                app.ui.mode_draw[i] = md[i];
            }
            // Calendario de ejemplo: cuatro semanas con altibajos (hoy es la
            // última casilla, la que lleva el aro).
            const int cal[ui::kStatsCalendarDays] = {2, 1, 0, 2, 2, 0, 1, 2, 0, 0, 1, 2, 0, 2,
                                                     1, 2, 2, 0, 1, 0, 2, 2, 1, 0, 0, 2, 1, 2};
            for (int i = 0; i < ui::kStatsCalendarDays; ++i) app.ui.streak_day[i] = cal[i];
        } else if (state == "stats3") {
            // «stats3» es la página 3 (logros), con datos de ejemplo: ocho
            // desbloqueados y el resto a medias.
            app.ui.stats_page = 2;
            const int unl[stats::kAchievements] = {1, 1, 1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0};
            const int prog[stats::kAchievements] = {1, 7, 1, 0, 1, 1, 2, 2, 1, 2, 1, 3, 18};
            const int targ[stats::kAchievements] = {1, 10, 1, 1, 1, 1, 3, 7, 1, 5, 1, 3, 50};
            for (int i = 0; i < stats::kAchievements; ++i) {
                app.ui.ach_unlocked[i] = unl[i];
                app.ui.ach_progress[i] = prog[i];
                app.ui.ach_target[i] = targ[i];
            }
        }
    } else if (state == "replay") {
        // Partida de ejemplo con jugadas guardadas: se entra en la repetición
        // y se avanza hasta el final (la X gana con la fila superior).
        stats::GameResult r;
        r.date = "2026-12-30";
        r.result = stats::Result::XWins;
        r.level = ai::Level::Invincible;
        r.winner = domain::PLAYER_X;
        r.side = 3;
        r.k = 3;
        r.moves = {{'X', 0}, {'O', 4}, {'X', 1}, {'O', 3}, {'X', 2}};
        app.history = stats::History();
        app.history.add(r);
        app.refresh_stats();
        app.open_replay_entry(0, now);
        app.replay_step(5, now, false);
        app.ui.screen_time = now - 1000;  // sin fundido de entrada
        app.ui.last_move_time = now - 1000;  // animación de la ficha terminada
    } else if (state == "help") {
        app.ui.screen = ui::Screen::Help;
    } else if (state == "paused") {
        fill_partial_game(app.game, 4);
        app.ui.last_move_cell = app.game.history().back().cell;
        app.ui.last_move_player = static_cast<int>(app.game.history().back().player);
        app.ui.last_move_time = now - 1000;
        app.ui.score_x = 2;
        app.ui.score_o = 1;
        app.ui.draws = 1;
        app.ui.paused = true;
        app.ui.screen = ui::Screen::Playing;
    } else if (state == "spectator") {
        // IA vs IA de ejemplo: las dos fichas las ha movido la máquina.
        fill_partial_game(app.game, 5);
        if (!app.game.history().empty()) {
            app.ui.last_move_cell = app.game.history().back().cell;
            app.ui.last_move_player = static_cast<int>(app.game.history().back().player);
        }
        app.ui.last_move_time = now - 1000;
        app.ui.score_x = 1;
        app.ui.score_o = 2;
        app.ui.draws = 0;
        app.ui.can_undo = false;
        app.ui.spectator = true;
        app.ui.screen = ui::Screen::Playing;
    } else if (state == "attract") {
        // Modo demostración: una partida de la IA contra sí misma a medias.
        const int demo_moves[5] = {4, 0, 8, 2, 5};
        for (int i = 0; i < 5; ++i) (void)app.attract_game.play(demo_moves[i]);
        app.ui.attract = true;
        app.ui.screen = ui::Screen::Menu;
    } else if (state == "puzzle" || state == "pista") {
        // Puzle diario de ejemplo con semilla fijo (la captura no depende del
        // día): posición con victoria forzada y la X al mover. Con «pista»
        // se ve además el aro que marca la casilla de la solución.
        app.puzzle_def = ai::daily_puzzle(20261230ULL);
        app.game = game::Session(domain::PLAYER_X, 3, 3);
        app.puzzle_moves.clear();
        for (const ai::PuzzleMove& m : app.puzzle_def.moves) {
            if (app.game.play(m.cell)) {
                app.puzzle_moves.push_back(
                    game::Move{m.player, static_cast<std::uint8_t>(m.cell)});
            }
        }
        app.ui.preset_moves = static_cast<int>(app.game.history().size());
        app.ui.puzzle = true;
        app.ui.puzzle_date = "2026-12-30";
        app.ui.last_move_cell = app.game.history().back().cell;
        app.ui.last_move_player = static_cast<int>(app.game.history().back().player);
        app.ui.last_move_time = now - 1000;
        if (state == "pista") {
            app.ui.hint_cell = app.puzzle_def.solution;
            app.ui.hint_time = now - 1000;
        }
        app.ui.screen = ui::Screen::Playing;
    } else if (state == "share") {
        // Resultado de un reto diario con el panel de compartir abierto.
        fill_winning_game(app.game);
        app.ui.daily = true;
        app.ui.daily_date = "2026-12-30";
        app.ui.score_x = 1;
        app.ui.win_time = static_cast<int>(now) - 260;
        app.ui.last_move_cell = app.game.history().back().cell;
        app.ui.last_move_player = static_cast<int>(app.game.history().back().player);
        app.ui.last_move_time = now - 1000;
        app.ui.screen = ui::Screen::Result;
        app.share_result(now);
        app.ui.screen_time = now - 1000;
    } else if (state == "online") {
        // Partida online de ejemplo: soy la O y la X del rival ya abrió.
        fill_partial_game(app.game, 2);
        if (!app.game.history().empty()) {
            app.ui.last_move_cell = app.game.history().back().cell;
            app.ui.last_move_player = static_cast<int>(app.game.history().back().player);
        }
        app.ui.last_move_time = now - 1000;
        app.ui.online = true;
        app.ui.online_ready = true;
        app.ui.my_role = 'O';
        app.ui.peer = "192.168.1.20:37777";
        app.ui.score_x = 1;
        app.ui.score_o = 2;
        app.ui.draws = 1;
        app.ui.can_undo = false;
        app.ui.screen = ui::Screen::Playing;
    } else {
        app.ui.screen = ui::Screen::Settings;
    }
}

void print_usage() {
    std::printf(
        "Tres en Raya — frontend SDL2\n"
        "uso: tresenraya_sdl [opciones]\n"
        "  --captura|--capture <archivo> [menu|continuar|playing|result|stats|stats2|stats3|settings|online|replay|help|paused|spectator|puzzle|pista|share|attract] [tema]\n"
        "  --gif <prefijo>        genera frames BMP de una jugada animada\n"
        "  --tema|--theme 0|1|2   oscuro (0), claro (1), retro (2)\n"
        "  --idioma|--language es|en|pt   idioma de la interfaz\n"
        "  --texto|--text grande|normal   tamaño del texto (accesibilidad)\n"
        "  --tablero|--board N K  tablero N x N con K en linea (3..5)\n"
        "  --puerto|--port N      puerto UDP local (por defecto 37777)\n"
        "  --unir|--join IP[:P]   buscar rival en IP (o IP:puerto)\n"
        "  --espectador|--spectator   modo IA vs IA (espectador)\n"
        "  --diario|--daily       reto diario (tablero y semilla por fecha)\n"
        "  --autopiloto|--autopilot   juega solo contra otra instancia (CI)\n"
        "  --rondas|--rounds N    rondas del piloto automatico (defecto 3)\n"
        "  --calidad|--quality 0|1    calidad normal (0) o alta con supersampling (1)\n"
        "  --ventana|--window W H     tamaño de la ventana (la escena se escala)\n"
        "  --sin-config|--no-config   no leer/guardar configuracion.txt\n"
        "  --exportar|--export <f>  vuelca el historial en CSV y sale\n"
        "  --ayuda|--help         esta ayuda\n");
}

}  // namespace

int main(int argc, char** argv) {
    std::string capture_file;
    std::string capture_state = "playing";
    std::string gif_prefix;
    int capture_theme = -1;
    int cli_side = -1;
    int cli_k = -1;
    int cli_quality = -1;
    int win_w = ui::kScreenWidth;
    int win_h = ui::kScreenHeight;
    std::uint16_t port = net::kDefaultPort;
    std::string join_host;
    std::uint16_t join_port = net::kDefaultPort;
    bool autopilot = false;
    bool cli_spectator = false;
    bool cli_daily = false;
    int rounds = 3;
    bool rounds_set = false;
    bool no_config = false;
    std::string export_file;  // --exportar: CSV del historial y salir
    int cli_language = -1;  // -1 = sin cambiar (manda la configuración)
    int cli_text = -1;      // -1 = sin cambiar; 0 normal, 1 grande

    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--ayuda" || a == "--help" || a == "-h") {
            print_usage();
            return 0;
        } else if (a == "--captura" || a == "--capture") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "--captura necesita un archivo\n");
                return 2;
            }
            capture_file = argv[++i];
            if (i + 1 < argc && argv[i + 1][0] != '-') capture_state = argv[++i];
            if (i + 1 < argc && argv[i + 1][0] != '-') capture_theme = std::atoi(argv[++i]);
        } else if (a == "--gif") {
            if (i + 1 < argc) gif_prefix = argv[++i];
        } else if (a == "--tema" || a == "--theme") {
            if (i + 1 < argc) capture_theme = std::atoi(argv[++i]);
        } else if (a == "--tablero" || a == "--board") {
            if (i + 2 < argc) {
                cli_side = std::atoi(argv[++i]);
                cli_k = std::atoi(argv[++i]);
            }
        } else if (a == "--puerto" || a == "--port") {
            if (i + 1 < argc) port = static_cast<std::uint16_t>(std::atoi(argv[++i]));
        } else if (a == "--unir" || a == "--join") {
            if (i + 1 < argc) {
                const std::string target = argv[++i];
                const std::size_t colon = target.rfind(':');
                if (colon != std::string::npos) {
                    join_host = target.substr(0, colon);
                    join_port = static_cast<std::uint16_t>(std::atoi(target.substr(colon + 1).c_str()));
                } else {
                    join_host = target;
                }
            }
        } else if (a == "--autopiloto" || a == "--autopilot") {
            autopilot = true;
        } else if (a == "--espectador" || a == "--spectator") {
            cli_spectator = true;
        } else if (a == "--diario" || a == "--daily") {
            cli_daily = true;
        } else if (a == "--rondas" || a == "--rounds") {
            if (i + 1 < argc) {
                rounds = std::atoi(argv[++i]);
                rounds_set = true;
            }
        } else if (a == "--idioma" || a == "--language") {
            if (i + 1 < argc) {
                const std::string lang = argv[++i];
                cli_language = static_cast<int>(i18n::language_from_code(lang));
            }
        } else if (a == "--texto" || a == "--text") {
            if (i + 1 < argc) {
                const std::string v = argv[++i];
                cli_text = (v == "grande" || v == "big" || v == "large") ? 1 : 0;
            }
        } else if (a == "--exportar" || a == "--export") {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "--exportar necesita un archivo\n");
                return 2;
            }
            export_file = argv[++i];
        } else if (a == "--sin-config" || a == "--no-config") {
            no_config = true;
        } else if (a == "--ventana" || a == "--window") {
            if (i + 2 < argc) {
                win_w = std::atoi(argv[++i]);
                win_h = std::atoi(argv[++i]);
            }
        } else if (a == "--calidad" || a == "--quality") {
            if (i + 1 < argc) cli_quality = std::atoi(argv[++i]);
        } else {
            std::fprintf(stderr, "Opción desconocida: %s (usa --ayuda)\n", a.c_str());
            return 2;
        }
    }

    // --- Controlador (sin ventanas ni dibujo) ---
    app::App app;
    if (no_config || !capture_file.empty() || !gif_prefix.empty()) {
        app.use_config_file = false;
        app.use_save_file = false;  // las capturas no tocan la partida a medias
    }
    app.net_port = port;
    app.join_host = join_host;
    app.join_port = join_port;
    app.autopilot = autopilot;
    app.autopilot_target = rounds > 0 ? rounds : 1;
    app.init();
    if (capture_theme >= 0) app.ui.settings.theme = std::clamp(capture_theme, 0, ui::kThemeCount - 1);
    if (cli_language >= 0) {
        app.ui.settings.language = std::clamp(cli_language, 0, i18n::kLanguageCount - 1);
        i18n::set_language(i18n::language_at(app.ui.settings.language));
        app.refresh_stats();  // las etiquetas del historial salen de la tabla
    }
    if (cli_text >= 0) {
        app.ui.settings.big_text = (cli_text != 0);
        app.apply_text_scale();
    }
    if (cli_quality >= 0) app.ui.settings.quality = std::clamp(cli_quality, 0, 1);
    if (cli_side >= 0) {
        app.ui.settings.side = std::clamp(cli_side, 3, 5);
        app.ui.settings.k = cli_k >= 0 ? std::clamp(cli_k, 3, app.ui.settings.side)
                                       : app.ui.settings.side;
    }

    // --- Exportar el historial a CSV y salir (sin abrir ventana) -------------
    if (!export_file.empty()) {
        std::ofstream out(export_file);
        if (!out) {
            std::fprintf(stderr, "No se pudo escribir %s\n", export_file.c_str());
            return 1;
        }
        out << app.history.to_csv();
        std::printf("historial exportado: %d partidas -> %s\n",
                    static_cast<int>(app.history.entries().size()), export_file.c_str());
        return 0;
    }

    // --- SDL: ventana y renderer ---
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "SDL_Init falló: %s\n", SDL_GetError());
        return 1;
    }
    (void)SDL_InitSubSystem(SDL_INIT_AUDIO);  // el sonido es opcional
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");

    SDL_Window* window = SDL_CreateWindow("Tres en Raya", SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED,
                                          std::max(320, win_w), std::max(240, win_h),
                                          SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow falló: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED |
                                                                   SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer falló: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    // Textura de supersampling (se crea solo con "calidad ALTA").
    auto make_ss = [&renderer](int ss) -> SDL_Texture* {
        if (ss <= 1) return nullptr;
        SDL_Texture* tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                             SDL_TEXTUREACCESS_TARGET, ui::kScreenWidth * ss,
                                             ui::kScreenHeight * ss);
        if (!tex) {
            std::fprintf(stderr, "No se pudo crear la textura de supersampling: %s\n",
                         SDL_GetError());
            return nullptr;
        }
#if SDL_VERSION_ATLEAST(2, 0, 12)
        SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);  // reducción suave
#endif
        return tex;
    };
    const int ss_default = app.ui.settings.quality > 0 ? 2 : 1;
    SDL_Texture* ss_tex = make_ss(ss_default);

    // Textura de la escena lógica (560x780): la ventana puede cambiar de
    // tamaño y la escena se escala con letterbox (sin deformarse).
    SDL_Texture* scene_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                               SDL_TEXTUREACCESS_TARGET, ui::kScreenWidth,
                                               ui::kScreenHeight);
    if (!scene_tex) {
        std::fprintf(stderr, "No se pudo crear la textura de escena: %s\n", SDL_GetError());
    }
#if SDL_VERSION_ATLEAST(2, 0, 12)
    if (scene_tex) SDL_SetTextureScaleMode(scene_tex, SDL_ScaleModeLinear);
#endif
    SDL_Rect dst = letterbox_rect(win_w, win_h);

    // --- Modo GIF: secuencia de frames BMP de una jugada animada ---
    if (!gif_prefix.empty()) {
        app.ui.settings.side = 3;
        app.ui.settings.k = 3;
        app.game = game::Session(domain::PLAYER_X, 3, 3);
        app.ui.screen = ui::Screen::Playing;
        app.ui.screen_time = 0;
        app.ui.hover = ui::kHoverNone;

        const int moves[] = {4, 0, 2, 6};
        const char players[] = {'X', 'O', 'X', 'O'};
        int frame = 0;
        for (int i = 0; i < 4; ++i) {
            (void)app.game.play(moves[i]);
            app.ui.last_move_cell = moves[i];
            app.ui.last_move_player = players[i];
            for (int sub = 0; sub < 6; ++sub) {
                // Tiempo relativo a la jugada: la ficha "rebota" al aparecer.
                app.ui.last_move_time = 1000;
                app.ui.anim_now = 1000 + static_cast<std::uint32_t>(sub * 40);
                present_frame(renderer, app, ss_tex, ss_default, scene_tex, dst);
                save_capture(renderer, window, (gif_prefix + "_" + std::to_string(frame) + ".bmp").c_str());
                SDL_RenderPresent(renderer);
                ++frame;
            }
        }
        if (ss_tex) SDL_DestroyTexture(ss_tex);
        if (scene_tex) SDL_DestroyTexture(scene_tex);
        app.shutdown();
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }

    // --- Modo captura: dibuja un estado y lo guarda ---
    if (!capture_file.empty()) {
        prepare_capture(app, capture_state, 1000);
        present_frame(renderer, app, ss_tex, ss_default, scene_tex, dst);
        save_capture(renderer, window, capture_file.c_str());
        SDL_RenderPresent(renderer);
        if (ss_tex) SDL_DestroyTexture(ss_tex);
        if (scene_tex) SDL_DestroyTexture(scene_tex);
        app.shutdown();
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 0;
    }

    // --- Juego normal ---
    // Modos directos desde la línea de comandos: --espectador (IA vs IA) y
    // --diario (reto del día). Con --rondas N el espectador encadena N partidas
    // y sale, que es lo que usa el CI.
    if (cli_spectator) app.start_game(4, SDL_GetTicks());
    else if (cli_daily) app.start_game(3, SDL_GetTicks());
    int spectator_rounds_done = 0;

    int ss = ss_default;
    while (!app.quit) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev) != 0) {
            if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                int ww = 0, wh = 0;
                SDL_GetWindowSize(window, &ww, &wh);
                dst = letterbox_rect(ww, wh);  // recalcular al redimensionar
            }
            translate_mouse_event(ev, dst);
            app.handle_event(ev);
        }

        const Uint32 now = SDL_GetTicks();
        app.update(now);

        if (cli_spectator && rounds_set && rounds > 0 && app.ui.screen == ui::Screen::Result) {
            ++spectator_rounds_done;
            if (spectator_rounds_done >= rounds) {
                std::printf("[espectador] %d partidas jugadas: saliendo\n", spectator_rounds_done);
                app.quit = true;
            } else {
                app.new_round(now);
            }
        }

        // La calidad puede cambiar en vivo desde la configuración.
        const int want = app.ui.settings.quality > 0 ? 2 : 1;
        if (want != ss) {
            if (ss_tex) SDL_DestroyTexture(ss_tex);
            ss_tex = make_ss(want);
            ss = want;
        }

        present_frame(renderer, app, ss_tex, ss, scene_tex, dst);
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    if (ss_tex) SDL_DestroyTexture(ss_tex);
    if (scene_tex) SDL_DestroyTexture(scene_tex);
    app.shutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}