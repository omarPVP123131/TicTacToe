# ============================================================================
#  Librería REGISTRO.
#  Responsabilidad única: formato binario propio, versionado, con suma, para
#  grabar y reproducir partidas byte a byte. Depende de domain, ai y game.
# ============================================================================
add_library(record STATIC
    src/serializer.cpp
    src/svg.cpp
)

target_include_directories(record PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_features(record PUBLIC cxx_std_17)
target_link_libraries(record PUBLIC domain ai game)
