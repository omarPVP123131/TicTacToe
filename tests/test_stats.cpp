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

    {
        // Un empate con ganador vacío se guarda como '-' y se puede volver a
        // leer (antes la línea acababa en un espacio y la carga fallaba).
        const std::string path = "historial_empate.txt";
        stats::History h;
        stats::GameResult draw;
        draw.date = "2026-12-30";
        draw.result = stats::Result::Draw;
        draw.level = ai::Level::Normal;
        draw.winner = domain::EMPTY;
        h.add(draw);
        CHECK(h.save(path));
        stats::History loaded;
        CHECK(loaded.load(path));
        CHECK(loaded.entries().size() == 1);
        if (loaded.entries().size() == 1) {
            CHECK(loaded.entries()[0].result == stats::Result::Draw);
            CHECK(loaded.entries()[0].winner == domain::EMPTY);
        }
        std::remove(path.c_str());
    }

    {
        // Formato extendido: jugadas, tablero y reto diario (ida y vuelta).
        const std::string path = "historial_moves.txt";
        stats::History h;
        stats::GameResult g;
        g.date = "2026-12-30";
        g.result = stats::Result::XWins;
        g.level = ai::Level::Normal;
        g.winner = domain::PLAYER_X;
        g.side = 3;
        g.k = 3;
        g.daily = true;
        g.moves = {{'X', 0}, {'O', 4}, {'X', 8}, {'O', 2}, {'X', 6}};
        h.add(g);
        CHECK(h.save(path));
        stats::History loaded;
        CHECK(loaded.load(path));
        CHECK(loaded.entries().size() == 1);
        if (loaded.entries().size() == 1) {
            const stats::GameResult& e = loaded.entries()[0];
            CHECK(e.daily);
            CHECK(e.side == 3 && e.k == 3);
            CHECK(e.moves.size() == 5);
            if (e.moves.size() == 5) {
                CHECK(e.moves[0].player == 'X' && e.moves[0].cell == 0);
                CHECK(e.moves[2].player == 'X' && e.moves[2].cell == 8);
                CHECK(e.moves[4].player == 'X' && e.moves[4].cell == 6);
            }
        }
        std::remove(path.c_str());
    }

    {
        // Compatibilidad: una línea con el formato antiguo (sin jugadas) carga.
        const std::string path = "historial_viejo.txt";
        {
            std::ofstream out(path);
            out << "2026-12-30 X I X\n";
            out << "2026-12-29 D N \n";  // empate antiguo: ganador en blanco
        }
        stats::History h;
        CHECK(h.load(path));
        CHECK(h.entries().size() == 2);
        if (h.entries().size() == 2) {
            CHECK(h.entries()[0].moves.empty() && !h.entries()[0].daily);
            CHECK(h.entries()[1].result == stats::Result::Draw);
            CHECK(h.entries()[1].winner == domain::EMPTY);
        }
        std::remove(path.c_str());
    }

    {
        // Racha diaria: días consecutivos con victoria; hoy sin jugar no la
        // rompe, un día perdido sí.
        stats::History h;
        auto add = [&h](const std::string& date, stats::Result r, bool daily) {
            stats::GameResult g;
            g.date = date;
            g.result = r;
            g.level = ai::Level::Normal;
            g.winner = r == stats::Result::XWins ? domain::PLAYER_X : domain::PLAYER_O;
            g.daily = daily;
            h.add(g);
        };
        add("2026-12-28", stats::Result::XWins, true);
        add("2026-12-29", stats::Result::XWins, true);
        add("2026-12-30", stats::Result::XWins, true);
        CHECK(h.daily_streak("2026-12-30") == 3);
        CHECK(h.daily_played("2026-12-30"));
        CHECK(!h.daily_played("2026-12-31"));
        // Hoy (31) aún sin jugar: la racha sigue en 3.
        CHECK(h.daily_streak("2026-12-31") == 3);
        // Si el día 31 se pierde, la racha queda en 0; el 30 no se repone.
        add("2026-12-31", stats::Result::OWins, true);
        CHECK(h.daily_streak("2026-12-31") == 0);
        CHECK(h.daily_streak("2027-01-01") == 0);
        // Un parón (día 27 sin reto) corta la racha de 28-29.
        stats::History h2;
        stats::GameResult a;
        a.date = "2026-12-28";
        a.result = stats::Result::XWins;
        a.level = ai::Level::Normal;
        a.winner = domain::PLAYER_X;
        a.daily = true;
        h2.add(a);
        a.date = "2026-12-30";
        h2.add(a);
        CHECK(h2.daily_streak("2026-12-30") == 1);
        CHECK(h2.daily_streak("2026-12-31") == 1);
        // Las partidas normales (no diarias) no cuentan para la racha.
        add("2026-12-27", stats::Result::XWins, false);
        CHECK(h.daily_streak("2026-12-27") == 0);
    }

    // --- Mini-gráfico: actividad de los últimos 7 días ------------------------
    {
        stats::History h;
        auto add = [&h](const char* date, stats::Result r) {
            stats::GameResult g;
            g.date = date;
            g.result = r;
            g.level = ai::Level::Normal;
            h.add(g);
        };
        add("2026-12-24", stats::Result::XWins);
        add("2026-12-24", stats::Result::OWins);
        add("2026-12-26", stats::Result::XWins);
        add("2026-12-26", stats::Result::XWins);
        add("2026-12-26", stats::Result::Draw);
        add("2026-12-30", stats::Result::XWins);
        const std::vector<stats::DayStat> week = h.last_days("2026-12-30", 7);
        CHECK(week.size() == 7);
        CHECK(week[0].date == "2026-12-24" && week[6].date == "2026-12-30");
        CHECK(week[0].games == 2 && week[0].wins == 1);
        CHECK(week[1].games == 0 && week[1].wins == 0);
        CHECK(week[2].games == 3 && week[2].wins == 2);
        CHECK(week[3].games == 0 && week[4].games == 0 && week[5].games == 0);
        CHECK(week[6].games == 1 && week[6].wins == 1);
        // La ventana cruza el cambio de mes y de año sin perder días.
        const std::vector<stats::DayStat> xmas = h.last_days("2027-01-02", 7);
        CHECK(xmas.size() == 7 && xmas[0].date == "2026-12-27" && xmas[6].date == "2027-01-02");
        CHECK(xmas[0].games == 0 && xmas[3].games == 1 && xmas[3].date == "2026-12-30");
        CHECK(h.last_days("2026-12-30", 0).empty());
        CHECK(h.last_days("2026-12-30", -3).empty());
        // Las partidas de puzle y de reto cuentan como partidas normales.
        stats::GameResult pz;
        pz.date = "2026-12-29";
        pz.result = stats::Result::XWins;
        pz.puzzle = true;
        h.add(pz);
        const std::vector<stats::DayStat> week2 = h.last_days("2026-12-30", 7);
        CHECK(week2[5].games == 1 && week2[5].wins == 1);

        // La racha de retos diarios cruza el cambio de año (enero y febrero
        // ya se calculan bien: antes el día anterior fallaba en esos meses).
        stats::History hs;
        for (const char* day : {"2026-12-30", "2026-12-31", "2027-01-01"}) {
            stats::GameResult g;
            g.date = day;
            g.result = stats::Result::XWins;
            g.daily = true;
            hs.add(g);
        }
        CHECK(hs.daily_streak("2027-01-01") == 3);
        CHECK(hs.daily_streak("2027-01-02") == 3);
    }

    // --- Exportar a CSV y borrar el historial --------------------------------
    {
        stats::History hc;
        stats::GameResult a;
        a.date = "2026-12-30";
        a.result = stats::Result::XWins;
        a.level = ai::Level::Invincible;
        a.winner = domain::PLAYER_X;
        a.side = 3;
        a.k = 3;
        a.daily = true;
        a.moves = {{'X', 0}, {'O', 4}, {'X', 1}, {'O', 5}, {'X', 2}};
        hc.add(a);
        stats::GameResult b;
        b.date = "2026-12-29";
        b.result = stats::Result::Draw;
        b.level = ai::Level::Easy;
        b.winner = domain::EMPTY;
        b.puzzle = true;
        hc.add(b);
        const std::string csv = hc.to_csv();
        CHECK(csv.rfind("fecha,resultado,nivel,ganador,modo,jugadas", 0) == 0);
        CHECK(csv.find("2026-12-30,X,I,X,diario,X0 O4 X1 O5 X2") != std::string::npos);;
        CHECK(csv.find("2026-12-29,D,F,-,puzle,") != std::string::npos);;
        // Contar filas: cabecera + 2 partidas.
        int lines = 0;
        for (char c : csv) {
            if (c == '\n') ++lines;
        }
        CHECK(lines == 3);

        // Borrar: se vacía en memoria y el archivo queda sin entradas.
        const std::string tmp = "stats_borrar.txt";
        std::remove(tmp.c_str());
        CHECK(hc.save(tmp));
        hc.clear();
        CHECK(hc.entries().empty());
        CHECK(hc.to_csv() == "fecha,resultado,nivel,ganador,modo,jugadas\n");;
        CHECK(hc.save(tmp));
        stats::History hd;
        CHECK(hd.load(tmp));
        CHECK(hd.entries().empty());
        CHECK(hd.stats_for(ai::Level::Invincible).total() == 0);
        std::remove(tmp.c_str());
    }

    std::printf("==== STATS: %d checks, %d fallos ====\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
