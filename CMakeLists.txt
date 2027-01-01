# ============================================================================
#  Tres en Raya — workspace de librerías independientes (equivalente a crates).
#
#  Cada componente vive en su propia librería estática con su propio
#  CMakeLists.txt, su include/ (API pública) y su src/ (implementación). Ningún
#  componente depende de otro salvo de los que realmente necesita. Esto evita
#  cualquier estructura monolítica.
#
#  Dependencias:
#    domain   (reglas)          <- no depende de nada
#    rng      (aleatoriedad)    <- no depende de nada
#    ai       (IA)              <- domain + rng
#    game     (sesión)          <- domain + ai
#    record   (serialización)   <- domain + ai + game
#    sound    (sonido)          <- no depende de nada (sintetiza WAV en memoria)
#    stats    (historial/stats)  <- domain + ai
#    net      (red LAN)           <- no depende de nada (sockets)
#    apps/*   (frontends)       <- las librerías que necesiten + E/S
# ============================================================================
cmake_minimum_required(VERSION 3.16)
project(tresenraya LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Advertencias fuertes desde el primer día: muchos bugs mueren aquí.
# (MSVC usa sus propias opciones: /W3 por defecto, que es lo que compila el
# job de Windows en CI; los flags de GCC/Clang no existen en cl.exe.)
if(NOT MSVC)
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# --- Librerías (cada una es un módulo con una responsabilidad única) ----------
add_subdirectory(libs/domain)
add_subdirectory(libs/rng)
add_subdirectory(libs/ai)
add_subdirectory(libs/game)
add_subdirectory(libs/record)
add_subdirectory(libs/sound)
add_subdirectory(libs/stats)
add_subdirectory(libs/net)
add_subdirectory(libs/i18n)

# --- Frontends (ejecutables que consumen las librerías) ----------------------
add_subdirectory(apps/console)
add_subdirectory(apps/sdl)

# --- Pruebas -----------------------------------------------------------------
enable_testing()
add_subdirectory(tests)

# --- Instalación y empaquetado ------------------------------------------------
# `cmake --install build --prefix ~/.local` deja los dos ejecutables en
# ~/.local/bin (los datos van en ~/.local/share/tresenraya).
include(GNUInstallDirs)
install(TARGETS tresenraya_console RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
# El frontend SDL solo existe si se encontró SDL2 (ver apps/sdl/CMakeLists.txt);
# sin él se instala únicamente la consola, sin romper `cmake --install`.
if(TARGET tresenraya_sdl)
    install(TARGETS tresenraya_sdl RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    # Entrada del menú e icono para escritorios Linux (rutas del estándar
    # freedesktop: share/applications y share/icons/hicolor/...). El .desktop
    # trae Exec=tresenraya_sdl: se instala tal cual en el sistema o lo
    # reescribe packaging/instalar.sh para una instalación de usuario.
    install(FILES apps/sdl/tresenraya.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES apps/sdl/tresenraya.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
endif()
install(FILES README.md PLAN.md CHANGELOG.md CONTRIBUTING.md LICENSE
              docs/ARQUITECTURA.md docs/GUIAS.md
              docs/REPRODUCIBILIDAD.md docs/DECISIONES.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/tresenraya)

# Paquete fuente (zip) con `cpack`: `cpack --config build/CPackConfig.cmake`.
# OJO: las variables CPACK_* tienen que fijarse ANTES de incluir CPack, porque
# el módulo escribe CPackConfig.cmake en ese momento (si se incluyen después, se
# queda con los valores por defecto: 0.1.1 y STGZ;TGZ;TZ).
set(CPACK_PACKAGE_NAME "tresenraya")
set(CPACK_PACKAGE_VENDOR "Tres en Raya")
set(CPACK_PACKAGE_VERSION_MAJOR 2)
set(CPACK_PACKAGE_VERSION_MINOR 5)
set(CPACK_PACKAGE_VERSION_PATCH 0)
set(CPACK_PACKAGE_FILE_NAME "tresenraya-${CPACK_PACKAGE_VERSION_MAJOR}.${CPACK_PACKAGE_VERSION_MINOR}.${CPACK_PACKAGE_VERSION_PATCH}")
set(CPACK_SOURCE_IGNORE_FILES "/build/;/build-web/;/\\.git/;/screenshots/;/assets/;\\.o$;\\.a$;\\.bmp$;\\.ttt$;\\.txt$")
set(CPACK_GENERATOR "ZIP;TGZ")
include(CPack)
