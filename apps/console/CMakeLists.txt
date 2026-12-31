# ============================================================================
#  Ejecutable FRONTEND-CONSOLA.
#  Depende de las librerías de dominio; sabe leer teclado y mostrar texto.
# ============================================================================
add_executable(tresenraya_console
    src/main.cpp
)

target_compile_features(tresenraya_console PRIVATE cxx_std_17)
target_link_libraries(tresenraya_console PRIVATE domain rng ai game record i18n)
