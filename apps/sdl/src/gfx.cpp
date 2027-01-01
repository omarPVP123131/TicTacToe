// ============================================================================
//  gfx.cpp — implementación de gfx.hpp.
// ============================================================================
#include "gfx.hpp"

#include "font.hpp"

#include <algorithm>
#include <cmath>

namespace gfx {

namespace {

constexpr float kPi = 3.14159265358979f;

// Mezcla lineal de dos colores (evita depender de ui.hpp en esta unidad).
SDL_Color mix_color(SDL_Color a, SDL_Color b, float t) {
    const auto lerp = [t](int x, int y) { return static_cast<Uint8>(x + (y - x) * t); };
    return {lerp(a.r, b.r), lerp(a.g, b.g), lerp(a.b, b.b), lerp(a.a, b.a)};
}

// Añade un círculo (abanico de triángulos) al lote.
void circle_fan(Canvas& cv, float cx, float cy, float r, SDL_Color c, int segments) {
    const int base = static_cast<int>(cv.verts.size());
    cv.vertex(cx, cy, c);
    for (int i = 0; i < segments; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(segments);
        cv.vertex(cx + r * std::cos(a), cy + r * std::sin(a), c);
    }
    for (int i = 0; i < segments; ++i) {
        cv.idx.push_back(base);
        cv.idx.push_back(base + 1 + i);
        cv.idx.push_back(base + 1 + (i + 1) % segments);
    }
}

// Genera los puntos de un rectángulo redondeado (recorrido antihorario).
void rounded_path(float x, float y, float w, float h, float radius, int seg, float* out,
                  int& count) {
    radius = std::min(radius, std::min(w, h) / 2.0f);
    count = 0;
    struct Corner {
        float cx, cy, a0;
    };
    const Corner corners[4] = {
        {x + w - radius, y + radius, -kPi / 2.0f},            // arriba-derecha
        {x + w - radius, y + h - radius, 0.0f},               // abajo-derecha
        {x + radius, y + h - radius, kPi / 2.0f},             // abajo-izquierda
        {x + radius, y + radius, kPi},                        // arriba-izquierda
    };
    for (const Corner& c : corners) {
        for (int i = 0; i <= seg; ++i) {
            const float a = c.a0 + (kPi / 2.0f) * static_cast<float>(i) / static_cast<float>(seg);
            out[count * 2 + 0] = c.cx + radius * std::cos(a);
            out[count * 2 + 1] = c.cy + radius * std::sin(a);
            ++count;
        }
    }
}

}  // namespace

void Canvas::begin() {
    verts.clear();
    idx.clear();
}

void Canvas::vertex(float x, float y, SDL_Color c) {
    SDL_Vertex v;
    v.position.x = x * scale;
    v.position.y = y * scale;
    v.color = c;
    v.tex_coord.x = 0.0f;
    v.tex_coord.y = 0.0f;
    verts.push_back(v);
}

void Canvas::add_tri(int a, int b, int c) {
    idx.push_back(a);
    idx.push_back(b);
    idx.push_back(c);
}

void Canvas::flush() {
    if (verts.empty() || idx.empty()) return;
    SDL_RenderGeometry(renderer, nullptr, verts.data(), static_cast<int>(verts.size()),
                       idx.data(), static_cast<int>(idx.size()));
    verts.clear();
    idx.clear();
}

// --- Primitivas ----------------------------------------------------------------
void Canvas::quad(float x, float y, float w, float h, SDL_Color c) {
    const int b = static_cast<int>(verts.size());
    vertex(x, y, c);
    vertex(x + w, y, c);
    vertex(x + w, y + h, c);
    vertex(x, y + h, c);
    add_tri(b, b + 1, b + 2);
    add_tri(b, b + 2, b + 3);
}

void Canvas::gradient_rect(float x, float y, float w, float h, SDL_Color top,
                           SDL_Color bottom) {
    const int b = static_cast<int>(verts.size());
    vertex(x, y, top);
    vertex(x + w, y, top);
    vertex(x + w, y + h, bottom);
    vertex(x, y + h, bottom);
    add_tri(b, b + 1, b + 2);
    add_tri(b, b + 2, b + 3);
}

void Canvas::round_rect(float x, float y, float w, float h, float radius, SDL_Color c) {
    constexpr int kSeg = 6;
    float pts[4 * (kSeg + 1) * 2];
    int count = 0;
    rounded_path(x, y, w, h, radius, kSeg, pts, count);
    const int base = static_cast<int>(verts.size());
    vertex(x + w / 2.0f, y + h / 2.0f, c);  // centro del abanico
    for (int i = 0; i < count; ++i) {
        vertex(pts[i * 2], pts[i * 2 + 1], c);
    }
    for (int i = 0; i < count; ++i) {
        add_tri(base, base + 1 + i, base + 1 + (i + 1) % count);
    }
}

void Canvas::round_rect_ring(float x, float y, float w, float h, float radius, float width,
                             SDL_Color c) {
    constexpr int kSeg = 6;
    float outer[4 * (kSeg + 1) * 2];
    float inner[4 * (kSeg + 1) * 2];
    int count = 0;
    rounded_path(x, y, w, h, radius, kSeg, outer, count);
    rounded_path(x + width, y + width, w - 2 * width, h - 2 * width,
                 std::max(0.0f, radius - width), kSeg, inner, count);
    const int base = static_cast<int>(verts.size());
    for (int i = 0; i < count; ++i) {
        vertex(outer[i * 2], outer[i * 2 + 1], c);
        vertex(inner[i * 2], inner[i * 2 + 1], c);
    }
    for (int i = 0; i < count; ++i) {
        const int o0 = base + i * 2;
        const int i0 = base + i * 2 + 1;
        const int o1 = base + ((i + 1) % count) * 2;
        const int i1 = base + ((i + 1) % count) * 2 + 1;
        add_tri(o0, o1, i1);
        add_tri(o0, i1, i0);
    }
}

void Canvas::add_circle_fan(float cx, float cy, float r, SDL_Color c, int segments) {
    circle_fan(*this, cx, cy, r, c, segments);
}

void Canvas::circle(float cx, float cy, float r, SDL_Color c) {
    circle_fan(*this, cx, cy, r, c, 24);
}

void Canvas::ring(float cx, float cy, float r, float width, SDL_Color c) {
    constexpr int kSegments = 48;
    const float inner = std::max(0.0f, r - width);
    const int base = static_cast<int>(verts.size());
    for (int i = 0; i < kSegments; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(kSegments);
        vertex(cx + r * std::cos(a), cy + r * std::sin(a), c);
        vertex(cx + inner * std::cos(a), cy + inner * std::sin(a), c);
    }
    for (int i = 0; i < kSegments; ++i) {
        const int o0 = base + i * 2;
        const int i0 = base + i * 2 + 1;
        const int o1 = base + ((i + 1) % kSegments) * 2;
        const int i1 = base + ((i + 1) % kSegments) * 2 + 1;
        add_tri(o0, o1, i1);
        add_tri(o0, i1, i0);
    }
}

void Canvas::soft_circle(float cx, float cy, float r, SDL_Color c, Uint8 alpha) {
    // Halo radial: centro con alfa, borde transparente. Es un degradado
    // radial hecho con un abanico de vértices (sin texturas).
    constexpr int kSegments = 32;
    const int base = static_cast<int>(verts.size());
    SDL_Color center = c;
    center.a = alpha;
    SDL_Color edge = c;
    edge.a = 0;
    vertex(cx, cy, center);
    for (int i = 0; i < kSegments; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / static_cast<float>(kSegments);
        vertex(cx + r * std::cos(a), cy + r * std::sin(a), edge);
    }
    for (int i = 0; i < kSegments; ++i) {
        add_tri(base, base + 1 + i, base + 1 + (i + 1) % kSegments);
    }
}

void Canvas::add_polyline_geometry(const float* pts, int count, float width, bool closed,
                                   SDL_Color c, SDL_Color top, SDL_Color bottom,
                                   float grad_y0, float grad_h, bool gradient) {
    const auto color_at = [&](float y) -> SDL_Color {
        if (!gradient) return c;
        float t = grad_h > 0.001f ? (y - grad_y0) / grad_h : 0.0f;
        t = std::min(1.0f, std::max(0.0f, t));
        return mix_color(top, bottom, t);
    };
    const float half = width / 2.0f;
    const int segments = closed ? count : count - 1;
    for (int s = 0; s < segments; ++s) {
        const int a = s;
        const int b = (s + 1) % count;
        const float x0 = pts[a * 2];
        const float y0 = pts[a * 2 + 1];
        const float x1 = pts[b * 2];
        const float y1 = pts[b * 2 + 1];
        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len < 0.0001f) continue;
        const float nx = -dy / len * half;
        const float ny = dx / len * half;
        const SDL_Color c0 = color_at(y0);
        const SDL_Color c1 = color_at(y1);
        const int base = static_cast<int>(verts.size());
        vertex(x0 + nx, y0 + ny, c0);
        vertex(x1 + nx, y1 + ny, c1);
        vertex(x1 - nx, y1 - ny, c1);
        vertex(x0 - nx, y0 - ny, c0);
        add_tri(base, base + 1, base + 2);
        add_tri(base, base + 2, base + 3);
    }
    // Círculo en cada vértice: redondea las uniones y los extremos.
    const int cap_segments = 10;
    for (int i = 0; i < count; ++i) {
        const float px = pts[i * 2];
        const float py = pts[i * 2 + 1];
        const SDL_Color cc = color_at(py);
        const int base = static_cast<int>(verts.size());
        vertex(px, py, cc);
        for (int k = 0; k < cap_segments; ++k) {
            const float a = 2.0f * kPi * static_cast<float>(k) / static_cast<float>(cap_segments);
            vertex(px + half * std::cos(a), py + half * std::sin(a), cc);
        }
        for (int k = 0; k < cap_segments; ++k) {
            add_tri(base, base + 1 + k, base + 1 + (k + 1) % cap_segments);
        }
    }
}

void Canvas::polyline(const float* pts, int count, float width, SDL_Color c, bool closed) {
    if (count < 2) return;
    add_polyline_geometry(pts, count, width, closed, c, c, c, 0.0f, 1.0f, false);
}

void Canvas::capsule(float x1, float y1, float x2, float y2, float width, SDL_Color c) {
    const float pts[4] = {x1, y1, x2, y2};
    add_polyline_geometry(pts, 2, width, false, c, c, c, 0.0f, 1.0f, false);
}

void Canvas::arc(float cx, float cy, float r, float width, float a0, float a1, SDL_Color c) {
    constexpr int kSteps = 24;
    float pts[(kSteps + 1) * 2];
    int count = 0;
    for (int i = 0; i <= kSteps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(kSteps);
        const float a = a0 + (a1 - a0) * t;
        pts[count * 2 + 0] = cx + r * std::cos(a);
        pts[count * 2 + 1] = cy + r * std::sin(a);
        ++count;
    }
    add_polyline_geometry(pts, count, width, false, c, c, c, 0.0f, 1.0f, false);
}

// --- Efectos ---------------------------------------------------------------------
void Canvas::sparkle(float cx, float cy, float r, SDL_Color c, Uint8 alpha) {
    // Destello de 4 puntas: abanico de 8 vértices alternando radio exterior (las
    // puntas, en los ejes) e interior (los valles, en las diagonales). El centro
    // lleva el alfa pedido y las puntas se desvanecen, así que se ve un brillo
    // suave sin texturas ni blur.
    constexpr int kOuter = 4;
    const int base = static_cast<int>(verts.size());
    SDL_Color center = c;
    center.a = alpha;
    vertex(cx, cy, center);
    for (int i = 0; i < kOuter * 2; ++i) {
        const bool tip = (i % 2) == 0;
        const float a = kPi * 0.25f * static_cast<float>(i);
        const float rr = tip ? r : r * 0.30f;
        SDL_Color edge = c;
        edge.a = tip ? static_cast<Uint8>(alpha / 4) : static_cast<Uint8>(alpha / 2);
        vertex(cx + rr * std::cos(a), cy + rr * std::sin(a), edge);
    }
    for (int i = 0; i < kOuter * 2; ++i) {
        add_tri(base, base + 1 + i, base + 1 + (i + 1) % (kOuter * 2));
    }
}

void Canvas::star(float cx, float cy, float r_out, float r_in, int points, SDL_Color c) {
    const int n = std::max(3, points) * 2;
    const int base = static_cast<int>(verts.size());
    vertex(cx, cy, c);
    for (int i = 0; i < n; ++i) {
        const float a = kPi * 0.5f + 2.0f * kPi * static_cast<float>(i) / static_cast<float>(n);
        const float rr = (i % 2 == 0) ? r_out : r_in;
        vertex(cx + rr * std::cos(a), cy + rr * std::sin(a), c);
    }
    for (int i = 0; i < n; ++i) {
        add_tri(base, base + 1 + i, base + 1 + (i + 1) % n);
    }
}

void Canvas::glow_round_rect(float x, float y, float w, float h, float radius, float spread,
                             SDL_Color c, Uint8 alpha) {
    // Halo exterior: tres anillos redondeados concéntricos con alfa decreciente
    // (igual que soft_shadow, pero con el color del acento en vez de negro).
    if (alpha == 0 || spread <= 0.0f) return;
    for (int i = 3; i >= 1; --i) {
        const float grow = spread * static_cast<float>(i) / 3.0f;
        SDL_Color col = c;
        col.a = static_cast<Uint8>(alpha / 4);
        round_rect_ring(x - grow, y - grow, w + 2 * grow, h + 2 * grow, radius + grow, grow,
                        col);
    }
}

void Canvas::soft_shadow(float x, float y, float w, float h, float radius, float spread,
                         Uint8 alpha) {
    // Sombra "suave" por capas: 3 rectángulos redondeados concéntricos con
    // alfa decreciente (sin blur real, pero se ve suave a tamaño de pantalla).
    for (int i = 3; i >= 1; --i) {
        const float grow = spread * static_cast<float>(i) / 3.0f;
        SDL_Color c = {0, 0, 0, static_cast<Uint8>(alpha / 4)};
        round_rect(x - grow, y - grow + spread * 0.6f, w + 2 * grow, h + 2 * grow,
                   radius + grow, c);
    }
}

// --- Texto -----------------------------------------------------------------------
void Canvas::text(std::string_view s, float x, float y, float px, SDL_Color c, int align,
                  float tracking) {
    const float ts = font::scale_for(px);  // «texto grande»: el texto crece, las cajas no
    px *= ts;
    tracking *= ts;
    const float unit = px * font::kUnitsPerPx;
    const float width = font::text_width_raw(s, px, tracking);
    float cursor = x;
    if (align == kCenter) cursor = x - width / 2.0f;
    else if (align == kRight) cursor = x - width;

    const float stroke = std::max(0.8f, px * 0.135f);
    std::size_t i = 0;
    while (i < s.size()) {
        const char32_t cp = font::next_codepoint(s, i);
        const font::Glyph& g = font::glyph_for(cp);
        for (const font::Stroke& st : g.strokes) {
            if (st.empty()) continue;
            float pts[64 * 2];
            const int n = std::min<int>(static_cast<int>(st.size()), 64);
            for (int k = 0; k < n; ++k) {
                pts[k * 2 + 0] = cursor + st[static_cast<std::size_t>(k)][0] * unit;
                pts[k * 2 + 1] = y + st[static_cast<std::size_t>(k)][1] * unit;
            }
            add_polyline_geometry(pts, n, stroke, false, c, c, c, 0.0f, 1.0f, false);
        }
        cursor += g.advance * unit + tracking;
    }
}

void Canvas::text_gradient(std::string_view s, float x, float y, float px, SDL_Color top,
                           SDL_Color bottom, int align, float tracking) {
    const float ts = font::scale_for(px);  // «texto grande»: el texto crece, las cajas no
    px *= ts;
    tracking *= ts;
    const float unit = px * font::kUnitsPerPx;
    const float width = font::text_width_raw(s, px, tracking);
    float cursor = x;
    if (align == kCenter) cursor = x - width / 2.0f;
    else if (align == kRight) cursor = x - width;

    const float stroke = std::max(0.8f, px * 0.135f);
    std::size_t i = 0;
    while (i < s.size()) {
        const char32_t cp = font::next_codepoint(s, i);
        const font::Glyph& g = font::glyph_for(cp);
        for (const font::Stroke& st : g.strokes) {
            if (st.empty()) continue;
            float pts[64 * 2];
            const int n = std::min<int>(static_cast<int>(st.size()), 64);
            for (int k = 0; k < n; ++k) {
                pts[k * 2 + 0] = cursor + st[static_cast<std::size_t>(k)][0] * unit;
                pts[k * 2 + 1] = y + st[static_cast<std::size_t>(k)][1] * unit;
            }
            add_polyline_geometry(pts, n, stroke, false, top, top, bottom, y, px, true);
        }
        cursor += g.advance * unit + tracking;
    }
}

void Canvas::text_shadow(std::string_view s, float x, float y, float px, SDL_Color c, int align,
                         float dx, float dy, Uint8 alpha) {
    SDL_Color sh = {0, 0, 0, alpha};
    text(s, x + dx, y + dy, px, sh, align);
    text(s, x, y, px, c, align);
}

// --- Iconos ---------------------------------------------------------------------
namespace {

// Dibuja un icono en coordenadas normalizadas [-1, 1] × [-1, 1].
void icon_line(Canvas& cv, const float* pts, int n, float cx, float cy, float half,
               float stroke, SDL_Color c, bool closed = false) {
    float out[64 * 2];
    const int count = std::min(n, 64);
    for (int i = 0; i < count; ++i) {
        out[i * 2 + 0] = cx + pts[i * 2 + 0] * half;
        out[i * 2 + 1] = cy + pts[i * 2 + 1] * half;
    }
    cv.polyline(out, count, stroke, c, closed);
}

void icon_dot(Canvas& cv, float x, float y, float cx, float cy, float half, float stroke,
              SDL_Color c) {
    cv.circle(cx + x * half, cy + y * half, stroke * 0.62f, c);
}

void icon_arc(Canvas& cv, float cx, float cy, float r, float a0, float a1, float half,
              float stroke, SDL_Color c) {
    cv.arc(cx, cy, r * half, stroke, a0, a1, c);
}

}  // namespace

void icon(Canvas& cv, Icon id, float cx, float cy, float size, SDL_Color c, float stroke) {
    const float half = size / 2.0f;
    const float lw = stroke;

    switch (id) {
        case Icon::Ai: {
            // Chip/robot: cuerpo redondeado (contorno), ojos y antena.
            cv.round_rect_ring(cx - half * 0.82f, cy - half * 0.58f, half * 1.64f, half * 1.34f,
                               half * 0.3f, lw, c);
            icon_dot(cv, -0.3f, -0.02f, cx, cy, half, lw * 1.25f, c);
            icon_dot(cv, 0.3f, -0.02f, cx, cy, half, lw * 1.25f, c);
            const float antenna[4] = {0.0f, -0.6f, 0.0f, -0.9f};
            icon_line(cv, antenna, 2, cx, cy, half, lw, c);
            icon_dot(cv, 0.0f, -0.96f, cx, cy, half, lw * 1.05f, c);
            break;
        }
        case Icon::Players: {
            // Dos personas: dos cabezas y dos hombros (arcos).
            cv.circle(cx - half * 0.34f, cy - half * 0.3f, half * 0.26f, c);
            cv.circle(cx + half * 0.34f, cy - half * 0.3f, half * 0.26f, c);
            const float sh1[4] = {-0.72f, 0.72f, -0.3f, 0.18f};
            icon_line(cv, sh1, 2, cx, cy, half, lw, c);
            const float sh2[4] = {0.72f, 0.72f, 0.3f, 0.18f};
            icon_line(cv, sh2, 2, cx, cy, half, lw, c);
            icon_arc(cv, cx - half * 0.34f, cy + half * 0.5f, half * 0.5f, kPi, 2.0f * kPi, 1.0f,
                     lw, c);
            icon_arc(cv, cx + half * 0.34f, cy + half * 0.5f, half * 0.5f, kPi, 2.0f * kPi, 1.0f,
                     lw, c);
            break;
        }
        case Icon::Online: {
            // Globo: círculo + meridianos + paralelo.
            cv.ring(cx, cy, half * 0.82f, lw, c);
            cv.ring(cx, cy, half * 0.36f, lw * 0.85f, c);  // meridiano (círculo pequeño)
            const float eq[4] = {-0.82f, 0.0f, 0.82f, 0.0f};
            icon_line(cv, eq, 2, cx, cy, half, lw * 0.85f, c);
            icon_arc(cv, cx, cy, half * 0.6f, kPi * 1.12f, kPi * 1.88f, 1.0f, lw * 0.8f, c);
            icon_arc(cv, cx, cy, half * 0.6f, kPi * 0.12f, kPi * 0.88f, 1.0f, lw * 0.8f, c);
            break;
        }
        case Icon::Undo: {
            // Flecha curva hacia la izquierda.
            const float shaft[4] = {-0.62f, 0.1f, 0.34f, 0.1f};
            icon_line(cv, shaft, 2, cx, cy, half, lw, c);
            icon_arc(cv, cx + half * 0.1f, cy - half * 0.1f, half * 0.55f, -kPi / 2.0f,
                     kPi / 2.0f, 1.0f, lw, c);
            const float head1[4] = {-0.62f, 0.1f, -0.28f, -0.26f};
            icon_line(cv, head1, 2, cx, cy, half, lw, c);
            const float head2[4] = {-0.62f, 0.1f, -0.28f, 0.44f};
            icon_line(cv, head2, 2, cx, cy, half, lw, c);
            break;
        }
        case Icon::New: {
            const float h[4] = {-0.72f, 0.0f, 0.72f, 0.0f};
            const float v[4] = {0.0f, -0.72f, 0.0f, 0.72f};
            icon_line(cv, h, 2, cx, cy, half, lw, c);
            icon_line(cv, v, 2, cx, cy, half, lw, c);
            break;
        }
        case Icon::Menu: {
            for (int i = -1; i <= 1; ++i) {
                const float line[4] = {-0.72f, static_cast<float>(i) * 0.5f,
                                       0.72f, static_cast<float>(i) * 0.5f};
                icon_line(cv, line, 2, cx, cy, half, lw, c);
            }
            break;
        }
        case Icon::Settings: {
            // Tres deslizadores con perilla.
            for (int i = -1; i <= 1; ++i) {
                const float y = static_cast<float>(i) * 0.55f;
                const float line[4] = {-0.8f, y, 0.8f, y};
                icon_line(cv, line, 2, cx, cy, half, lw * 0.85f, c);
                const float knob_x = (i == 0) ? 0.3f : (i == 1 ? -0.32f : 0.1f);
                cv.circle(cx + knob_x * half, cy + y * half, lw * 1.15f, c);
            }
            break;
        }
        case Icon::Stats: {
            const float w = half * 0.28f;
            const float x0 = -0.66f;
            const float heights[3] = {0.62f, 1.0f, 0.42f};
            for (int i = 0; i < 3; ++i) {
                const float bx = cx + (x0 + i * 0.52f) * half;
                const float bh = heights[i] * half * 1.3f;
                cv.round_rect(bx - w / 2.0f, cy + half * 0.72f - bh, w, bh, w * 0.45f, c);
            }
            break;
        }
        case Icon::SoundOn: {
            const float sp[8] = {-0.62f, -0.24f, -0.28f, -0.24f, 0.1f, -0.62f,
                                 0.1f, 0.62f};
            icon_line(cv, sp, 3, cx, cy, half, lw, c, false);
            // altavoz (cuerpo)
            const float body[6] = {-0.62f, -0.24f, -0.62f, 0.24f, 0.1f, 0.62f};
            icon_line(cv, body, 3, cx, cy, half, lw, c, false);
            icon_arc(cv, cx + half * 0.16f, cy, half * 0.42f, -kPi / 3.2f, kPi / 3.2f, 1.0f, lw,
                     c);
            icon_arc(cv, cx + half * 0.16f, cy, half * 0.72f, -kPi / 3.4f, kPi / 3.4f, 1.0f, lw,
                     c);
            break;
        }
        case Icon::SoundOff: {
            const float sp[4] = {-0.62f, -0.24f, -0.28f, -0.24f};
            icon_line(cv, sp, 2, cx, cy, half, lw, c);
            const float body[4] = {-0.28f, -0.24f, 0.1f, -0.62f};
            icon_line(cv, body, 2, cx, cy, half, lw, c);
            const float body2[4] = {0.1f, -0.62f, 0.1f, 0.62f};
            icon_line(cv, body2, 2, cx, cy, half, lw, c);
            const float body3[4] = {0.1f, 0.62f, -0.28f, 0.24f};
            icon_line(cv, body3, 2, cx, cy, half, lw, c);
            const float body4[4] = {-0.28f, 0.24f, -0.62f, 0.24f};
            icon_line(cv, body4, 2, cx, cy, half, lw, c);
            const float x1[4] = {0.42f, -0.4f, 0.92f, 0.4f};
            icon_line(cv, x1, 2, cx, cy, half, lw, c);
            const float x2[4] = {0.92f, -0.4f, 0.42f, 0.4f};
            icon_line(cv, x2, 2, cx, cy, half, lw, c);
            break;
        }
        case Icon::Back: {
            const float shaft[4] = {-0.7f, 0.0f, 0.66f, 0.0f};
            icon_line(cv, shaft, 2, cx, cy, half, lw, c);
            const float h1[4] = {-0.7f, 0.0f, -0.24f, -0.46f};
            icon_line(cv, h1, 2, cx, cy, half, lw, c);
            const float h2[4] = {-0.7f, 0.0f, -0.24f, 0.46f};
            icon_line(cv, h2, 2, cx, cy, half, lw, c);
            break;
        }
        case Icon::Trophy: {
            const float cup[8] = {-0.42f, -0.66f, 0.42f, -0.66f, 0.42f, -0.1f,
                                  0.0f, 0.34f};
            icon_line(cv, cup, 3, cx, cy, half, lw, c);
            const float cup2[6] = {-0.42f, -0.66f, -0.42f, -0.1f, 0.0f, 0.34f};
            icon_line(cv, cup2, 3, cx, cy, half, lw, c);
            const float stem[4] = {0.0f, 0.34f, 0.0f, 0.66f};
            icon_line(cv, stem, 2, cx, cy, half, lw, c);
            const float base[4] = {-0.42f, 0.72f, 0.42f, 0.72f};
            icon_line(cv, base, 2, cx, cy, half, lw, c);
            icon_arc(cv, cx - half * 0.44f, cy - half * 0.42f, half * 0.24f, kPi / 2.0f,
                     kPi * 1.5f, 1.0f, lw * 0.85f, c);
            icon_arc(cv, cx + half * 0.44f, cy - half * 0.42f, half * 0.24f, -kPi / 2.0f,
                     kPi / 2.0f, 1.0f, lw * 0.85f, c);
            break;
        }
        case Icon::Grid: {
            for (int i = -1; i <= 1; ++i) {
                const float v[4] = {static_cast<float>(i) * 0.55f, -0.75f,
                                    static_cast<float>(i) * 0.55f, 0.75f};
                icon_line(cv, v, 2, cx, cy, half, lw, c);
                const float h[4] = {-0.75f, static_cast<float>(i) * 0.55f,
                                    0.75f, static_cast<float>(i) * 0.55f};
                icon_line(cv, h, 2, cx, cy, half, lw, c);
            }
            break;
        }
        case Icon::Play: {
            // Triángulo hacia la derecha (contorno).
            const float tri[6] = {-0.34f, -0.56f, 0.6f, 0.0f, -0.34f, 0.56f};
            icon_line(cv, tri, 3, cx, cy, half, lw, c, true);
            break;
        }
        case Icon::Pause: {
            const float b1[4] = {-0.34f, -0.56f, -0.34f, 0.56f};
            const float b2[4] = {0.34f, -0.56f, 0.34f, 0.56f};
            icon_line(cv, b1, 2, cx, cy, half, lw * 1.5f, c);
            icon_line(cv, b2, 2, cx, cy, half, lw * 1.5f, c);
            break;
        }
        case Icon::Prev: {
            // Barra + triángulo hacia la izquierda.
            const float bar[4] = {-0.6f, -0.56f, -0.6f, 0.56f};
            icon_line(cv, bar, 2, cx, cy, half, lw, c);
            const float tri[6] = {0.56f, -0.56f, 0.56f, 0.56f, -0.12f, 0.0f};
            icon_line(cv, tri, 3, cx, cy, half, lw, c, true);
            break;
        }
        case Icon::Next: {
            const float bar[4] = {0.6f, -0.56f, 0.6f, 0.56f};
            icon_line(cv, bar, 2, cx, cy, half, lw, c);
            const float tri[6] = {-0.56f, -0.56f, -0.56f, 0.56f, 0.12f, 0.0f};
            icon_line(cv, tri, 3, cx, cy, half, lw, c, true);
            break;
        }
        case Icon::Calendar: {
            // Calendario: marco redondeado, anillas y un día marcado.
            cv.round_rect_ring(cx - half * 0.74f, cy - half * 0.56f, half * 1.48f,
                               half * 1.28f, half * 0.22f, lw, c);
            const float top[4] = {-0.74f, -0.16f, 0.74f, -0.16f};
            icon_line(cv, top, 2, cx, cy, half, lw, c);
            const float r1[4] = {-0.36f, -0.82f, -0.36f, -0.5f};
            const float r2[4] = {0.36f, -0.82f, 0.36f, -0.5f};
            icon_line(cv, r1, 2, cx, cy, half, lw, c);
            icon_line(cv, r2, 2, cx, cy, half, lw, c);
            cv.circle(cx, cy + half * 0.26f, half * 0.2f, c);
            break;
        }
        case Icon::Help: {
            // Signo de interrogación dentro de un aro.
            cv.ring(cx, cy, half * 0.86f, lw * 0.85f, c);
            const float hook[10] = {-0.2f, -0.32f, 0.16f, -0.36f, 0.24f, -0.08f,
                                    0.0f, 0.06f,  0.0f, 0.24f};
            icon_line(cv, hook, 5, cx, cy, half, lw, c);
            icon_dot(cv, 0.0f, 0.46f, cx, cy, half, lw * 1.1f, c);
            break;
        }
        case Icon::Eye: {
            // Ojo: contorno de almendra y pupila.
            const float eye[8] = {-0.82f, 0.0f, -0.36f, -0.5f, 0.36f, -0.5f,
                                  0.82f, 0.0f};
            icon_line(cv, eye, 3, cx, cy, half, lw, c);
            const float eye2[8] = {0.82f, 0.0f, 0.36f, 0.5f, -0.36f, 0.5f,
                                   -0.82f, 0.0f};
            icon_line(cv, eye2, 3, cx, cy, half, lw, c);
            cv.circle(cx, cy, half * 0.26f, c);
            break;
        }
        case Icon::Puzzle: {
            // Bombilla: bulbo, casquillo y dos rayos.
            cv.ring(cx, cy - half * 0.12f, half * 0.46f, lw, c);
            const float base[4] = {-0.26f, 0.5f, 0.26f, 0.5f};
            icon_line(cv, base, 2, cx, cy, half, lw, c);
            const float base2[4] = {-0.16f, 0.72f, 0.16f, 0.72f};
            icon_line(cv, base2, 2, cx, cy, half, lw, c);
            const float ray1[4] = {-0.66f, -0.66f, -0.46f, -0.46f};
            icon_line(cv, ray1, 2, cx, cy, half, lw, c);
            const float ray2[4] = {0.66f, -0.66f, 0.46f, -0.46f};
            icon_line(cv, ray2, 2, cx, cy, half, lw, c);
            break;
        }
        case Icon::Share: {
            // Tres nodos unidos: compartir.
            cv.circle(cx - half * 0.58f, cy, half * 0.2f, c);
            cv.circle(cx + half * 0.56f, cy - half * 0.5f, half * 0.2f, c);
            cv.circle(cx + half * 0.56f, cy + half * 0.5f, half * 0.2f, c);
            const float l1[4] = {-0.44f, -0.08f, 0.42f, -0.42f};
            icon_line(cv, l1, 2, cx, cy, half, lw * 0.8f, c);
            const float l2[4] = {-0.44f, 0.08f, 0.42f, 0.42f};
            icon_line(cv, l2, 2, cx, cy, half, lw * 0.8f, c);
            break;
        }
        case Icon::Trash: {
            // Papelera: tapa, asa y cuerpo con dos rayas.
            const float lid[4] = {-0.68f, -0.42f, 0.68f, -0.42f};
            icon_line(cv, lid, 2, cx, cy, half, lw, c);
            const float handle[4] = {-0.24f, -0.42f, -0.24f, -0.66f};
            icon_line(cv, handle, 2, cx, cy, half, lw, c);
            const float handle2[4] = {-0.24f, -0.66f, 0.24f, -0.66f};
            icon_line(cv, handle2, 2, cx, cy, half, lw, c);
            const float handle3[4] = {0.24f, -0.66f, 0.24f, -0.42f};
            icon_line(cv, handle3, 2, cx, cy, half, lw, c);
            const float side_l[4] = {-0.5f, -0.26f, -0.4f, 0.68f};
            icon_line(cv, side_l, 2, cx, cy, half, lw, c);
            const float side_r[4] = {0.5f, -0.26f, 0.4f, 0.68f};
            icon_line(cv, side_r, 2, cx, cy, half, lw, c);
            const float bottom[4] = {-0.4f, 0.68f, 0.4f, 0.68f};
            icon_line(cv, bottom, 2, cx, cy, half, lw, c);
            const float rib1[4] = {-0.16f, -0.12f, -0.14f, 0.42f};
            icon_line(cv, rib1, 2, cx, cy, half, lw * 0.8f, c);
            const float rib2[4] = {0.16f, -0.12f, 0.14f, 0.42f};
            icon_line(cv, rib2, 2, cx, cy, half, lw * 0.8f, c);
            break;
        }
    }
}

}  // namespace gfx