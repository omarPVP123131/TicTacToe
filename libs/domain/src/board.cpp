#include "domain/board.hpp"

#include <utility>

namespace domain {

namespace {
// Constantes del algoritmo FNV-1a, fijadas aquí para que la huella de un
// tablero no dependa de ninguna librería ni configuración.
constexpr std::uint64_t FNV_BASE = 0xcbf29ce484222325ULL;
constexpr std::uint64_t FNV_PRIME = 0x100000001b3ULL;
}  // namespace

std::uint64_t fnv1a(const void* data, std::size_t bytes, std::uint64_t seed) noexcept {
    const auto* p = static_cast<const std::uint8_t*>(data);
    std::uint64_t h = seed;
    for (std::size_t i = 0; i < bytes; ++i) {
        h ^= p[i];
        h *= FNV_PRIME;
    }
    return h;
}

std::uint64_t fnv1a(std::string_view sv, std::uint64_t seed) noexcept {
    return fnv1a(sv.data(), sv.size(), seed);
}

// ---------------------------------------------------------------------------
//  Líneas ganadoras generadas por código (cache por tamaño).
// ---------------------------------------------------------------------------
namespace {

// Genera todas las líneas de longitud k en un tablero side×side: filas,
// columnas y ambas diagonales. Cada línea se guarda como array fijo con -1
// en las posiciones no usadas.
std::vector<Line> build_lines(int side, int k) {
    std::vector<Line> out;
    // Filas.
    for (int r = 0; r < side; ++r) {
        for (int c0 = 0; c0 + k <= side; ++c0) {
            Line line;
            line.fill(-1);
            for (int i = 0; i < k; ++i) line[static_cast<std::size_t>(i)] = r * side + c0 + i;
            out.push_back(line);
        }
    }
    // Columnas.
    for (int c = 0; c < side; ++c) {
        for (int r0 = 0; r0 + k <= side; ++r0) {
            Line line;
            line.fill(-1);
            for (int i = 0; i < k; ++i)
                line[static_cast<std::size_t>(i)] = (r0 + i) * side + c;
            out.push_back(line);
        }
    }
    // Diagonal descendente (↘).
    for (int r0 = 0; r0 + k <= side; ++r0) {
        for (int c0 = 0; c0 + k <= side; ++c0) {
            Line line;
            line.fill(-1);
            for (int i = 0; i < k; ++i)
                line[static_cast<std::size_t>(i)] = (r0 + i) * side + c0 + i;
            out.push_back(line);
        }
    }
    // Diagonal ascendente (↗).
    for (int r0 = 0; r0 + k <= side; ++r0) {
        for (int c0 = 0; c0 + k <= side; ++c0) {
            Line line;
            line.fill(-1);
            for (int i = 0; i < k; ++i)
                line[static_cast<std::size_t>(i)] = (r0 + i) * side + c0 + (k - 1 - i);
            out.push_back(line);
        }
    }
    return out;
}

using LineCache = std::vector<std::pair<std::pair<int, int>, std::vector<Line>>>;

LineCache& line_cache() {
    static LineCache cache;
    return cache;
}

}  // namespace

const std::vector<Line>& all_lines(int side, int k) {
    const int s = (side < 3) ? 3 : (side > kMaxSide ? kMaxSide : side);
    const int w = (k < 3) ? 3 : (k > s ? s : k);
    LineCache& cache = line_cache();
    for (auto& entry : cache) {
        if (entry.first.first == s && entry.first.second == w) return entry.second;
    }
    cache.push_back({{s, w}, build_lines(s, w)});
    return cache.back().second;
}

// ---------------------------------------------------------------------------
//  Tablero
// ---------------------------------------------------------------------------
Board::Board(int side, int k) {
    side_ = (side < 3) ? 3 : (side > kMaxSide ? kMaxSide : side);
    k_ = (k < 3) ? 3 : (k > side_ ? side_ : k);
    cells_.fill(EMPTY);
}

bool Board::play(int index, Player player) {
    if (index < 0 || index >= cell_count()) return false;
    if (cells_[static_cast<std::size_t>(index)] != EMPTY) return false;
    if (!is_valid_mark(player)) return false;
    cells_[static_cast<std::size_t>(index)] = player;
    return true;
}

Player Board::at(int index) const {
    if (index < 0 || index >= cell_count()) return EMPTY;
    return cells_[static_cast<std::size_t>(index)];
}

bool Board::is_free(int index) const {
    return index >= 0 && index < cell_count() && at(index) == EMPTY;
}

int Board::free_count() const {
    int total = 0;
    for (int i = 0; i < cell_count(); ++i) {
        if (cells_[static_cast<std::size_t>(i)] == EMPTY) ++total;
    }
    return total;
}

State Board::state() const {
    // Se recorren todas las líneas ganadoras; la primera que cumpla devuelve el
    // resultado. El orden es irrelevante para la verificación.
    for (const Line& line : all_lines(side_, k_)) {
        const Player a = at(line[0]);
        if (a == EMPTY) continue;
        bool same = true;
        for (int i = 1; i < k_; ++i) {
            if (at(line[static_cast<std::size_t>(i)]) != a) {
                same = false;
                break;
            }
        }
        if (same) return (a == PLAYER_X) ? State::XWins : State::OWins;
    }
    // Sin ganador: empate si no hay celdas libres, en curso si aún se puede jugar.
    return (free_count() == 0) ? State::Draw : State::InProgress;
}

std::optional<Line> Board::winning_line() const {
    for (const Line& line : all_lines(side_, k_)) {
        const Player a = at(line[0]);
        if (a == EMPTY) continue;
        bool same = true;
        for (int i = 1; i < k_; ++i) {
            if (at(line[static_cast<std::size_t>(i)]) != a) {
                same = false;
                break;
            }
        }
        if (same) return line;
    }
    return std::nullopt;
}

std::uint64_t Board::fingerprint() const {
    // Bytes canónicos: side + k + celdas significativas.
    const char header[2] = {static_cast<char>(side_), static_cast<char>(k_)};
    const std::uint64_t h = fnv1a(header, sizeof(header), FNV_BASE);
    return fnv1a(cells_.data(), static_cast<std::size_t>(cell_count()), h);
}

std::string Board::to_text() const {
    std::string out;
    out.reserve(static_cast<std::size_t>(cell_count()));
    for (int i = 0; i < cell_count(); ++i) {
        // Las celdas vacías se representan con '.', que no es un marcador válido.
        const Player p = cells_[static_cast<std::size_t>(i)];
        out.push_back(p == EMPTY ? '.' : p);
    }
    return out;
}

Board Board::from_text(const std::string& text, int side, int k) {
    Board board(side, k);
    if (text.size() != static_cast<std::size_t>(board.cell_count())) {
        return board;
    }
    for (int i = 0; i < board.cell_count(); ++i) {
        const char c = text[static_cast<std::size_t>(i)];
        // '.' y ' ' equivalen a vacío; se omite para no ocupar la celda.
        if (c == EMPTY || c == '.') continue;
        (void)board.play(i, static_cast<Player>(c));
    }
    return board;
}

}  // namespace domain