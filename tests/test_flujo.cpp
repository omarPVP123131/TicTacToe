// ============================================================================
//  test_flujo.cpp — prueba del CONTROLADOR de la interfaz (app.hpp), sin
//  ventana: se juega una partida completa contra la IA, se deshace, se pide
//  revancha, se miran las estadísticas y se cambia la configuración. Así se
//  cubre el código que une la lógica (libs/*) con la interfaz (view.cpp), que
//  no lo cubren las pruebas de librería.
//
//  Necesita SDL2 (el controlador usa SDL_Event/SDL_Renderer): solo se compila
//  cuando SDL2 está disponible.
// ============================================================================
#include <SDL.h>

#include <cstdio>
#include <cstring>
#include <ctime>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <cmath>
#include <string>

#include "app.hpp"
#include "ai/puzzle.hpp"
#include "domain/board.hpp"
#include "i18n/i18n.hpp"
#include "font.hpp"
#include "game/session.hpp"
#include "stats/achievements.hpp"
#include "ui.hpp"
#include "viewport.hpp"

namespace {

// Fecha de hoy en formato YYYY-MM-DD, igual que la calcula el juego.
std::string test_today() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[16];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", &tm);
    return std::string(buf);
}

// Misma semilla que usa el juego para el puzle de una fecha (FNV-1a de 64 bits).
std::uint64_t test_seed(const std::string& date) {
    std::uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : date) {
        h ^= static_cast<std::uint64_t>(c);
        h *= 1099511628211ULL;
    }
    return h;
}

int g_checks = 0;
int g_fails = 0;

#define CHECK(cond, msg)                              \
    do {                                              \
        ++g_checks;                                   \
        if (!(cond)) {                                \
            ++g_fails;                                \
            std::printf("  FALLO: %s\n", msg);        \
        }                                             \
    } while (0)

}  // namespace

int main() {
    (void)SDL_Init(SDL_INIT_AUDIO);  // si no hay audio, el juego sigue igual

    const std::string hist_path = "flujo_historial.txt";
    const std::string save_path = "flujo_partida.txt";
    std::remove(hist_path.c_str());
    std::remove(save_path.c_str());

    app::App app;
    app.use_config_file = false;
    app.history_path = hist_path;
    app.save_path = save_path;
    app.init();

    CHECK(app.ui.screen == ui::Screen::Menu, "arranca en el menú");
    CHECK(app.game.board().side() == 3 && app.game.board().win_length() == 3,
          "tablero por defecto 3×3·K3");

    // --- 1) Modo contra la IA ------------------------------------------------
    app.ui.level_index = 1;  // Normal
    app.ui.hover = ui::kHoverVsAi;
    app.activate_hover(100);
    CHECK(app.ui.screen == ui::Screen::Playing, "«1 jugador» abre la partida");
    CHECK(app.vs_ai, "modo contra la IA activo");

    // La X juega el centro; la máquina responde tras su pausa de 300 ms.
    CHECK(app.try_play_cell(4, 200), "la X juega el centro");
    CHECK(app.game.history().size() == 1, "una jugada en el historial");
    for (std::uint32_t t = 216; t < 1400; t += 16) app.update(t);
    CHECK(app.game.history().size() == 2, "la máquina respondió");
    CHECK(app.game.board().at(4) == domain::PLAYER_X, "la X está en el centro");
    CHECK(app.game.turn() == domain::PLAYER_X, "el turno vuelve a la X");

    // --- 2) Deshacer quita la respuesta y la jugada del humano --------------
    app.ui.hover = ui::kHoverUndo;
    app.undo_move(1400);
    CHECK(app.game.history().empty(), "deshacer deja el tablero vacío");
    CHECK(app.game.turn() == domain::PLAYER_X, "el turno vuelve a la X tras deshacer");

    // --- 3) Partida completa contra la IA hasta el final ----------------------
    // Pasos de 64 ms: la pausa de 300 ms de la máquina se cumple en 5 frames.
    int guard = 0;
    while (guard++ < 200) {
        app.update(app.ui.anim_now + 64);
        if (app.ui.screen != ui::Screen::Playing) break;
        if (app.is_machine_turn()) continue;  // la máquina mueve dentro de update
        int cell = -1;
        for (int i = 0; i < app.game.board().cell_count(); ++i) {
            if (app.game.board().is_free(i)) {
                cell = i;
                break;
            }
        }
        if (cell >= 0) app.try_play_cell(cell, app.ui.anim_now + 64);
    }
    CHECK(app.game.is_over(), "la partida terminó");
    CHECK(app.ui.screen == ui::Screen::Result, "pantalla de resultado");
    CHECK(app.ui.score_x + app.ui.score_o + app.ui.draws == 1, "el marcador suma 1");

    // --- 4) Estadísticas e historial -----------------------------------------
    app.open_stats(2000);
    CHECK(app.ui.screen == ui::Screen::Stats, "pantalla de estadísticas");
    const std::uint64_t total = app.ui.stats_easy_w + app.ui.stats_easy_l + app.ui.stats_easy_d +
                                app.ui.stats_normal_w + app.ui.stats_normal_l +
                                app.ui.stats_normal_d + app.ui.stats_inv_w + app.ui.stats_inv_l +
                                app.ui.stats_inv_d;
    CHECK(total == 1, "una partida registrada en el historial");
    CHECK(!app.ui.recent.empty(), "lista de últimas partidas rellenada");
    CHECK(std::ifstream(hist_path).good(), "historial.txt guardado en disco");
    // Página 2 de estadísticas: resumen por modo y calendario de 28 días.
    CHECK(ui::hover_id_at(ui::Screen::Stats, 3, ui::stats_next_rect().x + 4,
                          ui::stats_next_rect().y + 4) == ui::kHoverStatsNext,
          "la flecha de página está en la cabecera de estadísticas");
    app.ui.hover = ui::kHoverStatsNext;
    app.activate_hover(2050);
    CHECK(app.ui.stats_page == 1, "la flecha abre la página 2");
    CHECK(app.ui.mode_total[0] == 1, "la partida contra la IA cuenta en su modo");
    CHECK(app.ui.mode_won[0] + app.ui.mode_lost[0] + app.ui.mode_draw[0] == 1,
          "el modo IA reparte la partida entre ganadas, perdidas y empates");
    CHECK(app.ui.mode_total[1] == 0 && app.ui.mode_total[2] == 0,
          "reto diario y puzle siguen sin jugar");
    CHECK(app.ui.streak_day[ui::kStatsCalendarDays - 1] != 0, "hoy sale en el calendario");
    CHECK(app.ui.streak_day[0] == 0, "hace 28 días no se jugó nada");
    // Con el teclado: las flechas llevan el foco a la flecha de página y
    // Enter la activa (igual que cualquier otro botón). Son tres páginas y
    // el paso de página es circular en los dos sentidos.
    app.ui.hover = ui::kHoverStatsNext;
    SDL_Event enter2{};
    enter2.type = SDL_KEYDOWN;
    enter2.key.keysym.sym = SDLK_RETURN;
    app.handle_event(enter2);
    CHECK(app.ui.stats_page == 2, "Enter sobre la flecha abre la página 3");
    app.ui.hover = ui::kHoverStatsNext;
    app.handle_event(enter2);
    CHECK(app.ui.stats_page == 0, "Enter sobre la flecha vuelve a la página 1");
    app.ui.hover = ui::kHoverStatsPrev;
    app.handle_event(enter2);
    CHECK(app.ui.stats_page == 2, "la flecha izquierda retrocede en ciclo a la página 3");
    app.ui.hover = ui::kHoverStatsPrev;
    app.handle_event(enter2);
    CHECK(app.ui.stats_page == 1, "la flecha izquierda vuelve a la página 2");
    app.ui.hover = ui::kHoverStatsPrev;
    app.handle_event(enter2);
    CHECK(app.ui.stats_page == 0, "la flecha izquierda vuelve a la página 1");
    app.back_from_overlay(2100);
    CHECK(app.ui.screen == ui::Screen::Result, "volver de estadísticas al resultado");

    // Exportar el tablero como SVG (tecla E en la pantalla de resultado).
    {
        SDL_Event e_key{};
        e_key.type = SDL_KEYDOWN;
        e_key.key.keysym.sym = SDLK_e;
        app.handle_event(e_key);
        const std::string svg_path = "tablero-" + test_today() + ".svg";
        std::ifstream svg(svg_path);
        CHECK(svg.good(), "la tecla E escribe el SVG junto al historial");
        const std::string content((std::istreambuf_iterator<char>(svg)),
                                  std::istreambuf_iterator<char>());
        CHECK(content.find("<svg ") != std::string::npos, "el archivo es un SVG");
        CHECK(content.find("</svg>") != std::string::npos, "el SVG está cerrado");
        CHECK(content.find("viewBox=\"0 0 480 560\"") != std::string::npos,
              "el SVG tiene el lienzo del tablero");
        CHECK(app.ui.status.find("SVG") != std::string::npos, "el resultado avisa del SVG");
        CHECK(app.ui.status_tone == 1, "el aviso va en color de acento");
        std::remove(svg_path.c_str());
    }

    // --- 5) Revancha: tablero vacío -------------------------------------------
    app.new_round(2200);
    CHECK(app.ui.screen == ui::Screen::Playing, "revancha abre la partida");
    CHECK(app.game.history().empty(), "revancha deja el tablero vacío");
    CHECK(app.game.turn() == domain::PLAYER_X, "la X abre la revancha");

    // --- 6) Configuración: tema, tablero y K ----------------------------------
    app.open_settings(2300);
    CHECK(app.ui.screen == ui::Screen::Settings, "pantalla de configuración");
    app.ui.hover = ui::kHoverSetBase - 0 * 10 - 1;  // TEMA → CLARO
    app.activate_hover(2400);
    CHECK(app.ui.settings.theme == ui::kThemeLight, "tema claro seleccionado");
    app.ui.hover = ui::kHoverSetBase - 6 * 10 - 1;  // TABLERO → 4
    app.activate_hover(2500);
    CHECK(app.ui.settings.side == 4, "tablero 4×4 seleccionado");
    CHECK(app.game.board().side() == 4, "el tablero en curso cambia a 4×4");
    app.ui.hover = ui::kHoverSetBase - 7 * 10 - 0;  // K → 3
    app.activate_hover(2600);
    CHECK(app.ui.settings.k == 3 && app.game.board().win_length() == 3, "K=3 con 4×4");
    app.ui.hover = ui::kHoverSetBase - 6 * 10 - 0;  // TABLERO → 3
    app.activate_hover(2700);
    CHECK(app.ui.settings.side == 3 && app.ui.settings.k == 3, "volver a 3×3·K3");
    app.ui.hover = ui::kHoverSettingsBack;
    app.activate_hover(2800);
    CHECK(app.ui.screen == ui::Screen::Playing, "volver a la partida");

    // --- 7) Menú y modo dos jugadores -----------------------------------------
    app.go_menu(2900);
    CHECK(app.ui.screen == ui::Screen::Menu, "menú");
    app.ui.hover = ui::kHoverTwoPlayers;
    app.activate_hover(3000);
    CHECK(app.ui.screen == ui::Screen::Playing && !app.vs_ai, "modo 2 jugadores");
    CHECK(app.try_play_cell(0, 3100), "la X juega");
    CHECK(app.try_play_cell(1, 3200), "la O juega");
    CHECK(app.game.board().at(0) == domain::PLAYER_X, "la X quedó en la celda 0");
    CHECK(app.game.board().at(1) == domain::PLAYER_O, "la O quedó en la celda 1");

    // --- 8) Ajustes rápidos del menú -------------------------------------------
    app.go_menu(3300);
    app.ui.hover = ui::kHoverQuickBoard - 1;  // preajuste 4×4·K4
    app.activate_hover(3400);
    CHECK(app.ui.settings.side == 4 && app.ui.settings.k == 4, "preajuste 4×4·K4 del menú");
    app.ui.hover = ui::kHoverQuickLevel - 0;  // nivel fácil
    app.activate_hover(3500);
    CHECK(app.ui.level_index == 0 && app.engine.level() == ai::Level::Easy, "nivel fácil");

    // --- 9) Navegación por teclado (foco) ---------------------------------------
    // Coordenadas del centro de la tarjeta «1 jugador» (la geometría del menú
    // está en ui.hpp; se calcula aquí para que la prueba no dependa de números
    // sueltos).
    const SDL_Rect card0 = ui::menu_mode_rect(0);
    app.ui.hover = ui::hover_id_at(ui::Screen::Menu, 3, card0.x + card0.w / 2,
                                   card0.y + card0.h / 2);
    CHECK(app.ui.hover == ui::kHoverVsAi, "hover calculado con las coordenadas");
    const int next = app.hover_focus_next(1);
    CHECK(next == ui::kHoverTwoPlayers, "el foco baja al siguiente botón");

    // --- 10) Eventos de ratón y teclado de verdad ------------------------------
    SDL_Event click{};
    click.type = SDL_MOUSEBUTTONDOWN;
    click.button.button = SDL_BUTTON_LEFT;
    const SDL_Rect card1 = ui::menu_mode_rect(1);
    click.button.x = card1.x + card1.w / 2;
    click.button.y = card1.y + card1.h / 2;  // centro del botón «2 jugadores»
    app.handle_event(click);
    CHECK(app.ui.hover == ui::kHoverTwoPlayers, "el clic actualiza el hover");
    SDL_Event release = click;
    release.type = SDL_MOUSEBUTTONUP;
    app.handle_event(release);
    CHECK(app.ui.screen == ui::Screen::Playing && !app.vs_ai,
          "soltar el clic sobre el botón lo activa");

    // ESC vuelve al menú; las flechas + Enter juegan sin ratón.
    SDL_Event esc{};
    esc.type = SDL_KEYDOWN;
    esc.key.keysym.sym = SDLK_ESCAPE;
    app.handle_event(esc);
    CHECK(app.ui.screen == ui::Screen::Menu, "ESC vuelve al menú");

    app.ui.hover = app.hover_focus_next(1);
    CHECK(app.ui.hover == ui::kHoverVsAi, "el foco empieza en «1 jugador»");
    SDL_Event enter = esc;
    enter.key.keysym.sym = SDLK_RETURN;
    app.handle_event(enter);
    CHECK(app.ui.screen == ui::Screen::Playing && app.vs_ai,
          "Enter activa el botón enfocado");

    // Teclado en partida: «n» empieza una ronda nueva.
    CHECK(app.try_play_cell(0, 4000), "la X juega la celda 0");
    SDL_Event key_n = esc;
    key_n.key.keysym.sym = SDLK_n;
    app.handle_event(key_n);
    CHECK(app.game.history().empty(), "la tecla N reinicia la ronda");

    // --- 11) Guardar y cargar la configuración (configuracion.txt) -------------
    {
        const std::string cfg = "flujo_config.txt";
        std::remove(cfg.c_str());
        app::App a;
        a.use_config_file = true;
        a.settings_path = cfg;
        a.history_path = hist_path;
        a.init();
        a.ui.settings.theme = ui::kThemeRetro;
        a.ui.settings.side = 5;
        a.ui.settings.k = 4;
        a.ui.settings.quality = 0;
        a.ui.settings.sound = false;
        a.ui.level_index = 0;
        a.save_settings();
        a.shutdown();

        app::App b;
        b.use_config_file = true;
        b.settings_path = cfg;
        b.history_path = hist_path;
        b.init();
        CHECK(b.ui.settings.theme == ui::kThemeRetro, "tema retro guardado y cargado");
        CHECK(b.ui.settings.side == 5 && b.ui.settings.k == 4, "tablero 5×5·K4 guardado");
        CHECK(b.ui.settings.quality == 0, "calidad normal guardada");
        CHECK(!b.ui.settings.sound, "sonido desactivado guardado");
        CHECK(b.ui.level_index == 0, "nivel fácil guardado");
        CHECK(b.game.board().side() == 5, "el tablero arranca con lo guardado");
        b.shutdown();
        std::remove(cfg.c_str());

        // Claves en inglés: el archivo nuevo usa "theme", "board", "k"... y las
        // claves antiguas en español siguen leyéndose (compatibilidad).
        {
            std::ofstream legacy(cfg);
            legacy << "# configuracion.txt de una version previa\n"
                   << "tema=1\n"
                   << "tablero=4\n"
                   << "k=3\n"
                   << "sonido=0\n"
                   << "idioma=1\n";
        }
        app::App c;
        c.use_config_file = true;
        c.settings_path = cfg;
        c.history_path = hist_path;
        c.init();
        CHECK(c.ui.settings.theme == ui::kThemeLight, "claves en español antiguas: tema");
        CHECK(c.ui.settings.side == 4 && c.ui.settings.k == 3, "claves antiguas: tablero y k");
        CHECK(!c.ui.settings.sound, "claves antiguas: sonido");
        CHECK(i18n::language() == i18n::Language::English, "claves antiguas: idioma");
        c.shutdown();
        std::remove(cfg.c_str());
        i18n::set_language(i18n::Language::Spanish);
    }

    // --- 12) Geometría de ventana: letterbox y coordenadas de ratón ----------
    {
        const viewport::Rect full = viewport::letterbox(ui::kScreenWidth, ui::kScreenHeight);
        CHECK(full.x == 0 && full.y == 0 && full.w == ui::kScreenWidth &&
                  full.h == ui::kScreenHeight, "ventana 1:1 sin bandas");

        const viewport::Rect wide = viewport::letterbox(1280, 720);
        CHECK(wide.h == 720 && wide.w > 0 && wide.w < 1280, "16:9 se ajusta a lo alto");
        CHECK(wide.x > 0 && wide.y == 0, "bandas negras solo a los lados");
        CHECK(std::abs(static_cast<long>(wide.w) * ui::kScreenHeight -
                       static_cast<long>(wide.h) * ui::kScreenWidth) <= 4000,
              "la proporción se mantiene (sin deformar)");

        // Ventana exactamente al doble: la escena ocupa 1120x1560 centrada.
        const viewport::Rect x2 = viewport::letterbox(1122, 1560);
        CHECK(x2.w == ui::kScreenWidth * 2 && x2.h == ui::kScreenHeight * 2,
              "2x ocupa el doble de lado");
        int lx = 0, ly = 0;
        viewport::to_logical(x2.x + x2.w / 2, x2.y + x2.h / 2, x2, lx, ly);
        CHECK(lx == ui::kScreenWidth / 2 && ly == ui::kScreenHeight / 2,
              "el centro de la ventana cae en el centro de la escena");
        viewport::to_logical(x2.x, x2.y, x2, lx, ly);
        CHECK(lx == 0 && ly == 0, "la esquina de la escena cae en (0,0)");
        viewport::to_logical(0, 0, x2, lx, ly);  // banda negra
        CHECK(lx == 0 && ly == 0, "clic en la banda se recorta al borde");
        viewport::to_logical(1279, 719, wide, lx, ly);
        CHECK(lx == ui::kScreenWidth - 1 && ly == ui::kScreenHeight - 1,
              "clic fuera recorta al borde opuesto");
        viewport::to_logical(wide.x + wide.w / 2, wide.y + wide.h / 2, wide, lx, ly);
        CHECK(std::abs(lx - ui::kScreenWidth / 2) <= 1 &&
                  std::abs(ly - ui::kScreenHeight / 2) <= 1,
              "el centro de un 16:9 cae en el centro (±1 px de redondeo)");
    }

    // --- 13) Idioma: botón ES/EN, ajuste de configuración, tecla L y guardado --
    {
        i18n::set_language(i18n::Language::Spanish);
        CHECK(std::strcmp(i18n::t("menu.level"), "NIVEL") == 0, "idioma inicial: español");

        // Botón de la esquina (kHoverLanguage) en el menú: pasa a inglés.
        app.ui.screen = ui::Screen::Menu;
        app.ui.hover = ui::kHoverLanguage;
        app.activate_hover(2000);
        CHECK(i18n::language() == i18n::Language::English, "el botón ES/EN pasa a inglés");
        CHECK(app.ui.settings.language == 1, "el ajuste de idioma queda en inglés");
        CHECK(std::strcmp(i18n::t("menu.level"), "LEVEL") == 0, "los textos salen en inglés");
        CHECK(std::strcmp(i18n::t("playing.turn_you"), "YOUR TURN") == 0, "textos de partida en inglés");

        // Fila 8 de la configuración (IDIOMA): vuelve al español.
        app.ui.screen = ui::Screen::Settings;
        app.ui.hover = ui::kHoverSetBase - 8 * 10 - 0;  // fila 8, columna 0 (ESPAÑOL)
        app.activate_hover(2100);
        CHECK(i18n::language() == i18n::Language::Spanish, "la fila de idioma vuelve al español");
        CHECK(app.ui.settings.language == 0, "el ajuste de idioma vuelve a 0");
        CHECK(std::strcmp(i18n::t("settings.language"), "IDIOMA") == 0, "textos de nuevo en español");

        // Fila 8 de la configuración: la píldora de portugués (columna 2).
        app.ui.hover = ui::kHoverSetBase - 8 * 10 - 2;
        app.activate_hover(2150);
        CHECK(i18n::language() == i18n::Language::Portuguese, "la fila de idioma pasa al portugués");
        CHECK(app.ui.settings.language == 2, "el ajuste de idioma queda en portugués");
        CHECK(std::strcmp(i18n::t("menu.level"), "NÍVEL") == 0, "los textos salen en portugués");

        // Tecla L (SDL_KEYDOWN) en el menú: rota español → inglés → portugués → español.
        SDL_Event ev{};
        ev.type = SDL_KEYDOWN;
        ev.key.keysym.sym = SDLK_l;
        app.ui.screen = ui::Screen::Menu;
        app.ui.settings.language = 0;
        i18n::set_language(i18n::Language::Spanish);
        app.handle_event(ev);
        CHECK(i18n::language() == i18n::Language::English, "la tecla L pasa a inglés");
        app.handle_event(ev);
        CHECK(i18n::language() == i18n::Language::Portuguese, "la tecla L pasa al portugués");
        app.handle_event(ev);
        CHECK(i18n::language() == i18n::Language::Spanish, "la tecla L vuelve al español");

        // La geometría de la fila de idioma existe y las tres píldoras caben.
        for (int col = 0; col < 3; ++col) {
            const SDL_Rect pill = ui::settings_pill(8, col, 3);
            CHECK(pill.x >= 40 && pill.x + pill.w <= ui::kScreenWidth - 40,
                  "píldora de idioma dentro de la pantalla");
            CHECK(ui::hover_id_at(ui::Screen::Settings, 3, pill.x + 4, pill.y + 4) ==
                      ui::kHoverSetBase - 8 * 10 - col,
                  "el hover de cada píldora de idioma devuelve su id");
        }
        CHECK(ui::hover_id_at(ui::Screen::Menu, 3, ui::language_icon_rect().x + 4,
                              ui::language_icon_rect().y + 4) == ui::kHoverLanguage,
              "el botón de idioma del menú responde al hover");

        // Persistencia: el idioma se guarda en configuracion.txt y se recarga.
        const std::string cfg = "flujo_idioma.txt";
        std::remove(cfg.c_str());
        {
            app::App a;
            a.use_config_file = true;
            a.settings_path = cfg;
            a.history_path = hist_path;
            a.init();
            a.ui.settings.language = 2;
            i18n::set_language(i18n::Language::Portuguese);
            a.save_settings();
            a.shutdown();
            app::App b;
            b.use_config_file = true;
            b.settings_path = cfg;
            b.history_path = hist_path;
            b.init();
            CHECK(b.ui.settings.language == 2, "idioma portugués guardado en configuracion.txt");
            CHECK(i18n::language() == i18n::Language::Portuguese, "idioma recargado en la librería i18n");
            b.shutdown();
        }
        std::remove(cfg.c_str());
        i18n::set_language(i18n::Language::Spanish);
    }

    // --- 14) Puzle diario y compartir resultado -------------------------------
    app.go_menu(3600);
    app.ui.hover = ui::kHoverPuzzle;
    app.activate_hover(3700);
    CHECK(app.ui.screen == ui::Screen::Playing && app.puzzle, "modo puzle diario");
    CHECK(app.game.board().side() == 3 && app.game.board().win_length() == 3, "el puzle es 3x3");
    CHECK(app.ui.preset_moves >= 4 && app.ui.preset_moves <= 6, "el puzle trae unas jugadas hechas");
    CHECK(app.ui.preset_moves == static_cast<int>(app.game.history().size()),
          "preset_moves cuenta las jugadas iniciales");
    const int sol = app.puzzle_def.solution;
    CHECK(sol >= 0 && app.game.board().is_free(sol), "la solución del puzle es una celda libre");

    // ¿Con esta jugada la X gana al acto, o deja a la O sin defensa?
    auto jugada_ganadora = [](const game::Session& s, int cell) {
        game::Session c = s;
        if (!c.play(cell)) return false;
        if (c.state() == domain::State::XWins) return true;
        if (c.state() != domain::State::InProgress) return false;
        for (int d = 0; d < c.board().cell_count(); ++d) {
            if (!c.board().is_free(d)) continue;
            game::Session a = c;
            (void)a.play(d);  // responde la O
            if (a.state() == domain::State::OWins || a.state() == domain::State::Draw) return false;
            if (a.state() != domain::State::XWins &&
                !ai::has_forced_win(a.board(), domain::PLAYER_X, 1)) {
                return false;
            }
        }
        return true;
    };

    // Se juega la solución: mate en 1 gana al acto; mate en 2 exige rematar
    // después de la respuesta de la máquina.
    int guard2 = 0;
    while (guard2++ < 300) {
        app.update(app.ui.anim_now + 64);
        if (app.ui.screen != ui::Screen::Playing) break;
        if (app.is_machine_turn()) continue;
        int pick = -1;
        if (app.game.history().size() == static_cast<std::size_t>(app.ui.preset_moves)) {
            pick = sol;  // primera jugada: la solución del puzle
        } else {
            for (int i = 0; i < app.game.board().cell_count(); ++i) {
                if (app.game.board().is_free(i) && jugada_ganadora(app.game, i)) {
                    pick = i;
                    break;
                }
            }
        }
        CHECK(pick >= 0, "hay jugada ganadora en el puzle");
        if (pick >= 0) app.try_play_cell(pick, app.ui.anim_now + 64);
    }
    CHECK(app.game.is_over(), "el puzle terminó");
    CHECK(app.ui.screen == ui::Screen::Result, "resultado del puzle");
    CHECK(app.game.state() == domain::State::XWins, "el puzle se resuelve ganando");
    const int puz_moves = static_cast<int>(app.game.history().size()) - app.ui.preset_moves;
    CHECK(puz_moves >= 1 && puz_moves <= 3, "el puzle se resuelve en pocas jugadas");

    // Compartir: botón en el resultado, texto con la fecha y panel que se cierra.
    const SDL_Rect share_r = ui::result_share_rect();
    CHECK(ui::hover_id_at(ui::Screen::Result, 3, share_r.x + 4, share_r.y + 4) == ui::kHoverShare,
          "el botón compartir está en el resultado del puzle");
    app.share_result(4000);
    CHECK(app.ui.share_open, "el panel de compartir se abre");
    CHECK(!app.ui.share_text.empty(), "hay texto para compartir");
    CHECK(app.ui.share_text.find("TRES EN RAYA") != std::string::npos, "el texto menciona el juego");
    CHECK(app.ui.share_text.find(app.ui.puzzle_date) != std::string::npos, "el texto lleva la fecha");
    CHECK(app.ui.share_lines.size() == 3, "tres líneas visibles");
    CHECK(app.ui.share_lines[2] == "X O X" || app.ui.share_lines[2].find('X') != std::string::npos,
          "la secuencia de jugadas se muestra");
    app.close_share();
    CHECK(!app.ui.share_open, "el panel se cierra");

    // El resultado del puzle queda marcado en el historial como puzle.
    app.open_stats(4100);
    CHECK(app.ui.puzzle_today_state == 1, "el puzle de hoy queda resuelto en estadísticas");
    CHECK(app.ui.puzzle_today_done, "puzzle_today_done activo");
    app.back_from_overlay(4200);
    CHECK(app.ui.screen == ui::Screen::Result, "volver de estadísticas al resultado del puzle");

    // --- 15) Modo demostración: la IA contra sí misma si el menú se queda solo --
    app.go_menu(5000);
    CHECK(app.ui.screen == ui::Screen::Menu && !app.ui.attract, "sin demo al volver al menú");
    // Menú sin tocar nada durante 12 s: arranca la demo y la IA mueve sola.
    for (std::uint32_t t = 5064; t < 18000; t += 64) app.update(t);
    CHECK(app.ui.attract, "la demo arranca tras un rato de inactividad en el menú");
    const std::size_t demo_moves = app.attract_game.history().size();
    for (std::uint32_t t = 18000; t < 21000; t += 64) app.update(t);
    CHECK(app.attract_game.history().size() > demo_moves, "la IA de la demo juega sola");
    CHECK(app.attract_game.board().side() == 3, "la demo es un 3x3");
    // Una tecla cierra la demo y no se cuela al menú que hay debajo.
    SDL_Event key{};
    key.type = SDL_KEYDOWN;
    key.key.keysym.sym = SDLK_d;
    app.handle_event(key);
    CHECK(!app.ui.attract, "una tecla cierra la demo");
    CHECK(app.ui.screen == ui::Screen::Menu, "la tecla no abre el reto diario desde la demo");
    // La tecla siguiente ya funciona con normalidad.
    app.handle_event(key);
    CHECK(app.ui.screen == ui::Screen::Playing && app.daily, "tras la demo el menú responde");
    app.go_menu(22000);
    CHECK(app.ui.screen == ui::Screen::Menu && !app.ui.attract, "volver al menú tras la demo");

    // --- 16) «Por defecto» en configuración y «borrar historial» ---------------
    app.open_settings(23100);
    CHECK(app.ui.screen == ui::Screen::Settings, "configuración abierta");
    app.ui.hover = ui::kHoverSetBase - 0 * 10 - 3;  // TEMA → CONTRASTE
    app.activate_hover(23200);
    CHECK(app.ui.settings.theme == ui::kThemeContrast, "tema de contraste elegido");
    app.ui.hover = ui::kHoverSetBase - 6 * 10 - 2;  // TABLERO → 5
    app.activate_hover(23300);
    CHECK(app.ui.settings.side == 5, "tablero 5×5 elegido");
    app.ui.hover = ui::kHoverSettingsReset;
    app.activate_hover(23400);
    CHECK(app.ui.settings.theme == ui::kThemeDark, "«por defecto» devuelve el tema oscuro");
    CHECK(app.ui.settings.side == 3 && app.ui.settings.k == 3, "«por defecto» devuelve 3×3·K3");
    CHECK(app.ui.level_index == 2, "«por defecto» devuelve el nivel invencible");
    CHECK(i18n::language() == i18n::Language::Spanish, "«por defecto» vuelve al español");
    app.ui.hover = ui::kHoverSettingsBack;
    app.activate_hover(23500);
    CHECK(app.ui.screen == ui::Screen::Menu, "volver de configuración al menú");

    // Borrar historial: el primer clic arma el botón y el segundo borra.
    app.open_stats(23600);
    CHECK(app.ui.screen == ui::Screen::Stats, "estadísticas abiertas");
    const std::size_t before = app.history.entries().size();
    CHECK(before > 0, "hay partidas en el historial antes de borrar");
    app.ui.hover = ui::kHoverStatsClear;
    app.activate_hover(23700);
    CHECK(app.ui.confirm_clear, "el primer clic arma el borrado");
    CHECK(app.history.entries().size() == before, "armar no borra nada");
    app.activate_hover(23800);
    CHECK(!app.ui.confirm_clear, "el segundo clic desarma");
    CHECK(app.history.entries().empty(), "el segundo clic vacía el historial");
    CHECK(app.ui.recent.empty(), "las últimas partidas desaparecen");
    // ESC con el borrado armado: lo desarma y no sale de la pantalla.
    app.ui.hover = ui::kHoverStatsClear;
    app.activate_hover(23900);
    SDL_Event esc2{};
    esc2.type = SDL_KEYDOWN;
    esc2.key.keysym.sym = SDLK_ESCAPE;
    app.handle_event(esc2);
    CHECK(!app.ui.confirm_clear && app.ui.screen == ui::Screen::Stats,
          "ESC desarma el borrado sin salir de estadísticas");
    app.back_from_overlay(24000);
    CHECK(app.ui.screen == ui::Screen::Menu, "volver de estadísticas al menú");

    // --- 17) Pista del puzle y puzle libre -------------------------------------
    app.go_menu(24100);
    SDL_Event key_o = esc2;
    key_o.key.keysym.sym = SDLK_o;
    app.handle_event(key_o);
    CHECK(app.ui.screen == ui::Screen::Playing && app.puzzle, "la tecla O abre un puzle");
    CHECK(app.puzzle_free && app.ui.puzzle_free, "el puzle de la tecla O es libre");
    CHECK(app.ui.puzzle_date.empty(), "el puzle libre no lleva fecha");
    CHECK(app.ui.preset_moves >= 4 && app.ui.preset_moves <= 6,
          "el puzle libre trae jugadas hechas");
    const int sol_free = app.puzzle_def.solution;
    CHECK(sol_free >= 0 && app.game.board().is_free(sol_free),
          "el puzle libre tiene una casilla de solución libre");
    // Pista: el botón de la barra superior marca la casilla de la solución.
    CHECK(ui::hover_id_at(ui::Screen::Playing, 3, ui::playing_hint_rect().x + 4,
                          ui::playing_hint_rect().y + 4) == ui::kHoverHint,
          "el botón de pista está en la barra superior");
    app.ui.hover = ui::kHoverHint;
    app.activate_hover(24200);
    CHECK(app.ui.hint_cell == sol_free, "la pista marca la casilla de la solución");
    SDL_Event key_h = esc2;
    key_h.key.keysym.sym = SDLK_h;
    app.handle_event(key_h);
    CHECK(app.ui.hint_cell == sol_free, "la tecla H también pide la pista en el puzle");
    CHECK(app.try_play_cell(sol_free, 24300), "se juega la casilla de la pista");
    CHECK(app.ui.hint_cell == -1, "la pista caduca al mover");
    // El puzle libre no es el de hoy: no deja rastro en las estadísticas.
    app.go_menu(24400);
    app.open_stats(24500);
    CHECK(app.history.entries().empty(), "el puzle libre a medias no se registra");
    CHECK(app.ui.puzzle_today_state == 0, "el puzle libre no marca el puzle de hoy");
    app.back_from_overlay(24600);
    CHECK(app.ui.screen == ui::Screen::Menu, "volver de estadísticas al menú");
    // Puzle de ayer (tecla Y): la semilla es la de la fecha de ayer.
    SDL_Event key_y = esc2;
    key_y.key.keysym.sym = SDLK_y;
    app.handle_event(key_y);
    CHECK(app.ui.screen == ui::Screen::Playing && app.puzzle, "la tecla Y abre un puzle");
    CHECK(app.puzzle_yesterday && app.ui.puzzle_yesterday, "el puzle de la tecla Y es el de ayer");
    CHECK(!app.puzzle_free, "el puzle de ayer no es libre");
    const std::string yesterday = stats::prev_day(test_today());
    CHECK(app.ui.puzzle_date == yesterday, "el puzle de ayer lleva la fecha de ayer");
    CHECK(app.puzzle_def.board.to_text() ==
              ai::daily_puzzle(test_seed(yesterday)).board.to_text(),
          "el tablero del puzle de ayer es el de la semilla de ayer");
    app.go_menu(24650);
    app.open_stats(24660);
    CHECK(app.ui.puzzle_today_state == 0, "el puzle de ayer no marca el puzle de hoy");
    app.back_from_overlay(24670);

    // --- 18) Partida a medias: guardar y reanudar ------------------------------
    app.go_menu(24700);
    app.ui.hover = ui::kHoverVsAi;
    app.activate_hover(24800);
    CHECK(app.ui.screen == ui::Screen::Playing && app.vs_ai, "partida contra la IA para guardar");
    CHECK(app.try_play_cell(4, 24900), "la X juega el centro");
    for (std::uint32_t t = 24964; t < 25500; t += 64) app.update(t);  // responde la máquina
    CHECK(app.game.history().size() == 2, "la máquina respondió antes de salir");
    const std::string board_before = app.game.board().to_text();
    app.go_menu(25600);
    CHECK(app.ui.can_continue, "el menú ofrece continuar la partida a medias");
    CHECK(ui::hover_id_at(ui::Screen::Menu, 3, ui::menu_continue_rect().x + 4,
                          ui::menu_continue_rect().y + 4, true) == ui::kHoverContinue,
          "el botón CONTINUAR está en el pie del menú");
    // Reinicio de verdad: otra instancia lee el archivo desde disco.
    {
        app::App fresh;
        fresh.use_config_file = false;
        fresh.history_path = hist_path;
        fresh.save_path = save_path;
        fresh.init();
        CHECK(fresh.ui.can_continue, "tras reiniciar, el menú ofrece continuar");
        fresh.ui.hover = ui::kHoverContinue;
        fresh.activate_hover(25700);
        CHECK(fresh.ui.screen == ui::Screen::Playing && fresh.vs_ai,
              "CONTINUAR reabre la partida tras reiniciar");
        CHECK(fresh.game.board().to_text() == board_before, "el tablero es el que se dejó");
        CHECK(fresh.game.history().size() == 2, "las jugadas guardadas se conservan");
        CHECK(fresh.ui.score_x == 0 && fresh.ui.score_o == 0, "el marcador se conserva");
        CHECK(!fresh.ui.can_continue, "con la partida abierta no se ofrece continuar");
        fresh.shutdown();
    }
    app.ui.hover = ui::kHoverContinue;
    app.activate_hover(25700);
    CHECK(app.ui.screen == ui::Screen::Playing && app.vs_ai, "CONTINUAR reabre la partida");
    CHECK(app.game.board().to_text() == board_before, "el tablero es el que se dejó");
    CHECK(app.game.history().size() == 2, "las jugadas guardadas se conservan");
    CHECK(!app.ui.can_continue, "con la partida abierta no se ofrece continuar");
    // Una partida terminada no deja nada que continuar.
    app.go_menu(25800);
    app.ui.hover = ui::kHoverTwoPlayers;
    app.activate_hover(25900);
    for (int c : {0, 3, 1, 4, 2}) app.try_play_cell(c, 26000);
    app.update(26100);  // el fin de ronda se detecta en update()
    CHECK(app.ui.screen == ui::Screen::Result, "la partida de dos jugadores terminó");
    app.go_menu(26100);
    CHECK(!app.ui.can_continue, "una partida terminada no se puede continuar");
    CHECK(std::ifstream(save_path).good() == false, "el archivo de partida a medias se borró");

    // Un archivo de partida a medias corrupto no rompe el arranque: se ignora.
    {
        std::ofstream out(save_path);
        out << "partida1 9 3 3 2 0 0 0 0 - - 0 0 X0,X0\n";
        out.close();
        app::App fresh;
        fresh.use_config_file = false;
        fresh.history_path = hist_path;
        fresh.save_path = save_path;
        fresh.init();
        CHECK(!fresh.ui.can_continue, "una partida a medias corrupta se ignora");
        fresh.shutdown();
    }

    // --- 19) Texto grande (accesibilidad): escala la fuente, no las cajas -----
    {
        app.ui.screen = ui::Screen::Settings;
        app.ui.settings.big_text = false;
        app.apply_text_scale();
        CHECK(font::scale() == 1.0f, "sin texto grande la escala de la fuente es 1.0");
        const float base_w = font::text_width("CONFIGURACION", 13.0f, 0.6f);

        // Fila 9 de CONFIGURACIÓN (TEXTO): la píldora GRANDE.
        app.ui.hover = ui::kHoverSetBase - 9 * 10 - 1;
        app.activate_hover(27000);
        CHECK(app.ui.settings.big_text, "la píldora GRANDE activa el texto grande");
        CHECK(font::scale() == ui::kTextScaleBig, "la fuente pasa a la escala grande");
        CHECK(font::text_width("CONFIGURACION", 13.0f, 0.6f) > base_w * 1.1f,
              "el texto medido crece con la escala");
        // Los titulares (px >= 16) no se escalan: ya ocupan casi todo el ancho.
        CHECK(font::scale_for(13.0f) == ui::kTextScaleBig, "el texto de cuerpo sí se escala");
        CHECK(font::scale_for(46.0f) == 1.0f, "los titulares no se escalan");
        CHECK(std::abs(font::text_width("TRES EN RAYA", 46.0f, 2.5f) -
                        font::text_width_raw("TRES EN RAYA", 46.0f, 2.5f)) < 0.01f,
              "el ancho de un titular no cambia con el texto grande");

        // La píldora NORMAL lo desactiva.
        app.ui.hover = ui::kHoverSetBase - 9 * 10 - 0;
        app.activate_hover(27100);
        CHECK(!app.ui.settings.big_text, "la píldora NORMAL desactiva el texto grande");
        CHECK(font::scale() == 1.0f, "la fuente vuelve a la escala 1.0");

        // Persistencia: el ajuste se guarda en configuracion.txt y se recarga.
        const std::string cfg = "flujo_texto.txt";
        std::remove(cfg.c_str());
        {
            app::App a;
            a.use_config_file = true;
            a.settings_path = cfg;
            a.history_path = hist_path;
            a.init();
            a.ui.settings.big_text = true;
            a.apply_text_scale();
            a.save_settings();
            a.shutdown();
            app::App b;
            b.use_config_file = true;
            b.settings_path = cfg;
            b.history_path = hist_path;
            b.init();
            CHECK(b.ui.settings.big_text, "el texto grande se guarda en configuracion.txt");
            CHECK(font::scale() == ui::kTextScaleBig, "el texto grande se recarga al arrancar");
            // «Por defecto» lo devuelve a normal.
            b.reset_settings(27200);
            CHECK(!b.ui.settings.big_text, "«por defecto» desactiva el texto grande");
            CHECK(font::scale() == 1.0f, "«por defecto» devuelve la fuente a su tamaño");
            b.shutdown();
        }
        std::remove(cfg.c_str());
        app.apply_text_scale();
    }

    // --- 20) Logros: se calculan solos a partir del historial ------------------
    {
        CHECK(ui::kStatsPages == 3, "estadísticas tiene tres páginas");
        CHECK(stats::kAchievements == 13, "hay trece logros");
        // Solo las partidas contra la IA entran en el historial: se añade una
        // victoria en Normal y se recalcula la pantalla de estadísticas.
        {
            stats::GameResult r;
            r.date = test_today();
            r.result = stats::Result::XWins;
            r.level = ai::Level::Normal;
            r.winner = domain::PLAYER_X;
            r.side = 3;
            r.k = 3;
            app.history.add(r);
        }
        app.refresh_stats();
        int unlocked = 0;
        for (int i = 0; i < stats::kAchievements; ++i) unlocked += app.ui.ach_unlocked[i] ? 1 : 0;
        CHECK(unlocked >= 1, "refresh_stats rellena los logros con el historial");
        CHECK(app.ui.ach_unlocked[static_cast<int>(stats::Achievement::FirstWin)] == 1,
              "la primera victoria desbloquea su logro");
        CHECK(app.ui.ach_progress[static_cast<int>(stats::Achievement::FirstWin)] ==
                  app.ui.ach_target[static_cast<int>(stats::Achievement::FirstWin)],
              "un logro desbloqueado tiene el progreso completo");
        CHECK(app.ui.ach_target[static_cast<int>(stats::Achievement::TenWins)] == 10,
              "el logro de diez victorias pide diez");
        // La página 3 existe y el paginador es circular con tres páginas.
        app.ui.screen = ui::Screen::Stats;
        app.ui.stats_page = 0;
        app.ui.hover = ui::kHoverStatsNext;
        app.activate_hover(27300);
        CHECK(app.ui.stats_page == 1, "la primera flecha va a la página 2");
        app.ui.hover = ui::kHoverStatsNext;
        app.activate_hover(27400);
        CHECK(app.ui.stats_page == 2, "la segunda flecha va a la página 3 (logros)");
        app.ui.hover = ui::kHoverStatsNext;
        app.activate_hover(27500);
        CHECK(app.ui.stats_page == 0, "la tercera vuelve a la página 1");
    }

    app.shutdown();
    std::remove(hist_path.c_str());
    std::remove(save_path.c_str());
    std::printf("==== FLUJO UI: %d comprobaciones, %d fallos ====\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}