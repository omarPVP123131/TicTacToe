#include "stats/history.hpp"

#include <cstdio>
#include <cstdlib>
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

void History::clear() {
    entries_.clear();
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
// Días desde 1970-01-01 (algoritmo de Howard Hinnant, sin zona horaria).
long long days_from_civil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<long long>(doe) - 719468;
}

void civil_from_days(long long z, int& y, unsigned& m, unsigned& d) {
    z += 719468;
    const long long era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = static_cast<int>(yoe) + static_cast<int>(era * 400);
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    // `mp` va de 0 (marzo) a 11 (febrero del año siguiente): los dos últimos
    // son enero y febrero, que cierran el año en curso.
    if (mp >= 10) {
        m = mp - 9;
        y += 1;
    } else {
        m = mp + 3;
    }
}

// ¿Hay un reto diario ganado en esa fecha?
bool daily_won_on(const std::vector<GameResult>& entries, const std::string& day) {
    for (const GameResult& e : entries) {
        if (e.daily && e.date == day && e.result == Result::XWins) return true;
    }
    return false;
}
}  // namespace

// Día siguiente a "YYYY-MM-DD". Si la fecha no se entiende, devuelve la misma.
std::string next_day(const std::string& date) {
    int y = 0;
    int m = 0;
    int d = 0;
    if (std::sscanf(date.c_str(), "%4d-%2d-%2d", &y, &m, &d) != 3) return date;
    if (m < 1 || m > 12 || d < 1 || d > 31) return date;
    int ny = 0;
    unsigned nm = 0;
    unsigned nd = 0;
    civil_from_days(days_from_civil(y, static_cast<unsigned>(m), static_cast<unsigned>(d)) + 1,
                    ny, nm, nd);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02u-%02u", ny, nm, nd);
    return std::string(buf);
}

// Día anterior a "YYYY-MM-DD". Si la fecha no se entiende, devuelve la misma.
std::string prev_day(const std::string& date) {
    int y = 0;
    int m = 0;
    int d = 0;
    if (std::sscanf(date.c_str(), "%4d-%2d-%2d", &y, &m, &d) != 3) return date;
    if (m < 1 || m > 12 || d < 1 || d > 31) return date;
    int py = 0;
    unsigned pm = 0;
    unsigned pd = 0;
    civil_from_days(days_from_civil(y, static_cast<unsigned>(m), static_cast<unsigned>(d)) - 1,
                    py, pm, pd);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02u-%02u", py, pm, pd);
    return std::string(buf);
}

std::string History::to_csv() const {
    std::string out = "fecha,resultado,nivel,ganador,modo,jugadas\n";
    for (const GameResult& e : entries_) {
        out += e.date;
        out += ',';
        out += result_text(e.result);
        out += ',';
        out += level_token(e.level);
        out += ',';
        out += (e.winner == domain::EMPTY) ? std::string("-") : std::string(1, e.winner);
        out += ',';
        out += e.puzzle ? "puzle" : (e.daily ? "diario" : "ia");
        out += ',';
        for (std::size_t i = 0; i < e.moves.size(); ++i) {
            if (i != 0) out += ' ';
            out += e.moves[i].player;
            out += std::to_string(e.moves[i].cell);
        }
        out += '\n';
    }
    return out;
}

bool History::save(const std::string& path) const {
    std::ofstream out(path);
    if (!out) return false;
    for (const GameResult& e : entries_) {
        out << e.date << ' ' << result_text(e.result) << ' ' << level_token(e.level) << ' ';
        // El ganador vacío (empate) se escribe como '-': antes se escribía un
        // espacio y la línea no se podía volver a leer.
        out << (e.winner == domain::EMPTY ? '-' : e.winner);
        if (e.daily) out << " d";
        if (e.puzzle) out << " p";
        if (!e.moves.empty() && e.side >= 3) {
            out << " m=" << e.side << 'x' << e.k << ':';
            for (std::size_t i = 0; i < e.moves.size(); ++i) {
                if (i != 0) out << ',';
                out << e.moves[i].player << e.moves[i].cell;
            }
        }
        out << '\n';
    }
    return static_cast<bool>(out);
}

int History::daily_streak(const std::string& today) const {
    std::string day = today;
    if (!daily_won_on(entries_, day)) {
        // Hoy ya se jugó y se perdió: la racha se rompe. Si hoy aún no se ha
        // jugado, la racha de ayer sigue viva.
        if (daily_played(today)) return 0;
        day = prev_day(day);
    }
    int streak = 0;
    while (streak < 3650) {
        if (!daily_won_on(entries_, day)) break;
        ++streak;
        const std::string prev = prev_day(day);
        if (prev == day) break;
        day = prev;
    }
    return streak;
}

bool History::daily_played(const std::string& today) const {
    for (const GameResult& e : entries_) {
        if (e.daily && e.date == today) return true;
    }
    return false;
}

bool History::puzzle_solved(const std::string& today) const {
    for (const GameResult& e : entries_) {
        if (e.puzzle && e.date == today && e.result == Result::XWins) return true;
    }
    return false;
}

bool History::puzzle_played(const std::string& today) const {
    for (const GameResult& e : entries_) {
        if (e.puzzle && e.date == today) return true;
    }
    return false;
}

std::vector<DayStat> History::last_days(const std::string& today, int days) const {
    std::vector<DayStat> out;
    if (days <= 0) return out;
    // Se retrocede hasta el primer día de la ventana y se avanza rellenando.
    std::string day = today;
    for (int i = 1; i < days; ++i) day = prev_day(day);
    for (int i = 0; i < days; ++i) {
        DayStat d;
        d.date = day;
        for (const GameResult& e : entries_) {
            if (e.date != day) continue;
            ++d.games;
            if (e.result == Result::XWins) ++d.wins;
        }
        out.push_back(d);
        day = next_day(day);
    }
    return out;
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
        // El ganador: 'X', 'O' o '-' (empate). En las líneas antiguas un
        // empate se guardaba como un espacio en blanco: si no hay token,
        // se acepta como empate en vez de invalidar toda la línea.
        std::string winner_str;
        if (iss >> winner_str) {
            e.winner = (winner_str == "X") ? domain::PLAYER_X
                             : (winner_str == "O") ? domain::PLAYER_O
                                                  : domain::EMPTY;
        } else {
            e.winner = domain::EMPTY;
        }

        // Datos opcionales: marca de reto diario ("d") y jugadas
        // ("m=<lado>x<k>:<ficha><celda>,..."). Se ignoran los tokens que no
        // se entienden, pero una línea con los cuatro primeros campos
        // siempre es válida.
        std::string extra;
        while (iss >> extra) {
            if (extra == "d") {
                e.daily = true;
                continue;
            }
            if (extra == "p") {
                e.puzzle = true;
                continue;
            }
            if (extra.rfind("m=", 0) != 0) continue;
            const std::size_t colon = extra.find(':');
            if (colon == std::string::npos) continue;
            const std::string head = extra.substr(2, colon - 2);
            const std::size_t cross = head.find('x');
            if (cross == std::string::npos) continue;
            const int side = std::atoi(head.substr(0, cross).c_str());
            const int k = std::atoi(head.substr(cross + 1).c_str());
            if (side < 3 || side > domain::kMaxSide || k < 3 || k > side) continue;
            std::vector<MoveRecord> moves;
            bool ok = true;
            std::size_t start = colon + 1;
            while (start < extra.size()) {
                const std::size_t comma = extra.find(',', start);
                const std::string tok =
                    extra.substr(start, comma == std::string::npos ? std::string::npos
                                                                  : comma - start);
                if (tok.size() < 2 || (tok[0] != 'X' && tok[0] != 'O')) {
                    ok = false;
                    break;
                }
                const int cell = std::atoi(tok.c_str() + 1);
                if (cell < 0 || cell >= side * side) {
                    ok = false;
                    break;
                }
                moves.push_back(MoveRecord{tok[0], cell});
                if (comma == std::string::npos) break;
                start = comma + 1;
            }
            if (ok && !moves.empty()) {
                e.side = side;
                e.k = k;
                e.moves = std::move(moves);
            }
        }
        loaded.push_back(e);
    }

    entries_ = std::move(loaded);
    return true;
}

}  // namespace stats
