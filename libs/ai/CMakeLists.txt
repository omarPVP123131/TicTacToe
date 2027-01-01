# ============================================================================
#  Librería IA.
#  Responsabilidad única: decidir la mejor jugada para un jugador.
#  Depende de domain (reglas) y rng (determinismo).
# ============================================================================
add_library(ai STATIC
    src/engine.cpp
    src/puzzle.cpp
)

target_include_directories(ai PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_features(ai PUBLIC cxx_std_17)
target_link_libraries(ai PUBLIC domain rng)
