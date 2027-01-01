# ============================================================================
#  Frontend WEB: versión compilada a WebAssembly con Emscripten.
#  Se compila con:
#      emcmake cmake -S apps/web -B build/web -DCMAKE_BUILD_TYPE=Release
#      emmake cmake --build build/web -j4
#  y queda un index.html autocontenido (más .js y .wasm) en build/web.
#  Reutiliza las librerías de dominio y el mismo código de dibujo/control que
#  el frontend SDL (view.cpp, player.cpp), solo cambia el bucle principal, que
#  Emscripten gestiona con emscripten_set_main_loop.
# ============================================================================
cmake_minimum_required(VERSION 3.16)
project(tresenraya_web LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Wpedantic)
# En la web todo se optimiza para tamaño (-Oz), también las librerías: el
# wasm se descarga entero antes del primer fotograma y el juego no necesita
# -O3 (la IA tarda milisegundos). La última opción -O de la línea manda, así
# que esto manda sobre el -O3 de CMAKE_BUILD_TYPE=Release.
if(EMSCRIPTEN)
    add_compile_options(-Oz)
endif()

# --- Librerías de dominio (mismas que el resto del proyecto) -----------------
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../libs/domain ${CMAKE_BINARY_DIR}/libs/domain)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../libs/rng ${CMAKE_BINARY_DIR}/libs/rng)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../libs/ai ${CMAKE_BINARY_DIR}/libs/ai)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../libs/game ${CMAKE_BINARY_DIR}/libs/game)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../libs/record ${CMAKE_BINARY_DIR}/libs/record)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../libs/sound ${CMAKE_BINARY_DIR}/libs/sound)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../libs/stats ${CMAKE_BINARY_DIR}/libs/stats)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../libs/net ${CMAKE_BINARY_DIR}/libs/net)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../libs/i18n ${CMAKE_BINARY_DIR}/libs/i18n)

# --- SDL2 --------------------------------------------------------------------
# En Emscripten no hace falta compilar SDL2 a mano: emsdk trae el puerto
# oficial de SDL2 (-sUSE_SDL=2) con su sdl2-config.cmake en el sysroot, que
# `find_package(SDL2)` localiza en modo config. En escritorio (por si alguien
# quiere compilar este frontal con el SDL2 del sistema) vale el fallback de
# SDL2_STATIC_DIR, igual que en apps/sdl.
if(EMSCRIPTEN)
    # Emscripten trae SDL2 como "port": no hay que compilarlo, basta pedirlo
    # con -sUSE_SDL=2 (añade los includes del sysroot y enlaza libSDL2.a).
    #
    # No se usa find_package(SDL2) aquí a propósito: su sdl2-config.cmake se
    # genera DENTRO del sysroot la primera vez que se compila algo con el
    # port, así que en un runner con la caché de Emscripten vacía (CI) el
    # paquete todavía no existe y find_package falla. Estos dos targets son
    # exactamente los que crea ese config (tools/ports/sdl2.py de Emscripten).
    add_library(SDL2::SDL2 INTERFACE IMPORTED)
    set_target_properties(SDL2::SDL2 PROPERTIES
        INTERFACE_COMPILE_OPTIONS "-sUSE_SDL=2"
        INTERFACE_LINK_LIBRARIES "-sUSE_SDL=2")
    # Los includes no se declaran aquí: en un sysroot recién creado la carpeta
    # include/SDL2 todavía no existe (el port se descarga al compilar) y CMake
    # falla con "Imported target includes non-existent path". emcc añade esa
    # ruta solo en cuanto ve -sUSE_SDL=2 en la línea de compilación.
    add_library(SDL2::SDL2main INTERFACE IMPORTED)
else()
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

    if(NOT SDL2_FOUND)
        message(FATAL_ERROR "SDL2 no encontrado. Instala libsdl2-dev o setea SDL2_STATIC_DIR.")
    endif()
endif()

# --- Ejecutable web ----------------------------------------------------------
# Reutiliza el dibujo (view.cpp) y el sonido (player.cpp) del frontend SDL:
# la lógica gráfica es idéntica, solo cambia el bucle de eventos.
add_executable(tresenraya_web
    src/main.cpp
    ../sdl/src/app.cpp
    ../sdl/src/view.cpp
    ../sdl/src/gfx.cpp
    ../sdl/src/font.cpp
    ../sdl/src/player.cpp
    ../sdl/src/netplay.cpp
)

target_include_directories(tresenraya_web PRIVATE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/../sdl/src>
)

target_compile_features(tresenraya_web PRIVATE cxx_std_17)
target_link_libraries(tresenraya_web PRIVATE
    domain rng ai game record sound stats net i18n
    SDL2::SDL2 SDL2::SDL2main
)

if(EMSCRIPTEN)
    # Emscripten: tamaño reducido, memoria creciente y bucle principal propio.
    # El ejecutable se nombra .html para que el enlazador genere la página
    # (tresenraya_web.html + .js + .wasm) en vez de solo el módulo .js, y el
    # shell HTML se pasa para maquetar el canvas.
    # OUTPUT_NAME index: la página queda como index.html (raíz de GitHub Pages)
    # junto a index.js e index.wasm.
    set_target_properties(tresenraya_web PROPERTIES OUTPUT_NAME "index" SUFFIX ".html")
    # EM_ASM() sin argumentos variádicos avisa en C++17 (-Wvariadic-macro-arguments-omitted)
    # y usa identificadores con '$' que clang marca con -Wpedantic.
    # -Oz: el juego es pequeño y el coste de la IA es de milisegundos; en la
    # web lo que se nota es el tamaño de la descarga (el wasm se baja entero
    # antes del primer fotograma). Con -Oz el wasm pesa ~un 40 % menos que con
    # -O2 y el primer fotograma sale antes; tools/web_perf.py lo mide.
    target_compile_options(tresenraya_web PRIVATE -Oz -Wno-dollar-in-identifier-extension
                                                       -Wno-variadic-macro-arguments-omitted)
    target_link_options(tresenraya_web PRIVATE
        -sASSERTIONS=0
        # Solo navegador: fuera el código de worker y node (el juego no los usa).
        -sENVIRONMENT=web
        --shell-file=${CMAKE_CURRENT_SOURCE_DIR}/shell.html
        -sALLOW_MEMORY_GROWTH=1
        # Module.FS se usa desde EM_ASM (persistencia en localStorage): sin
        # exportarlo, Module.FS es undefined y el guardado se pierde en silencio.
        -sEXPORTED_RUNTIME_METHODS=FS
    )

    # PWA: manifest, service worker e iconos se copian junto al index.html
    # para que la carpeta de build se pueda publicar tal cual (Pages) y la
    # demo se pueda instalar y jugar sin conexión.
    file(GLOB PWA_FILES "${CMAKE_CURRENT_SOURCE_DIR}/pwa/*")
    add_custom_command(TARGET tresenraya_web POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${PWA_FILES} $<TARGET_FILE_DIR:tresenraya_web>
        COMMENT "Copiando la PWA (manifest, sw.js e iconos)")
    # Regenerar los iconos desde el logotipo (opcional: hace falta Pillow).
    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND)
        add_custom_target(pwa_iconos
            COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../../tools/make_icons.py
            COMMENT "Regenerando los iconos de la PWA (requiere Pillow)"
            VERBATIM)
    endif()
endif()