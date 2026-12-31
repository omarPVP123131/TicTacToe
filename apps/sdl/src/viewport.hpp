// ============================================================================
//  viewport.hpp — geometría de la ventana (sin SDL, sin lógica del juego).
//
//  La escena se dibuja siempre en un espacio lógico de 560x780
//  (ui::kScreenWidth x ui::kScreenHeight). La ventana puede tener cualquier
//  tamaño: la escena se escala manteniendo la proporción (letterbox) y los
//  eventos de ratón se traducen de coordenadas de ventana a lógicas. Estas
//  dos funciones son las únicas que hacen esa traducción, así que se pueden
//  probar sin abrir ninguna ventana (tests/test_flujo.cpp).
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>

namespace viewport {

/// Rectángulo en píxeles de ventana o en unidades lógicas.
struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

/// Tamaño lógico de la escena (coincide con ui::kScreenWidth/kScreenHeight).
inline constexpr int kLogicalW = 560;
inline constexpr int kLogicalH = 780;

/// Rectángulo destino (letterbox) de la escena dentro de una ventana de
/// `win_w x win_h`: centrado, sin deformar y con bandas negras a los lados.
[[nodiscard]] inline Rect letterbox(int win_w, int win_h) {
    if (win_w <= 0 || win_h <= 0) return {0, 0, kLogicalW, kLogicalH};
    const double scale = std::min(static_cast<double>(win_w) / kLogicalW,
                                  static_cast<double>(win_h) / kLogicalH);
    const int w = std::max(1, static_cast<int>(std::lround(kLogicalW * scale)));
    const int h = std::max(1, static_cast<int>(std::lround(kLogicalH * scale)));
    return {(win_w - w) / 2, (win_h - h) / 2, w, h};
}

/// Convierte un punto de ventana a coordenadas lógicas de la escena, con
/// recorte a los bordes (un clic en las bandas negras cae en el borde).
inline void to_logical(int win_x, int win_y, const Rect& dst, int& lx, int& ly) {
    if (dst.w <= 0 || dst.h <= 0) {
        lx = kLogicalW / 2;
        ly = kLogicalH / 2;
        return;
    }
    const double fx = (win_x - dst.x) * static_cast<double>(kLogicalW) / dst.w;
    const double fy = (win_y - dst.y) * static_cast<double>(kLogicalH) / dst.h;
    lx = std::clamp(static_cast<int>(std::lround(fx)), 0, kLogicalW - 1);
    ly = std::clamp(static_cast<int>(std::lround(fy)), 0, kLogicalH - 1);
}

}  // namespace viewport