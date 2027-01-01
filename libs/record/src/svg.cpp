// ============================================================================
//  record :: svg — tablero a dibujo vectorial.
//  Se escribe a mano (sin librerías) para que el resultado sea determinista y
//  se pueda probar con una simple comparación de cadenas.
// ============================================================================
#include "record/svg.hpp"

#include <cmath>
#include <cstdio>
#include <sstream>

namespace record {
namespace {

// Escapa lo que en XML rompería el documento.
std::string xml_escape(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char c : text) {
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default: out += c; break;
        }
    }
    return out;
}

// Número con decimales y sin ceros de cola: "12.5", "40", "3.25".
std::string num(double v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f", v);
    std::string s(buf);
    while (s.size() > 1 && s.back() == '0') s.pop_back();
    if (s.size() > 1 && s.back() == '.') s.pop_back();
    return s;
}

constexpr double kSize = 480.0;   // lado del tablero dibujado
constexpr double kMargin = 34.0;  // margen interior
constexpr double kFooter = 80.0;  // alto del pie (título + subtítulo)

}  // namespace

std::string board_to_svg(const domain::Board& board, std::string_view title,
                         std::string_view caption) {
    const int n = board.side();
    const double area = kSize - 2.0 * kMargin;
    const double cell = area / static_cast<double>(n);
    const double gap = (n <= 3) ? 10.0 : (n == 4 ? 8.0 : 6.0);
    const double mark = cell * 0.30f;  // semilado de la X
    const double radio = cell * 0.27f; // radio de la O
    const double stroke = std::max(3.0, cell * 0.085);

    std::ostringstream o;
    o << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n";
    o << "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 " << num(kSize) << " "
      << num(kSize + kFooter) << "\" width=\"" << num(kSize) << "\" height=\""
      << num(kSize + kFooter) << "\" role=\"img\" aria-label=\""
      << xml_escape(title.empty() ? std::string_view("Tres en Raya") : title) << "\">\n";
    o << "  <rect width=\"" << num(kSize) << "\" height=\"" << num(kSize + kFooter)
      << "\" rx=\"18\" fill=\"#0b0f0d\"/>\n";
    o << "  <rect x=\"1\" y=\"1\" width=\"" << num(kSize - 2) << "\" height=\"" << num(kSize - 2)
      << "\" rx=\"17\" fill=\"none\" stroke=\"#22332c\" stroke-width=\"2\"/>\n";

    // Casillas.
    for (int i = 0; i < n * n; ++i) {
        const double x = kMargin + static_cast<double>(i % n) * cell + gap * 0.5;
        const double y = kMargin + static_cast<double>(i / n) * cell + gap * 0.5;
        const double lado = cell - gap;
        o << "  <rect x=\"" << num(x) << "\" y=\"" << num(y) << "\" width=\"" << num(lado)
          << "\" height=\"" << num(lado) << "\" rx=\"" << num(lado * 0.16)
          << "\" fill=\"#111a16\" stroke=\"#24352d\" stroke-width=\"1.5\"/>\n";
    }

    // Fichas: la X son dos trazos y la O un círculo (vectores puros).
    for (int i = 0; i < n * n; ++i) {
        const domain::Player p = board.at(i);
        if (p != domain::PLAYER_X && p != domain::PLAYER_O) continue;
        const double cx = kMargin + static_cast<double>(i % n) * cell + cell * 0.5;
        const double cy = kMargin + static_cast<double>(i / n) * cell + cell * 0.5;
        const char* color = (p == domain::PLAYER_X) ? "#a3e635" : "#4cc9f0";
        if (p == domain::PLAYER_X) {
            o << "  <path d=\"M " << num(cx - mark) << " " << num(cy - mark) << " L " << num(cx + mark)
              << " " << num(cy + mark) << " M " << num(cx + mark) << " " << num(cy - mark) << " L "
              << num(cx - mark) << " " << num(cy + mark) << "\" fill=\"none\" stroke=\"" << color
              << "\" stroke-width=\"" << num(stroke) << "\" stroke-linecap=\"round\"/>\n";
        } else {
            o << "  <circle cx=\"" << num(cx) << "\" cy=\"" << num(cy) << "\" r=\"" << num(radio)
              << "\" fill=\"none\" stroke=\"" << color << "\" stroke-width=\"" << num(stroke)
              << "\"/>\n";
        }
    }

    // Pie: título y subtítulo (opcionales).
    if (!title.empty()) {
        o << "  <text x=\"" << num(kSize * 0.5) << "\" y=\"" << num(kSize + 30)
          << "\" text-anchor=\"middle\" font-family=\"monospace\" font-size=\"20\" fill=\"#cfe3d6\">"
          << xml_escape(title) << "</text>\n";
    }
    if (!caption.empty()) {
        o << "  <text x=\"" << num(kSize * 0.5) << "\" y=\"" << num(kSize + 56)
          << "\" text-anchor=\"middle\" font-family=\"monospace\" font-size=\"14\" fill=\"#7d9488\">"
          << xml_escape(caption) << "</text>\n";
    }
    o << "</svg>\n";
    return o.str();
}

}  // namespace record