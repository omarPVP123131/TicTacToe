# ============================================================================
#  Pruebas. Cada test ejecutable cubre una librería y se enlaza solo con esa
#  librería y sus dependencias. Así las pruebas se organizan por responsabilidad,
#  igual que el código.
# ============================================================================

# Prueba de DOMINIO: reglas puras.
add_executable(test_domain test_domain.cpp)
target_link_libraries(test_domain PRIVATE domain)
add_test(NAME domain COMMAND test_domain)

# Prueba de RNG: determinismo del generador.
add_executable(test_rng test_rng.cpp)
target_link_libraries(test_rng PRIVATE rng)
add_test(NAME rng COMMAND test_rng)

# Prueba de IA: niveles, invencibilidad, determinismo.
add_executable(test_ai test_ai.cpp)
target_link_libraries(test_ai PRIVATE domain rng ai)
add_test(NAME ai COMMAND test_ai)

# Prueba de PARTIDA: turnos, undo, huella.
add_executable(test_session test_session.cpp)
target_link_libraries(test_session PRIVATE domain rng ai game)
add_test(NAME game COMMAND test_session)

# Prueba de REGISTRO: serialización byte a byte, suma, reproducción.
add_executable(test_serializer test_serializer.cpp)
target_link_libraries(test_serializer PRIVATE domain rng ai game record)
add_test(NAME record COMMAND test_serializer)

# Prueba de NET: empaquetado, decode y loopback UDP real.
add_executable(test_net test_net.cpp)
target_link_libraries(test_net PRIVATE net)
add_test(NAME net COMMAND test_net)

# Prueba de FUZZ/PROPIEDADES: los decodificadores que reciben bytes de fuera
# (registros de partida y mensajes UDP) con basura determinista: bytes
# aleatorios, truncados, con un bit cambiado o con bytes de más. No usa
# ventana ni sockets: corre también bajo AddressSanitizer.
add_executable(test_fuzz test_fuzz.cpp)
target_link_libraries(test_fuzz PRIVATE domain rng ai game record net)
target_compile_features(test_fuzz PRIVATE cxx_std_17)
add_test(NAME fuzz COMMAND test_fuzz)

# Prueba de STATS: historial y estadísticas por nivel.
add_executable(test_stats test_stats.cpp)
target_link_libraries(test_stats PRIVATE domain ai stats)
add_test(NAME stats COMMAND test_stats)

# Prueba de SOUND: WAV válido, determinista y con la forma esperada.
add_executable(test_sound test_sound.cpp)
target_link_libraries(test_sound PRIVATE sound)
add_test(NAME sound COMMAND test_sound)

# Prueba de NETPLAY: dos instancias reales (dos procesos) juegan una partida
# completa por UDP: descubrimiento, roles, MOVE, BYE. Usa el netplay del
# frontend SDL (apps/sdl/src/netplay.cpp), que es el código que corre el juego.
add_executable(test_netplay test_netplay.cpp ../apps/sdl/src/netplay.cpp)
target_include_directories(test_netplay PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../apps/sdl/src)
target_link_libraries(test_netplay PRIVATE domain rng ai game net i18n)
target_compile_features(test_netplay PRIVATE cxx_std_17)
add_test(NAME netplay COMMAND test_netplay)

# --- i18n: textos de interfaz ES/EN ---
add_executable(test_i18n test_i18n.cpp)
target_link_libraries(test_i18n PRIVATE i18n)
target_compile_features(test_i18n PRIVATE cxx_std_17)
add_test(NAME i18n COMMAND test_i18n)

# Prueba de FLUJO DE INTERFAZ: el controlador completo (app.cpp) juega contra
# la IA, deshace, revancha, estadísticas y ajustes sin ventana. Necesita SDL2
# (el controlador usa SDL_Event/SDL_Renderer), así que solo existe si SDL2 está
# disponible: en entornos sin SDL2 se omite sin romper la configuración.
find_package(SDL2 QUIET)  # puede no estar: entonces la prueba se omite
if(TARGET SDL2::SDL2)
    add_executable(test_flujo
        test_flujo.cpp
        ../apps/sdl/src/app.cpp
        ../apps/sdl/src/view.cpp
        ../apps/sdl/src/gfx.cpp
        ../apps/sdl/src/font.cpp
        ../apps/sdl/src/player.cpp
        ../apps/sdl/src/netplay.cpp
    )
    target_include_directories(test_flujo PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../apps/sdl/src)
    target_link_libraries(test_flujo PRIVATE domain rng ai game record sound stats net i18n SDL2::SDL2)
    if(WIN32)
        # El test tiene su propio main() (no es una app SDL): sin SDL_MAIN_HANDLED,
        # SDL_main.h renombraría main a SDL_main y fallaría el enlazado.
        target_compile_definitions(test_flujo PRIVATE SDL_MAIN_HANDLED)
    endif()
    if(UNIX)
        target_link_libraries(test_flujo PRIVATE pthread dl m)
    endif()
    target_compile_features(test_flujo PRIVATE cxx_std_17)
    add_test(NAME flujo COMMAND test_flujo)
endif()
