# ============================================================================
#  Librería STATS / HISTORIAL.
#  Responsabilidad única: guardar los resultados de las partidas en un texto
#  plano y calcular estadísticas por nivel de dificultad. Depende de domain y
#  de ai. Tiene E/S de archivos (historial.txt).
# ============================================================================
add_library(stats STATIC
    src/history.cpp
    src/achievements.cpp
)

target_include_directories(stats PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_features(stats PUBLIC cxx_std_17)
target_link_libraries(stats PUBLIC domain ai)
