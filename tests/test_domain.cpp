// ============================================================================
//  Pruebas de DOMINIO (reglas puras).
//  Mini-framework propio: CHECK cuenta siempre, incluso en Release (-DNDEBUG).
// ============================================================================
#include "domain/board.hpp"

#include <cstdio>
#include <string>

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
    std::printf("==== Pruebas de DOMINIO ====\n");

    {
        domain::Board empty;
        CHECK(empty.free_count() == domain::CELL_COUNT);
        CHECK(empty.state() == domain::State::InProgress);
        CHECK(!empty.winning_line().has_value());
        CHECK(!empty.play(-1, domain::PLAYER_X));
        CHECK(!empty.play(9, domain::PLAYER_X));
        CHECK(!empty.play(0, domain::EMPTY));
        CHECK(empty.play(0, domain::PLAYER_X));
        CHECK(!empty.play(0, domain::PLAYER_O));
        CHECK(empty.to_text() == std::string("X........"));
    }

    {
        const std::string names[8] = {
            "XXX......", "...XXX...", "......XXX", "X..X..X..",
            ".X..X..X.", "..X..X..X", "X...X...X", "..X.X.X..",
        };
        for (const std::string& s : names) {
            domain::Board board = domain::Board::from_text(s);
            CHECK(board.state() == domain::State::XWins);
            CHECK(board.winning_line().has_value());
        }
    }

    {
        // Tablero lleno y sin línea ganadora: empate.
        domain::Board board = domain::Board::from_text("XOXOXXOXO");
        CHECK(board.free_count() == 0);
        CHECK(board.state() == domain::State::Draw);
        CHECK(!board.winning_line().has_value());
    }

    {
        domain::Board a = domain::Board::from_text("X...O....");
        domain::Board b = domain::Board::from_text("X...O....");
        CHECK(a == b);
        CHECK(a.fingerprint() == b.fingerprint());
        CHECK(a.fingerprint() != domain::Board().fingerprint());
    }

    {
        // NxN con K en línea: 4x4-K4. Las líneas se generan, no son constantes.
        domain::Board b4(4, 4);
        CHECK(b4.side() == 4);
        CHECK(b4.win_length() == 4);
        CHECK(b4.cell_count() == 16);
        CHECK(b4.to_text() == std::string(16, '.'));
        CHECK(domain::all_lines(4, 4).size() == 10);  // 4 filas + 4 cols + 2 diag
        CHECK(domain::all_lines(3, 3).size() == 8);   // el clásico sigue teniendo 8
        CHECK(domain::all_lines(5, 4).size() == 28);  // 5*2 filas+cols + 2*4 diag
        // diagonal principal de 4 en línea
        domain::Board diag = domain::Board::from_text("X...X...X...X...", 4, 4);
        CHECK(diag.state() == domain::State::XWins);
        CHECK(diag.winning_line().has_value());
        // tres repartidas no ganan en 4x4
        domain::Board three = domain::Board::from_text("X..X.X..X.......", 4, 4);
        CHECK(three.state() == domain::State::InProgress);
        // columna completa
        domain::Board col = domain::Board::from_text("X...X...X...X...", 4, 4);
        CHECK(col.state() == domain::State::XWins);
        // K menor que N: 5x5 con K=3 sí gana con 3 en línea
        domain::Board b53(5, 3);
        CHECK(b53.win_length() == 3);
        domain::Board three5 = domain::Board::from_text("X.O..X...................", 5, 3);
        CHECK(three5.state() == domain::State::InProgress);
        domain::Board win5 = domain::Board::from_text("XXX.O....................", 5, 3);
        CHECK(win5.state() == domain::State::XWins);
        // 5x5-K5: diagonal de 5
        domain::Board b55(5, 5);
        CHECK(b55.win_length() == 5);
        domain::Board win55 = domain::Board::from_text("X.....X.....X.....X.....X", 5, 5);
        CHECK(win55.state() == domain::State::XWins);
        // rango: k se ajusta a min(k, side)
        domain::Board clamped(4, 9);
        CHECK(clamped.win_length() == 4);
        // huella distinta para tableros distintos
        CHECK(domain::Board(3, 3).fingerprint() != domain::Board(4, 4).fingerprint());
    }

    std::printf("==== DOMINIO: %d checks, %d fallos ====\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
