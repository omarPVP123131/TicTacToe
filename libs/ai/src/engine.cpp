#include "ai/engine.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace ai {

namespace {

constexpr int IMPOSIBLE = 1000;
constexpr int WIN_SCORE = 10;
constexpr int DRAW_SCORE = 0;

// Búsqueda con profundidad (tableros N×N): valores grandes que dominan la
// evaluación heurística. `depth` se suma al ganar/perder para preferir la
// victoria rápida y retrasar la derrota.
constexpr int BIG_WIN = 100000;

// Valora un tablero terminado para `player`: victoria, derrota o empate.
int evaluate(const domain::Board& board, domain::Player player) {
    const domain::State state = board.state();
    if (state == domain::State::InProgress) return 0;
    const bool won = (player == domain::PLAYER_X)
                          ? (state == domain::State::XWins)
                          : (state == domain::State::OWins);
    const bool lost = (player == domain::PLAYER_X)
                          ? (state == domain::State::OWins)
                          : (state == domain::State::XWins);
    if (won) return WIN_SCORE;
    if (lost) return -WIN_SCORE;
    return DRAW_SCORE;
}

// Devuelve la celda vacía que completa una línea a solo un paso de ganar para
// `player`, o -1 si no hay amenaza. Se usa para ganar y para bloquear. Funciona
// con cualquier N×N-K: recorre las líneas generadas por el domain.
int threat(const domain::Board& board, domain::Player player) {
    const int k = board.win_length();
    for (const domain::Line& line : domain::all_lines(board.side(), k)) {
        int counted = 0;
        int empty = -1;
        bool blocked = false;
        for (int i = 0; i < k; ++i) {
            const domain::Player p = board.at(line[static_cast<std::size_t>(i)]);
            if (p == domain::EMPTY) {
                if (empty >= 0) {
                    blocked = true;  // dos huecos: no es una amenaza inmediata
                    break;
                }
                empty = line[static_cast<std::size_t>(i)];
                continue;
            }
            if (p == player) {
                ++counted;
            } else {
                blocked = true;
                break;
            }
        }
        if (!blocked && counted == k - 1 && empty >= 0) return empty;
    }
    return -1;
}

// Orden de exploración: del centro hacia fuera (estable, fija el empate en
// empates; no depende del rng). Para 3×3 coincide con el orden clásico
// {4, 0, 2, 6, 8, 1, 3, 5, 7}, así el minimax exacto no cambia.
const std::vector<int>& move_order(int side) {
    static std::vector<std::pair<int, std::vector<int>>> cache;
    for (const auto& entry : cache) {
        if (entry.first == side) return entry.second;
    }
    std::vector<std::pair<int, int>> cells;  // (distancia² al centro, índice)
    const double center = (side - 1) / 2.0;
    for (int i = 0; i < side * side; ++i) {
        const double dx = (i % side) - center;
        const double dy = (i / side) - center;
        cells.push_back({static_cast<int>(std::lround(dx * dx + dy * dy)), i});
    }
    std::sort(cells.begin(), cells.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<int> order;
    order.reserve(cells.size());
    for (const auto& c : cells) order.push_back(c.second);
    cache.push_back({side, order});
    return cache.back().second;
}

// Normaliza un texto: quita acentos y pasa a minúsculas, para tolerar entradas
// como "F", "invencible" o "Invencible" sin que fallen.
std::string strip_accents(std::string text) {
    static const std::string mapa[][2] = {
        {"á", "a"}, {"é", "e"}, {"í", "i"}, {"ó", "o"}, {"ú", "u"},
        {"Á", "a"}, {"É", "e"}, {"Í", "i"}, {"Ó", "o"}, {"Ú", "u"},
    };
    for (const auto& entry : mapa) {
        for (std::size_t i = text.find(entry[0]); i != std::string::npos; i = text.find(entry[0])) {
            text.replace(i, entry[0].size(), entry[1]);
        }
    }
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

// Peso de una línea según cuántas fichas propias tiene (sin fichas del rival).
int line_weight(int count) {
    switch (count) {
        case 0: return 0;
        case 1: return 1;
        case 2: return 10;
        case 3: return 60;
        case 4: return 400;
        default: return 3000;
    }
}

// Bonificación posicional: las celdas centrales valen más.
int center_bonus(const domain::Board& board, int cell) {
    const int side = board.side();
    const int r = cell / side;
    const int c = cell % side;
    const double center = (side - 1) / 2.0;
    const double dist = std::fabs(r - center) + std::fabs(c - center);
    if (dist <= 0.5) return 4;              // centro exacto
    if (dist <= 1.5) return 2;              // anillo interior
    if (side <= 5 && dist >= side - 2.5) return 2;  // esquinas (3×3, 4×4, 5×5)
    return 0;
}

// Evaluación heurística para tableros en curso (búsqueda con profundidad).
int evaluate_board(const domain::Board& board, domain::Player player) {
    const domain::Player other = domain::opposite(player);
    const int k = board.win_length();
    int score = 0;

    for (const domain::Line& line : domain::all_lines(board.side(), k)) {
        int mine = 0;
        int theirs = 0;
        for (int i = 0; i < k; ++i) {
            const domain::Player p = board.at(line[static_cast<std::size_t>(i)]);
            if (p == player) ++mine;
            else if (p == other) ++theirs;
        }
        if (mine > 0 && theirs == 0) score += line_weight(mine);
        else if (theirs > 0 && mine == 0) score -= (line_weight(theirs) * 115) / 100;  // sesgo defensivo
    }
    for (int i = 0; i < board.cell_count(); ++i) {
        const domain::Player p = board.at(i);
        if (p == player) score += center_bonus(board, i);
        else if (p == other) score -= center_bonus(board, i);
    }
    return score;
}

// Profundidad de búsqueda según tamaño: tableros pequeños, más profundos.
int depth_for(const domain::Board& board) {
    if (board.free_count() <= 8) return 6;   // final de partida: buscar casi exacto
    if (board.side() <= 4) return 4;
    if (board.side() <= 5) return 3;
    return 2;
}

}  // namespace

const char* level_name(Level level) noexcept {
    switch (level) {
        case Level::Easy: return "Fácil (juega al rng)";
        case Level::Normal: return "Normal (gana/bloquea)";
        case Level::Invincible: return "Invencible (minimax)";
    }
    return "?";
}

bool level_from_text(const char* text, Level& out) noexcept {
    const std::string normalized = strip_accents(text ? text : "");
    if (normalized.empty()) return false;

    const char c = normalized[0];
    // 'F' sigue siendo alias de Easy por compatibilidad; 'E' (de "easy") también.
    if (c == 'f' || c == 'e') {
        if (normalized.size() == 1 || normalized.rfind("easy", 0) == 0) {
            out = Level::Easy;
            return true;
        }
    } else if (c == 'n') {
        if (normalized.size() == 1 || normalized.rfind("normal", 0) == 0) {
            out = Level::Normal;
            return true;
        }
    } else if (c == 'i') {
        if (normalized.size() == 1 || normalized.rfind("invincible", 0) == 0) {
            out = Level::Invincible;
            return true;
        }
    }
    return false;
}

int Engine::choose(const domain::Board& board, domain::Player player) {
    nodes_ = 0;  // cada búsqueda se contabiliza desde cero
    switch (level_) {
        case Level::Easy: return random_move(board);
        case Level::Normal: {
            const int v = win_or_block(board, player);
            return (v >= 0) ? v : random_move(board);
        }
        case Level::Invincible: {
            // 3×3-K3: minimax exacto (nunca pierde). N×N: búsqueda acotada.
            const bool classic = board.side() == domain::SIDE_LENGTH &&
                                 board.win_length() == domain::DEFAULT_K;
            return classic ? minimax_exact(board, player) : minimax_limited(board, player);
        }
    }
    return random_move(board);
}

int Engine::random_move(const domain::Board& board) {
    if (board.free_count() == 0) return -1;

    // Rechazo: muestrear hasta caer en una celda libre. Determinista para
    // una semilla dada, así que una partida reproducida es byte a byte la misma.
    while (true) {
        const int candidate = rng_.range(board.cell_count());
        if (board.is_free(candidate)) return candidate;
    }
}

int Engine::win_or_block(const domain::Board& board, domain::Player player) {
    if (const int mate = threat(board, player)) return mate;
    if (const int block = threat(board, domain::opposite(player))) return block;
    return -1;
}

// ---------------------------------------------------------------------------
//  Minimax exacto (3×3-K3): idéntico al algoritmo original.
// ---------------------------------------------------------------------------
int Engine::minimax_exact(const domain::Board& board, domain::Player player) {
    int best = -1;
    int best_value = -IMPOSIBLE;

    // Se prueba cada celda en orden fijo; se guarda la jugada de mayor valor.
    // El rango [alpha, beta] se refina por jugada: alpha sube con el máximo
    // local, beta baja con el mínimo del rival. Es la poda alpha-beta.
    int alpha = -IMPOSIBLE;
    int beta = IMPOSIBLE;

    for (const int i : move_order(board.side())) {
        if (!board.is_free(i)) continue;
        domain::Board next = board;
        if (!next.play(i, player)) continue;

        const int value = -minimax_value(next, domain::opposite(player), -beta, -alpha);
        if (value > best_value) {
            best_value = value;
            best = i;
            if (value >= WIN_SCORE) break;  // jugada mate: nada puede superarla
        }
        if (best_value > alpha) alpha = best_value;
    }
    return best;
}

int Engine::minimax_value(const domain::Board& board, domain::Player player,
                          int alpha, int beta) {
    // Devuelve un VALOR (no una jugada) y usa negamax. Confundir valor con
    // jugada fue el bug que dejaba que la IA perdiera.
    ++nodes_;  // cada nodo visitado se cuenta para la interfaz.
    if (board.state() != domain::State::InProgress) {
        return evaluate(board, player);
    }

    int best_value = -IMPOSIBLE;
    for (const int i : move_order(board.side())) {
        if (!board.is_free(i)) continue;
        domain::Board next = board;
        if (!next.play(i, player)) continue;

        const int v = -minimax_value(next, domain::opposite(player), -beta, -alpha);
        if (v > best_value) {
            best_value = v;
            if (best_value >= WIN_SCORE) break;
        }
        // Poda alpha-beta: si el rival ya no puede mejorar, se salta el resto.
        if (best_value >= beta) break;
        if (best_value > alpha) alpha = best_value;
    }
    return best_value;
}

// ---------------------------------------------------------------------------
//  Búsqueda con profundidad + evaluación heurística (NxN con K en línea).
// ---------------------------------------------------------------------------
int Engine::minimax_limited(const domain::Board& board, domain::Player player) {
    // Atajos baratos y correctos para cualquier tablero: ganar ya, o bloquear.
    if (const int mate = threat(board, player); mate >= 0) return mate;
    if (const int block = threat(board, domain::opposite(player)); block >= 0) return block;

    const int depth = depth_for(board);
    int best = -1;
    int best_value = -BIG_WIN * 2;
    int alpha = -BIG_WIN * 2;
    int beta = BIG_WIN * 2;

    for (const int i : move_order(board.side())) {
        if (i >= board.cell_count() || !board.is_free(i)) continue;
        domain::Board next = board;
        if (!next.play(i, player)) continue;
        const int value = -negamax(next, domain::opposite(player), depth - 1, -beta, -alpha);
        if (value > best_value) {
            best_value = value;
            best = i;
            if (value >= BIG_WIN) break;
        }
        if (best_value > alpha) alpha = best_value;
    }
    return best;
}

int Engine::negamax(const domain::Board& board, domain::Player player, int depth, int alpha,
                    int beta) {
    ++nodes_;
    const domain::State state = board.state();
    if (state != domain::State::InProgress) {
        const bool won = (player == domain::PLAYER_X) ? (state == domain::State::XWins)
                                                      : (state == domain::State::OWins);
        const bool lost = (player == domain::PLAYER_X) ? (state == domain::State::OWins)
                                                       : (state == domain::State::XWins);
        if (won) return BIG_WIN + depth;   // cuanto antes gane, mejor
        if (lost) return -(BIG_WIN + depth);
        return 0;
    }
    if (depth <= 0) return evaluate_board(board, player);

    int best_value = -BIG_WIN * 2;
    for (const int i : move_order(board.side())) {
        if (i >= board.cell_count() || !board.is_free(i)) continue;
        domain::Board next = board;
        if (!next.play(i, player)) continue;
        const int v = -negamax(next, domain::opposite(player), depth - 1, -beta, -alpha);
        if (v > best_value) {
            best_value = v;
            if (best_value >= BIG_WIN) break;
        }
        if (best_value >= beta) break;
        if (best_value > alpha) alpha = best_value;
    }
    return best_value;
}

}  // namespace ai