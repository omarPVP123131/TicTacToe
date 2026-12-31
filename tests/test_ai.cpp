// ============================================================================
//  Pruebas de IA: niveles, invencibilidad, determinismo.
// ============================================================================
#include "ai/engine.hpp"
#include "domain/board.hpp"

#include <cstdint>
#include <cstdio>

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
    std::printf("==== Pruebas de IA ====\n");

    {
        // Invencible vs Invencible: siempre empate.
        for (std::uint64_t seed = 0; seed < 30; ++seed) {
            ai::Engine ix(ai::Level::Invincible, seed);
            ai::Engine io(ai::Level::Invincible, 5000ULL + seed);
            domain::Board board;
            while (board.state() == domain::State::InProgress) {
                const int x = ix.choose(board, domain::PLAYER_X);
                CHECK(x >= 0);
                CHECK(board.play(x, domain::PLAYER_X));
                if (board.state() != domain::State::InProgress) break;
                const int o = io.choose(board, domain::PLAYER_O);
                CHECK(o >= 0);
                CHECK(board.play(o, domain::PLAYER_O));
            }
            CHECK(board.state() == domain::State::Draw);
        }
    }

    {
        // Invencible (X) nunca pierde contra un rival al rng.
        for (std::uint64_t seed = 0; seed < 50; ++seed) {
            ai::Engine ix(ai::Level::Invincible, seed);
            ai::Engine opponent(ai::Level::Easy, 1000ULL + seed);
            domain::Board board;
            while (board.state() == domain::State::InProgress) {
                const int x = ix.choose(board, domain::PLAYER_X);
                CHECK(x >= 0);
                CHECK(board.play(x, domain::PLAYER_X));
                if (board.state() != domain::State::InProgress) break;
                const int o = opponent.choose(board, domain::PLAYER_O);
                CHECK(o >= 0);
                CHECK(board.play(o, domain::PLAYER_O));
            }
            CHECK(board.state() != domain::State::OWins);
        }
    }

    {
        // Determinista: misma semilla => misma jugada.
        ai::Engine a(ai::Level::Invincible, 42);
        ai::Engine b(ai::Level::Invincible, 42);
        const int fixed[9] = {4, 0, 8, 1, 7, 2, 6, 3, 5};
        for (int step = 0; step < 9; ++step) {
            domain::Board board;
            for (int k = 0; k < step; ++k) {
                CHECK(board.play(fixed[k], (k % 2 == 0) ? domain::PLAYER_X : domain::PLAYER_O));
            }
            CHECK(a.choose(board, domain::PLAYER_X) == b.choose(board, domain::PLAYER_X));
        }
    }

    {
        // Easy devuelve celdas legales.
        ai::Engine ix(ai::Level::Easy, 7);
        domain::Board board;
        for (int k = 0; k < 4; ++k) {
            const int v = ix.choose(board, domain::PLAYER_X);
            CHECK(v >= 0 && v < domain::CELL_COUNT);
            CHECK(board.is_free(v));
            CHECK(board.play(v, domain::PLAYER_X));
        }
    }

    {
        // Parsing de niveles (mayúsculas, minúsculas, letra inicial).
        ai::Level level;
        CHECK(ai::level_from_text("easy", level) && level == ai::Level::Easy);
        CHECK(ai::level_from_text("Normal", level) && level == ai::Level::Normal);
        CHECK(ai::level_from_text("INVINCIBLE", level) && level == ai::Level::Invincible);
        CHECK(ai::level_from_text("F", level) && level == ai::Level::Easy);
        CHECK(ai::level_from_text("N", level) && level == ai::Level::Normal);
        CHECK(ai::level_from_text("I", level) && level == ai::Level::Invincible);
        CHECK(!ai::level_from_text("mal", level));
        CHECK(!ai::level_from_text("", level));
    }

    {
        // Contador de nodos: alpha-beta evalúa nodos y se puede resetear.
        ai::Engine eng(ai::Level::Invincible, 123);
        domain::Board board;
        eng.reset_nodes();
        CHECK(eng.nodes() == 0);
        (void)eng.choose(board, domain::PLAYER_X);
        CHECK(eng.nodes() > 0);
        eng.reset_nodes();
        CHECK(eng.nodes() == 0);
    }

    {
        // IA en tableros N×N: legal, gana si puede y bloquea al rival.
        // 4x4-K4: si la IA tiene 3 en fila, debe completarla.
        ai::Engine ix(ai::Level::Invincible, 1);
        domain::Board board(4, 4);
        (void)board.play(0, domain::PLAYER_X);   // X en 0,1,2
        (void)board.play(1, domain::PLAYER_X);
        (void)board.play(2, domain::PLAYER_X);
        (void)board.play(8, domain::PLAYER_O);
        (void)board.play(9, domain::PLAYER_O);
        (void)board.play(10, domain::PLAYER_O);
        CHECK(ix.choose(board, domain::PLAYER_X) == 3);  // completa la fila
        // Si el rival tiene 3 en fila y la IA no puede ganar, bloquea.
        domain::Board threat_board(4, 4);
        (void)threat_board.play(4, domain::PLAYER_O);   // O en 4,5,6
        (void)threat_board.play(5, domain::PLAYER_O);
        (void)threat_board.play(6, domain::PLAYER_O);
        (void)threat_board.play(0, domain::PLAYER_X);
        ai::Engine io(ai::Level::Invincible, 2);
        CHECK(io.choose(threat_board, domain::PLAYER_X) == 7);  // bloquea
        // Normal también gana/bloquea en N×N.
        ai::Engine in(ai::Level::Normal, 3);
        CHECK(in.choose(board, domain::PLAYER_X) == 3);
        // Nivel fácil: siempre una celda legal.
        ai::Engine ie(ai::Level::Easy, 4);
        domain::Board big(5, 4);
        const int c = ie.choose(big, domain::PLAYER_X);
        CHECK(c >= 0 && c < 25);
        CHECK(big.is_free(c));
        // Invencible en 5x5-K4 nunca devuelve ilegal y es rápido (nodos > 0).
        domain::Board b5(5, 4);
        (void)b5.play(12, domain::PLAYER_X);
        (void)b5.play(6, domain::PLAYER_O);
        ai::Engine i5(ai::Level::Invincible, 5);
        i5.reset_nodes();
        const int m5 = i5.choose(b5, domain::PLAYER_X);
        CHECK(m5 >= 0 && m5 < 25);
        CHECK(b5.is_free(m5));
        CHECK(i5.nodes() > 0);
        // Determinismo también en N×N.
        ai::Engine a(ai::Level::Invincible, 99);
        ai::Engine b(ai::Level::Invincible, 99);
        domain::Board c1(4, 4);
        (void)c1.play(5, domain::PLAYER_X);
        domain::Board c2(4, 4);
        (void)c2.play(5, domain::PLAYER_X);
        CHECK(a.choose(c1, domain::PLAYER_O) == b.choose(c2, domain::PLAYER_O));
    }

    std::printf("==== IA: %d checks, %d fallos ====\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
