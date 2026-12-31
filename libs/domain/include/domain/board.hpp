// ============================================================================
//  domain :: board
//  Módulo DOMINIO. Responsabilidad única: las reglas del juego.
//  Sin E/S, sin aleatoriedad, sin estado global. Es la única fuente de verdad.
//  Ningún otro módulo sabe más que este sobre qué es una jugada legal.
//
//  El tablero es GENERAL: N×N con K en línea (NxN-K). El caso clásico 3×3-K3
//  es solo una instancia (side=3, k=3). Las líneas ganadoras ya no son una
//  constante fija: se GENERAN a partir de (side, k) y se cachean por pares.
// ============================================================================
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace domain {

/// Límite duro del tablero (el frontend usa como mucho 7×7).
inline constexpr int kMaxSide = 15;
inline constexpr int kMaxWin = 15;
inline constexpr int kMaxCells = kMaxSide * kMaxSide;

/// Tamaño clásico (compatibilidad con el juego original 3×3).
inline constexpr int SIDE_LENGTH = 3;
inline constexpr int CELL_COUNT = SIDE_LENGTH * SIDE_LENGTH;

/// Valores por defecto de un tablero nuevo.
inline constexpr int DEFAULT_SIDE = SIDE_LENGTH;
inline constexpr int DEFAULT_K = 3;

/// Jugador: 'X', 'O' o ' ' (vacío).
using Player = char;

inline constexpr Player EMPTY = ' ';
inline constexpr Player PLAYER_X = 'X';
inline constexpr Player PLAYER_O = 'O';

/// Resultado de un tablero.
enum class State { InProgress, XWins, OWins, Draw };

/// Una línea ganadora: k índices de celda (el resto, -1).
using Line = std::array<int, kMaxWin>;

/// Las 8 líneas del tablero clásico 3×3 (mismo orden que siempre). Se mantiene
/// por compatibilidad; para cualquier otro tamaño se usa `all_lines(side, k)`.
inline constexpr std::array<Line, 8> WIN_LINES = {{
    Line{{0, 1, 2}}, Line{{3, 4, 5}}, Line{{6, 7, 8}}, Line{{0, 3, 6}},
    Line{{1, 4, 7}}, Line{{2, 5, 8}}, Line{{0, 4, 8}}, Line{{2, 4, 6}},
}};

[[nodiscard]] constexpr Player opposite(Player p) noexcept {
    return (p == PLAYER_X) ? PLAYER_O : PLAYER_X;
}

[[nodiscard]] constexpr bool is_valid_mark(Player p) noexcept {
    return p == PLAYER_X || p == PLAYER_O;
}

[[nodiscard]] constexpr bool is_winner(State s) noexcept {
    return s == State::XWins || s == State::OWins;
}

/// Todas las líneas ganadoras de un tablero `side`×`side` con `k` en línea:
/// filas, columnas y las dos diagonales. Resultado cacheado e inmutable.
[[nodiscard]] const std::vector<Line>& all_lines(int side, int k);

/// Tablero con semántica de valor: se copia, se compara y se pasa por const&.
class Board {
public:
    /// Crea un tablero vacío N×N con K en línea. Se ajusta a rangos válidos:
    /// 3 ≤ side ≤ kMaxSide y 3 ≤ k ≤ min(side, kMaxWin).
    explicit Board(int side = DEFAULT_SIDE, int k = DEFAULT_K);

    [[nodiscard]] int side() const noexcept { return side_; }
    [[nodiscard]] int win_length() const noexcept { return k_; }
    [[nodiscard]] int cell_count() const noexcept { return side_ * side_; }

    /// Coloca `player` en `index`. Devuelve false si la celda no existe,
    /// está ocupada o el jugador no es válido. El tablero no se modifica entonces.
    [[nodiscard]] bool play(int index, Player player);

    [[nodiscard]] Player at(int index) const;
    [[nodiscard]] bool is_free(int index) const;
    [[nodiscard]] int free_count() const;

    [[nodiscard]] State state() const;
    [[nodiscard]] std::optional<Line> winning_line() const;

    /// Huella FNV-1a de 64 bits del contenido canónico (incluye side y k).
    [[nodiscard]] std::uint64_t fingerprint() const;

    /// Volcado canónico de side*side caracteres ('X', 'O', '.').
    [[nodiscard]] std::string to_text() const;

    /// Reconstruye un tablero de un texto canónico (para pruebas).
    [[nodiscard]] static Board from_text(const std::string& text,
                                         int side = DEFAULT_SIDE, int k = DEFAULT_K);

    /// Celdas (array fijo de kMaxCells; solo [0, side*side) es significativo).
    [[nodiscard]] const std::array<Player, kMaxCells>& cells() const noexcept {
        return cells_;
    }

    friend bool operator==(const Board& a, const Board& b) {
        if (a.side_ != b.side_ || a.k_ != b.k_) return false;
        return a.cells_ == b.cells_;
    }
    friend bool operator!=(const Board& a, const Board& b) { return !(a == b); }

private:
    int side_ = DEFAULT_SIDE;
    int k_ = DEFAULT_K;
    std::array<Player, kMaxCells> cells_{};
};

/// FNV-1a de 64 bits sobre un bloque de bytes. Algoritmo propio y fijado en
/// el código: no depende de la implementación de la librería estándar.
[[nodiscard]] std::uint64_t fnv1a(const void* data, std::size_t bytes,
                                 std::uint64_t seed = 0xcbf29ce484222325ULL) noexcept;

[[nodiscard]] std::uint64_t fnv1a(std::string_view sv,
                                 std::uint64_t seed = 0xcbf29ce484222325ULL) noexcept;

}  // namespace domain