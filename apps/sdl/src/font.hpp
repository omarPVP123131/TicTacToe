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

/// Ancho en píxeles de un texto con altura de mayúscula `px` (alto de la
/// rejilla = 6 unidades). `tracking` es el espacio extra entre glifos (px).
float text_width(std::string_view text, float px, float tracking = 0.0f);

/// Unidades de rejilla por píxel de altura de mayúscula.
constexpr float kUnitsPerPx = 1.0f / 6.0f;

}  // namespace font