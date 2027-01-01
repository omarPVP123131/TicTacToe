// ============================================================================
//  ai :: puzzle
//  Puzle diario: una posición 3×3 con victoria forzada en 1 o 2 jugadas.
//  Se genera de forma determinista a partir de una semilla (la fecha), así
//  que todo el mundo tiene el mismo puzle el mismo día. Solo usa las reglas
//  (domain) y el generador propio (rng): no decide jugadas, las comprueba.
// ============================================================================
#pragma once

#include "domain/board.hpp"
#include "rng/random.hpp"

#include <cstdint>
#include <vector>

namespace ai {

/// Una jugada del puzle, tal como hay que aplicarla para llegar a la posición.
struct PuzzleMove {
    domain::Player player = domain::PLAYER_X;
    int cell = 0;
};

/// Puzle generado: las jugadas que llevan a la posición, la posición, a quién
/// le toca (siempre la X, que es quien juega la persona) y la solución.
struct Puzzle {
    std::vector<PuzzleMove> moves;    // jugadas para reconstruir la posición
    domain::Board board;              // posición inicial (3×3)
    domain::Player turn = domain::PLAYER_X;
    int solution = -1;                // celda que fuerza la victoria
    int depth = 1;                    // 1 = gana ya · 2 = gana en dos jugadas
};

/// Puzle determinista para una semilla (p. ej. la fecha del día).
[[nodiscard]] Puzzle daily_puzzle(std::uint64_t seed);

/// ¿Tiene `player` (que mueve) una victoria forzada en `depth` jugadas suyas?
/// `depth` 1 = gana en el acto; 2 = juega, el rival responde lo que quiera y
/// gana a la siguiente. Cuenta como victoria solo si el rival no puede ganar
/// antes (sus respuestas se comprueban una a una).
[[nodiscard]] bool has_forced_win(const domain::Board& board, domain::Player player, int depth);

}  // namespace ai
