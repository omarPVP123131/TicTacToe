// ============================================================================
//  Pruebas de RNG (generador determinista).
// ============================================================================
#include "rng/random.hpp"

#include <cstdio>

namespace {
int failures = 0;
int checks = 0;
#define CHECK(cond)                                                   \
    do {                                                              \
        ++checks;                                                     \
        if (!(cond)) {                                                \
            ++failures;                                               \
            std::printf("  FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                             \
    } while (0)
}  // namespace

int main() {
    std::printf("==== Pruebas de RNG ====\n");

    {
        rng::RandomEngine a(42);
        rng::RandomEngine b(42);
        for (int i = 0; i < 100; ++i) {
            CHECK(a.next() == b.next());
        }
    }

    {
        rng::RandomEngine a(7);
        for (int i = 0; i < 1000; ++i) {
            CHECK(a.range(9) < 9);
        }
    }

    std::printf("==== RNG: %d checks, %d fallos ====\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
