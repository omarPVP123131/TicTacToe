// ============================================================================
//  stats :: achievements
//  Módulo ESTADÍSTICA / LOGROS. Responsabilidad única: decidir qué logros están
//  desbloqueados a partir del historial. No guarda nada: es una función pura
//  del historial y de la fecha de hoy, así que no hay migraciones ni archivos
//  nuevos y se puede probar sin interfaz.
// ============================================================================
#pragma once

#include "stats/history.hpp"

#include <string>
#include <vector>

namespace stats {

/// Logros disponibles. El orden es el de la pantalla (fila a fila).
enum class Achievement {
    FirstWin = 0,  // gana tu primera partida
    TenWins,       // 10 victorias
    WinNormal,     // gana a la IA Normal
    WinInvincible, // gana a la IA Invencible
    DrawInvincible,// empata con la IA Invencible
    DailyOne,      // resuelve un reto diario
    Streak3,       // racha de 3 retos diarios
    Streak7,       // racha de 7 retos diarios
    PuzzleOne,     // resuelve un puzle diario
    PuzzleFive,    // resuelve 5 puzles diarios
    BigBoard,      // juega una partida en 5×5
    AllLevels,     // ha jugado en los tres niveles
    Veteran,       // 50 partidas en el historial
    Count
};

inline constexpr int kAchievements = static_cast<int>(Achievement::Count);

/// Estado de un logro: si está desbloqueado y cuánto falta.
struct AchievementState {
    bool unlocked = false;
    int progress = 0;  // cuota actual (se recorta a `target`)
    int target = 1;    // cuota necesaria
};

/// Evalúa todos los logros con el historial y la fecha de hoy (para la racha).
/// Devuelve `kAchievements` estados en el orden del enum.
[[nodiscard]] std::vector<AchievementState> evaluate_achievements(const History& history,
                                                                   const std::string& today);

}  // namespace stats
