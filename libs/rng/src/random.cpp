#include "rng/random.hpp"

namespace rng {

int RandomEngine::range(int n) noexcept {
    if (n <= 1) return 0;

    // Muestreo con rechazo: se descartan los valores del tramo incompleto para
    // que todas las celdas tengan EXACTAMENTE la misma probabilidad. El
    // número de intentos depende del rango, pero es completamente determinista
    // para una semilla dada: la partida reproducida es byte a byte la misma.
    const std::uint64_t limit =
        (0xFFFFFFFFFFFFFFFFULL / static_cast<std::uint64_t>(n)) *
            static_cast<std::uint64_t>(n) -
        1ULL;
    std::uint64_t v = next();
    while (v > limit) {
        v = next();
    }
    return static_cast<int>(v % static_cast<std::uint64_t>(n));
}

}  // namespace rng
