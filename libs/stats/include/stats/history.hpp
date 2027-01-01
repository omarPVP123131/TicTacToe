// ============================================================================
//  stats :: history
//  Módulo ESTADÍSTICA / HISTORIAL. Responsabilidad única: registrar los
//  resultados de las partidas jugadas y consultar las estadísticas por nivel
//  de dificultad. Depende del domain (resultados) y del ai (nivel). Tiene
//  E/S de archivos: guarda el historial en un texto plano.
//
//  El formato de cada línea es determinista y tolerante hacia atrás:
//    <fecha> <resultado> <nivel> <ficha_del_jugador> [d] [p] [m=<lado>x<k>:<jugadas>]
//  Ejemplo: 2026-12-30 X I X d m=3x3:X0,O4,X8,O2,X6
//  · «d» marca la partida como reto diario, «p» como puzle diario y «m=…»
//    guarda las jugadas para la repetición. Los tres son opcionales: una
//    línea con solo los cuatro primeros campos (formato antiguo) se carga
//    igual, sin jugadas.
// ============================================================================
#pragma once

#include "ai/engine.hpp"
#include "domain/board.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace stats {

/// Resultado de una partida terminada.
enum class Result { XWins, OWins, Draw };

[[nodiscard]] const char* result_text(Result r) noexcept;
[[nodiscard]] bool result_from_text(const char* text, Result& out) noexcept;

/// Una jugada tal como se guarda en el historial (para la repetición).
struct MoveRecord {
    char player = 'X';  // 'X' u 'O'
    int cell = 0;       // 0 .. lado*lado-1
};

/// Una partida terminada, tal como se guarda en el historial.
struct GameResult {
    std::string date;    // fecha YYYY-MM-DD (se fija el frontend)
    Result result = Result::Draw;
    ai::Level level = ai::Level::Invincible;
    domain::Player winner = domain::PLAYER_X;  // ganador o ' ' (empate)

    // --- Datos opcionales (formato extendido; 0/vacío en entradas antiguas) ---
    int side = 0;                    // lado del tablero (0 = desconocido)
    int k = 0;                       // K en línea (0 = desconocido)
    std::vector<MoveRecord> moves;   // jugadas en orden (para REPETICIÓN)
    bool daily = false;              // partida del reto diario
    bool puzzle = false;             // partida del puzle diario
};

/// Agrupación de estadísticas para un nivel de dificultad.
struct LevelStats {
    std::uint64_t wins = 0;     // partidas ganadas por el jugador
    std::uint64_t losses = 0;   // partidas perdidas
    std::uint64_t draws = 0;    // empates
    std::uint64_t total() const noexcept { return wins + losses + draws; }
};

/// Actividad de un día: partidas jugadas y ganadas (la X es la persona).
struct DayStat {
    std::string date;  // YYYY-MM-DD
    int games = 0;
    int wins = 0;
};

/// Historial de partidas. Se carga desde un archivo y se guarda de nuevo.
/// Día anterior a "YYYY-MM-DD" (para el puzle de ayer). Si la fecha no se
/// entiende, devuelve la misma.
[[nodiscard]] std::string prev_day(const std::string& date);

/// Día siguiente a "YYYY-MM-DD". Si la fecha no se entiende, devuelve la misma.
[[nodiscard]] std::string next_day(const std::string& date);

class History {
public:
    [[nodiscard]] const std::vector<GameResult>& entries() const noexcept {
        return entries_;
    }

    /// Añade un resultado al historial (en memoria).
    void add(GameResult result);

    /// Devuelve las estadísticas del nivel indicado. El jugador se considera
    /// la X: si gana la X es victoria, si gana la O es derrota.
    [[nodiscard]] LevelStats stats_for(ai::Level level) const;

    /// Racha de retos diarios ganados: días consecutivos con victoria,
    /// contando desde hoy (si hoy aún no se ha ganado, desde ayer).
    [[nodiscard]] int daily_streak(const std::string& today) const;

    /// ¿Se ha jugado ya el reto de hoy? (hay una entrada daily con esa fecha).
    [[nodiscard]] bool daily_played(const std::string& today) const;

    /// ¿Se ha resuelto ya el puzle de hoy? (hay una entrada puzzle con esa
    /// fecha y resultado de victoria: el puzle se resuelve ganando).
    [[nodiscard]] bool puzzle_solved(const std::string& today) const;

    /// ¿Se ha intentado ya el puzle de hoy? (hay una entrada puzzle con esa
    /// fecha, se haya ganado o no).
    [[nodiscard]] bool puzzle_played(const std::string& today) const;

    /// Actividad de los últimos `days` días, del más antiguo al más reciente
    /// (hoy es el último). Es lo que dibuja el mini-gráfico de barras de la
    /// pantalla de estadísticas.
    [[nodiscard]] std::vector<DayStat> last_days(const std::string& today, int days = 7) const;

    /// Vacía el historial en memoria (para el botón «borrar historial»).
    /// Después hay que llamar a `save()` para que el cambio quede en disco.
    void clear();

    /// El historial como texto CSV (una fila por partida, cabecera incluida),
    /// para exportarlo a una hoja de cálculo. No depende del idioma: las
    /// columnas son fecha, resultado (X/O/D), nivel (F/N/I), ganador, modo
    /// (ia/diario/puzle) y jugadas.
    [[nodiscard]] std::string to_csv() const;

    /// Guarda el historial en un texto plano. Devuelve false si no se puede.
    [[nodiscard]] bool save(const std::string& path) const;

    /// Carga el historial de un texto plano. Devuelve false si el archivo no
    /// se puede leer o alguna línea es inválida (entonces no se carga nada).
    [[nodiscard]] bool load(const std::string& path);

private:
    std::vector<GameResult> entries_;
};

}  // namespace stats
