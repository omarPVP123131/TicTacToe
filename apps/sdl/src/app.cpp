// ============================================================================
//  app.cpp — implementación del controlador (app.hpp).
//  Traduce eventos y tiempo en acciones: pantallas, jugadas, turnos de la IA,
//  red (netplay), historial y configuración. No sabe dibujar ni abrir ventanas.
// ============================================================================
#include "app.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "domain/board.hpp"
#include "i18n/i18n.hpp"
#include "record/svg.hpp"
#include "sound/synth.hpp"
#include "font.hpp"
#include "view.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace app {

namespace {

// Pausa de UX antes de que la máquina mueva (para que se lea "piensa...").
constexpr std::uint32_t kThinkMs = 300;

ai::Level level_from_index(int index) {
    if (index == 0) return ai::Level::Easy;
    if (index == 1) return ai::Level::Normal;
    return ai::Level::Invincible;
}

// Fecha actual en formato YYYY-MM-DD, fijada aquí para el historial.
std::string today_date() {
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

// Semilla del reto diario: FNV-1a de la fecha. La misma fecha da la misma
// semilla en cualquier máquina y compilador, así que el reto es idéntico para
// todo el mundo (mismo tablero e mismas respuestas de la IA).
std::uint64_t daily_seed_for(const std::string& date) {
    std::uint64_t h = 1469598103934665603ULL;  // offset basis de FNV-1a 64
    for (unsigned char c : date) {
        h ^= static_cast<std::uint64_t>(c);
        h *= 1099511628211ULL;
    }
    return h;
}

// Recorta espacios en blanco de una cadena.
std::string trim(const std::string& s) {
    std::size_t a = 0;
    std::size_t b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

}  // namespace

// ----------------------------------------------------------------------------
//  Ciclo de vida
// ----------------------------------------------------------------------------
void App::init() {
    load_settings();
    engine.set_level(level_from_index(ui.level_index));

    sfx.open();
    sfx.set_enabled(ui.settings.sound);

    if (!history.load(history_path)) history = stats::History();
    refresh_stats();
    read_in_progress();  // ¿hay una partida a medias? el menú ofrecerá CONTINUAR

    game = game::Session(domain::PLAYER_X, ui.settings.side, ui.settings.k);
    ui.screen = ui::Screen::Menu;
    ui.screen_time = 0;
    ui.anim_now = 0;
    ui.hover = ui::kHoverNone;
}

void App::shutdown() {
    // Manda BYE al rival (si había partida) y cierra el socket: el otro lado
    // vuelve al menú en vez de quedarse esperando una jugada que no llega.
    net.shutdown();
    sfx.close();
}

// ----------------------------------------------------------------------------
//  Ajustes (configuracion.txt)
// ----------------------------------------------------------------------------
void App::load_settings() {
    ui.settings = ui::Settings{};
    ui.level_index = 2;
    if (!use_config_file) return;

    std::ifstream in(settings_path);
    if (!in) return;  // sin archivo: valores por defecto

    std::string line;
    while (std::getline(in, line)) {
        const std::string t = trim(line);
        if (t.empty() || t[0] == '#') continue;
        const std::size_t eq = t.find('=');
        if (eq == std::string::npos) continue;
        const std::string key = trim(t.substr(0, eq));
        const std::string val = trim(t.substr(eq + 1));
        const int n = std::atoi(val.c_str());
        // Claves en inglés (las que se escriben) y, por compatibilidad, las
        // antiguas en español: así un configuracion.txt de una versión previa
        // sigue cargando sin cambios.
        if (key == "theme" || key == "tema") ui.settings.theme = std::clamp(n, 0, ui::kThemeCount - 1);
        else if (key == "background" || key == "fondo") ui.settings.background = (n != 0);
        else if (key == "animations" || key == "animaciones") ui.settings.animations = (n != 0);
        else if (key == "quality" || key == "calidad") ui.settings.quality = (n == 0) ? 0 : 1;
        else if (key == "nodes" || key == "nodos") ui.settings.show_nodes = (n != 0);
        else if (key == "sound" || key == "sonido") ui.settings.sound = (n != 0);
        else if (key == "board" || key == "tablero") ui.settings.side = n;
        else if (key == "k") ui.settings.k = n;
        else if (key == "level" || key == "nivel") ui.level_index = std::clamp(n, 0, 2);
        else if (key == "language" || key == "idioma")
            ui.settings.language = std::clamp(n, 0, i18n::kLanguageCount - 1);
        else if (key == "texto" || key == "big_text" || key == "text")
            ui.settings.big_text = (n != 0);
    }
    // El idioma es estado global de la librería i18n: se fija al cargar.
    i18n::set_language(i18n::language_at(ui.settings.language));
    apply_text_scale();  // el ajuste «texto grande» también es global (fuente)
    // Saneamiento: el tablero es N×N con K en línea y K nunca supera N.
    ui.settings.side = std::clamp(ui.settings.side, 3, 5);
    if (ui.settings.k > ui.settings.side) ui.settings.k = ui.settings.side;
    if (ui.settings.k < 3) ui.settings.k = 3;
}

void App::save_settings() {
    if (!use_config_file) return;
    std::ofstream out(settings_path);
    if (!out) return;
    const ui::Settings& s = ui.settings;
    out << "# Configuración de Tres en Raya (se guarda sola)\n"
        << "theme=" << s.theme << '\n'
        << "background=" << (s.background ? 1 : 0) << '\n'
        << "animations=" << (s.animations ? 1 : 0) << '\n'
        << "quality=" << (s.quality > 0 ? 1 : 0) << '\n'
        << "nodes=" << (s.show_nodes ? 1 : 0) << '\n'
        << "sound=" << (s.sound ? 1 : 0) << '\n'
        << "board=" << s.side << '\n'
        << "k=" << s.k << '\n'
        << "level=" << ui.level_index << '\n'
        << "language=" << s.language << '\n'
        << "texto=" << (s.big_text ? 1 : 0) << '\n';
}

void App::apply_text_scale() {
    font::set_scale(ui.settings.big_text ? ui::kTextScaleBig : 1.0f);
}

// --- Partida a medias ----------------------------------------------------------
// Se guarda en un texto de una línea (misma idea que el historial):
//   partida1 <modo> <lado> <k> <nivel> <x> <o> <empates> <preset> <fecha diaria|-> <fecha puzle|->
//            <libre 0|1> <semilla> <X0,O4,...>
// Solo se escribe si la partida está en curso, no es online ni de espectador y
// ya tiene alguna jugada. Al terminar la partida el archivo se borra.
void App::save_in_progress() {
    if (ui.online || spectator || game.is_over() || game.history().empty()) return;
    saved = SavedGame{};
    saved.valid = true;
    saved.mode = puzzle ? 5 : (daily ? 3 : (vs_ai ? 0 : 1));
    saved.side = game.board().side();
    saved.k = game.board().win_length();
    saved.level = ui.level_index;
    saved.score_x = ui.score_x;
    saved.score_o = ui.score_o;
    saved.draws = ui.draws;
    saved.preset = ui.preset_moves;
    saved.daily_date = daily ? ui.daily_date : std::string();
    saved.puzzle_date = puzzle ? ui.puzzle_date : std::string();
    saved.free = puzzle_free;
    saved.yesterday = puzzle_yesterday;
    saved.seed = puzzle ? puzzle_seed : 0;
    for (const game::Move& m : game.history()) saved.moves.push_back(m);
    if (!use_save_file) return;
    std::ofstream out(save_path);
    if (!out) return;
    out << "partida1 " << saved.mode << ' ' << saved.side << ' ' << saved.k << ' ' << saved.level
        << ' ' << saved.score_x << ' ' << saved.score_o << ' ' << saved.draws << ' ' << saved.preset
        << ' ' << (saved.daily_date.empty() ? "-" : saved.daily_date) << ' '
        << (saved.puzzle_date.empty() ? "-" : saved.puzzle_date) << ' ' << (saved.free ? 1 : 0) << ' '
        << (saved.yesterday ? 1 : 0) << ' ' << saved.seed << ' ';
    for (std::size_t i = 0; i < saved.moves.size(); ++i) {
        if (i != 0) out << ',';
        out << saved.moves[i].player << static_cast<int>(saved.moves[i].cell);
    }
    out << '\n';
}

void App::clear_in_progress() {
    saved = SavedGame{};
    ui.can_continue = false;
    if (use_save_file) std::remove(save_path.c_str());
}

bool App::read_in_progress() {
    saved = SavedGame{};
    ui.can_continue = false;
    if (!use_save_file) return false;
    std::ifstream in(save_path);
    if (!in) return false;
    std::string magic, daily_date = "-", puzzle_date = "-", moves;
    int mode = 0, side = 3, k = 3, level = 2, sx = 0, so = 0, sd = 0, preset = 0, free = 0, yday = 0;
    std::uint64_t seed = 0;
    if (!(in >> magic >> mode >> side >> k >> level >> sx >> so >> sd >> preset >> daily_date >>
          puzzle_date >> free >> yday >> seed >> moves)) {
        return false;
    }
    if (magic != "partida1") return false;
    if (mode != 0 && mode != 1 && mode != 3 && mode != 5) return false;
    if (side < 3 || side > domain::kMaxSide || k < 3 || k > side) return false;
    if (level < 0 || level > 2) return false;
    // Las jugadas se validan de verdad: se reproducen en un tablero nuevo y
    // tienen que ser legales y dejar la partida sin terminar.
    std::vector<game::Move> mv;
    std::size_t start = 0;
    while (start < moves.size()) {
        const std::size_t comma = moves.find(',', start);
        const std::string tok =
            moves.substr(start, comma == std::string::npos ? std::string::npos : comma - start);
        if (tok.size() < 2 || (tok[0] != 'X' && tok[0] != 'O')) return false;
        const int cell = std::atoi(tok.c_str() + 1);
        if (cell < 0 || cell >= side * side) return false;
        mv.push_back(game::Move{tok[0], static_cast<std::uint8_t>(cell)});
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    if (mv.empty()) return false;
    game::Session probe(domain::PLAYER_X, side, k);
    for (const game::Move& m : mv) {
        if (probe.turn() != static_cast<domain::Player>(m.player)) return false;
        if (!probe.play(m.cell)) return false;
    }
    if (probe.is_over()) return false;  // terminada: no hay nada que continuar
    saved.valid = true;
    saved.mode = mode;
    saved.side = side;
    saved.k = k;
    saved.level = level;
    saved.score_x = sx;
    saved.score_o = so;
    saved.draws = sd;
    saved.preset = preset;
    saved.daily_date = (daily_date == "-") ? std::string() : daily_date;
    saved.puzzle_date = (puzzle_date == "-") ? std::string() : puzzle_date;
    saved.free = (free != 0);
    saved.yesterday = (yday != 0);
    saved.seed = seed;
    saved.moves = std::move(mv);
    ui.can_continue = true;
    return true;
}

void App::continue_game(std::uint32_t now) {
    if (!saved.valid) return;
    const SavedGame g = saved;  // start_game pisa `saved`
    start_game(g.mode, now);
    if (g.mode == 5) {
        // Puzle: se regenera con la semilla guardada (diario o libre) y se
        // vuelven a poner las jugadas que ya traía la posición.
        puzzle_def = ai::daily_puzzle(g.seed);
        game = game::Session(domain::PLAYER_X, 3, 3);
        puzzle_moves.clear();
        for (const ai::PuzzleMove& m : puzzle_def.moves) {
            if (game.play(m.cell)) {
                puzzle_moves.push_back(game::Move{m.player, static_cast<std::uint8_t>(m.cell)});
            }
        }
        ui.preset_moves = static_cast<int>(game.history().size());
        engine.set_level(ai::Level::Normal);
        engine.set_seed(g.seed);
        puzzle_seed = g.seed;
        puzzle_free = g.free;
        ui.puzzle_free = g.free;
        puzzle_yesterday = g.yesterday;
        ui.puzzle_yesterday = g.yesterday;
        ui.puzzle_date = g.puzzle_date;
    } else if (g.mode == 3) {
        // Reto diario: la IA vuelve a tener la semilla de la fecha del reto.
        ui.daily_date = g.daily_date;
        engine.set_seed(daily_seed_for(g.daily_date));
    } else {
        game = game::Session(domain::PLAYER_X, g.side, g.k);
        ui.level_index = g.level;
        engine.set_level(level_from_index(g.level));
    }
    for (const game::Move& m : g.moves) (void)game.play(m.cell);
    ui.score_x = g.score_x;
    ui.score_o = g.score_o;
    ui.draws = g.draws;
    ui.hint_cell = -1;
    ui.can_continue = false;
    save_in_progress();  // el archivo vuelve a reflejar la partida en curso
}

bool App::export_board_svg(const std::string& path) {
    const int n = game.board().side();
    const int k = game.board().win_length();
    std::string title = std::string(i18n::t("app.title")) + " · " + std::to_string(n) + "x" +
                        std::to_string(n) + " · K" + std::to_string(k);
    std::string caption;
    switch (game.state()) {
        case domain::State::XWins: caption = i18n::t("svg.x_wins"); break;
        case domain::State::OWins: caption = i18n::t("svg.o_wins"); break;
        case domain::State::Draw: caption = i18n::t("svg.draw"); break;
        default: caption = std::string(i18n::t("svg.turn")) + std::string(1, game.turn()); break;
    }
    const std::string svg = record::board_to_svg(game.board(), title, caption);
    std::ofstream out(path, std::ios::binary);
    if (!out) return false;
    out << svg;
    return out.good();
}

void App::reset_settings(std::uint32_t now) {
    (void)now;
    // Vuelve a los valores de fábrica: tema oscuro, fondo y animaciones, calidad
    // alta, nodos, sonido, 3×3·K3, nivel invencible y español. Si la partida
    // aún no tiene jugadas, el tablero cambia al instante.
    ui.settings = ui::Settings{};
    ui.level_index = 2;
    engine.set_level(level_from_index(ui.level_index));
    sfx.set_enabled(ui.settings.sound);
    i18n::set_language(i18n::Language::Spanish);
    apply_text_scale();  // «por defecto» también devuelve el texto a su tamaño
    if (game.history().empty()) {
        game = game::Session(domain::PLAYER_X, ui.settings.side, ui.settings.k);
    }
    save_settings();
    refresh_stats();
    sfx.play(sound::click());
}

void App::clear_history(std::uint32_t now) {
    (void)now;
    if (!ui.confirm_clear) {
        // Primer clic: el botón se arma («¿SEGURO?»). El segundo borra.
        ui.confirm_clear = true;
        sfx.play(sound::click());
        return;
    }
    history.clear();
    (void)history.save(history_path);
    ui.confirm_clear = false;
    refresh_stats();
    sfx.play(sound::click());
}

void App::refresh_stats() {
    const auto fill = [this](ai::Level lv, std::uint64_t& w, std::uint64_t& l,
                             std::uint64_t& d) {
        const stats::LevelStats s = history.stats_for(lv);
        w = s.wins;
        l = s.losses;
        d = s.draws;
    };
    fill(ai::Level::Easy, ui.stats_easy_w, ui.stats_easy_l, ui.stats_easy_d);
    fill(ai::Level::Normal, ui.stats_normal_w, ui.stats_normal_l, ui.stats_normal_d);
    fill(ai::Level::Invincible, ui.stats_inv_w, ui.stats_inv_l, ui.stats_inv_d);

    // Últimas 4 partidas, de la más antigua a la más reciente.
    // Reto diario: si ya se ha jugado hoy y cuántos días seguidos se ha ganado.
    const std::string today = today_date();
    ui.daily_today_done = history.daily_played(today);
    ui.daily_streak = history.daily_streak(today);
    ui.puzzle_today_done = history.puzzle_solved(today);
    ui.puzzle_today_state =
        ui.puzzle_today_done ? 1 : (history.puzzle_played(today) ? 2 : 0);
    // Mini-gráfico de los últimos 7 días (del más antiguo a hoy).
    const std::vector<stats::DayStat> week = history.last_days(today, ui::UiState::kWeekDays);
    for (int i = 0; i < ui::UiState::kWeekDays; ++i) {
        ui.week_games[i] = 0;
        ui.week_wins[i] = 0;
        ui.week_day[i] = 0;
        if (i < static_cast<int>(week.size())) {
            ui.week_games[i] = week[static_cast<std::size_t>(i)].games;
            ui.week_wins[i] = week[static_cast<std::size_t>(i)].wins;
            const std::string& date = week[static_cast<std::size_t>(i)].date;
            if (date.size() >= 10) ui.week_day[i] = std::atoi(date.c_str() + 8);
        }
    }

    // Página 2: resumen por modo (IA, reto diario, puzle) y calendario de 28 días.
    for (int i = 0; i < ui::kStatsModes; ++i) {
        ui.mode_total[i] = ui.mode_won[i] = ui.mode_lost[i] = ui.mode_draw[i] = 0;
    }
    for (const stats::GameResult& e : history.entries()) {
        const int m = e.puzzle ? 2 : (e.daily ? 1 : 0);
        ui.mode_total[m]++;
        if (e.result == stats::Result::XWins) ui.mode_won[m]++;
        else if (e.result == stats::Result::OWins) ui.mode_lost[m]++;
        else ui.mode_draw[m]++;
    }
    std::string days[ui::kStatsCalendarDays];
    std::string day = today;
    for (int i = ui::kStatsCalendarDays - 1; i >= 0; --i) {
        days[i] = day;
        day = stats::prev_day(day);
    }
    for (int i = 0; i < ui::kStatsCalendarDays; ++i) ui.streak_day[i] = 0;
    for (const stats::GameResult& e : history.entries()) {
        for (int i = 0; i < ui::kStatsCalendarDays; ++i) {
            if (days[i] != e.date) continue;
            if (e.result == stats::Result::XWins) ui.streak_day[i] = 2;
            else if (ui.streak_day[i] == 0) ui.streak_day[i] = 1;
        }
    }

    // Página 3: logros (función pura del historial y de la fecha de hoy).
    const std::vector<stats::AchievementState> ach = stats::evaluate_achievements(history, today);
    for (int i = 0; i < stats::kAchievements && i < static_cast<int>(ach.size()); ++i) {
        ui.ach_unlocked[i] = ach[static_cast<std::size_t>(i)].unlocked ? 1 : 0;
        ui.ach_progress[i] = ach[static_cast<std::size_t>(i)].progress;
        ui.ach_target[i] = ach[static_cast<std::size_t>(i)].target;
    }

    ui.recent.clear();
    ui.recent_index.clear();
    ui.recent_can_replay.clear();
    const auto& entries = history.entries();
    const std::size_t first = entries.size() > 4 ? entries.size() - 4 : 0;
    for (std::size_t i = first; i < entries.size(); ++i) {
        const stats::GameResult& e = entries[i];
        const char* tag = e.result == stats::Result::XWins
                              ? i18n::t("stats.result_win")
                              : (e.result == stats::Result::OWins ? i18n::t("stats.result_loss")
                                                                 : i18n::t("stats.result_draw"));
        const char* lvl = e.level == ai::Level::Easy
                              ? i18n::t("level.easy")
                              : (e.level == ai::Level::Normal ? i18n::t("level.normal")
                                                              : i18n::t("level.invincible"));
        ui.recent.push_back(e.date + "  " + tag + "  " + lvl);
        ui.recent_index.push_back(static_cast<int>(i));
        ui.recent_can_replay.push_back(e.moves.empty() ? '\0' : '1');
    }
}

// ----------------------------------------------------------------------------
//  Consulta
// ----------------------------------------------------------------------------
bool App::is_machine_turn() const {
    return vs_ai && !ui.online && !game.is_over() && game.turn() == domain::PLAYER_O;
}

bool App::is_my_turn() const {
    if (ui.online) {
        return ui.online_ready && !game.is_over() &&
               game.turn() == static_cast<domain::Player>(ui.my_role);
    }
    return !game.is_over() && game.turn() == domain::PLAYER_X;
}

void App::set_hover(int id) {
    if (id != ui.hover) ui.hover = id;
}

// ----------------------------------------------------------------------------
//  Acciones
// ----------------------------------------------------------------------------
void App::mark_local_move(int cell, domain::Player player, std::uint32_t now) {
    ui.last_move_cell = cell;
    ui.last_move_time = now;
    ui.last_move_player = static_cast<int>(player);
}

bool App::try_play_cell(int cell, std::uint32_t now) {
    if (ui.screen != ui::Screen::Playing) return false;
    if (ui.paused) return false;
    if (spectator) return false;  // IA vs IA: aquí no juega ninguna persona
    if (game.is_over()) return false;
    if (cell < 0 || cell >= game.board().cell_count()) return false;
    if (is_machine_turn()) return false;
    if (ui.online) {
        if (!ui.online_ready || !net.is_online()) return false;
        if (game.turn() != static_cast<domain::Player>(ui.my_role)) return false;
    }

    const domain::Player player = game.turn();  // turno actual antes de jugar
    if (!game.play(cell)) return false;
    ui.hint_cell = -1;  // la pista era para la jugada que se acaba de hacer
    mark_local_move(cell, player, now);
    if (ui.online) (void)net.send_move(cell);  // el rival juega su turno
    sfx.play(sound::tick());
    haptic(8);
    save_in_progress();  // por si se cierra el juego a mitad de partida
    return true;
}

void App::start_game(int mode, std::uint32_t now) {
    // Limpiar cualquier sesión anterior (por ejemplo, una partida online).
    if (ui.online) {
        net.shutdown();
        ui.online = false;
        ui.online_ready = false;
        ui.online_joining = false;
        ui.peer.clear();
    }
    clear_in_progress();  // una partida nueva sustituye a la que estaba a medias
    ui.status.clear();
    ui.status_tone = 0;
    ui.score_x = ui.score_o = ui.draws = 0;
    ui.win_time = -1;
    ui.last_move_cell = -1;
    ui.last_move_player = ' ';
    think_pending = false;
    replay_active = false;
    replay_playing = false;
    ui.replay.playing = false;
    ui.machine_thinking = false;
    ui.nodes_searched = 0;
    ui.hover = ui::kHoverNone;
    vs_ai = (mode == 0 || mode == 3 || mode == 4 || mode == 5);
    spectator = (mode == 4);
    daily = (mode == 3);
    puzzle = (mode == 5);
    ui.share_open = false;
    ui.preset_moves = 0;
    ui.hint_cell = -1;
    puzzle_free = false;
    puzzle_yesterday = false;
    game = game::Session(domain::PLAYER_X, ui.settings.side, ui.settings.k);
    engine.set_level(level_from_index(ui.level_index));
    engine.reset_nodes();

    if (mode == 3) {
        // Reto diario: tablero 3×3 fijo y IA Normal con semilla derivada de la
        // fecha. Todo el mundo juega el mismo reto, con las mismas respuestas.
        game = game::Session(domain::PLAYER_X, 3, 3);
        engine.set_level(ai::Level::Normal);
        engine.set_seed(daily_seed_for(today_date()));
    }
    if (mode == 5) {
        // Puzle diario: posición fija con victoria forzada en 1-2 jugadas,
        // derivada de la fecha (igual para todo el mundo). Se juega contra la
        // IA Normal y se reconstruye aplicando las jugadas que la generaron.
        const std::string today = today_date();
        puzzle_seed = daily_seed_for(today);
        puzzle_def = ai::daily_puzzle(puzzle_seed);
        game = game::Session(domain::PLAYER_X, 3, 3);
        puzzle_moves.clear();
        for (const ai::PuzzleMove& m : puzzle_def.moves) {
            if (game.play(m.cell)) {
                puzzle_moves.push_back(game::Move{m.player, static_cast<std::uint8_t>(m.cell)});
            }
        }
        ui.preset_moves = static_cast<int>(game.history().size());
        engine.set_level(ai::Level::Normal);
        engine.set_seed(puzzle_seed);
    }
    ui.paused = false;
    ui.spectator = spectator;
    ui.daily = daily;
    ui.daily_date = daily ? today_date() : std::string();
    ui.puzzle = puzzle;
    ui.puzzle_free = false;
    ui.puzzle_yesterday = false;
    ui.puzzle_date = puzzle ? today_date() : std::string();

    if (mode == 2) {
#ifdef __EMSCRIPTEN__
        // El navegador no tiene sockets UDP: el modo online no aplica aquí.
        ui.status = i18n::t("online.browser");
        ui.status_tone = 2;
        sfx.play(sound::click());
        return;  // nos quedamos en el menú
#else
        if (!net.start(net_port, join_host, join_port)) {
            // Puerto ocupado u otro fallo de red: se explica y se vuelve al menú.
            ui.status = std::string(i18n::t("online.no_port")) + std::to_string(net_port);
            ui.status_tone = 2;
            sfx.play(sound::click());
            return;
        }
        ui.online = true;
        ui.online_ready = false;
        ui.online_joining = true;
        ui.my_role = 'X';
        ui.status = net.has_join() ? (std::string(i18n::t("online.connecting")) + join_host + "...")
                                   : std::string(i18n::t("online.searching"));
        ui.status_tone = 2;
#endif
    }

    ui.screen = ui::Screen::Playing;
    ui.screen_time = now;
    sfx.play(sound::click());
}

void App::new_round(std::uint32_t now) {
    if (ui.online) {
        // Revancha online: ambos tableros vuelven a vacío y la X abre; no hace
        // falta mensaje (los dos reinician igual). Si aún no hay rival, se
        // espera tal cual.
        if (net.is_online() && ui.online_ready) {
            net.restart_round(game);
            ui.win_time = -1;
            ui.last_move_cell = -1;
            ui.last_move_player = ' ';
            ui.status.clear();
            ui.status_tone = 1;
            ui.hover = ui::kHoverNone;
            ui.screen = ui::Screen::Playing;
            ui.screen_time = now;
            sfx.play(sound::click());
        }
        return;
    }
    clear_in_progress();  // la revancha es una partida nueva
    if (puzzle) {
        // El puzle se repite igual: misma posición y misma IA.
        game = game::Session(domain::PLAYER_X, 3, 3);
        for (const ai::PuzzleMove& m : puzzle_def.moves) (void)game.play(m.cell);
        ui.win_time = -1;
        ui.last_move_cell = -1;
        ui.last_move_player = ' ';
        ui.hint_cell = -1;
        think_pending = false;
        ui.paused = false;
        ui.machine_thinking = false;
        ui.nodes_searched = 0;
        ui.hover = ui::kHoverNone;
        ui.share_open = false;
        ui.screen = ui::Screen::Playing;
        ui.screen_time = now;
        sfx.play(sound::click());
        return;
    }
    ui.hint_cell = -1;
    game = game::Session(domain::PLAYER_X, ui.settings.side, ui.settings.k);
    ui.win_time = -1;
    ui.last_move_cell = -1;
    ui.last_move_player = ' ';
    think_pending = false;
    ui.paused = false;
    ui.machine_thinking = false;
    ui.nodes_searched = 0;
    ui.hover = ui::kHoverNone;
    ui.share_open = false;
    ui.screen = ui::Screen::Playing;
    ui.screen_time = now;
    sfx.play(sound::click());
}

void App::undo_move(std::uint32_t now) {
    (void)now;
    if (ui.online) return;  // no se deshace en partida online
    if (ui.screen != ui::Screen::Playing || game.history().empty()) return;
    // Contra la máquina se quitan dos jugadas (la respuesta y la nuestra) para
    // que el turno vuelva al humano; en 2 jugadores, solo una.
    if (vs_ai && game.history().back().player == domain::PLAYER_O) (void)game.undo();
    if (!game.history().empty()) (void)game.undo();
    ui.last_move_cell = -1;
    ui.last_move_player = ' ';
    ui.hint_cell = -1;
    ui.win_time = -1;
    think_pending = false;
    ui.machine_thinking = false;
    if (game.history().empty()) clear_in_progress();
    else save_in_progress();
    sfx.play(sound::click());
}

void App::go_menu(std::uint32_t now) {
    if (ui.online) {
        net.shutdown();  // manda BYE al rival y cierra el socket
        ui.online = false;
        ui.online_ready = false;
        ui.online_joining = false;
        ui.peer.clear();
    }
    ui.status.clear();
    ui.status_tone = 0;
    ui.hover = ui::kHoverNone;
    ui.spectator = false;
    ui.daily = false;
    ui.daily_date.clear();
    spectator = false;
    daily = false;
    ui.machine_thinking = false;
    think_pending = false;
    replay_active = false;
    replay_playing = false;
    ui.replay.playing = false;
    ui.win_time = -1;
    ui.last_move_cell = -1;
    ui.last_move_player = ' ';
    ui.hint_cell = -1;
    ui.puzzle_free = false;
    ui.puzzle_yesterday = false;
    puzzle_free = false;
    puzzle_yesterday = false;
    game = game::Session(domain::PLAYER_X, ui.settings.side, ui.settings.k);
    ui.screen = ui::Screen::Menu;
    ui.screen_time = now;
    ui.attract = false;
    ui.can_continue = saved.valid;  // ¿se dejó una partida a medias?
    last_input_ms = now;  // el menú vuelve a contar desde cero
    refresh_stats();
    sfx.play(sound::click());
}

void App::open_stats(std::uint32_t now) {
    refresh_stats();
    ui.confirm_clear = false;
    ui.paused = false;
    ui.previous = ui.screen;
    ui.screen = ui::Screen::Stats;
    ui.screen_time = now;
    ui.hover = ui::kHoverNone;
    ui.stats_page = 0;  // siempre se entra por la página de niveles
    ui.confirm_clear = false;
    sfx.play(sound::click());
}

void App::open_settings(std::uint32_t now) {
    ui.paused = false;
    ui.previous = ui.screen;
    ui.screen = ui::Screen::Settings;
    ui.screen_time = now;
    ui.hover = ui::kHoverNone;
    sfx.play(sound::click());
}

void App::back_from_overlay(std::uint32_t now) {
    ui.confirm_clear = false;
    ui.screen = ui.previous;
    ui.screen_time = now;
    ui.hover = ui::kHoverNone;
    sfx.play(sound::click());
}

// --- Repetición de una partida guardada ---------------------------------------
// La repetición no juega: reconstruye el tablero jugada a jugada a partir de
// las jugadas guardadas en el historial (o de la partida recién terminada).
void App::open_replay_from_game(std::uint32_t now) {
    if (ui.screen != ui::Screen::Result || game.history().empty()) return;
    replay_moves = game.history();
    replay_game = game::Session(domain::PLAYER_X, game.board().side(), game.board().win_length());
    replay_index = 0;
    replay_playing = false;
    replay_active = true;
    ui.replay.date = today_date();
    ui.replay.result = game.state() == domain::State::XWins
                           ? 0
                           : (game.state() == domain::State::OWins ? 1 : 2);
    ui.replay.level = engine.level() == ai::Level::Easy
                          ? 0
                          : (engine.level() == ai::Level::Normal ? 1 : 2);
    ui.replay.index = 0;
    ui.replay.total = static_cast<int>(replay_moves.size());
    ui.replay.playing = false;
    ui.previous_before_replay = ui.previous;
    ui.previous = ui.screen;
    ui.screen = ui::Screen::Replay;
    ui.screen_time = now;
    ui.hover = ui::kHoverNone;
    ui.win_time = -1;
    ui.last_move_cell = -1;
    ui.last_move_player = ' ';
    sfx.play(sound::click());
}

void App::open_replay_entry(std::size_t entry_index, std::uint32_t now) {
    const auto& entries = history.entries();
    if (entry_index >= entries.size()) return;
    const stats::GameResult& e = entries[entry_index];
    if (e.moves.empty()) return;  // entradas antiguas: no hay jugadas que repetir
    const int side = (e.side >= 3) ? e.side : ui.settings.side;
    const int k = (e.k >= 3 && e.k <= side) ? e.k : side;
    replay_moves.clear();
    for (const stats::MoveRecord& m : e.moves) {
        replay_moves.push_back(game::Move{m.player, static_cast<std::uint8_t>(m.cell)});
    }
    replay_game = game::Session(domain::PLAYER_X, side, k);
    replay_index = 0;
    replay_playing = false;
    replay_active = true;
    ui.replay.date = e.date;
    ui.replay.result = e.result == stats::Result::XWins ? 0
                        : (e.result == stats::Result::OWins ? 1 : 2);
    ui.replay.level = e.level == ai::Level::Easy ? 0
                       : (e.level == ai::Level::Normal ? 1 : 2);
    ui.replay.index = 0;
    ui.replay.total = static_cast<int>(replay_moves.size());
    ui.replay.playing = false;
    ui.previous_before_replay = ui.previous;
    ui.previous = ui.screen;
    ui.screen = ui::Screen::Replay;
    ui.screen_time = now;
    ui.hover = ui::kHoverNone;
    ui.win_time = -1;
    ui.last_move_cell = -1;
    ui.last_move_player = ' ';
    sfx.play(sound::click());
}

void App::replay_step(int delta, std::uint32_t now, bool auto_play) {
    if (!replay_active) return;
    const int total = static_cast<int>(replay_moves.size());
    int target = static_cast<int>(replay_index) + delta;
    target = std::clamp(target, 0, total);
    // Avanzar: se juegan las jugadas guardadas (si una no es legal, se para).
    while (static_cast<int>(replay_index) < target) {
        const game::Move m = replay_moves[replay_index];
        if (!replay_game.play(m.cell)) break;
        ++replay_index;
        mark_local_move(m.cell, m.player, now);
    }
    // Retroceder: se deshace (reconstrucción exacta del tablero).
    while (static_cast<int>(replay_index) > target) {
        if (!replay_game.undo()) break;
        --replay_index;
        const auto& hist = replay_game.history();
        ui.last_move_cell = hist.empty() ? -1 : static_cast<int>(hist.back().cell);
        ui.last_move_player = hist.empty() ? ' ' : static_cast<int>(hist.back().player);
        ui.last_move_time = now;
    }
    ui.win_time = replay_game.is_over() ? static_cast<int>(now) : -1;
    ui.replay.index = static_cast<int>(replay_index);
    if (!auto_play) {
        replay_playing = false;
        ui.replay.playing = false;
        sfx.play(sound::tick());
    }
    if (replay_index >= replay_moves.size()) {
        replay_playing = false;
        ui.replay.playing = false;
    }
}

void App::replay_toggle(std::uint32_t now) {
    if (!replay_active) return;
    if (!replay_playing && replay_index >= replay_moves.size()) {
        // Al final, «reproducir» vuelve a empezar desde el principio.
        replay_game = game::Session(domain::PLAYER_X, replay_game.board().side(),
                                    replay_game.board().win_length());
        replay_index = 0;
        ui.replay.index = 0;
        ui.win_time = -1;
        ui.last_move_cell = -1;
        ui.last_move_player = ' ';
    }
    replay_playing = !replay_playing;
    ui.replay.playing = replay_playing;
    replay_last_step = now;
    sfx.play(sound::click());
}

void App::replay_exit(std::uint32_t now) {
    replay_active = false;
    replay_playing = false;
    ui.replay.playing = false;
    // Vuelve a la pantalla desde la que se abrió (resultado o estadísticas) y
    // restaura el overlay que había debajo, para que otro ESC siga funcionando
    // (si se venía de ESTADÍSTICAS, el siguiente ESC tiene que ir al menú).
    ui.screen = ui.previous;
    ui.previous = ui.previous_before_replay;
    ui.screen_time = now;
    ui.hover = ui::kHoverNone;
    sfx.play(sound::click());
}

void App::toggle_sound() {
    ui.settings.sound = !ui.settings.sound;
    sfx.set_enabled(ui.settings.sound);
    save_settings();
    if (ui.settings.sound) sfx.play(sound::click());
}

void App::toggle_language() {
    ui.settings.language = (ui.settings.language + 1) % i18n::kLanguageCount;
    i18n::set_language(i18n::language_at(ui.settings.language));
    refresh_stats();  // las etiquetas del historial salen de la tabla
    save_settings();
    sfx.play(sound::click());
}

void App::toggle_pause(std::uint32_t now) {
    if (ui.screen != ui::Screen::Playing || ui.online || game.is_over()) return;
    ui.paused = !ui.paused;
    think_pending = false;
    ui.machine_thinking = false;
    ui.hover = ui::kHoverNone;
    ui.screen_time = now;
    sfx.play(sound::click());
}

void App::start_puzzle(std::uint32_t now) {
    start_game(5, now);
}

void App::start_free_puzzle(std::uint32_t now) {
    // Puzle libre: misma mecánica que el diario, pero con una semilla al azar
    // (no depende de la fecha y no cuenta para el puzle de hoy). Se juega
    // igual contra la IA Normal.
    start_game(5, now);  // deja el modo puzle y la interfaz listos
    const std::uint64_t seed = static_cast<std::uint64_t>(std::time(nullptr)) ^
                               (static_cast<std::uint64_t>(SDL_GetTicks()) << 20);
    puzzle_seed = seed;
    puzzle_def = ai::daily_puzzle(seed);
    game = game::Session(domain::PLAYER_X, 3, 3);
    puzzle_moves.clear();
    for (const ai::PuzzleMove& m : puzzle_def.moves) {
        if (game.play(m.cell)) {
            puzzle_moves.push_back(game::Move{m.player, static_cast<std::uint8_t>(m.cell)});
        }
    }
    ui.preset_moves = static_cast<int>(game.history().size());
    engine.set_level(ai::Level::Normal);
    engine.set_seed(seed);
    puzzle_free = true;
    ui.puzzle_free = true;
    puzzle_yesterday = false;
    ui.puzzle_yesterday = false;
    ui.puzzle_date.clear();
    ui.hint_cell = -1;
}

void App::start_yesterday_puzzle(std::uint32_t now) {
    // Puzle de ayer: el mismo generador con la semilla de la fecha de ayer.
    // Se juega igual que el diario, pero no cuenta para el puzle de hoy.
    const std::string day = stats::prev_day(today_date());
    start_game(5, now);
    const std::uint64_t seed = daily_seed_for(day);
    puzzle_seed = seed;
    puzzle_def = ai::daily_puzzle(seed);
    game = game::Session(domain::PLAYER_X, 3, 3);
    puzzle_moves.clear();
    for (const ai::PuzzleMove& m : puzzle_def.moves) {
        if (game.play(m.cell)) {
            puzzle_moves.push_back(game::Move{m.player, static_cast<std::uint8_t>(m.cell)});
        }
    }
    ui.preset_moves = static_cast<int>(game.history().size());
    engine.set_level(ai::Level::Normal);
    engine.set_seed(seed);
    puzzle_free = false;
    ui.puzzle_free = false;
    puzzle_yesterday = true;
    ui.puzzle_yesterday = true;
    ui.puzzle_date = day;
    ui.hint_cell = -1;
}

void App::show_hint(std::uint32_t now) {
    // Solo en el puzle, con la partida en curso y en el turno de la X: marca
    // con un aro la casilla de la solución (la que calculó el generador).
    if (!ui.puzzle || ui.screen != ui::Screen::Playing || ui.paused) return;
    if (game.is_over() || game.turn() != domain::PLAYER_X) return;
    if (puzzle_def.solution < 0 || puzzle_def.solution >= game.board().cell_count()) return;
    if (!game.board().is_free(puzzle_def.solution)) return;
    ui.hint_cell = puzzle_def.solution;
    ui.hint_time = now;
    sfx.play(sound::click());
}

void App::close_share() {
    ui.share_open = false;
    ui.hover = ui::kHoverNone;
    sfx.play(sound::click());
}

void App::share_result(std::uint32_t now) {
    (void)now;
    if (ui.screen != ui::Screen::Result) return;
    if (!ui.daily && !ui.puzzle) return;
    const domain::State st = game.state();
    const int moves = std::max(0, static_cast<int>(game.history().size()) - ui.preset_moves);
    const std::string date = ui.puzzle ? ui.puzzle_date : ui.daily_date;
    const char* kind = ui.puzzle ? i18n::t(ui.puzzle_yesterday ? "share.puzzle_yesterday"
                                          : (ui.puzzle_free ? "share.puzzle_free" : "share.puzzle"))
                                 : i18n::t("share.daily");
    const char* res = st == domain::State::XWins   ? i18n::t("share.win")
                      : st == domain::State::OWins ? i18n::t("share.loss")
                                                   : i18n::t("share.draw");
    const char* lvl = engine.level() == ai::Level::Easy   ? i18n::t("level.easy")
                      : engine.level() == ai::Level::Normal ? i18n::t("level.normal")
                                                            : i18n::t("level.invincible");
    const std::string line1 = std::string("TRES EN RAYA · ") + kind + date;
    const std::string line2 = std::string(res) + std::to_string(moves) + i18n::t("share.moves") +
                              i18n::t("share.level") + lvl;
    // Secuencia de jugadas: X = 🟥, O = 🟦 (solo las del jugador: el puzle
    // ya trae unas cuantas hechas).
    std::string seq_plain;
    std::string seq_emoji;
    const auto& hist = game.history();
    for (std::size_t i = static_cast<std::size_t>(ui.preset_moves); i < hist.size(); ++i) {
        if (!seq_plain.empty()) seq_plain += " ";
        seq_plain += hist[i].player;
        seq_emoji += (hist[i].player == domain::PLAYER_X) ? "\xF0\x9F\x9F\xA5" : "\xF0\x9F\x9F\xA6";
    }
    ui.share_lines = {line1, line2, seq_plain};
    ui.share_text = line1 + "\n" + line2 + "\n" + seq_emoji;
    ui.share_open = true;
    ui.share_copied = false;
    ui.share_sheet = false;
#ifdef __EMSCRIPTEN__
    // En el navegador el portapapeles es asíncrono y puede pedir permiso. Si
    // existe el menú de compartir del sistema (navigator.share, típico en
    // móvil) se usa ese, que es lo que la gente espera; si no, o si el usuario
    // lo cancela, se cae al portapapeles. El texto siempre se ve en el panel
    // para copiarlo a mano si todo falla.
    const int sheet = EM_ASM_INT(
        {
            try {
                var text = UTF8ToString($0);
                if (navigator.share) {
                    var data = { text: text };
                    if (!navigator.canShare || navigator.canShare(data)) {
                        navigator.share(data).then(
                            function () { window.TTT_share_ok = 1; },
                            function () {
                                // Cancelado o sin permiso: se intenta copiar.
                                try {
                                    if (navigator.clipboard && navigator.clipboard.writeText) {
                                        navigator.clipboard.writeText(text).then(
                                            function () { window.TTT_clipboard_ok = 1; },
                                            function () { window.TTT_clipboard_ok = 0; });
                                    }
                                } catch (e) { /* sin portapapeles: se ignora */ }
                            });
                        return 1;
                    }
                }
                if (navigator.clipboard && navigator.clipboard.writeText) {
                    navigator.clipboard.writeText(text).then(
                        function () { window.TTT_clipboard_ok = 1; },
                        function () { window.TTT_clipboard_ok = 0; });
                }
            } catch (e) { /* sin compartir ni portapapeles: se ignora */ }
            return 0;
        },
        ui.share_text.c_str());
    ui.share_sheet = (sheet != 0);
    ui.share_copied = !ui.share_sheet;
#else
    ui.share_copied = SDL_SetClipboardText(ui.share_text.c_str()) == 0;
#endif
    sfx.play(sound::click());
}

void App::open_help(std::uint32_t now) {
    ui.previous = ui.screen;
    ui.paused = false;
    ui.screen = ui::Screen::Help;
    ui.screen_time = now;
    ui.hover = ui::kHoverNone;
    sfx.play(sound::click());
}

namespace {
// Modo demostración: segundos de menú sin tocar nada antes de arrancar, y
// ritmo de la partida de la IA contra sí misma.
constexpr std::uint32_t kAttractDelayMs = 12000;
constexpr std::uint32_t kAttractMoveMs = 700;
constexpr std::uint32_t kAttractRestartMs = 2600;
}  // namespace

void App::haptic(int ms) {
    // Vibración háptica en móvil: sigue al ajuste de sonido y solo actúa en
    // dispositivos táctiles (shell.html lo detecta con `pointer: coarse`).
    if (!ui.settings.sound) return;
#ifdef __EMSCRIPTEN__
    EM_ASM(
        {
            try {
                if (window.TTT_touch && navigator.vibrate) navigator.vibrate($0);
            } catch (e) { /* sin vibración: se ignora */ }
        },
        ms);
#else
    (void)ms;  // el escritorio no vibra
#endif
}

void App::apply_preset(int col) {
    // Los 4 preajustes del menú: 3×3·K3, 4×4·K4, 5×5·K4 y 5×5·K5.
    static const int sides[4] = {3, 4, 5, 5};
    static const int ks[4] = {3, 4, 4, 5};
    if (col < 0 || col > 3) return;
    ui.settings.side = sides[col];
    ui.settings.k = ks[col];
    if (game.history().empty()) {
        game = game::Session(domain::PLAYER_X, ui.settings.side, ui.settings.k);
    }
    save_settings();
    sfx.play(sound::click());
}

void App::apply_setting_row(int row, int col) {
    ui::Settings& s = ui.settings;
    bool board_changed = false;
    switch (row) {
        case 0:  // TEMA
            s.theme = std::clamp(col, 0, ui::kThemeCount - 1);
            break;
        case 1:  // FONDO
            s.background = (col == 0);
            break;
        case 2:  // ANIMACIONES
            s.animations = (col == 0);
            break;
        case 3:  // CALIDAD (con low_perf no hay supersampling: no-op)
            if (!ui.low_perf) s.quality = (col == 1) ? 1 : 0;
            break;
        case 4:  // NODOS DE LA IA
            s.show_nodes = (col == 0);
            break;
        case 5:  // SONIDO
            s.sound = (col == 0);
            sfx.set_enabled(s.sound);
            break;
        case 6: {  // TABLERO (N)
            const int side = std::clamp(3 + col, 3, 5);
            if (side != s.side) {
                s.side = side;
                board_changed = true;
            }
            if (s.k > s.side) s.k = s.side;
            break;
        }
        case 7: {  // K EN LÍNEA
            const int k = 3 + col;
            if (k <= s.side && k != s.k) {
                s.k = k;
                board_changed = true;
            }
            break;
        }
        case 8:  // IDIOMA (español / inglés / portugués): cambia en caliente
            s.language = col;
            i18n::set_language(i18n::language_at(s.language));
            refresh_stats();  // las etiquetas del historial salen de la tabla
            break;
        case 9:  // TEXTO GRANDE (accesibilidad): escala la fuente vectorial
            s.big_text = (col == 1);
            apply_text_scale();
            refresh_stats();
            break;
        default:
            return;
    }
    // Si la partida aún no tiene jugadas, el tablero cambia al instante.
    if (board_changed && game.history().empty()) {
        game = game::Session(domain::PLAYER_X, s.side, s.k);
    }
    save_settings();
    sfx.play(sound::click());
}

void App::on_round_over(std::uint32_t now) {
    const domain::State st = game.state();
    switch (st) {
        case domain::State::XWins:
            ui.score_x++;
            // Con el reloj congelado (capturas E2E) el instante del triunfo es
            // fijo, para que la captura salga idéntica en cualquier máquina.
            ui.win_time =
                static_cast<int>(ui.anim_frozen ? (ui.anim_freeze_ms - 400u) : now);
            sfx.play(sound::victory());
            haptic(30);
            break;
        case domain::State::OWins:
            ui.score_o++;
            ui.win_time =
                static_cast<int>(ui.anim_frozen ? (ui.anim_freeze_ms - 400u) : now);
            sfx.play(sound::victory());
            haptic(30);
            break;
        case domain::State::Draw:
            ui.draws++;
            ui.win_time = -1;
            sfx.play(sound::draw());
            haptic(15);
            break;
        default:
            return;
    }

    // Solo se registran las partidas contra la máquina (el jugador es la X).
    // En modo espectador no hay jugador: la partida no cuenta para las
    // estadísticas.
    if (vs_ai && !ui.online && !spectator) {
        stats::GameResult r;
        r.date = today_date();
        r.result = st == domain::State::XWins
                       ? stats::Result::XWins
                       : (st == domain::State::OWins ? stats::Result::OWins : stats::Result::Draw);
        r.winner = st == domain::State::XWins
                       ? domain::PLAYER_X
                       : (st == domain::State::OWins ? domain::PLAYER_O : domain::EMPTY);
        r.level = engine.level();
        // Se guardan también el tablero y las jugadas: son los que permiten
        // REPETIR la partida después, incluso tras reiniciar el juego.
        r.side = game.board().side();
        r.k = game.board().win_length();
        r.daily = daily;
        r.puzzle = puzzle && !puzzle_free && !puzzle_yesterday;  // ni el libre ni el de ayer
        for (const game::Move& m : game.history()) {
            r.moves.push_back(stats::MoveRecord{m.player, m.cell});
        }
        history.add(r);
        (void)history.save(history_path);
        refresh_stats();
    }

    clear_in_progress();  // terminada: no hay partida a medias que continuar
    ui.hover = ui::kHoverNone;
    ui.machine_thinking = false;
    think_pending = false;
    ui.screen = ui::Screen::Result;
    ui.screen_time = now;

    // Traza del piloto automático (útil en los logs de CI).
    if (autopilot) {
        const char* name = st == domain::State::XWins
                               ? "gana X"
                               : (st == domain::State::OWins ? "gana O" : "empate");
        std::fprintf(stderr, "[autopiloto] ronda %d: %s\n", autopilot_rounds + 1, name);
    }
}

// ----------------------------------------------------------------------------
//  Navegación por teclado
// ----------------------------------------------------------------------------
int App::hover_focus_next(int delta) {
    std::vector<int> ids;
    switch (ui.screen) {
        case ui::Screen::Menu:
            ids = {ui::kHoverVsAi, ui::kHoverTwoPlayers, ui::kHoverOnline, ui::kHoverDaily,
                   ui::kHoverSpectator, ui::kHoverPuzzle};
            for (int c = 0; c < 3; ++c) ids.push_back(ui::kHoverQuickLevel - c);
            for (int c = 0; c < 4; ++c) ids.push_back(ui::kHoverQuickTheme - c);
            for (int c = 0; c < 4; ++c) ids.push_back(ui::kHoverQuickBoard - c);
            ids.push_back(ui::kHoverHelp);
            ids.push_back(ui::kHoverSound);
            ids.push_back(ui::kHoverGear);
            ids.push_back(ui::kHoverSettings);
            ids.push_back(ui::kHoverStats);
            if (ui.can_continue) ids.push_back(ui::kHoverContinue);
            break;
        case ui::Screen::Result:
            if (ui.share_open) {
                ids = {ui::kHoverShareClose};
            } else {
                ids = {ui::kHoverRevancha, ui::kHoverMenuResult, ui::kHoverStatsResult};
                if (ui.daily || ui.puzzle) ids.push_back(ui::kHoverShare);
            }
            break;
        case ui::Screen::Stats: {
            // Las filas de últimas partidas que tienen jugadas guardadas
            // también se pueden enfocar (Enter las abre en la repetición).
            for (int i = 0; i < static_cast<int>(ui.recent_index.size()) && i < 4; ++i) {
                if (ui.recent_can_replay[i]) ids.push_back(ui::kHoverRecentBase - i);
            }
            ids.push_back(ui::kHoverStatsPrev);
            ids.push_back(ui::kHoverStatsNext);
            ids.push_back(ui::kHoverStatsBack);
            ids.push_back(ui::kHoverStatsClear);
            break;
        }
        case ui::Screen::Replay:
            ids = {ui::kHoverReplayPrev, ui::kHoverReplayPlay, ui::kHoverReplayNext,
                   ui::kHoverReplayExit};
            break;
        case ui::Screen::Help:
            ids = {ui::kHoverHelpBack};
            break;
        case ui::Screen::Settings: {
            const int counts[ui::kSettingsRows] = {4, 2, 2, 2, 2, 2, 3, 3, 2};
            for (int row = 0; row < ui::kSettingsRows; ++row) {
                for (int col = 0; col < counts[row]; ++col) {
                    if (row == 7 && 3 + col > ui.settings.side) continue;  // K > N: no aplica
                    ids.push_back(ui::kHoverSetBase - row * 10 - col);
                }
            }
            ids.push_back(ui::kHoverSettingsBack);
            ids.push_back(ui::kHoverSettingsReset);
            break;
        }
        case ui::Screen::Playing:
            break;  // en la partida las flechas mueven el cursor del tablero
    }
    if (ids.empty()) return ui::kHoverNone;
    const int n = static_cast<int>(ids.size());
    int idx = -1;
    for (int i = 0; i < n; ++i) {
        if (ids[i] == ui.hover) {
            idx = i;
            break;
        }
    }
    // Sin nada enfocado, la primera flecha va al primer elemento (o al último
    // si se va hacia atrás): así el teclado siempre tiene por dónde empezar.
    if (idx < 0) idx = (delta > 0) ? -1 : 0;
    idx = ((idx + delta) % n + n) % n;
    return ids[idx];
}

// ----------------------------------------------------------------------------
//  Activación (clic, Enter)
// ----------------------------------------------------------------------------
void App::activate_hover(std::uint32_t now) {
    const int h = ui.hover;
    switch (ui.screen) {
        case ui::Screen::Menu:
            if (h == ui::kHoverVsAi) start_game(0, now);
            else if (h == ui::kHoverTwoPlayers) start_game(1, now);
            else if (h == ui::kHoverOnline) start_game(2, now);
            else if (h == ui::kHoverDaily) start_game(3, now);
            else if (h == ui::kHoverSpectator) start_game(4, now);
            else if (h == ui::kHoverPuzzle) start_puzzle(now);
            else if (h == ui::kHoverSound) toggle_sound();
            else if (h == ui::kHoverLanguage) toggle_language();
            else if (h == ui::kHoverHelp) open_help(now);
            else if (h == ui::kHoverGear || h == ui::kHoverSettings) open_settings(now);
            else if (h == ui::kHoverStats) open_stats(now);
            else if (h == ui::kHoverContinue) continue_game(now);
            else if (h >= ui::kHoverQuickLevel - 2 && h <= ui::kHoverQuickLevel) {
                ui.level_index = ui::kHoverQuickLevel - h;
                engine.set_level(level_from_index(ui.level_index));
                save_settings();
                sfx.play(sound::click());
            } else if (h >= ui::kHoverQuickTheme - 3 && h <= ui::kHoverQuickTheme) {
                ui.settings.theme = ui::kHoverQuickTheme - h;
                save_settings();
                sfx.play(sound::click());
            } else if (h >= ui::kHoverQuickBoard - 3 && h <= ui::kHoverQuickBoard) {
                apply_preset(ui::kHoverQuickBoard - h);
            }
            break;

        case ui::Screen::Playing: {
            const int cells = game.board().cell_count();
            if (h >= 0 && h < cells) try_play_cell(h, now);
            else if (h == ui::kHoverNew) new_round(now);
            else if (h == ui::kHoverUndo) undo_move(now);
            else if (h == ui::kHoverMenuPlaying) go_menu(now);
            else if (h == ui::kHoverSound) toggle_sound();
            else if (h == ui::kHoverLanguage) toggle_language();
            else if (h == ui::kHoverPause) toggle_pause(now);
            else if (h == ui::kHoverHint) show_hint(now);
            else if (h == ui::kHoverGear) open_settings(now);
            break;
        }

        case ui::Screen::Result:
            if (ui.share_open) {
                if (h == ui::kHoverShareClose) close_share();
                break;
            }
            if (h == ui::kHoverRevancha) new_round(now);
            else if (h == ui::kHoverMenuResult) go_menu(now);
            else if (h == ui::kHoverStatsResult) open_stats(now);
            else if (h == ui::kHoverShare) share_result(now);
            break;

        case ui::Screen::Stats:
            if (h == ui::kHoverStatsBack) {
                back_from_overlay(now);
            } else if (h == ui::kHoverStatsClear) {
                clear_history(now);
            } else if (h == ui::kHoverStatsPrev || h == ui::kHoverStatsNext) {
                // Tres páginas: la flecha avanza y la otra retrocede (con
                // tres, «una menos» y «una más» ya no son lo mismo).
                ui.stats_page = (ui.stats_page + (h == ui::kHoverStatsNext ? 1 : ui::kStatsPages - 1)) %
                                ui::kStatsPages;
                ui.hover = ui::kHoverNone;
                sfx.play(sound::click());
            } else if (h <= ui::kHoverRecentBase && h > ui::kHoverRecentBase - 4) {
                const int row = ui::kHoverRecentBase - h;
                if (row < static_cast<int>(ui.recent_index.size()) && ui.recent_can_replay[row]) {
                    open_replay_entry(static_cast<std::size_t>(ui.recent_index[row]), now);
                }
            }
            break;

        case ui::Screen::Help:
            if (h == ui::kHoverHelpBack) back_from_overlay(now);
            break;

        case ui::Screen::Replay:
            if (h == ui::kHoverReplayPrev) replay_step(-1, now, false);
            else if (h == ui::kHoverReplayPlay) replay_toggle(now);
            else if (h == ui::kHoverReplayNext) replay_step(+1, now, false);
            else if (h == ui::kHoverReplayExit) replay_exit(now);
            break;

        case ui::Screen::Settings: {
            if (h == ui::kHoverSettingsBack) {
                back_from_overlay(now);
                break;
            }
            if (h == ui::kHoverSettingsReset) {
                reset_settings(now);
                break;
            }
            const int code = ui::kHoverSetBase - h;  // fila*10 + columna
            if (code >= 0 && code / 10 < ui::kSettingsRows && code % 10 < 4) {
                apply_setting_row(code / 10, code % 10);
            }
            break;
        }
    }
}

// ----------------------------------------------------------------------------
//  Entrada
// ----------------------------------------------------------------------------
void App::handle_event(const SDL_Event& ev) {
    const Uint32 now = SDL_GetTicks();
    const int side = game.board().side();
    // Cualquier evento del usuario cuenta como actividad y cierra el modo
    // demostración; el evento que lo cierra no se procesa (solo se salía de
    // la demo, no se pulsaba un botón del menú que había debajo).
    last_input_ms = now;
    if (ui.attract) {
        ui.attract = false;
        if (ev.type != SDL_MOUSEMOTION) return;
    }
    // Con el panel de compartir abierto, el ratón solo puede pulsar «cerrar».
    const auto hover_at = [this, side](int x, int y) {
        if (ui.share_open) {
            return ui::share_close_at(x, y) ? ui::kHoverShareClose : ui::kHoverNone;
        }
        return ui::hover_id_at(ui.screen, side, x, y, ui.can_continue);
    };

    switch (ev.type) {
        case SDL_QUIT:
            quit = true;
            break;

        case SDL_MOUSEMOTION:
            ui.hover = hover_at(ev.motion.x, ev.motion.y);
            break;

        case SDL_MOUSEBUTTONDOWN:
            if (ev.button.button == SDL_BUTTON_LEFT) {
                ui.hover = hover_at(ev.button.x, ev.button.y);
                ui.press_id = ui.hover;
                ui.press_time = now;
            }
            break;

        case SDL_MOUSEBUTTONUP:
            if (ev.button.button == SDL_BUTTON_LEFT) {
                const int id = hover_at(ev.button.x, ev.button.y);
                // Se activa al soltar SOBRE el mismo botón (feedback de pulsación).
                const bool same = (id == ui.press_id && id != ui::kHoverNone);
                ui.press_id = ui::kHoverNone;
                ui.press_time = now;
                ui.hover = id;
                if (same) activate_hover(now);
            }
            break;

        case SDL_KEYDOWN:
            handle_key(ev.key.keysym.sym, now);
            break;

        default:
            break;
    }
}

void App::handle_key(SDL_Keycode key, std::uint32_t now) {
    // ESC: salir, volver o cerrar (manda BYE si hay partida online).
    if (key == SDLK_ESCAPE) {
        switch (ui.screen) {
            case ui::Screen::Menu:
                quit = true;
                break;
            case ui::Screen::Stats:
                // Si «borrar historial» estaba armado, ESC lo desarma.
                if (ui.confirm_clear) {
                    ui.confirm_clear = false;
                    sfx.play(sound::click());
                } else {
                    back_from_overlay(now);
                }
                break;
            case ui::Screen::Settings:
            case ui::Screen::Help:
                back_from_overlay(now);
                break;
            case ui::Screen::Playing:
                // En pausa, ESC (o P) continúa la partida; si no, vuelve al menú.
                if (ui.paused) toggle_pause(now);
                else go_menu(now);
                break;
            case ui::Screen::Replay:
                replay_exit(now);
                break;
            case ui::Screen::Result:
                if (ui.share_open) close_share();
                else go_menu(now);
                break;
            default:
                go_menu(now);
                break;
        }
        return;
    }

    // «L» cambia el idioma en cualquier pantalla (español ↔ inglés).
    if (key == SDLK_l) {
        toggle_language();
        return;
    }

    // En la repetición las flechas son un paso atrás/adelante y el espacio
    // arranca o para el avance automático.
    if (ui.screen == ui::Screen::Replay) {
        if (key == SDLK_LEFT) {
            replay_step(-1, now, false);
            return;
        }
        if (key == SDLK_RIGHT) {
            replay_step(+1, now, false);
            return;
        }
        if (key == SDLK_SPACE) {
            replay_toggle(now);
            return;
        }
    }

    const bool arrow = key == SDLK_UP || key == SDLK_DOWN || key == SDLK_LEFT || key == SDLK_RIGHT;
    if (arrow) {
        if (ui.screen == ui::Screen::Playing) {
            // Las flechas mueven el cursor por las celdas del tablero (con salto).
            const int n = game.board().side();
            int cell = ui.hover;
            if (cell < 0 || cell >= n * n) cell = (n * n) / 2;
            int row = cell / n;
            int col = cell % n;
            if (key == SDLK_UP) row = (row + n - 1) % n;
            else if (key == SDLK_DOWN) row = (row + 1) % n;
            else if (key == SDLK_LEFT) col = (col + n - 1) % n;
            else col = (col + 1) % n;
            ui.hover = row * n + col;
        } else {
            const int delta = (key == SDLK_UP || key == SDLK_LEFT) ? -1 : 1;
            ui.hover = hover_focus_next(delta);
        }
        return;
    }

    if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
        if (ui.hover != ui::kHoverNone) {
            ui.press_id = ui.hover;
            ui.press_time = now;
            activate_hover(now);
        }
        return;
    }

    if (ui.screen == ui::Screen::Playing) {
        if (key >= SDLK_1 && key <= SDLK_9) {
            const int cell = static_cast<int>(key - SDLK_1);
            if (cell < game.board().cell_count()) try_play_cell(cell, now);
        } else if (key == SDLK_n) {
            new_round(now);
        } else if (key == SDLK_z || key == SDLK_u) {
            undo_move(now);
        } else if (key == SDLK_m) {
            go_menu(now);
        } else if (key == SDLK_p) {
            toggle_pause(now);
        } else if (key == SDLK_h && ui.puzzle) {
            show_hint(now);  // pista del puzle (la H del menú abre la ayuda)
        }
    } else if (ui.screen == ui::Screen::Result) {
        if (key == SDLK_r) {
            new_round(now);  // revancha
        } else if (key == SDLK_v) {
            open_replay_from_game(now);  // repetir la partida recién jugada
        } else if (key == SDLK_c && (ui.daily || ui.puzzle)) {
            if (ui.share_open) close_share();
            else share_result(now);  // texto del reto para compartir
        } else if (key == SDLK_e) {
            // Exportar el tablero como SVG junto al historial.
            const std::string dir = [&]() -> std::string {
                const std::size_t slash = history_path.find_last_of("/\\");
                return slash == std::string::npos ? std::string(".") : history_path.substr(0, slash);
            }();
            const std::string name = "tablero-" + today_date() + ".svg";
            const std::string path = dir + "/" + name;
            if (export_board_svg(path)) {
                ui.status = std::string(i18n::t("svg.saved")) + name;
                ui.status_tone = 1;
            } else {
                ui.status = i18n::t("svg.failed");
                ui.status_tone = 2;
            }
            sfx.play(sound::click());
        }
    } else if (ui.screen == ui::Screen::Menu) {
        if (key == SDLK_t) {  // rota el tema
            ui.settings.theme = (ui.settings.theme + 1) % ui::kThemeCount;
            save_settings();
            sfx.play(sound::click());
        } else if (key == SDLK_d) {
            start_game(3, now);  // reto diario
        } else if (key == SDLK_a) {
            start_game(4, now);  // IA vs IA (espectador)
        } else if (key == SDLK_p) {
            start_puzzle(now);  // puzle diario
        } else if (key == SDLK_c && ui.can_continue) {
            continue_game(now);  // retomar la partida a medias
        } else if (key == SDLK_o) {
            start_free_puzzle(now);  // puzle libre (semilla al azar)
        } else if (key == SDLK_y) {
            start_yesterday_puzzle(now);  // el puzle de ayer
        } else if (key == SDLK_h || key == SDLK_F1) {
            open_help(now);  // cómo jugar
        }
    }
}

// ----------------------------------------------------------------------------
//  Piloto automático (dos instancias reales en CI: cada una juega sola)
// ----------------------------------------------------------------------------
int App::autopilot_choose_cell() const {
    // Orden centro-fuera determinista: primero el centro, luego los anillos.
    const int n = game.board().side();
    const double c = (n - 1) * 0.5;
    int best = -1;
    double best_d = 1e18;
    for (int i = 0; i < n * n; ++i) {
        if (!game.board().is_free(i)) continue;
        const double dx = static_cast<double>(i % n) - c;
        const double dy = static_cast<double>(i / n) - c;
        const double d = dx * dx + dy * dy + 0.001 * i;  // desempate por índice
        if (d < best_d) {
            best_d = d;
            best = i;
        }
    }
    return best;
}

void App::autopilot_step(std::uint32_t now) {
    switch (autopilot_state) {
        case 0:  // en el menú: abrir la partida online
            if (ui.screen == ui::Screen::Menu) {
                start_game(2, now);
                autopilot_state = 1;
            }
            break;
        case 1:  // esperando rival
            if (ui.screen == ui::Screen::Result) {
                autopilot_state = 3;
                autopilot_rounds++;
            } else if (ui.screen == ui::Screen::Playing && ui.online_ready) {
                autopilot_state = 2;
            }
            break;
        case 2:  // jugando
            if (ui.screen == ui::Screen::Result) {
                autopilot_state = 3;
                autopilot_rounds++;
            } else if (ui.screen == ui::Screen::Playing && game.is_over()) {
                autopilot_state = 3;
            } else if (ui.screen == ui::Screen::Playing && !game.is_over() && ui.online_ready &&
                       !ui.machine_thinking &&
                       game.turn() == static_cast<domain::Player>(ui.my_role)) {
                const int cell = autopilot_choose_cell();
                if (cell >= 0) try_play_cell(cell, now);
            }
            break;
        case 3:  // resultado: revancha hasta agotar las rondas, o salir
            if (ui.screen == ui::Screen::Menu) {
                quit = true;  // el rival se fue (BYE)
            } else if (ui.screen == ui::Screen::Result) {
                if (autopilot_rounds >= autopilot_target) {
                    std::fprintf(stderr, "[autopiloto] %d rondas jugadas: saliendo\n",
                                 autopilot_rounds);
                    quit = true;
                } else {
                    new_round(now);
                    autopilot_state = 1;
                }
            }
            break;
        default:
            break;
    }
}

// ----------------------------------------------------------------------------
//  Actualización por frame
// ----------------------------------------------------------------------------
void App::update(std::uint32_t now) {
    // --- Modo demostración ---------------------------------------------------
    // Si el menú pasa un rato sin que nadie toque nada, la IA juega contra sí
    // misma a pantalla completa (como las máquinas recreativas). Cualquier
    // tecla, clic o toque lo cierra y devuelve el menú tal cual estaba.
    if (ui.screen == ui::Screen::Menu) {
        if (last_input_ms == 0) last_input_ms = now;
        if (!ui.attract && ui.attract_enabled && now - last_input_ms >= kAttractDelayMs) {
            ui.attract = true;
            attract_game = game::Session(domain::PLAYER_X, 3, 3);
            attract_engine.set_level(ai::Level::Normal);
            attract_engine.set_seed(0xA77AC7ULL + (now % 100000ULL));
            attract_next_ms = now + 400;
            attract_restart_ms = 0;
        }
    } else if (ui.attract) {
        ui.attract = false;
    }
    if (ui.attract && ui.screen == ui::Screen::Menu && now >= attract_next_ms) {
        if (!attract_game.is_over()) {
            const int cell = attract_engine.choose(attract_game.board(), attract_game.turn());
            if (cell >= 0) (void)attract_game.play(cell);
            attract_next_ms = now + kAttractMoveMs;
            if (attract_game.is_over()) attract_restart_ms = now + kAttractRestartMs;
        } else if (attract_restart_ms != 0 && now >= attract_restart_ms) {
            attract_game = game::Session(domain::PLAYER_X, 3, 3);
            attract_restart_ms = 0;
            attract_next_ms = now + kAttractMoveMs;
        }
    }

    if (ui.anim_frozen) {
        // Reloj de animación congelado (capturas E2E deterministas): el dibujo
        // no depende del instante real; la lógica (turnos, pausas) sigue con
        // `now`.
        ui.anim_now = ui.anim_freeze_ms;
        ui.screen_time = ui.anim_freeze_ms > 5000u ? ui.anim_freeze_ms - 5000u : 0u;
        ui.last_move_time = ui.screen_time;
        ui.press_time = 0;
    } else {
        ui.anim_now = now;
    }

    // --- Red (netplay LAN): solo se lee mientras se juega, para que los
    // mensajes del rival queden encolados si estamos en la pantalla de
    // resultado (no se pierde ninguna jugada de la revancha).
    if (ui.online && net.is_online() && ui.screen == ui::Screen::Playing) {
        const netplay::Events ev = net.poll(game, now);
        if (ev.started) {
            ui.online_ready = true;
            ui.online_joining = false;
            ui.my_role = static_cast<int>(net.role());
            ui.peer = net.peer_host();
            if (net.peer_port() != net::kDefaultPort) {
                ui.peer += ":" + std::to_string(net.peer_port());
            }
            ui.status.clear();
            ui.status_tone = 1;
            if (!game.history().empty() || game.is_over() || ui.score_x || ui.score_o ||
                ui.draws) {
                // Conexión nueva o reconexión: partida limpia y marcador a cero.
                game = game::Session(domain::PLAYER_X, ui.settings.side, ui.settings.k);
                ui.score_x = ui.score_o = ui.draws = 0;
                ui.win_time = -1;
                ui.last_move_cell = -1;
                ui.last_move_player = ' ';
                ui.hover = ui::kHoverNone;
            }
            sfx.play(sound::click());
        }
        if (ev.move_applied) {
            const domain::Player peer_player = domain::opposite(static_cast<domain::Player>(ui.my_role));
            mark_local_move(ev.move_cell, peer_player, now);
            sfx.play(sound::tick());
        }
        if (ev.peer_left) {
            const bool explicit_bye = !ev.peer_timed_out && !ev.peer_restarted;
            if (explicit_bye) {
                // BYE del rival: volver al menú con el tablero limpio.
                net.shutdown();
                ui.online = false;
                ui.online_ready = false;
                ui.online_joining = false;
                ui.peer.clear();
                ui.status.clear();
                ui.status_tone = 0;
                game = game::Session(domain::PLAYER_X, ui.settings.side, ui.settings.k);
                ui.win_time = -1;
                ui.last_move_cell = -1;
                ui.hover = ui::kHoverNone;
                ui.screen = ui::Screen::Menu;
                ui.screen_time = now;
                refresh_stats();
                sfx.play(sound::click());
                return;
            }
            // Sin BYE: el rival dejó de contestar o se reinició. La sesión
            // sigue viva buscando rival (netplay ya está anunciando otra vez)
            // y la partida se reinicia cuando vuelva a haber alguien.
            ui.online_ready = false;
            ui.online_joining = true;
            ui.peer.clear();
            ui.status = ev.peer_restarted ? i18n::t("online.peer_restarted")
                                          : i18n::t("online.peer_lost");
            ui.status_tone = 2;
            game = game::Session(domain::PLAYER_X, ui.settings.side, ui.settings.k);
            ui.score_x = ui.score_o = ui.draws = 0;
            ui.win_time = -1;
            ui.last_move_cell = -1;
            ui.last_move_player = ' ';
            ui.hover = ui::kHoverNone;
            sfx.play(sound::click());
            return;
        }
    }

    // --- Turno de la máquina (contra la IA y en modo espectador) ---
    ui.machine_thinking = false;
    const bool machine_turn_now =
        (vs_ai && !ui.online && game.turn() == domain::PLAYER_O) || spectator;
    if (!ui.online && ui.screen == ui::Screen::Playing && machine_turn_now && !game.is_over() &&
        !ui.paused) {
        if (!think_pending) {
            think_pending = true;
            think_start = now;
        }
        ui.machine_thinking = true;
        if (now - think_start >= kThinkMs) {
            const int cell = game.play_machine(engine);
            if (cell >= 0) {
                mark_local_move(cell, domain::PLAYER_O, now);
                sfx.play(sound::tick());
                save_in_progress();
            }
            think_pending = false;
            ui.machine_thinking = false;
        }
    } else {
        think_pending = false;
    }

    ui.can_undo = !ui.online && !game.history().empty();
    ui.nodes_searched = (ui.settings.show_nodes && !ui.online) ? engine.nodes() : 0;

    // --- Repetición: avance automático (una jugada cada 650 ms) ---
    if (replay_active && ui.screen == ui::Screen::Replay && replay_playing &&
        now - replay_last_step >= 650) {
        replay_last_step = now;
        replay_step(+1, now, true);
    }

    // --- Fin de ronda: pasar a la pantalla de resultado ---
    if (ui.screen == ui::Screen::Playing && game.is_over()) {
        on_round_over(now);
    }

    if (autopilot) autopilot_step(now);
}

// ----------------------------------------------------------------------------
//  Render
// ----------------------------------------------------------------------------
void App::render(SDL_Renderer* renderer) {
    view::render(renderer, game, ui, replay_active ? &replay_game : nullptr,
                 ui.attract ? &attract_game : nullptr);
}

}  // namespace app