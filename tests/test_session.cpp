// ============================================================================
//  Pruebas de PARTIDA: turnos, validación, undo, huella.
// ============================================================================
#include "ai/engine.hpp"
#include "domain/board.hpp"
#include "game/session.hpp"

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
    std::printf("==== Pruebas de PARTIDA ====\n");

    {
        game::Session game;
        CHECK(game.turn() == domain::PLAYER_X);
        CHECK(game.play(4));
        CHECK(game.turn() == domain::PLAYER_O);
        CHECK(game.history().size() == 1);
        CHECK(!game.play(4));
        CHECK(game.history().size() == 1);
        CHECK(!game.play(-1));
        CHECK(!game.play(9));
    }

    {
        game::Session game;
        (void)game.play(0);
        (void)game.play(4);
        CHECK(game.history().size() == 2);
        CHECK(game.undo());
        CHECK(game.history().size() == 1);
        CHECK(game.board().at(4) == domain::EMPTY);
        CHECK(game.turn() == domain::PLAYER_O);
        CHECK(game.undo());
        CHECK(game.history().empty());
        CHECK(game.turn() == domain::PLAYER_X);
        CHECK(!game.undo());
    }

    {
        // Huella determinista: dos partidas con las mismas jugadas son iguales.
        game::Session a;
        (void)a.play(4);
        (void)a.play(0);
        game::Session b;
        (void)b.play(4);
        (void)b.play(0);
        CHECK(a.board().to_text() == b.board().to_text());
        CHECK(a.fingerprint() == b.fingerprint());
    }

    {
        // Partida N×N (4×4, K=4): turnos, undo y reset conservan el tamaño.
        game::Session game(domain::PLAYER_X, 4, 4);
        CHECK(game.board().side() == 4);
        CHECK(game.board().win_length() == 4);
        CHECK(game.play(0));
        CHECK(game.play(5));
        CHECK(game.undo());
        CHECK(game.board().at(5) == domain::EMPTY);
        CHECK(game.board().side() == 4);  // undo no pierde el tamaño
        game.reset();
        CHECK(game.board().side() == 4);
        CHECK(game.board().free_count() == 16);
        CHECK(game.turn() == domain::PLAYER_X);
    }

    std::printf("==== PARTIDA: %d checks, %d fallos ====\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
