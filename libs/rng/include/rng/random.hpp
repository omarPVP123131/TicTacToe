// ============================================================================
//  rng :: rng
//  Módulo AZAR. Responsabilidad única: generar aleatoriedad DETERMINISTA.
//
//  ¿Por qué no std::mt19937 + std::uniform_int_distribution? Porque el estándar
//  NO especifica cómo se calcula `uniform_int_distribution`: libstdc++, MSVC
//  STL y libc++ pueden devolver secuencias distintas para la misma seed.
//  Con este generador propio, la misma semilla da EXACTAMENTE la misma partida
//  en cualquier máquina y compilador: base de la reproducibilidad byte a byte.
// ============================================================================
#pragma once

#include <cstdint>

namespace rng {

/// xorshift64* + mezcla splitmix64. Periodo 2^64-1, cabe en 20 líneas auditables.
class RandomEngine {
public:
    explicit RandomEngine(std::uint64_t seed = 0x5eedULL)
        : state_(seed == 0 ? 0x9e3779b97f4a7c15ULL : seed) {}

    /// Siguiente valor de 64 bits.
    [[nodiscard]] std::uint64_t next() noexcept {
        state_ ^= state_ >> 12;
        state_ ^= state_ << 25;
        state_ ^= state_ >> 27;
        return state_ * 0x2545F4914F6CDD1DULL;
    }

    /// Entero uniforme en [0, n) por muestreo con rechazo (sin sesgo).
    /// Determinista: consume un número variable, pero reproducible.
    [[nodiscard]] int range(int n) noexcept;

    [[nodiscard]] std::uint64_t state() const noexcept { return state_; }

private:
    std::uint64_t state_;
};

}  // namespace rng
