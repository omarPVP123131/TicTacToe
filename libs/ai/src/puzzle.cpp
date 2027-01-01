// ============================================================================
//  puzzle.cpp — generador determinista de puzles diarios (ver puzzle.hpp).
//  Idea: se juegan unas cuantas jugadas al azar (con el rng propio, a partir
//  de la semilla) y se busca una posición en la que la X, que mueve, tenga
//  victoria forzada en 1 o 2 jugadas. La búsqueda es exhaustiva y diminuta
//  (3×3), así que el puzle se puede comprobar con la misma función que se
//  usa para generarlo.
// ============================================================================
#include "ai/puzzle.hpp"

namespace ai {

namespace {

constexpr int kPuzzleSide = 3;
constexpr int kPuzzleK = 3;

/// Índice de la celda con la que `player` gana en el acto, o -1.
int immediate_win(const domain::Board& board, domain::Player player) {
    const domain::State win_state = (player == domain::PLAYER_X) ? domain::State::XWins
                                                                  : domain::State::OWins;
    for (int c = 0; c < board.cell_count(); ++c) {
        if (!board.is_free(c)) continue;
        domain::Board next = board;
        if (!next.play(c, player)) continue;
        if (next.state() == win_state) return c;
    }
    return -1;
}

/// ¿Hay una jugada de `player` que gana en `depth` jugadas suyas?
bool forced_win(const domain::Board& board, domain::Player player, int depth) {
    if (depth <= 0) return false;
    const domain::State win_state = (player == domain::PLAYER_X) ? domain::State::XWins
                                                                  : domain::State::OWins;
    const domain::State lose_state = (player == domain::PLAYER_X) ? domain::State::OWins
                                                                   : domain::State::XWins;
    const domain::Player rival = domain::opposite(player);
    for (int c = 0; c < board.cell_count(); ++c) {
        if (!board.is_free(c)) continue;
        domain::Board mine = board;
        if (!mine.play(c, player)) continue;
        if (mine.state() == win_state) return true;  // gana en el acto
        if (mine.state() != domain::State::InProgress) continue;  // empate: no vale
        if (depth == 1) continue;
        // El rival responde lo que quiera: todas sus respuestas tienen que
        // dejarnos ganar en depth-1 jugadas (y ninguna puede ganarle a él).
        bool all_replies_lose = true;
        for (int d = 0; d < mine.cell_count(); ++d) {
            if (!mine.is_free(d)) continue;
            domain::Board after = mine;
            if (!after.play(d, rival)) continue;
            if (after.state() == lose_state || after.state() == domain::State::Draw) {
                all_replies_lose = false;
                break;
            }
            if (!forced_win(after, player, depth - 1)) {
                all_replies_lose = false;
                break;
            }
        }
        if (all_replies_lose) return true;
    }
    return false;
}

/// Primera celda con la que `player` gana en `depth` jugadas, o -1.
int find_winning_move(const domain::Board& board, domain::Player player, int depth) {
    const domain::State win_state = (player == domain::PLAYER_X) ? domain::State::XWins
                                                                  : domain::State::OWins;
    const domain::Player rival = domain::opposite(player);
    for (int c = 0; c < board.cell_count(); ++c) {
        if (!board.is_free(c)) continue;
        domain::Board mine = board;
        if (!mine.play(c, player)) continue;
        if (mine.state() == win_state) return c;
        if (mine.state() != domain::State::InProgress) continue;
        if (depth == 1) continue;
        bool all_replies_lose = true;
        for (int d = 0; d < mine.cell_count(); ++d) {
            if (!mine.is_free(d)) continue;
            domain::Board after = mine;
            if (!after.play(d, rival)) continue;
            if (after.state() == domain::State::XWins || after.state() == domain::State::OWins ||
                after.state() == domain::State::Draw) {
                all_replies_lose = false;
                break;
            }
            if (immediate_win(after, player) < 0) {
                all_replies_lose = false;
                break;
            }
        }
        if (all_replies_lose) return c;
    }
    return -1;
}

Puzzle make_puzzle(const std::vector<PuzzleMove>& moves, int solution, int depth) {
    Puzzle p;
    p.moves = moves;
    p.board = domain::Board(kPuzzleSide, kPuzzleK);
    for (const PuzzleMove& m : p.moves) (void)p.board.play(m.cell, m.player);
    p.turn = domain::PLAYER_X;
    p.solution = solution;
    p.depth = depth;
    return p;
}

}  // namespace

bool has_forced_win(const domain::Board& board, domain::Player player, int depth) {
    return forced_win(board, player, depth);
}

Puzzle daily_puzzle(std::uint64_t seed) {
    rng::RandomEngine rng(seed);
    Puzzle easy_fallback;  // primer puzle de "gana ya" que aparezca
    bool have_easy = false;

    // Se prueban posiciones al azar hasta dar con una con victoria forzada.
    // 600 intentos es de sobra: en un 3×3 casi cualquier posición con 4-6
    // fichas y la X al mover tiene mate en 1 o en 2.
    for (int attempt = 0; attempt < 600; ++attempt) {
        domain::Board board(kPuzzleSide, kPuzzleK);
        std::vector<PuzzleMove> moves;
        // 4 o 6 jugadas (siempre par: la X abre y vuelve a mover).
        const int plies = 4 + 2 * rng.range(2);
        bool ok = true;
        for (int i = 0; i < plies && ok; ++i) {
            const domain::Player player = (i % 2 == 0) ? domain::PLAYER_X : domain::PLAYER_O;
            int free_cells = 0;
            for (int c = 0; c < board.cell_count(); ++c) {
                if (board.is_free(c)) ++free_cells;
            }
            if (free_cells == 0) {
                ok = false;
                break;
            }
            int pick = rng.range(free_cells);
            int cell = -1;
            for (int c = 0; c < board.cell_count(); ++c) {
                if (!board.is_free(c)) continue;
                if (pick == 0) {
                    cell = c;
                    break;
                }
                --pick;
            }
            if (cell < 0 || !board.play(cell, player)) {
                ok = false;
                break;
            }
            moves.push_back(PuzzleMove{player, cell});
            if (board.state() != domain::State::InProgress) ok = false;  // nadie ha ganado aún
        }
        if (!ok) continue;

        // Se prefieren los puzles de "gana en dos" (la primera jugada no
        // gana en el acto); si no aparece ninguno, vale uno de "gana ya".
        const int win1 = immediate_win(board, domain::PLAYER_X);
        if (win1 < 0) {
            const int win2 = find_winning_move(board, domain::PLAYER_X, 2);
            if (win2 >= 0) return make_puzzle(moves, win2, 2);
        } else if (!have_easy) {
            easy_fallback = make_puzzle(moves, win1, 1);
            have_easy = true;
        }
    }
    if (have_easy) return easy_fallback;

    // Reserva fija (no debería hacer falta): X: 0,1 · O: 3,4 → X gana en 2.
    std::vector<PuzzleMove> moves = {{domain::PLAYER_X, 0}, {domain::PLAYER_O, 3},
                                     {domain::PLAYER_X, 1}, {domain::PLAYER_O, 4}};
    return make_puzzle(moves, 2, 1);
}

}  // namespace ai
