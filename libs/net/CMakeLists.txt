# ============================================================================
#  Librería NET (LAN / netplay local).
#  Responsabilidad única: descubrimiento y comunicación UDP entre dos instancias
#  del juego en red local, sin servidor. Depende de nada del dominio. Tiene
#  E/S de sockets (lo usa el frontend para jugar en red).
# ============================================================================
add_library(net STATIC
    src/lan.cpp
)

target_include_directories(net PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_features(net PUBLIC cxx_std_17)
