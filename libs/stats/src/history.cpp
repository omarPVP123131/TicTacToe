#include "stats/history.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

namespace stats {

const char* result_text(Result r) noexcept {
    switch (r) {
        case Result::XWins: return "X";
        case Result::OWins: return "O";
        case Result::Draw: return "D";
    }
    return "?";
}

bool result_from_text(const char* text, Result& out) noexcept {
    const std::string s = text ? text : "";
    if (s == "X") { out = Result::XWins; return true; }
    if (s == "O") { out = Result::OWins; return true; }
    if (s == "D") { out = Result::Draw; return true; }
    return false;
}

void History::add(GameResult result) {
    entries_.push_back(result);
}

LevelStats History::stats_for(ai::Level level) const {
    // El jugador se considera la X: ganar la X es victoria, perder la O es
    // derrota. El nivel discrimina las partidas contra la IA.
    LevelStats s;
    for (const GameResult& e : entries_) {
        if (e.level != level) continue;
        if (e.result == Result::XWins) ++s.wins;
        else if (e.result == Result::OWins) ++s.losses;
        else ++s.draws;
    }
    return s;
}

namespace {
// Token compacto y estable para el nivel en el archivo: F=Easy, N=Normal,
// I=Invincible. Se usa en vez de level_name (que tiene paréntesis y texto)
// para que el formato sea determinista y fácil de parsear.
const char* level_token(ai::Level level) noexcept {
    switch (level) {
        case ai::Level::Easy: return "F";
        case ai::Level::Normal: return "N";
        case ai::Level::Invincible: return "I";
    }
    return "I";
}
}  // namespace

bool History::save(const std::string& path) const {
    std::ofstream out(path);
    if (!out) return false;
    for (const GameResult& e : entries_) {
        out << e.date << ' ' << result_text(e.result) << ' '
            << level_token(e.level) << ' ' << e.winner << '\n';
    }
    return static_cast<bool>(out);
}

bool History::load(const std::string& path) {
    std::ifstream in(path);
    if (!in) return false;

    std::vector<GameResult> loaded;
    std::string line;
    while (std::getline(in, line)) {
        // Ignorar líneas vacías.
        if (line.empty()) continue;
        std::istringstream iss(line);
        GameResult e;
        std::string result_str;
        if (!(iss >> e.date >> result_str)) return false;  // línea inválida
        if (!result_from_text(result_str.c_str(), e.result)) return false;
        // El nivel: se guarda como token compacto (F/N/I).
        std::string level_word;
        if (!(iss >> level_word)) return false;
        if (!ai::level_from_text(level_word.c_str(), e.level)) return false;
        // El ganador: 'X' o 'O' (o ' ' en empate).
        std::string winner_str;
        if (!(iss >> winner_str)) return false;
        e.winner = (winner_str == "X") ? domain::PLAYER_X
                         : (winner_str == "O") ? domain::PLAYER_O
                                              : domain::EMPTY;
        loaded.push_back(e);
    }

    entries_ = std::move(loaded);
    return true;
}

}  // namespace stats
