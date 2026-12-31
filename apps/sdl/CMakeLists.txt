# ============================================================================
#  Ejecutable FRONTEND-SDL.
#  Depende de las librerías de dominio + SDL2. Sabe dibujar y leer ratón/teclado.
#
#  Prioridad: find_package(SDL2) (lo que usa el usuario con libsdl2-dev).
#  Fallback: si no se encuentra y existe SDL2_STATIC_DIR (ruta a una SDL2
#  compilado desde fuente), se crea un target importado para probar/compilar
#  en entornos sin el paquete del sistema.
# ============================================================================
find_package(SDL2 QUIET)

if(NOT SDL2_FOUND AND DEFINED ENV{SDL2_STATIC_DIR} AND EXISTS "$ENV{SDL2_STATIC_DIR}/libSDL2.a")
    set(_sdl2_root "$ENV{SDL2_STATIC_DIR}")
    add_library(SDL2::SDL2 STATIC IMPORTED)
    set_target_properties(SDL2::SDL2 PROPERTIES
        IMPORTED_LOCATION "${_sdl2_root}/libSDL2.a"
        INTERFACE_INCLUDE_DIRECTORIES "${_sdl2_root}/../include"
    )
    add_library(SDL2::SDL2main STATIC IMPORTED)
    set_target_properties(SDL2::SDL2main PROPERTIES
        IMPORTED_LOCATION "${_sdl2_root}/libSDL2main.a"
        INTERFACE_INCLUDE_DIRECTORIES "${_sdl2_root}/../include"
    )
    set(SDL2_FOUND TRUE)
    message(STATUS "SDL2 desde SDL2_STATIC_DIR: ${_sdl2_root}")
endif()

if(SDL2_FOUND)
    add_executable(tresenraya_sdl
        src/main.cpp
        src/app.cpp
        src/view.cpp
        src/gfx.cpp
        src/font.cpp
        src/player.cpp
        src/netplay.cpp
    )

    target_compile_features(tresenraya_sdl PRIVATE cxx_std_17)
    target_include_directories(tresenraya_sdl PRIVATE
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
    )
    # SDL2::SDL2main primero: en Windows (MSVC, estático) aporta WinMain y
    # renombra nuestro main a SDL_main, así que debe ir antes que SDL2.
    target_link_libraries(tresenraya_sdl PRIVATE domain rng ai game record sound stats net i18n
        SDL2::SDL2main SDL2::SDL2)

    # La SDL2 estática necesita estas librerías del sistema en Linux.
    if(UNIX)
        target_link_libraries(tresenraya_sdl PRIVATE pthread dl m)
    endif()

    if(WIN32)
        # En Windows el .exe no debe abrir la consola detrás.
        set_target_properties(tresenraya_sdl PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()

    message(STATUS "SDL2 encontrado: se compila la versión gráfica")
else()
    message(STATUS "SDL2 no encontrado: solo se compila la versión de consola")
endif()
