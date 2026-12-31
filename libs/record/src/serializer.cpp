#include "record/serializer.hpp"

#include <cstring>
#include <fstream>

namespace record {

namespace {

// Convierte el nivel de IA a un índice de byte (0, 1, 2) para el formato.
constexpr std::uint8_t level_to_index(ai::Level level) {
    return (level == ai::Level::Easy) ? 0 : (level == ai::Level::Normal ? 1 : 2);
}

// Convierte el índice de byte de vuelta a nivel de IA.
constexpr ai::Level index_to_level(std::uint8_t v) {
    return (v == 0) ? ai::Level::Easy : (v == 1 ? ai::Level::Normal : ai::Level::Invincible);
}

// Encoge los bytes little-endian: no depende de la endianness de la máquina.
std::uint16_t rd16(const Bytes& b, std::size_t i) {
    return static_cast<std::uint16_t>(b[i] | (b[i + 1] << 8));
}
std::uint64_t rd64(const Bytes& b, std::size_t i) {
    std::uint64_t v = 0;
    for (int k = 0; k < 8; ++k) {
        v |= static_cast<std::uint64_t>(b[i + k]) << (8 * k);
    }
    return v;
}

void wr16(Bytes& b, std::uint16_t v) {
    b.push_back(static_cast<std::uint8_t>(v & 0xFF));
    b.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFF));
}
void wr64(Bytes& b, std::uint64_t v) {
    for (int k = 0; k < 8; ++k) {
        b.push_back(static_cast<std::uint8_t>((v >> (8 * k)) & 0xFF));
    }
}

// Cabecera fija del formato v2:
//   magia(4) + versión(2) + semilla(8) + nivel(1) + primero(1)
//   + side(1) + k(1) + cuenta(1) = 19 bytes; luego 2 bytes por jugada y 8 de suma.
constexpr std::size_t kHeaderSize = 19;

}  // namespace

Bytes serialize(const Record& record) {
    Bytes b;
    b.reserve(kHeaderSize + 2 * record.moves.size() + 8);

    b.insert(b.end(), RECORD_MAGIC, RECORD_MAGIC + 4);
    wr16(b, RECORD_VERSION);
    wr64(b, record.seed);
    b.push_back(level_to_index(record.level));
    b.push_back(record.first);
    b.push_back(static_cast<std::uint8_t>(record.side));
    b.push_back(static_cast<std::uint8_t>(record.k));
    b.push_back(static_cast<std::uint8_t>(record.moves.size()));

    for (const game::Move& m : record.moves) {
        b.push_back(m.player);
        b.push_back(m.cell);
    }

    // Suma de comprobación sobre todos los bytes previos a la suma (incluye
    // magia, versión, semilla, nivel, jugador, tamaño, cuenta y jugadas). Se
    // calcula antes de añadir los 8 bytes de la suma.
    const std::uint64_t checksum = domain::fnv1a(b.data(), b.size(), 0xcbf29ce484222325ULL);
    wr64(b, checksum);
    return b;
}

std::optional<Record> deserialize(const Bytes& bytes) {
    if (bytes.size() < kHeaderSize + 8) return std::nullopt;
    if (std::memcmp(bytes.data(), RECORD_MAGIC, 4) != 0) return std::nullopt;
    if (rd16(bytes, 4) != RECORD_VERSION) return std::nullopt;

    // La suma cubre todo excepto los últimos 8 bytes, que son la suma misma.
    const std::uint64_t stored = rd64(bytes, bytes.size() - 8);
    const std::uint64_t computed =
        domain::fnv1a(bytes.data(), bytes.size() - 8, 0xcbf29ce484222325ULL);
    if (stored != computed) return std::nullopt;

    const std::uint64_t seed = rd64(bytes, 6);
    const std::uint8_t level = bytes[14];
    const char first = static_cast<char>(bytes[15]);
    const int side = static_cast<int>(bytes[16]);
    const int k = static_cast<int>(bytes[17]);
    const std::uint8_t count = bytes[18];

    if (first != domain::PLAYER_X && first != domain::PLAYER_O) return std::nullopt;
    if (side < 3 || side > domain::kMaxSide) return std::nullopt;
    if (k < 3 || k > side) return std::nullopt;
    const int cells = side * side;
    if (count > static_cast<std::uint8_t>(cells)) return std::nullopt;
    if (bytes.size() != kHeaderSize + 2 * static_cast<std::size_t>(count) + 8)
        return std::nullopt;

    Record record;
    record.seed = seed;
    record.level = index_to_level(level);
    record.first = static_cast<domain::Player>(first);
    record.side = side;
    record.k = k;
    for (std::uint8_t i = 0; i < count; ++i) {
        const std::size_t base = kHeaderSize + 2 * i;
        const domain::Player player = static_cast<domain::Player>(bytes[base]);
        const int cell = bytes[base + 1];
        if (player != domain::PLAYER_X && player != domain::PLAYER_O) return std::nullopt;
        if (cell >= cells) return std::nullopt;
        record.moves.push_back({player, static_cast<std::uint8_t>(cell)});
    }
    return record;
}

bool reproduce(const Record& record, game::Session& game, ai::Engine& engine) {
    game = game::Session(record.first, record.side, record.k);
    engine = ai::Engine(record.level, record.seed);

    for (const game::Move& m : record.moves) {
        if (game.is_over()) return false;
        if (game.turn() != m.player) return false;
        if (!game.play(m.cell)) return false;
    }
    return true;
}

bool read_file(const char* path, Bytes& out) {
    std::ifstream f(path, std::ios::binary | std::ios::ate);
    if (!f) return false;
    const std::streamsize size = f.tellg();
    if (size <= 0) return false;
    f.seekg(0, std::ios::beg);
    out.resize(static_cast<std::size_t>(size));
    return static_cast<bool>(f.read(reinterpret_cast<char*>(out.data()), size));
}

bool write_file(const char* path, const Bytes& data) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    return static_cast<bool>(f);
}

}  // namespace record