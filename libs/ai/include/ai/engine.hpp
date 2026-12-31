// ============================================================================
//  ai :: engine
//  Módulo IA. Responsabilidad única: decidir la mejor jugada para un jugador.
//  Depende del domain (reglas) y del rng (determinismo). No tiene E/S.
//  La IA es un objeto con estado (su generador), no una función con rand global.
//
//  Los niveles son:
//    Easy      — movimiento aleatorio.
//    Normal    — ganar si se puede, o bloquear al rival (K en línea).
//    Invincible— minimax con poda alpha-beta (exacta: nunca pierde en 3×3-K3)
//                y búsqueda con profundidad + evaluación para tableros N×N.
//  El contador de nodos (nodes_) permite mostrar el costo de la búsqueda.
// ============================================================================
#pragma once

#include "domain/board.hpp"
#include "rng/random.hpp"

#include <cstdint>

namespace ai {

enum class Level { Easy, Normal, Invincible };

[[nodiscard]] const char* level_name(Level level) noexcept;
/// Interpreta un texto de nivel ("easy", "F", "invencible"...). Devuelve false
/// si no se reconoce. La salida se escribe en `out` cuando succeede.
[[nodiscard]] bool level_from_text(const char* text, Level& out) noexcept;

class Engine {
public:
    Engine(Level level, std::uint64_t seed) : level_(level), rng_(seed) {}

    /// Índice de la jugada elegida para `player`, o -1 si no hay celdas libres.
    /// No modifica el tablero. Funciona con cualquier tablero N×N con K en línea.
    [[nodiscard]] int choose(const domain::Board& board, domain::Player player);

    /// Número de nodos evaluados por la última búsqueda alpha-beta. Solo se
    /// actualiza cuando se llama con el nivel Invincible. Para poder mostrar
    /// el costo de la IA en la interfaz.
    [[nodiscard]] std::uint64_t nodes() const noexcept { return nodes_; }

    /// Reinicia el contador de nodos (para que se muestre por búsqueda).
    void reset_nodes() noexcept { nodes_ = 0; }

    [[nodiscard]] Level level() const noexcept { return level_; }
    void set_level(Level level) noexcept { level_ = level; }

    /// Cambia la semilla del generador (para que la misma secuencia de
    /// jugadas salga siempre igual: p. ej. el reto diario, que usa una semilla
    /// derivada de la fecha y es idéntico para todo el mundo).
    void set_seed(std::uint64_t seed) noexcept { rng_ = rng::RandomEngine(seed); }

private:
    /// Movimiento aleatorio: nivel Easy.
    [[nodiscard]] int random_move(const domain::Board& board);
    /// Ganar si se puede, o bloquear al rival: nivel Normal.
    [[nodiscard]] int win_or_block(const domain::Board& board, domain::Player player);
    /// Jugadas minimax exactas (3×3-K3). Devuelve índice o -1.
    [[nodiscard]] int minimax_exact(const domain::Board& board, domain::Player player);
    /// Valor negamax exacto para 3×3 (poda alpha-beta). Cuenta nodos.
    [[nodiscard]] int minimax_value(const domain::Board& board, domain::Player player,
                                     int alpha, int beta);
    /// Búsqueda con profundidad + evaluación heurística para N×N (K en línea).
    [[nodiscard]] int minimax_limited(const domain::Board& board, domain::Player player);
    /// Valor negamax con profundidad (poda alpha-beta). Cuenta nodos.
    [[nodiscard]] int negamax(const domain::Board& board, domain::Player player, int depth,
                               int alpha, int beta);

    Level level_;
    rng::RandomEngine rng_;
    std::uint64_t nodes_ = 0;
};

}  // namespace ai