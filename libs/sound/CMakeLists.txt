# ============================================================================
#  Librería SOUND.
#  Responsabilidad única: sintetizar efectos de sonido (tic, clic, victoria,
#  empate) como datos WAV en memoria. Sin E/S, sin dependencias: puro cálculo.
# ============================================================================
add_library(sound STATIC
    src/synth.cpp
)

target_include_directories(sound PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_features(sound PUBLIC cxx_std_17)
