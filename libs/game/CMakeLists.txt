# ============================================================================
#  Librería PARTIDA.
#  Responsabilidad única: la sesión de juego (turno, historial, final, undo).
#  Depende de domain y ai.
# ============================================================================
add_library(game STATIC
    src/session.cpp
)

target_include_directories(game PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_features(game PUBLIC cxx_std_17)
target_link_libraries(game PUBLIC domain ai)
