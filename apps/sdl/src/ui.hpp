// ============================================================================
//  ui.hpp — modelo de estado y geometría de la interfaz (sin dibujo).
//  Define la paleta por temas, los ajustes (configuración gráfica), la
//  geometría de cada pantalla y los helpers de animación. El dibujo vive en
//  gfx/view y el controlador en app: esta separación permite cambiar la
//  interfaz sin tocar la lógica y viceversa.
// ============================================================================
#pragma once

#include <SDL.h>

#include "stats/achievements.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace ui {

// --- Geometría general -------------------------------------------------------
inline constexpr int kScreenWidth = 560;
inline constexpr int kScreenHeight = 780;

// --- Paleta por tema ---------------------------------------------------------
struct Palette {
    SDL_Color bg_top;
    SDL_Color bg_bottom;
    SDL_Color blob_a;   // halos del fondo animado
    SDL_Color blob_b;
    SDL_Color blob_c;
    SDL_Color card;     // paneles
    SDL_Color card_hi;  // panel en hover
    SDL_Color border;
    SDL_Color text;
    SDL_Color text_dim;
    SDL_Color accent;   // color principal (botones, títulos)
    SDL_Color accent2;  // segundo color del degradado
    SDL_Color player_x;
    SDL_Color player_o;
    SDL_Color highlight;  // línea ganadora / resultado
    SDL_Color on_accent;  // texto sobre botones primarios (degradado accent→accent2)
    bool scanlines = false;  // retro: líneas CRT
};

// OSCURO: azul noche + acentos neón (el tema por defecto).
inline constexpr Palette kPaletteDark{
    {8, 10, 22, 255},    {21, 17, 48, 255},
    {99, 102, 241, 255}, {236, 72, 153, 255}, {45, 212, 191, 255},
    {25, 29, 52, 255},   {38, 44, 78, 255},  {62, 70, 116, 255},
    {236, 240, 252, 255}, {142, 150, 182, 255},
    {167, 139, 250, 255}, {56, 189, 248, 255},
    {56, 189, 248, 255}, {251, 113, 133, 255}, {250, 204, 21, 255},
    {10, 12, 26, 255},
    false};

// CLARO: papel + tinta, acentos índigo y turquesa.
inline constexpr Palette kPaletteLight{
    {247, 245, 252, 255}, {223, 231, 255, 255},
    {196, 181, 253, 255}, {253, 186, 116, 255}, {153, 246, 228, 255},
    {255, 255, 255, 255}, {238, 241, 250, 255}, {203, 211, 232, 255},
    {28, 32, 54, 255},   {104, 112, 140, 255},
    {124, 58, 237, 255}, {13, 148, 136, 255},
    {37, 99, 235, 255},  {225, 29, 72, 255},  {217, 119, 6, 255},
    {255, 255, 255, 255},
    false};

// RETRO: fósforo verde CRT.
inline constexpr Palette kPaletteRetro{
    {6, 12, 8, 255},   {9, 22, 13, 255},
    {16, 80, 40, 255}, {30, 100, 50, 255}, {10, 60, 30, 255},
    {14, 28, 18, 255}, {22, 44, 28, 255},  {44, 96, 58, 255},
    {190, 255, 200, 255}, {96, 176, 116, 255},
    {120, 255, 160, 255}, {255, 210, 90, 255},
    {80, 255, 120, 255}, {255, 190, 70, 255}, {255, 236, 130, 255},
    {6, 14, 9, 255},
    true};

// ALTO CONTRASTE: negro y blanco con el par azul/ámbar, que se distingue
// incluso con daltonismo, y sin medios tonos: para baja visión o mucha luz.
inline constexpr Palette kPaletteContrast{
    {0, 0, 0, 255},     {8, 8, 12, 255},
    {30, 30, 44, 255},  {44, 36, 12, 255}, {12, 36, 44, 255},
    {14, 14, 18, 255},  {28, 28, 36, 255}, {236, 236, 244, 255},
    {255, 255, 255, 255}, {196, 200, 214, 255},
    {255, 214, 102, 255}, {76, 201, 240, 255},
    {255, 214, 102, 255}, {76, 201, 240, 255}, {255, 255, 255, 255},
    {0, 0, 0, 255},
    false};

inline constexpr int kThemeDark = 0;
inline constexpr int kThemeLight = 1;
inline constexpr int kThemeRetro = 2;
inline constexpr int kThemeContrast = 3;
inline constexpr int kThemeCount = 4;

inline Palette palette_for(int theme_index) {
    if (theme_index == kThemeLight) return kPaletteLight;
    if (theme_index == kThemeRetro) return kPaletteRetro;
    if (theme_index == kThemeContrast) return kPaletteContrast;
    return kPaletteDark;
}

inline SDL_Color mix(SDL_Color a, SDL_Color b, float t) {
    const auto lerp = [t](int x, int y) {
        return static_cast<Uint8>(x + (y - x) * t);
    };
    return {lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b), lerp(a.a, b.a)};
}

inline SDL_Color with_alpha(SDL_Color c, Uint8 a) {
    c.a = a;
    return c;
}

inline SDL_Color lighten(SDL_Color c, float t) {
    return mix(c, SDL_Color{255, 255, 255, c.a}, t);
}

// --- Ajustes (configuración gráfica) ------------------------------------------
struct Settings {
    int theme = kThemeDark;   // 0 oscuro, 1 claro, 2 retro, 3 alto contraste
    bool background = true;   // fondo animado (halos + partículas)
    bool animations = true;   // animaciones de fichas, botones y pantallas
    int quality = 1;          // 0 = normal (1x), 1 = alta (2x supersampling)
    bool show_nodes = true;   // mostrar nodos evaluados por la IA
    bool sound = true;        // efectos de sonido
    int side = 3;             // tablero N×N
    int k = 3;                // K en línea
    int language = 0;         // 0 = español, 1 = inglés, 2 = portugués (i18n::Language)
    bool big_text = false;    // texto grande (accesibilidad): escala la fuente ×1.2
};

/// Escala de la fuente cuando el ajuste «texto grande» está activo.
inline constexpr float kTextScaleBig = 1.2f;

// --- Pantallas ----------------------------------------------------------------
enum class Screen { Menu, Playing, Result, Stats, Settings, Replay, Help };

// --- Tablero N×N: geometría calculada ------------------------------------------
inline constexpr int kBoardArea = 440;
inline constexpr int kBoardX = (kScreenWidth - kBoardArea) / 2;
inline constexpr int kBoardY = 176;

inline int board_gap(int n) { return n <= 3 ? 16 : (n == 4 ? 12 : 10); }

inline int board_cell(int n) {
    const int gap = board_gap(n);
    return (kBoardArea - gap * (n - 1)) / n;
}

inline int board_origin_x(int n) {
    const int gap = board_gap(n);
    const int grid = board_cell(n) * n + gap * (n - 1);
    return kBoardX + (kBoardArea - grid) / 2;
}

inline int board_origin_y(int n) {
    const int gap = board_gap(n);
    const int grid = board_cell(n) * n + gap * (n - 1);
    return kBoardY + (kBoardArea - grid) / 2;
}

inline SDL_Rect cell_rect(int index, int n) {
    const int gap = board_gap(n);
    const int cell = board_cell(n);
    return {board_origin_x(n) + (index % n) * (cell + gap),
            board_origin_y(n) + (index / n) * (cell + gap), cell, cell};
}

inline int cell_center_x(int index, int n) {
    const SDL_Rect r = cell_rect(index, n);
    return r.x + r.w / 2;
}

inline int cell_center_y(int index, int n) {
    const SDL_Rect r = cell_rect(index, n);
    return r.y + r.h / 2;
}

inline int cell_at_point(int n, int x, int y) {
    for (int i = 0; i < n * n; ++i) {
        const SDL_Rect r = cell_rect(i, n);
        if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) return i;
    }
    return -1;
}

inline SDL_Rect board_rect(int n) {
    return {board_origin_x(n), board_origin_y(n),
            board_cell(n) * n + board_gap(n) * (n - 1),
            board_cell(n) * n + board_gap(n) * (n - 1)};
}

// --- Identificadores de foco/hover ------------------------------------------------
// Celdas: 0 .. n*n-1. Botones: negativos.
inline constexpr int kHoverNone = -1;
inline constexpr int kHoverVsAi = -101;
inline constexpr int kHoverTwoPlayers = -102;
inline constexpr int kHoverOnline = -103;
inline constexpr int kHoverDaily = -104;       // reto diario
inline constexpr int kHoverSpectator = -105;   // IA vs IA (espectador)
inline constexpr int kHoverPuzzle = -108;      // puzle diario
inline constexpr int kHoverShare = -133;       // botón «compartir» del resultado
inline constexpr int kHoverShareClose = -134;  // cerrar el panel de compartir
inline constexpr int kHoverSound = -110;
inline constexpr int kHoverGear = -111;
inline constexpr int kHoverLanguage = -114;   // botón de idioma (ES/EN)
inline constexpr int kHoverPause = -115;      // pausa en partida
inline constexpr int kHoverHelp = -106;       // botón «?» del menú (cómo jugar)
inline constexpr int kHoverSettings = -112;
inline constexpr int kHoverStats = -113;
inline constexpr int kHoverNew = -120;
inline constexpr int kHoverUndo = -121;
inline constexpr int kHoverMenuPlaying = -122;
inline constexpr int kHoverRevancha = -130;
inline constexpr int kHoverMenuResult = -131;
inline constexpr int kHoverStatsResult = -132;
inline constexpr int kHoverStatsBack = -140;
inline constexpr int kHoverSettingsBack = -141;
inline constexpr int kHoverHelpBack = -142;
inline constexpr int kHoverSettingsReset = -143;  // «por defecto» en CONFIGURACIÓN
inline constexpr int kHoverStatsClear = -144;    // «borrar historial» en ESTADÍSTICAS
inline constexpr int kHoverStatsPrev = -147;     // página anterior de ESTADÍSTICAS
inline constexpr int kHoverStatsNext = -148;     // página siguiente de ESTADÍSTICAS
inline constexpr int kHoverHint = -145;          // «pista» del puzle (arriba, en partida)
inline constexpr int kHoverContinue = -146;      // «continuar» la partida a medias
inline constexpr int kHoverQuickLevel = -150;   // +0..2
inline constexpr int kHoverQuickTheme = -160;   // +0..3 (4 temas)
inline constexpr int kHoverQuickBoard = -170;   // +0..3
inline constexpr int kHoverSetRow = -180;       // +0..7 (fila de ajustes), columna 0..2
inline constexpr int kHoverQuickBase = -150;
inline constexpr int kHoverRecentBase = -155;  // +0..3 (filas de últimas partidas)
inline constexpr int kHoverSetBase = -180;
inline constexpr int kHoverReplayPrev = -190;  // botones de la repetición
inline constexpr int kHoverReplayPlay = -191;
inline constexpr int kHoverReplayNext = -192;
inline constexpr int kHoverReplayExit = -193;

inline bool is_cell_hover(int h) { return h >= 0 && h < 64; }

// --- Estados de animación ----------------------------------------------------------
// --- ESTADÍSTICAS: página 2 (resumen por modo y calendario de 28 días) ---------
inline constexpr int kStatsModes = 3;          // IA, reto diario, puzle
inline constexpr int kStatsCalendarDays = 28;  // 4 semanas
inline constexpr int kStatsPages = 3;          // 0 niveles, 1 por modo, 2 logros

struct UiState {
    Settings settings;
    // Bajo rendimiento: lo activa el frontend web cuando el navegador no da
    // para más (renderer por software o frames lentos). Fuerza la calidad
    // normal (sin supersampling 2x) sin tocar el ajuste guardado.
    bool low_perf = false;
    Screen screen = Screen::Menu;
    Screen previous = Screen::Menu;  // de dónde venimos (para volver de stats/ajustes)
    Screen previous_before_replay = Screen::Menu;  // overlay que había debajo de la repetición
    int hover = kHoverNone;

    int score_x = 0;
    int score_o = 0;
    int draws = 0;
    int level_index = 2;
    bool can_undo = false;
    bool machine_thinking = false;

    // --- Netplay ---
    bool paused = false;         // partida en pausa (revierte ESC, P o el botón)
    bool reduced_motion = false; // prefers-reduced-motion: sin animaciones decorativas
    bool anim_frozen = false;    // reloj de animación congelado (capturas E2E)
    Uint32 anim_freeze_ms = 0;

    bool spectator = false;      // IA vs IA: las dos fichas las mueve la máquina
    bool daily = false;          // partida del reto diario
    std::string daily_date;      // fecha del reto ("2026-12-30")
    bool daily_today_done = false;  // ¿se ha jugado ya el reto de hoy?
    int daily_streak = 0;        // racha de retos diarios ganados

    bool puzzle = false;         // puzle diario: posición fija, hay que ganar
    bool puzzle_free = false;    // puzle libre (semilla al azar): no cuenta para hoy
    bool puzzle_yesterday = false;  // puzle de ayer: tampoco cuenta para hoy
    std::string puzzle_date;     // fecha del puzle ("2026-12-30")
    bool puzzle_today_done = false;  // ¿está resuelto el puzle de hoy?
    int puzzle_today_state = 0;  // 0 sin intentar · 1 resuelto · 2 fallado
    int preset_moves = 0;        // jugadas que ya trae la posición del puzle
    int hint_cell = -1;          // casilla que marca la «pista» del puzle (-1 = ninguna)
    Uint32 hint_time = 0;        // instante en que se pidió la pista

    // --- Modo demostración (IA contra IA cuando el menú se queda solo) ---
    bool attract = false;          // pantalla de demostración activa
    bool attract_enabled = true;   // (en pruebas E2E se desactiva)

    // --- Mini-gráfico de actividad: últimos 7 días ---
    static constexpr int kWeekDays = 7;
    int week_games[kWeekDays] = {0, 0, 0, 0, 0, 0, 0};  // partidas por día
    int week_wins[kWeekDays] = {0, 0, 0, 0, 0, 0, 0};   // victorias por día
    int week_day[kWeekDays] = {0, 0, 0, 0, 0, 0, 0};    // día del mes de cada barra

    // --- Compartir resultado (reto/puzle diario) ---
    bool share_open = false;     // panel de compartir abierto
    bool share_copied = false;   // ¿se pudo copiar al portapapeles?
    bool share_sheet = false;    // ¿se abrió el menú de compartir del sistema? (web)
    std::string share_text;      // texto con emojis para pegar
    std::vector<std::string> share_lines;  // líneas ASCII que se dibujan

    bool online = false;         // sesión online activa
    bool online_ready = false;   // ambos peers listos
    bool online_joining = false; // buscando rival
    int my_role = 'X';
    std::string peer;            // "192.168.1.7:37777"
    std::string status;          // línea de estado (buscando rival, etc.)
    int status_tone = 0;         // 0 normal, 1 acento, 2 tenue

    // --- Estadísticas (se rellenan al abrir la pantalla) ---
    std::uint64_t stats_easy_w = 0, stats_easy_l = 0, stats_easy_d = 0;
    std::uint64_t stats_normal_w = 0, stats_normal_l = 0, stats_normal_d = 0;
    std::uint64_t stats_inv_w = 0, stats_inv_l = 0, stats_inv_d = 0;
    bool confirm_clear = false;  // «borrar historial» armado: pide un segundo clic
    bool can_continue = false;   // hay una partida a medias guardada (botón CONTINUAR)
    // --- ESTADÍSTICAS, página 2: resumen por modo y calendario de 28 días ---
    int stats_page = 0;  // 0 = niveles y actividad, 1 = por modo y calendario
    int mode_total[kStatsModes] = {0, 0, 0};  // IA, reto diario, puzle
    int mode_won[kStatsModes] = {0, 0, 0};
    int mode_lost[kStatsModes] = {0, 0, 0};
    int mode_draw[kStatsModes] = {0, 0, 0};
    int streak_day[kStatsCalendarDays] = {0};  // 0 sin jugar, 1 jugado, 2 ganado
    // --- ESTADÍSTICAS, página 3: logros (calculados en refresh_stats) ---
    int ach_unlocked[stats::kAchievements] = {0};
    int ach_progress[stats::kAchievements] = {0};
    int ach_target[stats::kAchievements] = {0};
    std::vector<std::string> recent;              // líneas ya traducidas
    std::vector<int> recent_index;                // índice en history.entries()
    std::vector<char> recent_can_replay;          // ¿la entrada tiene jugadas?

    std::uint64_t nodes_searched = 0;

    // --- Repetición de una partida guardada ---
    struct ReplayInfo {
        std::string date;  // "2026-12-30"
        int result = 0;    // 0 victoria, 1 derrota, 2 empate
        int level = 2;     // 0 fácil, 1 normal, 2 invencible
        int index = 0;     // jugadas aplicadas
        int total = 0;
        bool playing = false;
    };
    ReplayInfo replay;

    // --- Animación (el reloj lo fija el controlador; determinista) ---
    Uint32 anim_now = 0;
    int last_move_cell = -1;
    Uint32 last_move_time = 0;
    int last_move_player = ' ';
    int win_time = -1;
    Uint32 screen_time = 0;   // instante en que se entró a la pantalla actual
    int press_id = kHoverNone;
    Uint32 press_time = 0;
};

// Duraciones (ms).
inline constexpr Uint32 kAppearMs = 260;
inline constexpr Uint32 kShakeMs = 480;
inline constexpr Uint32 kFadeMs = 200;
inline constexpr Uint32 kPressMs = 140;

// Ease-out cuadrado.
inline double ease_out(double t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return 1.0 - (1.0 - t) * (1.0 - t);
}

// Ease-out con rebote suave (para la aparición de fichas): 0 → 1 con overshoot.
inline double ease_out_back(double t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    constexpr double c1 = 1.70158;
    constexpr double c3 = c1 + 1.0;
    return 1.0 + c3 * std::pow(t - 1.0, 3) + c1 * std::pow(t - 1.0, 2);
}

// ¿Hay animaciones decorativas activas? Se apagan con el ajuste de animaciones
// o cuando el sistema pide movimiento reducido (prefers-reduced-motion).
inline bool motion_ok(const UiState& ui) {
    return ui.settings.animations && !ui.reduced_motion;
}

// Escala de la ficha recién colocada (con rebote).
inline double appear_scale(const UiState& ui) {
    if (!motion_ok(ui)) return 1.0;
    if (ui.last_move_cell < 0) return 1.0;
    const Uint32 elapsed = ui.anim_now - ui.last_move_time;
    if (elapsed >= kAppearMs) return 1.0;
    const double t = static_cast<double>(elapsed) / static_cast<double>(kAppearMs);
    return 0.35 + 0.65 * ease_out_back(t);
}

// Desplazamiento del shake al ganar: seno decreciente.
inline double shake_offset_y(const UiState& ui) {
    if (!motion_ok(ui)) return 0.0;
    if (ui.win_time < 0) return 0.0;
    const Uint32 elapsed = ui.anim_now - static_cast<Uint32>(ui.win_time);
    if (elapsed >= kShakeMs) return 0.0;
    const double t = static_cast<double>(elapsed) / static_cast<double>(kShakeMs);
    const double amp = 6.0 * (1.0 - t);
    return amp * std::sin(t * 6.28318 * 2.0);
}

// Alfa del fundido de entrada de pantalla (0 = pantalla aún no visible).
inline double screen_fade(const UiState& ui) {
    if (!motion_ok(ui)) return 1.0;
    const Uint32 elapsed = ui.anim_now - ui.screen_time;
    if (elapsed >= kFadeMs) return 1.0;
    return static_cast<double>(elapsed) / static_cast<double>(kFadeMs);
}

// ¿El botón `id` está siendo pulsado ahora mismo?
inline bool is_pressed(const UiState& ui, int id) {
    if (ui.press_id != id) return false;
    if (!motion_ok(ui)) return false;
    return ui.anim_now - ui.press_time < kPressMs;
}

// --- Geometría de la pantalla MENÚ ----------------------------------------------
inline constexpr int kMenuLogoX = kScreenWidth / 2 - 30;
inline constexpr int kMenuLogoY = 30;
inline constexpr int kMenuLogoSize = 60;
inline constexpr int kMenuTitleY = 106;
inline constexpr int kMenuSubtitleY = 154;

// 6 modos: 1 jugador, 2 jugadores, online, reto diario, IA vs IA y puzle.
inline constexpr int kMenuModes = 6;
inline SDL_Rect menu_mode_rect(int i) { return {40, 172 + i * 46, 480, 42}; }

inline constexpr int kMenuCardY = 460;
inline constexpr int kMenuCardH = 156;
inline constexpr int kMenuQuickRowH = 46;
inline constexpr int kMenuQuickRowY0 = kMenuCardY + 12;

inline SDL_Rect menu_quick_pill(int row, int col) {
    // 3 píldoras alineadas a la derecha dentro de la tarjeta (x 40..520).
    const int w = 92;
    const int gap = 8;
    const int right = 504;
    const int x = right - (3 * w + 2 * gap) + col * (w + gap);
    return {x, kMenuQuickRowY0 + row * kMenuQuickRowH, w, 34};
}
inline int menu_quick_row_y(int row) { return kMenuQuickRowY0 + row * kMenuQuickRowH; }

inline SDL_Rect menu_quick_theme_pill(int col) {
    // La fila de tema tiene 4 opciones (oscuro, claro, retro y alto contraste).
    const int w = 68;
    const int gap = 8;
    const int right = 504;
    const int x = right - (4 * w + 3 * gap) + col * (w + gap);
    return {x, kMenuQuickRowY0 + kMenuQuickRowH, w, 34};
}

inline SDL_Rect menu_quick_board_pill(int col) {
    // La fila de tablero tiene 4 preajustes (3x3·K3, 4x4·K4, 5x5·K4, 5x5·K5).
    const int w = 70;
    const int gap = 8;
    const int right = 504;
    const int x = right - (4 * w + 3 * gap) + col * (w + gap);
    return {x, kMenuQuickRowY0 + 2 * kMenuQuickRowH, w, 34};
}

inline SDL_Rect menu_bottom_rect(int i) { return {i == 0 ? 40 : 286, 626, 234, 50}; }

// Botón «continuar» (solo se dibuja si hay una partida a medias guardada):
// ocupa la línea de la pista de pie, encima del pie de página.
inline SDL_Rect menu_continue_rect() { return {120, 679, 320, 30}; }

// --- Geometría de la pantalla PARTIDA -------------------------------------------
inline SDL_Rect playing_icon_rect(int i) { return {424 + i * 52, 24, 44, 44}; }
inline SDL_Rect playing_pause_rect() { return {320, 24, 44, 44}; }
inline SDL_Rect language_icon_rect() { return {372, 24, 44, 44}; }
inline constexpr int kPlayingTitleX = 40;
inline constexpr int kPlayingTitleY = 34;
inline constexpr int kPlayingChipsY = 104;
inline constexpr int kPlayingTurnY = 636;
inline SDL_Rect playing_button_rect(int i) {
    const int xs[3] = {45, 205, 385};
    const int ws[3] = {150, 170, 130};
    return {xs[i], 692, ws[i], 48};
}
// Botón «pista» del puzle: arriba, entre el título y el botón de pausa.
inline SDL_Rect playing_hint_rect() { return {214, 27, 96, 36}; }
inline constexpr int kPlayingNodesY = 676;
inline constexpr int kPlayingHintY = 752;

// --- Geometría de la pantalla RESULTADO ------------------------------------------
inline constexpr int kResultCardX = 40;
inline constexpr int kResultCardY = 396;
inline constexpr int kResultCardW = 480;
inline constexpr int kResultCardH = 360;
inline SDL_Rect result_button_rect(int i) {
    if (i == 0) return {60, kResultCardY + 188, 440, 54};    // REVANCHA
    if (i == 1) return {60, kResultCardY + 256, 216, 48};    // MENÚ
    return {284, kResultCardY + 256, 216, 48};               // ESTADÍSTICAS
}

// Botón «compartir» del resultado (solo en reto/puzle diario).
inline SDL_Rect result_share_rect() { return {180, kResultCardY + 152, 200, 30}; }

// --- Panel de COMPARTIR (texto listo para pegar) -----------------------------------
inline constexpr int kShareCardX = 60;
inline constexpr int kShareCardY = 190;
inline constexpr int kShareCardW = 440;
inline constexpr int kShareCardH = 400;
inline SDL_Rect share_close_rect() { return {160, 610, 240, 52}; }
inline constexpr int kShareHintY = 690;
inline bool share_close_at(int x, int y) {
    const SDL_Rect r = share_close_rect();
    return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

// --- Geometría de ESTADÍSTICAS ----------------------------------------------------
inline constexpr int kStatsCardY = 120;
inline constexpr int kStatsCardH = 360;
inline SDL_Rect stats_row_rect(int i) { return {56, 132 + i * 80, 448, 76}; }
inline SDL_Rect stats_back_rect() { return {40, 646, 200, 52}; }
inline SDL_Rect stats_clear_rect() { return {280, 646, 220, 52}; }
inline constexpr int kStatsRecentY = 520;
inline SDL_Rect stats_prev_rect() { return {40, 74, 44, 28}; }
inline SDL_Rect stats_next_rect() { return {476, 74, 44, 28}; }
inline SDL_Rect stats_recent_row_rect(int i) { return {56, kStatsRecentY - 4 + i * 27, 448, 23}; }

// --- Geometría de REPETICIÓN -------------------------------------------------------
// 4 botones: anterior, reproducir/pausa, siguiente y salir.
inline constexpr int kReplayButtonY = 692;
inline constexpr int kReplayButtonH = 48;
inline SDL_Rect replay_button_rect(int i) {
    switch (i) {
        case 0: return {45, kReplayButtonY, 112, kReplayButtonH};
        case 1: return {167, kReplayButtonY, 112, kReplayButtonH};
        case 2: return {289, kReplayButtonY, 112, kReplayButtonH};
        default: return {411, kReplayButtonY, 94, kReplayButtonH};
    }
}
inline constexpr int kReplayHintY = 752;

// --- Geometría de CÓMO JUGAR ------------------------------------------------------
inline SDL_Rect help_icon_rect() { return {40, 24, 44, 44}; }
inline constexpr int kHelpCardX = 40;
inline constexpr int kHelpCardW = 480;
inline constexpr int kHelpCardY0 = 108;
inline constexpr int kHelpCardH = 116;
inline constexpr int kHelpCardGap = 10;
inline constexpr int kHelpCards = 4;
inline SDL_Rect help_card_rect(int i) {
    return {kHelpCardX, kHelpCardY0 + i * (kHelpCardH + kHelpCardGap), kHelpCardW, kHelpCardH};
}
inline SDL_Rect help_back_rect() { return {160, 616, 240, 52}; }
inline constexpr int kHelpHintY = 692;

// --- Geometría de CONFIGURACIÓN ---------------------------------------------------
inline constexpr int kSettingsRowY0 = 118;
inline constexpr int kSettingsRowH = 50;
inline constexpr int kSettingsRows = 10;
inline SDL_Rect settings_pill(int row, int col, int count) {
    const int w = 96;
    const int gap = 8;
    const int right = 504;
    const int total = count * w + (count - 1) * gap;
    const int x = right - total + col * (w + gap);
    return {x, kSettingsRowY0 + row * kSettingsRowH + 8, w, 34};
}
inline SDL_Rect settings_back_rect() { return {40, 640, 230, 52}; }
inline SDL_Rect settings_reset_rect() { return {290, 640, 210, 52}; }

// --- Hover por pantalla -------------------------------------------------------------
inline int hover_id_at(Screen screen, int n, int x, int y, bool can_continue = false) {
    const auto in = [x, y](const SDL_Rect& r) {
        return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
    };
    switch (screen) {
        case Screen::Menu: {
            for (int i = 0; i < kMenuModes; ++i) {
                if (in(menu_mode_rect(i))) {
                    switch (i) {
                        case 0: return kHoverVsAi;
                        case 1: return kHoverTwoPlayers;
                        case 2: return kHoverOnline;
                        case 3: return kHoverDaily;
                        default: return kHoverSpectator;
                    }
                }
            }
            if (in(help_icon_rect())) return kHoverHelp;
            if (in({372, 24, 44, 44})) return kHoverLanguage;
            if (in({424, 24, 44, 44})) return kHoverSound;
            if (in({476, 24, 44, 44})) return kHoverGear;
            for (int col = 0; col < 3; ++col) {
                if (in(menu_quick_pill(0, col))) return kHoverQuickLevel - col;
            }
            for (int col = 0; col < 4; ++col) {
                if (in(menu_quick_theme_pill(col))) return kHoverQuickTheme - col;
            }
            for (int col = 0; col < 4; ++col) {
                if (in(menu_quick_board_pill(col))) return kHoverQuickBoard - col;
            }
            if (in(menu_bottom_rect(0))) return kHoverSettings;
            if (in(menu_bottom_rect(1))) return kHoverStats;
            if (can_continue && in(menu_continue_rect())) return kHoverContinue;
            return kHoverNone;
        }
        case Screen::Playing: {
            const int cell = cell_at_point(n, x, y);
            if (cell >= 0) return cell;
            if (in(language_icon_rect())) return kHoverLanguage;
            if (in(playing_pause_rect())) return kHoverPause;
            if (in(playing_icon_rect(0))) return kHoverSound;
            if (in(playing_icon_rect(1))) return kHoverGear;
            if (in(playing_hint_rect())) return kHoverHint;
            for (int i = 0; i < 3; ++i) {
                if (in(playing_button_rect(i))) {
                    return i == 0 ? kHoverNew : (i == 1 ? kHoverUndo : kHoverMenuPlaying);
                }
            }
            return kHoverNone;
        }
        case Screen::Result: {
            for (int i = 0; i < 3; ++i) {
                if (in(result_button_rect(i))) {
                    return i == 0 ? kHoverRevancha : (i == 1 ? kHoverMenuResult : kHoverStatsResult);
                }
            }
            // Botón «compartir» (solo se dibuja en reto/puzle diario).
            if (in(result_share_rect())) return kHoverShare;
            return kHoverNone;
        }
        case Screen::Stats: {
            for (int i = 0; i < 4; ++i) {
                if (in(stats_recent_row_rect(i))) return kHoverRecentBase - i;
            }
            if (in(stats_back_rect())) return kHoverStatsBack;
            if (in(stats_clear_rect())) return kHoverStatsClear;
            if (in(stats_prev_rect())) return kHoverStatsPrev;
            if (in(stats_next_rect())) return kHoverStatsNext;
            return kHoverNone;
        }
        case Screen::Replay: {
            for (int i = 0; i < 4; ++i) {
                if (in(replay_button_rect(i))) {
                    return i == 0 ? kHoverReplayPrev
                           : (i == 1 ? kHoverReplayPlay
                                     : (i == 2 ? kHoverReplayNext : kHoverReplayExit));
                }
            }
            return kHoverNone;
        }
        case Screen::Help: {
            if (in(help_back_rect())) return kHoverHelpBack;
            return kHoverNone;
        }
        case Screen::Settings: {
            if (in(settings_back_rect())) return kHoverSettingsBack;
            if (in(settings_reset_rect())) return kHoverSettingsReset;
            const int counts[kSettingsRows] = {4, 2, 2, 2, 2, 2, 3, 3, 3, 2};
            for (int row = 0; row < kSettingsRows; ++row) {
                for (int col = 0; col < counts[row]; ++col) {
                    if (in(settings_pill(row, col, counts[row]))) {
                        return kHoverSetBase - row * 10 - col;
                    }
                }
            }
            return kHoverNone;
        }
    }
    return kHoverNone;
}

}  // namespace ui