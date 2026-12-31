#include "game/session.hpp"

#include <string>

namespace game {

bool Session::play(int cell) {
    if (is_over()) return false;
    if (cell < 0 || cell >= board_.cell_count()) return false;
    if (!board_.is_free(cell)) return false;
    if (!board_.play(cell, turn_)) return false;  // validado arriba

    history_.push_back({turn_, static_cast<std::uint8_t>(cell)});
    update_state();
    turn_ = domain::opposite(turn_);
    return true;
}

int Session::play_machine(ai::Engine& engine) {
    if (is_over()) return -1;
    const int cell = engine.choose(board_, turn_);
    if (cell < 0) return -1;
    if (!play(cell)) return -1;
    return cell;
}

bool Session::undo() {
    if (history_.empty()) return false;
    history_.pop_back();

    // Reconstrucción exacta: se reconstruye el tablero desde el historial
    // restante, sin mantener un "estado previo" que podría divergir.
    domain::Board restored(board_.side(), board_.win_length());
    for (const Move& m : history_) {
        if (!restored.play(m.cell, m.player)) {
            return false;  // no debería pasar: el historial siempre es legal
        }
    }
    board_ = restored;

    state_ = board_.state();
    // La última jugada restante (si existe) se hizo con el jugador contrario a
    // la que tiene turno ahora.
    turn_ = history_.empty() ? domain::PLAYER_X : domain::opposite(history_.back().player);
    return true;
}

void Session::reset(domain::Player first) {
    board_ = domain::Board(board_.side(), board_.win_length());
    turn_ = first;
    state_ = board_.state();
    history_.clear();
}

void Session::update_state() {
    state_ = board_.state();
}

std::uint64_t Session::fingerprint() const {
    // Bytes canónicos: side + k + to_text del tablero + turno + estado + cada
    // jugada. Incluir el tamaño hace que una partida N×N no choque con otra.
    std::string buffer;
    buffer.reserve(26 + 2 * history_.size());
    buffer.push_back(static_cast<char>(board_.side()));
    buffer.push_back(static_cast<char>(board_.win_length()));
    buffer.append(board_.to_text());
    buffer.push_back(turn_);
    buffer.push_back(static_cast<char>(static_cast<std::uint8_t>(state_)));
    for (const Move& m : history_) {
        buffer.push_back(m.player);
        buffer.push_back(static_cast<char>(m.cell));
    }
    return domain::fnv1a(buffer);
}

}  // namespace game