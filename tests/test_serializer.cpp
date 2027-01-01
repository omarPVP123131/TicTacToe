// ============================================================================
//  Pruebas de REGISTRO: serialización byte a byte, suma, reproducción.
// ============================================================================
#include "ai/engine.hpp"
#include "domain/board.hpp"
#include "game/session.hpp"
#include "record/serializer.hpp"
#include "record/svg.hpp"

#include <cstdint>
#include <cstdio>
#include <optional>

namespace {
int failures = 0;
int checks = 0;
#define CHECK(cond)                                                   \
    do {                                                              \
        ++checks;                                                     \
        if (!(cond)) {                                                \
            ++failures;                                               \
            std::printf("  FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                             \
    } while (0)
}  // namespace

int main() {
    std::printf("==== Pruebas de REGISTRO ====\n");

    {
        record::Record record;
        record.seed = 0x5eedULL;
        record.level = ai::Level::Invincible;
        record.first = domain::PLAYER_X;
        record.moves = {
            {domain::PLAYER_X, 4}, {domain::PLAYER_O, 0}, {domain::PLAYER_X, 8},
            {domain::PLAYER_O, 2}, {domain::PLAYER_X, 6},
        };

        const record::Bytes bytes = record::serialize(record);
        CHECK(bytes.size() == static_cast<std::size_t>(19 + 2 * record.moves.size() + 8));
        CHECK(bytes[0] == 'T' && bytes[1] == 'T' && bytes[2] == 'T' && bytes[3] == '1');

        const std::optional<record::Record> loaded = record::deserialize(bytes);
        CHECK(loaded.has_value());
        if (loaded) {
            CHECK(loaded->seed == record.seed);
            CHECK(loaded->level == record.level);
            CHECK(loaded->first == record.first);
            CHECK(loaded->side == record.side);
            CHECK(loaded->k == record.k);
            CHECK(loaded->moves == record.moves);
        }

        game::Session game;
        ai::Engine engine(ai::Level::Invincible, 0);
        CHECK(record::reproduce(record, game, engine));
        CHECK(game.history().size() == record.moves.size());
    }

    {
        // La suma detecta corrupción.
        record::Record record;
        record.moves = {{domain::PLAYER_X, 4}};

        record::Bytes bytes = record::serialize(record);
        CHECK(record::deserialize(bytes).has_value());

        bytes.back() ^= 0xFF;  // daña la suma
        CHECK(!record::deserialize(bytes).has_value());

        record::Bytes bytes2 = record::serialize(record);
        bytes2[4] = 'X';  // daña la magia
        CHECK(!record::deserialize(bytes2).has_value());
    }

    {
        // Reproducción completa: partida jugada con IA => idéntica byte a byte.
        game::Session original;
        ai::Engine engineO(ai::Level::Invincible, 0x5eedULL);
        while (!original.is_over()) {
            original.play_machine(engineO);
        }

        record::Record record;
        record.seed = 0x5eedULL;
        record.level = ai::Level::Invincible;
        record.first = domain::PLAYER_X;
        for (const game::Move& m : original.history()) {
            record.moves.push_back(m);
        }

        game::Session repro;
        ai::Engine engineR(ai::Level::Invincible, 0);
        CHECK(record::reproduce(record, repro, engineR));
        CHECK(repro.board().to_text() == original.board().to_text());
        CHECK(repro.history().size() == original.history().size());
        CHECK(repro.fingerprint() == original.fingerprint());
    }

    {
        // Misma semilla => partidas idénticas, byte a byte.
        for (std::uint64_t seed : {0ULL, 1ULL, 123456789ULL, 0xDEADBEEFULL}) {
            game::Session a;
            ai::Engine engineA(ai::Level::Easy, seed);
            while (!a.is_over()) a.play_machine(engineA);

            game::Session b;
            ai::Engine engineB(ai::Level::Easy, seed);
            while (!b.is_over()) b.play_machine(engineB);

            CHECK(a.board().to_text() == b.board().to_text());
            CHECK(a.fingerprint() == b.fingerprint());
            CHECK(a.history().size() == b.history().size());
        }
    }

    {
        // Registro de un tablero N×N (4×4, K=4): tamaño, ida y vuelta y replay.
        record::Record record;
        record.seed = 0xabc;
        record.level = ai::Level::Invincible;
        record.side = 4;
        record.k = 4;
        record.moves = {
            {domain::PLAYER_X, 0}, {domain::PLAYER_O, 5}, {domain::PLAYER_X, 1},
            {domain::PLAYER_O, 6}, {domain::PLAYER_X, 2}, {domain::PLAYER_O, 10},
            {domain::PLAYER_X, 3},
        };
        const record::Bytes bytes = record::serialize(record);
        CHECK(bytes.size() == static_cast<std::size_t>(19 + 2 * record.moves.size() + 8));
        const std::optional<record::Record> loaded = record::deserialize(bytes);
        CHECK(loaded.has_value());
        if (loaded) {
            CHECK(loaded->side == 4);
            CHECK(loaded->k == 4);
            CHECK(loaded->moves == record.moves);
        }
        game::Session game;
        ai::Engine engine(ai::Level::Invincible, 0);
        CHECK(record::reproduce(record, game, engine));
        CHECK(game.board().side() == 4);
        CHECK(game.board().win_length() == 4);
        CHECK(game.state() == domain::State::XWins);
    }

    // --- Exportar el tablero a SVG (vectorial) -------------------------------
    {
        domain::Board b;
        CHECK(b.play(0, domain::PLAYER_X));
        CHECK(b.play(4, domain::PLAYER_O));
        CHECK(b.play(1, domain::PLAYER_X));
        const std::string svg = record::board_to_svg(b, "Tres en Raya & Cia <3>", "Gana la X");
        CHECK(svg.rfind("<?xml", 0) == 0);
        CHECK(svg.find("<svg ") != std::string::npos);
        CHECK(svg.find("</svg>") != std::string::npos);
        CHECK(svg.find("viewBox=\"0 0 480 560\"") != std::string::npos);
        CHECK(svg.find("Tres en Raya &amp; Cia &lt;3&gt;") != std::string::npos);
        CHECK(svg.find("Gana la X") != std::string::npos);
        // 9 casillas, 2 cruces y 1 círculo.
        int cells = 0, xs = 0, os = 0;
        std::size_t pos = 0;
        while ((pos = svg.find("<rect ", pos)) != std::string::npos) {
            ++cells;
            pos += 6;
        }
        pos = 0;
        while ((pos = svg.find("stroke=\"#a3e635\"", pos)) != std::string::npos) {
            ++xs;
            pos += 10;
        }
        pos = 0;
        while ((pos = svg.find("stroke=\"#4cc9f0\"", pos)) != std::string::npos) {
            ++os;
            pos += 10;
        }
        CHECK(cells == 11);
        CHECK(xs == 2);
        CHECK(os == 1);
        // Determinista: el mismo tablero da exactamente el mismo texto.
        CHECK(record::board_to_svg(b, "T", "C") == record::board_to_svg(b, "T", "C"));
        // Y un tablero distinto, un SVG distinto.
        domain::Board c;
        CHECK(c.play(0, domain::PLAYER_X));
        CHECK(record::board_to_svg(b, "T", "C") != record::board_to_svg(c, "T", "C"));
        // 5x5: 25 casillas y el mismo formato.
        domain::Board big(5, 4);
        CHECK(big.play(12, domain::PLAYER_O));
        const std::string svg5 = record::board_to_svg(big, "", "");
        int cells5 = 0;
        pos = 0;
        while ((pos = svg5.find("<rect ", pos)) != std::string::npos) {
            ++cells5;
            pos += 6;
        }
        CHECK(cells5 == 27);
        CHECK(svg5.find("<text ") == std::string::npos);
    }

    std::printf("==== REGISTRO: %d checks, %d fallos ====\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
