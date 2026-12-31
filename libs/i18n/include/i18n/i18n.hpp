// ============================================================================
//  i18n.hpp — internacionalización de la interfaz (español / inglés).
//
//  Todo texto que ve el usuario (menús, botones, avisos, consola) se pide por
//  clave (`t("menu.level")`) y se resuelve al idioma activo. Cambiar el idioma
//  en caliente es solo llamar a `set_language`: el siguiente frame ya dibuja
//  el texto nuevo, sin reiniciar nada. La tabla vive en i18n.cpp; para añadir
//  un texto nuevo basta añadir una entrada `Entry{...}` en ambos idiomas y la
//  prueba `test_i18n` se asegura de que no falte ninguno.
// ============================================================================
#pragma once

#include <string_view>

namespace i18n {

/// Idiomas soportados. El índice coincide con el valor que se guarda en
/// `settings.txt` (clave `language`).
enum class Language { Spanish = 0, English = 1 };

inline constexpr int kLanguageCount = 2;
inline constexpr int kDefaultLanguage = 0;  // español

/// Código corto para archivos y CLI: "es" o "en".
[[nodiscard]] const char* language_code(Language lang) noexcept;

/// Convierte "es"/"en" (o cualquier texto) en un Language; desconocido → español.
[[nodiscard]] Language language_from_code(std::string_view code) noexcept;

/// Idioma activo.
[[nodiscard]] Language language() noexcept;

/// Cambia el idioma activo (afecta a todos los `t()` siguientes).
void set_language(Language lang) noexcept;

/// Texto localizado de la clave indicada en el idioma activo. Si la clave no
/// existe en la tabla devuelve "?".
[[nodiscard]] const char* t(const char* key) noexcept;

}  // namespace i18n