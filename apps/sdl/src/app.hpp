// ============================================================================
//  app.hpp — CONTROLADOR de la aplicación (compartido por SDL y Web).
//  Estado de la aplicación, máquina de pantallas, entrada (ratón/teclado),
//  turnos de la IA, red (netplay), historial y ajustes. No dibuja ni abre
//  ventanas: el frontend (main.cpp de SDL o el bucle de Emscripten) llama a
//  handle_event / update / render. Así el juego es idéntico en escritorio y
//  en el navegador.
// ============================================================================
#pragma once

#include <SDL.h>

#include <cstdint>
#include <string>
#include <vector>

#include "ai/engine.hpp"
#include "ai/puzzle.hpp"
#include "game/session.hpp"
#include "i18n/i18n.hpp"
#include "net/lan.hpp"
#include "netplay.hpp"
#include "player.hpp"
#include "stats/history.hpp"
#include "ui.hpp"

namespace app {

struct App {
    // --- Estado ---
    ui::UiState ui;
    game::Session game;
    ai::Engine engine{ai::Level::Invincible, 0x5eedULL};
    stats::History history;
    player::SoundPlayer sfx;
    netplay::Netplay net;

    bool vs_ai = true;          // true = contra la máquina (el humano es la X)
    bool spectator = false;     // IA vs IA: las dos fichas las mueve la máquina
    bool daily = false;         // partida del reto diario
    bool puzzle = false;        // puzle diario: posición fija, hay que ganar
    bool puzzle_free = false;   // puzle libre: semilla al azar, no cuenta para hoy
    bool puzzle_yesterday = false;  // puzle de ayer: tampoco cuenta para hoy
    ai::Puzzle puzzle_def;      // definición del puzle del día
    std::vector<game::Move> puzzle_moves;  // jugadas que llevan a la posición
    bool quit = false;
    bool use_config_file = true;  // lee/guarda configuracion.txt
    bool think_pending = false;   // la máquina "piensa" (pausa de UX)
    std::uint32_t think_start = 0;

    // --- Modo demostración: IA contra IA si el menú se queda solo ---
    game::Session attract_game;
    ai::Engine attract_engine{ai::Level::Normal, 0xD3A0ULL};
    std::uint32_t attract_next_ms = 0;     // cuándo mueve la IA de la demo
    std::uint32_t attract_restart_ms = 0;  // cuándo empieza otra partida demo
    std::uint32_t last_input_ms = 0;       // último evento del usuario

    // --- Red (LAN) ---
    std::uint16_t net_port = net::kDefaultPort;
    std::string join_host;                  // IP del rival (vacío = broadcast)
    std::uint16_t join_port = net::kDefaultPort;

    // --- Rutas de datos ---
    std::string history_path = "historial.txt";
    std::string settings_path = "configuracion.txt";
    std::string save_path = "partida.txt";  // partida a medias (se puede continuar)
    bool use_save_file = true;

    // --- Partida a medias: guardar y reanudar ---
    struct SavedGame {
        bool valid = false;
        int mode = 0;  // 0 contra la IA, 1 dos jugadores, 3 reto diario, 5 puzle
        int side = 3;
        int k = 3;
        int level = 2;
        int score_x = 0, score_o = 0, draws = 0;
        int preset = 0;  // jugadas que ya traía el puzle
        std::string daily_date, puzzle_date;
        bool free = false;       // puzle libre
        bool yesterday = false;  // puzle de ayer
        std::uint64_t seed = 0;
        std::vector<game::Move> moves;
    } saved;
    std::uint64_t puzzle_seed = 0;  // semilla del puzle en curso (diario o libre)

    // --- Piloto automático (pruebas de CI: juega solo contra otra instancia) ---
    bool autopilot = false;
    int autopilot_state = 0;
    int autopilot_rounds = 0;
    int autopilot_target = 3;

    // --- Repetición de una partida guardada ---
    bool replay_active = false;
    game::Session replay_game;
    std::vector<game::Move> replay_moves;   // jugadas completas
    std::size_t replay_index = 0;           // jugadas aplicadas
    bool replay_playing = false;            // avance automático
    std::uint32_t replay_last_step = 0;

    // --- Ciclo de vida ---
    void init();
    void shutdown();
    void handle_event(const SDL_Event& ev);
    void update(std::uint32_t now);
    void render(SDL_Renderer* renderer);

    // --- Acciones (las usan los eventos, los botones y el piloto automático) ---
    bool try_play_cell(int cell, std::uint32_t now);
    void activate_hover(std::uint32_t now);
    void start_game(int mode, std::uint32_t now);  // 0 vs IA, 1 dos jugadores, 2 online
    void new_round(std::uint32_t now);
    void undo_move(std::uint32_t now);
    void go_menu(std::uint32_t now);
    void open_stats(std::uint32_t now);
    void open_settings(std::uint32_t now);
    void back_from_overlay(std::uint32_t now);
    void toggle_sound();
    void toggle_language();       // español → inglés → portugués en caliente
    void apply_text_scale();      // aplica el ajuste «texto grande» a la fuente
    void toggle_pause(std::uint32_t now);
    void open_help(std::uint32_t now);
    void start_puzzle(std::uint32_t now);
    void start_free_puzzle(std::uint32_t now);
    void start_yesterday_puzzle(std::uint32_t now);  // puzle con semilla al azar (tecla O)
    void show_hint(std::uint32_t now);          // marca la casilla de la solución
    void share_result(std::uint32_t now);
    void close_share();
    void haptic(int ms);          // vibración en móvil (no-op en escritorio)
    void set_hover(int id);

    // --- Repetición (REPLAY) ---
    void open_replay_from_game(std::uint32_t now);              // desde el resultado
    void open_replay_entry(std::size_t entry_index, std::uint32_t now);
    void replay_step(int delta, std::uint32_t now, bool auto_play);
    void replay_toggle(std::uint32_t now);
    void replay_exit(std::uint32_t now);

    // --- Ajustes ---
    void load_settings();
    void save_settings();
    // Exporta el tablero en curso como dibujo vectorial (SVG) a `path`.
    bool export_board_svg(const std::string& path);
    void save_in_progress();                  // vuelca la partida en curso a disco
    void clear_in_progress();                 // borra la partida a medias
    bool read_in_progress();                  // lee la partida a medias (la deja en `saved`)
    void continue_game(std::uint32_t now);    // «continuar»: retoma la partida guardada
    void reset_settings(std::uint32_t now);  // «por defecto» en CONFIGURACIÓN
    void clear_history(std::uint32_t now);   // «borrar historial» (pide confirmación)
    void refresh_stats();

    // --- Consulta ---
    [[nodiscard]] bool is_machine_turn() const;
    [[nodiscard]] bool is_my_turn() const;
    [[nodiscard]] int hover_focus_next(int delta);  // navegación por teclado

private:
    void on_round_over(std::uint32_t now);
    void apply_setting_row(int row, int col);
    void apply_preset(int col);
    void handle_key(SDL_Keycode key, std::uint32_t now);
    void mark_local_move(int cell, domain::Player player, std::uint32_t now);
    void autopilot_step(std::uint32_t now);
    int autopilot_choose_cell() const;
};

}  // namespace app