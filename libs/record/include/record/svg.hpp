// ============================================================================
//  record :: svg
//  Módulo REGISTRO / EXPORTAR. Responsabilidad única: convertir un tablero en
//  un dibujo vectorial SVG (texto, sin dependencias) para guardarlo o
//  compartirlo. No dibuja la interfaz: solo el tablero y un pie con el título.
//  El resultado es determinista: el mismo tablero da siempre el mismo texto.
// ============================================================================
#pragma once

#include "domain/board.hpp"

#include <string>
#include <string_view>

namespace record {

/// Tablero N×N como SVG. `title` y `caption` son texto libre (se escapa para
/// XML); si vienen vacíos se omite su línea. El dibujo es 480 px de ancho por
/// 480 de alto más el pie (560 en total), con fondo oscuro y las fichas en los
/// dos colores de la casa (X lima, O cian).
[[nodiscard]] std::string board_to_svg(const domain::Board& board, std::string_view title,
                                       std::string_view caption);

}  // namespace record
