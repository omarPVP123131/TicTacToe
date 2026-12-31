# ============================================================================
#  Librería I18N (internacionalización).
#  Responsabilidad única: textos de la interfaz en español e inglés y el
#  idioma activo. No depende de nada (solo la STL) y no tiene E/S: el idioma
#  lo fija el frontend a partir de la configuración (settings.txt) o de la
#  línea de comandos.
# ============================================================================
add_library(i18n STATIC
    src/i18n.cpp
)

target_include_directories(i18n PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
)

target_compile_features(i18n PUBLIC cxx_std_17)