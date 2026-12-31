// ============================================================================
//  record :: serializer
//  Módulo REGISTRO. Responsabilidad única: grabar y reproducir partidas en un
//  formato binario PROPIO, versionado, con suma de comprobación. Depende del
//  domain (reglas) y de la game. Sin E/S de archivos en esta librería:
//  trabaja sobre bloques de bytes (los frontends se encargan de leer/escribir).
// ============================================================================
#pragma once

#include "ai/engine.hpp"
#include "domain/board.hpp"
#include "game/session.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace record {

inline constexpr std::uint16_t RECORD_VERSION = 2;
inline constexpr char RECORD_MAGIC[4] = {'T', 'T', 'T', '1'};

struct Record {
    std::uint64_t seed = 0;
    ai::Level level = ai::Level::Invincible;
    domain::Player first = domain::PLAYER_X;
    int side = domain::DEFAULT_SIDE;  // tablero N×N
    int k = domain::DEFAULT_K;        // K en línea
    std::vector<game::Move> moves{};
};

using Bytes = std::vector<std::uint8_t>;

/// Serializa el registro. El resultado es determinista: mismos datos, mismos bytes.
[[nodiscard]] Bytes serialize(const Record& record);

/// Reconstruye un registro validando magia, versión, longitudes y suma.
/// Devuelve std::nullopt si el fichero no es válido (no lanza excepciones).
[[nodiscard]] std::optional<Record> deserialize(const Bytes& bytes);

/// Reproduce un registro sobre una partida nueva. Devuelve false si alguna
/// jugada es ilegal (registro manipulado o incompatible).
[[nodiscard]] bool reproduce(const Record& record, game::Session& game,
                              ai::Engine& engine);

// --- Utilidades de archivo (usadas por los frontends) ------------------------
[[nodiscard]] bool read_file(const char* path, Bytes& out);
[[nodiscard]] bool write_file(const char* path, const Bytes& data);

}  // namespace record
