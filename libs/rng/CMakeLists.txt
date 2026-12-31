# ============================================================================
#  Librería RNG.
#  Responsabilidad única: aleatoriedad DETERMINISTA (generador propio).
#  Sin dependencias. La reproducibilidad byte a byte del proyecto vive aquí.
# ============================================================================
add_library(rng STATIC
    src/random.cpp
)

target_include_directories(rng PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_features(rng PUBLIC cxx_std_17)
