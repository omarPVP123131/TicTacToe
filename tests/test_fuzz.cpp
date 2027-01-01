// ============================================================================
//  test_fuzz.cpp — pruebas de propiedades de los decodificadores que reciben
//  bytes de fuera: record::deserialize (registros de partida) y net::decode
//  (mensajes UDP de la red local).
//
//  Idea: se les tira basura generada con un generador determinista —bytes
//  aleatorios, prefijos truncados, un bit cambiado, bytes de más— y se
//  comprueba que:
//    · nunca se salen de los límites ni fallan (también bajo ASan en CI);
//    · todo lo que aceptan cumple las invariantes del formato;
//    · lo que aceptan vuelve a serializarse exactamente igual (decodificar
//      y codificar es la misma información, sin normalizar a medias);
//    · un registro válido con un solo bit cambiado se rechaza siempre (la
//      suma de comprobación cubre todo el bloque).
//  Todo es determinista (semillas fijas) y barato: no necesita ventana.
// ============================================================================
#include <cstdint>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

#include "domain/board.hpp"
#include "game/session.hpp"
#include "net/lan.hpp"
#include "record/serializer.hpp"

namespace {

int g_checks = 0;
int g_fails = 0;

#define CHECK(cond)                                \
    do {                                           \
        ++g_checks;                                \
        if (!(cond)) {                             \
            ++g_fails;                             \
            std::printf("  FALLO: %s (linea %d)\n", #cond, __LINE__); \
        }                                          \
    } while (0)

/// Generador determinista: mismas semillas, mismos bytes en cualquier máquina.
std::mt19937 rng(0xF022ULL);

std::uint8_t rnd8() { return static_cast<std::uint8_t>(rng() & 0xFF); }

/// Un bloque de bytes basura de longitud aleatoria.
record::Bytes random_bytes(int max_len) {
    const int len = static_cast<int>(rng() % static_cast<unsigned>(max_len + 1));
    record::Bytes b;
    b.reserve(static_cast<std::size_t>(len));
    for (int i = 0; i < len; ++i) b.push_back(rnd8());
    return b;
}

/// ¿El registro aceptado cumple las invariantes del formato?
bool record_invariants(const record::Record& r, std::size_t encoded_size) {
    if (r.first != domain::PLAYER_X && r.first != domain::PLAYER_O) return false;
    if (r.side < 3 || r.side > domain::kMaxSide) return false;
    if (r.k < 3 || r.k > r.side) return false;
    const int cells = r.side * r.side;
    if (r.moves.size() > static_cast<std::size_t>(cells)) return false;
    if (encoded_size != 19 + 2 * r.moves.size() + 8) return false;
    for (const game::Move& m : r.moves) {
        if (m.player != domain::PLAYER_X && m.player != domain::PLAYER_O) return false;
        if (m.cell >= cells) return false;
    }
    return true;
}

bool same_record(const record::Record& a, const record::Record& b) {
    if (a.seed != b.seed || a.level != b.level || a.first != b.first || a.side != b.side ||
        a.k != b.k || a.moves.size() != b.moves.size()) {
        return false;
    }
    for (std::size_t i = 0; i < a.moves.size(); ++i) {
        if (a.moves[i] != b.moves[i]) return false;
    }
    return true;
}

/// Un registro válido (jugadas al azar, no necesariamente legales).
record::Record random_record() {
    record::Record r;
    r.seed = (static_cast<std::uint64_t>(rng()) << 32) ^ static_cast<std::uint64_t>(rng());
    r.level = static_cast<ai::Level>(rng() % 3);
    r.first = (rng() & 1) ? domain::PLAYER_X : domain::PLAYER_O;
    r.side = 3 + static_cast<int>(rng() % 4);  // 3..6
    r.k = 3 + static_cast<int>(rng() % static_cast<unsigned>(r.side - 2));
    const int cells = r.side * r.side;
    const int count = static_cast<int>(rng() % static_cast<unsigned>(cells + 1));
    for (int i = 0; i < count; ++i) {
        r.moves.push_back(game::Move{(rng() & 1) ? domain::PLAYER_X : domain::PLAYER_O,
                                     static_cast<std::uint8_t>(rng() % static_cast<unsigned>(cells))});
    }
    return r;
}

/// Un registro con una partida de verdad: jugadas legales hasta el final.
record::Record random_played_record() {
    const int side = 3 + static_cast<int>(rng() % 3);  // 3..5
    const int k = 3 + static_cast<int>(rng() % static_cast<unsigned>(side - 2));
    game::Session s(domain::PLAYER_X, side, k);
    record::Record r;
    r.seed = (static_cast<std::uint64_t>(rng()) << 32) ^ static_cast<std::uint64_t>(rng());
    r.level = static_cast<ai::Level>(rng() % 3);
    r.first = domain::PLAYER_X;
    r.side = side;
    r.k = k;
    int guard = 0;
    while (!s.is_over() && guard++ < side * side + 5) {
        // Elige una celda libre al azar (a veces se para antes para acortar).
        std::vector<int> free_cells;
        for (int c = 0; c < side * side; ++c) {
            if (s.board().is_free(c)) free_cells.push_back(c);
        }
        if (free_cells.empty()) break;
        const int cell = free_cells[rng() % free_cells.size()];
        const domain::Player player = s.turn();
        if (!s.play(cell)) break;
        r.moves.push_back(game::Move{player, static_cast<std::uint8_t>(cell)});
        if ((rng() % 5) == 0) break;  // a veces, partida a medias
    }
    return r;
}

// ---------------------------------------------------------------------------
//  1) record: bytes aleatorios de cualquier longitud
// ---------------------------------------------------------------------------
void fuzz_record_random() {
    int accepted = 0;
    for (int i = 0; i < 4000; ++i) {
        const record::Bytes junk = random_bytes(200);
        const std::optional<record::Record> rec = record::deserialize(junk);
        if (!rec) continue;
        ++accepted;
        CHECK(record_invariants(*rec, junk.size()));
        // Lo aceptado se puede volver a serializar y sale un registro igual.
        const record::Bytes again = record::serialize(*rec);
        const std::optional<record::Record> rec2 = record::deserialize(again);
        CHECK(rec2.has_value());
        if (rec2) CHECK(same_record(*rec, *rec2));
    }
    // 200 bytes de basura no deberían colarse casi nunca; si se cuela algo,
    // las invariantes de arriba lo tienen que validar igual.
    std::printf("  record: %d bloques aleatorios aceptados de 4000\n", accepted);
}

// ---------------------------------------------------------------------------
//  2) record: ida y vuelta de registros válidos
// ---------------------------------------------------------------------------
void fuzz_record_roundtrip() {
    for (int i = 0; i < 300; ++i) {
        const record::Record r = (i % 2 == 0) ? random_record() : random_played_record();
        const record::Bytes bytes = record::serialize(r);
        const std::optional<record::Record> back = record::deserialize(bytes);
        CHECK(back.has_value());
        if (!back) continue;
        CHECK(same_record(r, *back));
        // Serializar lo deserializado da exactamente los mismos bytes.
        CHECK(record::serialize(*back) == bytes);
    }
    // Las partidas jugadas de verdad se reproducen: mismas jugadas, mismo final.
    for (int i = 0; i < 120; ++i) {
        const record::Record r = random_played_record();
        const record::Bytes bytes = record::serialize(r);
        const std::optional<record::Record> back = record::deserialize(bytes);
        CHECK(back.has_value());
        if (!back) continue;
        game::Session session;
        ai::Engine engine(ai::Level::Easy, 1);
        const bool ok = record::reproduce(*back, session, engine);
        CHECK(ok);
        if (!ok) continue;
        CHECK(session.history().size() == r.moves.size());
        for (std::size_t j = 0; j < r.moves.size(); ++j) {
            CHECK(session.history()[j] == r.moves[j]);
        }
    }
}

// ---------------------------------------------------------------------------
//  2b) record: bloques con la suma recalculada a propósito
//      (campos al azar con la suma bien puesta: se prueba la validación)
// ---------------------------------------------------------------------------
void fuzz_record_crafted() {
    int accepted = 0;
    for (int i = 0; i < 3000; ++i) {
        const int side = static_cast<int>(rng() % 20);   // 0..19: a propósito, a veces inválido
        const int k = static_cast<int>(rng() % 20);
        const int count = static_cast<int>(rng() % 12);
        const char first = (rng() % 4 == 0) ? static_cast<char>('A' + (rng() % 26))
                                            : ((rng() & 1) ? 'X' : 'O');
        record::Bytes b;
        b.insert(b.end(), record::RECORD_MAGIC, record::RECORD_MAGIC + 4);
        b.push_back(record::RECORD_VERSION & 0xFF);
        b.push_back((record::RECORD_VERSION >> 8) & 0xFF);
        for (int j = 0; j < 8; ++j) b.push_back(rnd8());  // semilla
        b.push_back(rnd8());                              // nivel (cualquier byte)
        b.push_back(static_cast<std::uint8_t>(first));
        b.push_back(static_cast<std::uint8_t>(side));
        b.push_back(static_cast<std::uint8_t>(k));
        b.push_back(static_cast<std::uint8_t>(count));
        const int cells = side > 0 && side < 20 ? side * side : 0;
        bool bad_moves = false;  // ¿alguna jugada se sale del tablero o del jugador?
        for (int j = 0; j < count; ++j) {
            const char player = (rng() % 4 == 0) ? 'Z' : ((rng() & 1) ? 'X' : 'O');
            const int cell = cells > 0 ? static_cast<int>(rng() % static_cast<unsigned>(cells + 3))
                                       : static_cast<int>(rng() % 30);
            if ((player != 'X' && player != 'O') || cell >= cells) bad_moves = true;
            b.push_back(static_cast<std::uint8_t>(player));
            b.push_back(static_cast<std::uint8_t>(cell));
        }
        // La suma se calcula sobre todo lo anterior (como en serialize).
        const std::uint64_t sum = domain::fnv1a(b.data(), b.size(), 0xcbf29ce484222325ULL);
        for (int j = 0; j < 8; ++j) b.push_back(static_cast<std::uint8_t>((sum >> (8 * j)) & 0xFF));

        const std::optional<record::Record> rec = record::deserialize(b);
        if (!rec) {
            // Si se rechaza, alguno de los campos tenía que estar mal.
            const bool bad = first != 'X' && first != 'O';
            const bool bad2 = side < 3 || side > domain::kMaxSide || k < 3 || k > side ||
                              count > side * side || bad_moves;
            CHECK(bad || bad2);
            continue;
        }
        ++accepted;
        CHECK(record_invariants(*rec, b.size()));
        // Lo aceptado se puede re-serializar y vuelve a dar el mismo registro.
        const std::optional<record::Record> again =
            record::deserialize(record::serialize(*rec));
        CHECK(again.has_value());
        if (again) CHECK(same_record(*rec, *again));
    }
    std::printf("  record: %d bloques «con la suma bien» aceptados de 3000\n", accepted);
}

// ---------------------------------------------------------------------------
//  3) record: prefijos truncados y bytes de más
// ---------------------------------------------------------------------------
void fuzz_record_truncate() {
    for (int i = 0; i < 40; ++i) {
        const record::Record r = random_played_record();
        const record::Bytes bytes = record::serialize(r);
        CHECK(record::deserialize(bytes).has_value());
        // Todos los prefijos propios se rechazan (falta la suma o el tamaño).
        for (std::size_t cut = 0; cut < bytes.size(); ++cut) {
            const record::Bytes prefix(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(cut));
            CHECK(!record::deserialize(prefix).has_value());
        }
        // Añadir bytes al final también se rechaza (el tamaño no cuadra).
        for (int extra = 1; extra <= 4; ++extra) {
            record::Bytes longer = bytes;
            for (int j = 0; j < extra; ++j) longer.push_back(rnd8());
            CHECK(!record::deserialize(longer).has_value());
        }
    }
}

// ---------------------------------------------------------------------------
//  4) record: un solo bit cambiado se rechaza siempre (suma de comprobación)
// ---------------------------------------------------------------------------
void fuzz_record_bitflip() {
    for (int i = 0; i < 12; ++i) {
        const record::Record r = random_played_record();
        const record::Bytes bytes = record::serialize(r);
        for (std::size_t bit = 0; bit < bytes.size() * 8; ++bit) {
            record::Bytes flipped = bytes;
            flipped[bit / 8] ^= static_cast<std::uint8_t>(1u << (bit % 8));
            CHECK(!record::deserialize(flipped).has_value());
        }
    }
}

// ---------------------------------------------------------------------------
//  5) net: cualquier bloque de bytes
// ---------------------------------------------------------------------------
void fuzz_net_random() {
    int accepted = 0;
    for (int i = 0; i < 4000; ++i) {
        // La mitad son bloques de 16 bytes (para ejercitar el caso aceptado)
        // y la otra mitad, basura de longitud arbitraria.
        net::Bytes junk;
        if (i % 2 == 0) {
            junk.resize(net::kMessageSize);
            for (std::size_t j = 0; j < junk.size(); ++j) junk[j] = rnd8();
        } else {
            const record::Bytes any = random_bytes(48);
            junk.assign(any.begin(), any.end());
        }
        net::Message msg;
        const bool ok = net::decode(junk, msg);
        if (!ok) {
            // Solo se aceptan bloques de 16 bytes con un tipo conocido.
            CHECK(junk.size() != net::kMessageSize || junk[0] < 1 || junk[0] > 5);
            continue;
        }
        ++accepted;
        CHECK(junk.size() == net::kMessageSize);
        CHECK(static_cast<std::uint8_t>(msg.type) >= 1 &&
              static_cast<std::uint8_t>(msg.type) <= 5);
        // Decodificar y volver a codificar da los mismos bytes: no se
        // normaliza nada por el camino.
        CHECK(net::encode(msg) == junk);
    }
    std::printf("  net: %d bloques aleatorios aceptados de 4000\n", accepted);
}

// ---------------------------------------------------------------------------
//  6) net: los 256 tipos posibles y mutaciones de mensajes válidos
// ---------------------------------------------------------------------------
void fuzz_net_types_and_mutations() {
    // Con el resto a cero, solo los tipos 1..5 son válidos.
    for (int type = 0; type < 256; ++type) {
        net::Bytes b(net::kMessageSize, 0);
        b[0] = static_cast<std::uint8_t>(type);
        net::Message msg;
        const bool ok = net::decode(b, msg);
        CHECK(ok == (type >= 1 && type <= 5));
    }
    // Mutaciones de un mensaje válido: si se acepta, vuelve a dar sus bytes.
    for (int i = 0; i < 150; ++i) {
        net::Message m;
        m.type = static_cast<net::MessageType>(1 + (rng() % 5));
        m.id = rng();
        m.peer_id = rng();
        m.session = rng();
        m.seq = static_cast<std::uint16_t>(rng() & 0xFFFF);
        m.cell = rnd8();
        const net::Bytes bytes = net::encode(m);
        CHECK(bytes.size() == net::kMessageSize);
        net::Message back;
        CHECK(net::decode(bytes, back));
        CHECK(net::encode(back) == bytes);
        // Un bit cambiado en un mensaje válido: se acepta (con otro valor)
        // o se rechaza, pero nunca se cuela un mensaje que no sepa
        // re-serializarse igual.
        for (std::size_t bit = 0; bit < bytes.size() * 8; bit += 7) {
            net::Bytes flipped = bytes;
            flipped[bit / 8] ^= static_cast<std::uint8_t>(1u << (bit % 8));
            net::Message out;
            if (net::decode(flipped, out)) CHECK(net::encode(out) == flipped);
        }
    }
}

}  // namespace

int main() {
    std::printf("==== FUZZ: decodificadores record y net ====\n");
    fuzz_record_random();
    fuzz_record_roundtrip();
    fuzz_record_crafted();
    fuzz_record_truncate();
    fuzz_record_bitflip();
    fuzz_net_random();
    fuzz_net_types_and_mutations();
    std::printf("==== FUZZ: %d checks, %d fallos ====\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}