// ============================================================================
//  Pruebas de STATS/HISTORIAL: guarda/carga, estadísticas por nivel.
// ============================================================================
#include "stats/history.hpp"

#include <cstdio>
#include <fstream>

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
    std::printf("==== Pruebas de STATS/HISTORIAL ====\n");

    {
        // Añadir resultados y calcular estadísticas por nivel.
        stats::History h;
        stats::GameResult win;
        win.date = "2026-12-30";
        win.result = stats::Result::XWins;
        win.level = ai::Level::Invincible;
        win.winner = domain::PLAYER_X;
        h.add(win);

        stats::GameResult loss;
        loss.date = "2026-12-30";
        loss.result = stats::Result::OWins;
        loss.level = ai::Level::Invincible;
        loss.winner = domain::PLAYER_O;
        h.add(loss);

        stats::GameResult draw;
        draw.date = "2026-12-30";
        draw.result = stats::Result::Draw;
        draw.level = ai::Level::Normal;
        draw.winner = domain::EMPTY;
        h.add(draw);

        const stats::LevelStats inv = h.stats_for(ai::Level::Invincible);
        CHECK(inv.wins == 1);
        CHECK(inv.losses == 1);
        CHECK(inv.draws == 0);
        CHECK(inv.total() == 2);

        const stats::LevelStats nor = h.stats_for(ai::Level::Normal);
        CHECK(nor.wins == 0);
        CHECK(nor.losses == 0);
        CHECK(nor.draws == 1);

        const stats::LevelStats eas = h.stats_for(ai::Level::Easy);
        CHECK(eas.total() == 0);
    }

    {
        // Guardar y cargar en un archivo: round-trip con igual contenido.
        // Ruta relativa al directorio de trabajo (el build de ctest): en
        // Windows "/tmp/..." no existe y el archivo no se podía ni crear.
        const std::string path = "historial_prueba.txt";
        stats::History h;
        stats::GameResult win;
        win.date = "2026-12-30";
        win.result = stats::Result::XWins;
        win.level = ai::Level::Invincible;
        win.winner = domain::PLAYER_X;
        h.add(win);

        CHECK(h.save(path));
        stats::History loaded;
        CHECK(loaded.load(path));
        CHECK(loaded.entries().size() == 1);
        // Indexar un vector vacío es UB (y en MSVC Release acaba en SEGFAULT):
        // solo se comprueba el contenido si la carga devolvió la entrada.
        if (loaded.entries().size() == 1) {
            CHECK(loaded.entries()[0].date == win.date);
            CHECK(loaded.entries()[0].result == win.result);
            CHECK(loaded.entries()[0].level == win.level);
            CHECK(loaded.entries()[0].winner == win.winner);

            const stats::LevelStats inv = loaded.stats_for(ai::Level::Invincible);
            CHECK(inv.wins == 1);
        }

        std::remove(path.c_str());
    }

    {
        // Textos de resultado.
        stats::Result r;
        CHECK(stats::result_from_text("X", r) && r == stats::Result::XWins);
        CHECK(stats::result_from_text("O", r) && r == stats::Result::OWins);
        CHECK(stats::result_from_text("D", r) && r == stats::Result::Draw);
        CHECK(!stats::result_from_text("Z", r));
        CHECK(std::string(stats::result_text(stats::Result::Draw)) == "D");
    }

    {
        // Cargar un archivo inválido devuelve false.
        const std::string bad = "historial_malo.txt";
        {
            std::ofstream out(bad);
            out << "no-es-una-linea-valida\n";
        }
        stats::History h;
        CHECK(!h.load(bad));
        std::remove(bad.c_str());
    }

    std::printf("==== STATS: %d checks, %d fallos ====\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
