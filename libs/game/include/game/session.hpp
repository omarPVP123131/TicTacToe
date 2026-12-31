// ============================================================================
//  game :: session
//  Módulo PARTIDA. Responsabilidad única: la sesión de juego: turno, historial,
//  validación de turnos, detección de final y undo. Depende del domain y
//  de la IA. Sin E/S: todo su estado es serializable y por tanto reproducible.
//  El tablero es N×N con K en línea (por defecto 3×3-K3, el clásico).
// ============================================================================
#pragma once

#include "ai/engine.hpp"
#include "domain/board.hpp"

#include <cstdint>
#include <vector>

namespace game {

struct Move {
    domain::Player player;
    std::uint8_t cell;  // 0 .. side*side-1

    friend bool operator==(const Move& a, const Move& b) {
        return a.player == b.player && a.cell == b.cell;
    }
    friend bool operator!=(const Move& a, const Move& b) { return !(a == b); }
};

/// Una partida completa: acepta jugadas, valida turnos y detecta el final.
class Session {
public:
    /// `first` es el jugador que abre; `side`/`k` fijan el tablero N×N con K
    /// en línea (por defecto el clásico 3×3 con K=3).
    explicit Session(domain::Player first = domain::PLAYER_X, int side = domain::SIDE_LENGTH,
                     int k = domain::DEFAULT_K)
        : board_(side, k), turn_(first) {}

    [[nodiscard]] const domain::Board& board() const noexcept { return board_; }
    [[nodiscard]] domain::Player turn() const noexcept { return turn_; }
    [[nodiscard]] domain::State state() const noexcept { return state_; }
    [[nodiscard]] bool is_over() const noexcept { return state_ != domain::State::InProgress; }
    [[nodiscard]] const std::vector<Move>& history() const noexcept { return history_; }

    /// Juega la celda indicada con el jugador del turno. Devuelve false (y no
    /// modifica nada) si la celda es ilegal o la partida ya terminó.
    [[nodiscard]] bool play(int cell);

    /// Hace play de la IA con el jugador del turno. Devuelve la celda jugada o -1.
    int play_machine(ai::Engine& engine);

    /// Deshace la última jugada.
    [[nodiscard]] bool undo();

    /// Reinicia la partida con el mismo tablero y el jugador `first` de turno.
    void reset(domain::Player first = domain::PLAYER_X);

    /// Huella determinista del estado completo (tablero + turno + estado +
    /// historial). Dos partidas con la misma huella son idénticas byte a byte.
    [[nodiscard]] std::uint64_t fingerprint() const;

private:
    void update_state();

    domain::Board board_{};
    domain::Player turn_ = domain::PLAYER_X;
    domain::State state_ = domain::State::InProgress;
    std::vector<Move> history_{};
};

}  // namespace game