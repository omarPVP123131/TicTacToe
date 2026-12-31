# ============================================================================
#  Librería DOMINIO.
#  Responsabilidad única: las reglas del juego (tablero, estado, victoria).
#  Sin E/S, sin dependencias externas. Es la base del resto del proyecto.
# ============================================================================
add_library(domain STATIC
    src/board.cpp
)

target_include_directories(domain PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_features(domain PUBLIC cxx_std_17)
