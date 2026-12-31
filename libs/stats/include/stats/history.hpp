// ============================================================================
//  stats :: history
//  Módulo ESTADÍSTICA / HISTORIAL. Responsabilidad única: registrar los
//  resultados de las partidas jugadas y consultar las estadísticas por nivel
//  de dificultad. Depende del domain (resultados) y del ai (nivel). Tiene
//  E/S de archivos: guarda el historial en un texto plano.
//
//  El formato de cada línea es determinista:
//    <fecha> <resultado> <nivel> <ficha_del_jugador>
//  Ejemplo: 2026-12-30 X invencible X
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

/// Una partida terminada, tal como se guarda en el historial.
struct GameResult {
    std::string date;    // fecha YYYY-MM-DD (se fija el frontend)
    Result result = Result::Draw;
    ai::Level level = ai::Level::Invincible;
    domain::Player winner = domain::PLAYER_X;  // ganador o ' ' (empate)
};

/// Agrupación de estadísticas para un nivel de dificultad.
struct LevelStats {
    std::uint64_t wins = 0;     // partidas ganadas por el jugador
    std::uint64_t losses = 0;   // partidas perdidas
    std::uint64_t draws = 0;    // empates
    std::uint64_t total() const noexcept { return wins + losses + draws; }
};

/// Historial de partidas. Se carga desde un archivo y se guarda de nuevo.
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

    /// Guarda el historial en un texto plano. Devuelve false si no se puede.
    [[nodiscard]] bool save(const std::string& path) const;

    /// Carga el historial de un texto plano. Devuelve false si el archivo no
    /// se puede leer o alguna línea es inválida (entonces no se carga nada).
    [[nodiscard]] bool load(const std::string& path);

private:
    std::vector<GameResult> entries_;
};

}  // namespace stats
