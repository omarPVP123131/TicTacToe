// ============================================================================
//  font.hpp — FUENTE VECTORIAL PROPIA (trazo simple, 5×7 de rejilla).
//
//  Por qué una fuente de trazos y no SDL_ttf: SDL_ttf obliga a instalar
//  FreeType y a copiar un .ttf junto al ejecutable. Con esta tabla el juego
//  sigue siendo autocontenido (compila igual en Linux, Windows, macOS y
//  Emscripten) y además se dibuja como VECTORES: se puede escalar a
//  cualquier tamaño, rellenar con degradados y pintar con trazo redondeado.
//  Es el mismo concepto de las fuentes "stroke" de los plots de los 80,
//  pero con geometría moderna.
//
//  Cada glifo vive en una rejilla de 4×6 unidades (alto de mayúscula = 6).
//  Un glifo es una lista de trazos (polilíneas); cada trazo es una lista de
//  puntos. El renderer une los puntos con segmentos de grosor `w` y pega un
//  círculo en cada vértice: el resultado es un trazo redondeado y suave.
//  Los textos se escriben en UTF-8: la fuente decodifica y acepta los acentos
//  del español (Á É Í Ó Ú Ñ Ü) y los signos ¡ ¿.
// ============================================================================
#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace font {

using Point = std::array<float, 2>;
using Stroke = std::vector<Point>;

struct Glyph {
    std::vector<Stroke> strokes;
    float advance = 4.0f;  // ancho de avance en unidades de rejilla
};

/// Glifo de un code point Unicode (U+0041 'A', U+00C1 'Á', ...). No distingue
/// mayúsculas/minúsculas (se normaliza a mayúscula); los desconocidos se
/// dibujan como espacio.
const Glyph& glyph_for(char32_t cp);

/// Lee el siguiente code point de un texto UTF-8 y avanza `index`.
char32_t next_codepoint(std::string_view text, std::size_t& index);

/// Escala global de texto (accesibilidad: «texto grande»). 1.0 = normal.
/// Afecta a `text_width` y a los primitivos de dibujo, que escalan `px` una
/// sola vez; las cajas y la maquetación no se mueven.
void set_scale(float s) noexcept;
[[nodiscard]] float scale() noexcept;

/// A partir de este tamaño de mayúscula el texto NO se escala: son los
/// titulares y las cifras grandes, que ya ocupan casi todo el ancho y no
/// tienen sitio para crecer (botones y etiquetas sí crecen).
constexpr float kUnscaledPx = 16.0f;

/// Escala que le toca a un texto de `px` lógicos (1.0 si es un titular).
[[nodiscard]] float scale_for(float px) noexcept;
/// Tamaño real de un texto de `px` lógicos con la escala aplicada.
[[nodiscard]] float scaled_px(float px) noexcept;

/// Ancho en píxeles de un texto con altura de mayúscula `px` (alto de la
/// rejilla = 6 unidades). `tracking` es el espacio extra entre glifos (px).
/// Aplica la escala global de texto.
float text_width(std::string_view text, float px, float tracking = 0.0f);

/// Igual que `text_width` pero sin la escala global: lo usan los primitivos de
/// dibujo, que ya han multiplicado `px` por la escala.
float text_width_raw(std::string_view text, float px, float tracking = 0.0f);

/// Unidades de rejilla por píxel de altura de mayúscula.
constexpr float kUnitsPerPx = 1.0f / 6.0f;

}  // namespace font