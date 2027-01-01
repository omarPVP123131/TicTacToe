// ============================================================================
//  Frontend: consola.
//  Este ejecutable SABE leer teclado y mostrar texto. No sabe las reglas: todo
//  lo del juego vive en las librerías domain / rng / ai / game / record.
//  Cambiar de interfaz gráfica no toca ni una línea de lógica.
//
//  Los textos salen de la librería i18n (español / inglés) y se cambian en
//  caliente desde la opción 5 del menú.
//
//  Uso: tresenraya_consola [N] [K]   (tablero NxN con K en línea; por defecto 3 3)
// ============================================================================
#include "ai/engine.hpp"
#include "domain/board.hpp"
#include "game/session.hpp"
#include "i18n/i18n.hpp"
#include "record/serializer.hpp"

#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>

namespace {

using domain::Board;
using domain::Player;
using game::Session;
using ai::Engine;
using ai::Level;
using record::Record;

// Celdas (1..N*N) como en el teléfono:
//   1 | 2 | 3         1 | 2 | 3 | 4 | 5
//  ---+---+---       ---+---+---+---+---
//   4 | 5 | 6         6 | 7 | 8 | 9 | 10
//  ---+---+---       ---+---+---+---+---
//   7 | 8 | 9        11 | 12 | 13 | 14 | 15
std::string instructions(int side) {
    std::string out = std::string(i18n::t("console.instructions")) + std::to_string(side * side) +
                      i18n::t("console.instructions_tail");
    for (int r = 0; r < side; ++r) {
        out += "  ";
        for (int c = 0; c < side; ++c) {
            out += std::to_string(r * side + c + 1);
            if (c + 1 < side) {
                // alinear a la derecha con dos caracteres de margen
                const int w = static_cast<int>(std::to_string(side * side).size());
                out.append(w + 1 - std::to_string(r * side + c + 1).size(), ' ');
                out += "|";
            }
        }
        out += "\n";
    }
    return out;
}

void print_board(const Board& board) {
    const int side = board.side();
    const int w = static_cast<int>(std::to_string(side * side).size());
    for (int row = 0; row < side; ++row) {
        for (int col = 0; col < side; ++col) {
            const int idx = row * side + col;
            const Player p = board.at(idx);
            std::cout << ' ';
            if (p == domain::EMPTY) std::cout << std::string(w, '.');
            else std::cout << std::string(w, p);
            if (col < side - 1) std::cout << " |";
        }
        if (row < side - 1) {
            std::cout << "\n";
            for (int col = 0; col < side; ++col) {
                std::cout << std::string(w + 1, '-');
                if (col < side - 1) std::cout << "-+-";
            }
            if (side == 1) std::cout << "-";
        }
        std::cout << "\n";
    }
}

std::optional<int> read_int() {
    std::string line;
    if (!std::getline(std::cin, line)) return std::nullopt;  // EOF
    const std::size_t space = line.find_first_not_of(" \t\r\n");
    if (space == std::string::npos) return std::nullopt;
    try {
        return std::stoi(line.substr(space));
    } catch (const std::exception&) {
        return -1;
    }
}

const char* state_text(domain::State state) {
    switch (state) {
        case domain::State::InProgress: return i18n::t("console.state_in_progress");
        case domain::State::XWins: return i18n::t("console.state_x");
        case domain::State::OWins: return i18n::t("console.state_o");
        case domain::State::Draw: return i18n::t("console.state_draw");
    }
    return "?";
}

// Lee una celda 1..N*N y la devuelve como índice 0..N*N-1 (o -1 si es inválida).
int read_cell(int cells) {
    const std::optional<int> v = read_int();
    if (!v) return -2;  // EOF
    if (*v < 1 || *v > cells) {
        std::cout << i18n::t("console.choose_cell") << cells << i18n::t("console.cell_range");
        return -1;
    }
    return *v - 1;
}

int play_human(Session& game) {
    const int cells = game.board().cell_count();
    while (true) {
        const int cell = read_cell(cells);
        if (cell == -2) return -1;  // EOF: salimos
        if (cell == -1) continue;   // re-pregunta
        if (!game.play(cell)) {
            std::cout << i18n::t("console.cell_busy");
            continue;
        }
        return 0;
    }
}

void play_machine(Session& game, Engine& engine) {
    const int move = game.play_machine(engine);
    if (move >= 0) {
        std::cout << i18n::t("console.machine_played") << (move + 1)
                  << i18n::t("console.machine_played_tail");
    }
}

Record record_moves(const Session& game, const Engine& engine) {
    Record record;
    record.seed = 0x5eedULL;
    record.level = engine.level();
    record.first = domain::PLAYER_X;
    record.side = game.board().side();
    record.k = game.board().win_length();
    for (const game::Move& m : game.history()) {
        record.moves.push_back(m);
    }
    return record;
}

void save_record(const Session& game, const Engine& engine) {
    const std::string name = "game.ttt";
    if (record::write_file(name.c_str(), record::serialize(record_moves(game, engine)))) {
        std::cout << i18n::t("console.saved") << name << "\n";
    } else {
        std::cout << i18n::t("console.save_failed");
    }
}

bool replay_file(Session& game, Engine& engine) {
    record::Bytes bytes;
    if (!record::read_file("game.ttt", bytes)) {
        std::cout << i18n::t("console.no_saved");
        return false;
    }
    const std::optional<Record> r = record::deserialize(bytes);
    if (!r) {
        std::cout << i18n::t("console.corrupt");
        return false;
    }
    if (!record::reproduce(*r, game, engine)) {
        std::cout << i18n::t("console.replay_failed");
        return false;
    }
    std::cout << i18n::t("console.replaying") << game.board().side() << "x" << game.board().side()
              << " K=" << game.board().win_length() << i18n::t("console.replaying_tail");
    print_board(game.board());
    std::cout << "  " << state_text(game.state()) << i18n::t("console.turn") << game.turn() << "\n";
    std::cout << i18n::t("console.result") << state_text(game.state()) << "\n";
    return true;
}

int menu() {
    while (true) {
        std::cout << "\n" << i18n::t("console.title") << "\n"
                  << i18n::t("console.menu_ai") << i18n::t("console.menu_two")
                  << i18n::t("console.menu_replay") << i18n::t("console.menu_exit")
                  << i18n::t("console.menu_language")
                  << (i18n::language() == i18n::Language::English
                          ? i18n::t("console.lang_name_en")
                          : (i18n::language() == i18n::Language::Portuguese
                                 ? i18n::t("console.lang_name_pt")
                                 : i18n::t("console.lang_name_es")))
                  << "\n"
                  << i18n::t("console.choose_option");
        const std::optional<int> option = read_int();
        if (!option) {
            std::cout << i18n::t("console.exiting");
            return 0;
        }
        if (*option == -1) continue;
        if (*option == 5) {  // cambia el idioma en caliente (es → en → pt → es)
            const int next = (static_cast<int>(i18n::language()) + 1) % i18n::kLanguageCount;
            i18n::set_language(i18n::language_at(next));
            continue;
        }
        if (*option >= 1 && *option <= 4) return *option;
        std::cout << i18n::t("console.invalid_option");
    }
}

Level choose_level() {
    while (true) {
        std::cout << i18n::t("console.level");
        std::string line;
        if (!std::getline(std::cin, line)) return Level::Invincible;
        const std::size_t space = line.find_first_not_of(" \t\r\n");
        if (space == std::string::npos) return Level::Invincible;  // Enter: el nivel por defecto
        int value = -1;
        try {
            value = std::stoi(line.substr(space));
        } catch (const std::exception&) {
            continue;  // texto no numérico: se vuelve a preguntar
        }
        if (value == 1) return Level::Easy;
        if (value == 2) return Level::Normal;
        if (value == 3) return Level::Invincible;
    }
}

}  // namespace

int main(int argc, char** argv) {
    // Tablero NxN con K en línea: `tresenraya_consola 5 4` juega 5x5 con 4 en
    // línea. Sin argumentos, el clásico 3x3 con 3 en línea.
    int side = domain::SIDE_LENGTH;
    int k = domain::DEFAULT_K;
    if (argc > 1) {
        const int s = std::atoi(argv[1]);
        if (s >= 3 && s <= domain::kMaxSide) side = s;
    }
    if (argc > 2) {
        const int kk = std::atoi(argv[2]);
        if (kk >= 3 && kk <= side) k = kk;
    }

    std::cout << i18n::t("console.title") << "\n" << instructions(side) << i18n::t("console.board")
              << side << "x" << side << " · " << k << i18n::t("console.in_line");

    while (true) {
        const int option = menu();
        if (option == 4 || option == 0) break;

        if (option == 3) {
            Session game(domain::PLAYER_X, side, k);
            Engine engine(Level::Invincible, 0);
            replay_file(game, engine);
            continue;
        }

        const bool vs_ai = (option == 1);
        const Level level = vs_ai ? choose_level() : Level::Easy;

        Session game(domain::PLAYER_X, side, k);
        Engine engine(level, 0x5eedULL);
        int moves = 0;

        while (!game.is_over()) {
            print_board(game.board());
            std::cout << state_text(game.state()) << i18n::t("console.turn") << game.turn() << "\n";

            if ((vs_ai && game.turn() == domain::PLAYER_O) || !vs_ai) {
                if (play_human(game) == -1) break;
            } else {
                play_machine(game, engine);
            }
            ++moves;
        }

        if (moves == 0) continue;

        print_board(game.board());
        std::cout << state_text(game.state()) << "\n";
        if (vs_ai) {
            save_record(game, engine);
        }

        std::cout << i18n::t("console.again");
        const std::optional<int> again = read_int();
        if (!again || *again != 1) {
            std::cout << i18n::t("console.thanks");
            break;
        }
    }
    return 0;
}