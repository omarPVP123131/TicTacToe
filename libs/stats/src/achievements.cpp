// ============================================================================
//  stats :: achievements — reglas de los logros (función pura del historial).
// ============================================================================
#include "stats/achievements.hpp"

#include <algorithm>

namespace stats {
namespace {

int count_wins(const History& h) {
    int n = 0;
    for (const GameResult& e : h.entries()) {
        if (e.result == Result::XWins) ++n;
    }
    return n;
}

int count_wins_at(const History& h, ai::Level level) {
    int n = 0;
    for (const GameResult& e : h.entries()) {
        if (e.result == Result::XWins && e.level == level) ++n;
    }
    return n;
}

int count_draws_at(const History& h, ai::Level level) {
    int n = 0;
    for (const GameResult& e : h.entries()) {
        if (e.result == Result::Draw && e.level == level) ++n;
    }
    return n;
}

int count_daily_wins(const History& h) {
    int n = 0;
    for (const GameResult& e : h.entries()) {
        if (e.daily && e.result == Result::XWins) ++n;
    }
    return n;
}

int count_puzzle_wins(const History& h) {
    int n = 0;
    for (const GameResult& e : h.entries()) {
        if (e.puzzle && e.result == Result::XWins) ++n;
    }
    return n;
}

int count_big_boards(const History& h) {
    int n = 0;
    for (const GameResult& e : h.entries()) {
        if (e.side >= 5) ++n;
    }
    return n;
}

int count_levels_played(const History& h) {
    int n = 0;
    for (const GameResult& e : h.entries()) {
        if (e.level == ai::Level::Easy) { n |= 1; }
        if (e.level == ai::Level::Normal) { n |= 2; }
        if (e.level == ai::Level::Invincible) { n |= 4; }
    }
    return ((n & 1) ? 1 : 0) + ((n & 2) ? 1 : 0) + ((n & 4) ? 1 : 0);
}

}  // namespace

std::vector<AchievementState> evaluate_achievements(const History& history,
                                                     const std::string& today) {
    const int wins = count_wins(history);
    const int daily_wins = count_daily_wins(history);
    const int puzzle_wins = count_puzzle_wins(history);
    const int streak = history.daily_streak(today);
    const int total = static_cast<int>(history.entries().size());

    struct Regla {
        int progress;
        int target;
    };
    const Regla reglas[kAchievements] = {
        {wins, 1},                          // FirstWin
        {wins, 10},                         // TenWins
        {count_wins_at(history, ai::Level::Normal), 1},      // WinNormal
        {count_wins_at(history, ai::Level::Invincible), 1},   // WinInvincible
        {count_draws_at(history, ai::Level::Invincible), 1},  // DrawInvincible
        {daily_wins, 1},                    // DailyOne
        {streak, 3},                        // Streak3
        {streak, 7},                        // Streak7
        {puzzle_wins, 1},                   // PuzzleOne
        {puzzle_wins, 5},                   // PuzzleFive
        {count_big_boards(history), 1},     // BigBoard
        {count_levels_played(history), 3},  // AllLevels
        {total, 50},                        // Veteran
    };

    std::vector<AchievementState> out;
    out.reserve(kAchievements);
    for (int i = 0; i < kAchievements; ++i) {
        AchievementState s;
        s.target = reglas[i].target;
        s.progress = std::min(reglas[i].progress, reglas[i].target);
        s.unlocked = reglas[i].progress >= reglas[i].target;
        out.push_back(s);
    }
    return out;
}

}  // namespace stats
