#include "font.hpp"

namespace font {

namespace {

// Escala global de texto (ajuste «texto grande»). 1.0 = tamaño normal.
float g_scale = 1.0f;

struct Entry {
    char32_t ch;
    Glyph glyph;
};

// Construye un trazo a partir de una lista plana x0,y0,x1,y1,...
Stroke S(std::initializer_list<float> xy) {
    Stroke out;
    out.reserve(xy.size() / 2);
    for (auto it = xy.begin(); it != xy.end(); it += 2) {
        out.push_back({*it, *(it + 1)});
    }
    return out;
}

Entry E(char32_t ch, float advance, std::vector<Stroke> strokes) {
    Entry e;
    e.ch = ch;
    e.glyph.advance = advance;
    e.glyph.strokes = std::move(strokes);
    return e;
}

const std::vector<Entry>& table() {
    static const std::vector<Entry> t = {
        // --- Mayúsculas ---
        E(U'A', 5.0f, {S({0, 6, 2, 0, 4, 6}), S({0.95f, 4.15f, 3.05f, 4.15f})}),
        E(U'B', 4.8f, {S({0, 0, 0, 6}),
                       S({0, 0, 2.6f, 0, 3.7f, 0.9f, 3.7f, 2.1f, 2.6f, 3, 0, 3}),
                       S({2.6f, 3, 3.9f, 3.8f, 3.9f, 5.1f, 2.8f, 6, 0, 6})}),
        E(U'C', 4.8f, {S({4, 1.1f, 3.1f, 0, 1.3f, 0, 0.2f, 1.1f, 0.2f, 4.9f, 1.3f, 6, 3.1f, 6, 4, 4.9f})}),
        E(U'D', 4.8f, {S({0, 0, 0, 6}),
                       S({0, 0, 2.2f, 0, 3.9f, 1.4f, 3.9f, 4.6f, 2.2f, 6, 0, 6})}),
        E(U'E', 4.4f, {S({4, 0, 0, 0, 0, 6, 4, 6}), S({0, 3, 3, 3})}),
        E(U'F', 4.2f, {S({4, 0, 0, 0, 0, 6}), S({0, 3, 3, 3})}),
        E(U'G', 4.9f, {S({4, 1.1f, 3.1f, 0, 1.3f, 0, 0.2f, 1.1f, 0.2f, 4.9f, 1.3f, 6, 3.1f, 6, 4, 4.9f,
                         4, 3.3f, 2.3f, 3.3f})}),
        E(U'H', 4.8f, {S({0, 0, 0, 6}), S({4, 0, 4, 6}), S({0, 3, 4, 3})}),
        E(U'I', 2.2f, {S({1.1f, 0, 1.1f, 6})}),
        E(U'J', 4.2f, {S({3.6f, 0, 3.6f, 4.9f, 2.7f, 6, 1.2f, 6, 0.2f, 5})}),
        E(U'K', 4.6f, {S({0, 0, 0, 6}), S({3.8f, 0, 0, 3.3f}), S({1.5f, 2.4f, 3.9f, 6})}),
        E(U'L', 4.0f, {S({0, 0, 0, 6, 3.8f, 6})}),
        E(U'M', 5.4f, {S({0, 6, 0, 0, 2.5f, 3.4f, 5, 0, 5, 6})}),
        E(U'N', 5.0f, {S({0, 6, 0, 0, 4.4f, 6, 4.4f, 0})}),
        E(U'O', 5.0f, {S({1.2f, 0, 3.2f, 0, 4.4f, 1.1f, 4.4f, 4.9f, 3.2f, 6, 1.2f, 6, 0, 4.9f, 0, 1.1f,
                         1.2f, 0})}),
        E(U'P', 4.4f, {S({0, 6, 0, 0, 2.5f, 0, 3.8f, 0.9f, 3.8f, 2.5f, 2.5f, 3.4f, 0, 3.4f})}),
        E(U'Q', 5.0f, {S({1.2f, 0, 3.2f, 0, 4.4f, 1.1f, 4.4f, 4.9f, 3.2f, 6, 1.2f, 6, 0, 4.9f, 0, 1.1f,
                         1.2f, 0}),
                       S({2.9f, 4.1f, 4.7f, 6.1f})}),
        E(U'R', 4.6f, {S({0, 6, 0, 0, 2.5f, 0, 3.8f, 0.9f, 3.8f, 2.5f, 2.5f, 3.4f, 0, 3.4f}),
                       S({1.5f, 3.4f, 3.9f, 6})}),
        E(U'S', 4.6f, {S({4, 1, 3.1f, 0, 1.3f, 0, 0.3f, 0.9f, 0.3f, 2, 1.3f, 2.9f, 2.9f, 3.1f, 3.9f, 4,
                         3.9f, 5.1f, 2.9f, 6, 1.1f, 6, 0.2f, 5})}),
        E(U'T', 4.4f, {S({0, 0, 4.4f, 0}), S({2.2f, 0, 2.2f, 6})}),
        E(U'U', 4.6f, {S({0, 0, 0, 4.9f, 1.2f, 6, 3.4f, 6, 4.6f, 4.9f, 4.6f, 0})}),
        E(U'V', 5.0f, {S({0, 0, 2.5f, 6, 5, 0})}),
        E(U'W', 6.0f, {S({0, 0, 1.4f, 6, 3, 2.6f, 4.6f, 6, 6, 0})}),
        E(U'X', 4.8f, {S({0, 0, 4.8f, 6}), S({4.8f, 0, 0, 6})}),
        E(U'Y', 4.8f, {S({0, 0, 2.4f, 3.1f, 4.8f, 0}), S({2.4f, 3.1f, 2.4f, 6})}),
        E(U'Z', 4.6f, {S({0, 0, 4.6f, 0, 0, 6, 4.6f, 6})}),

        // --- Dígitos ---
        E(U'0', 4.6f, {S({1.3f, 0, 2.9f, 0, 4, 1, 4, 5, 2.9f, 6, 1.3f, 6, 0.2f, 5, 0.2f, 1, 1.3f, 0}),
                       S({1.4f, 4.9f, 2.8f, 1.1f})}),
        E(U'1', 2.8f, {S({0.8f, 1.3f, 1.9f, 0, 1.9f, 6})}),
        E(U'2', 4.2f, {S({0.4f, 1.2f, 1.2f, 0, 3, 0, 3.9f, 1.2f, 3.9f, 2.5f, 0.3f, 6, 3.9f, 6})}),
        E(U'3', 4.2f, {S({0.4f, 0.8f, 1.2f, 0, 3, 0, 3.9f, 1, 3.9f, 2.2f, 2.6f, 2.9f, 1.4f, 2.9f}),
                       S({2.6f, 2.9f, 3.9f, 3.7f, 3.9f, 5, 3, 6, 1.2f, 6, 0.4f, 5.2f})}),
        E(U'4', 4.4f, {S({3.2f, 6, 3.2f, 0, 0.2f, 4.3f, 4.2f, 4.3f})}),
        E(U'5', 4.2f, {S({3.7f, 0, 0.8f, 0, 0.6f, 3, 2.7f, 2.8f, 3.9f, 3.8f, 3.9f, 5, 2.7f, 6, 1.2f, 6,
                         0.4f, 5.2f})}),
        E(U'6', 4.2f, {S({3.5f, 0.7f, 2.6f, 0, 1.3f, 0.6f, 0.4f, 2, 0.4f, 5, 1.2f, 6, 3, 6, 3.9f, 5,
                         3.9f, 3.6f, 3, 2.8f, 1.2f, 2.8f, 0.4f, 3.6f})}),
        E(U'7', 4.0f, {S({0.2f, 0, 4, 0, 1.7f, 6})}),
        E(U'8', 4.2f, {S({1.4f, 2.9f, 3, 2.9f, 3.9f, 2.1f, 3.9f, 1, 3, 0, 1.2f, 0, 0.3f, 1, 0.3f, 2.1f, 1.4f, 2.9f}),
                       S({1.4f, 2.9f, 0.3f, 3.9f, 0.3f, 5, 1.2f, 6, 3, 6, 3.9f, 5, 3.9f, 3.9f, 3, 2.9f,
                         1.4f, 2.9f})}),
        E(U'9', 4.2f, {S({0.7f, 5.3f, 1.6f, 6, 2.9f, 5.4f, 3.8f, 4, 3.8f, 1, 3, 0, 1.2f, 0, 0.3f, 1,
                         0.3f, 2.4f, 1.2f, 3.2f, 2.9f, 3.2f, 3.8f, 2.4f})}),

        // --- Signos y puntuación ---
        E(U' ', 3.0f, {}),
        E(U'.', 2.2f, {S({1.1f, 5.5f, 1.1f, 5.65f})}),
        E(U',', 2.2f, {S({1.1f, 5.2f, 0.7f, 6.6f})}),
        E(U':', 2.4f, {S({1.2f, 1.9f, 1.2f, 2.05f}), S({1.2f, 4.8f, 1.2f, 4.95f})}),
        E(U';', 2.4f, {S({1.2f, 1.9f, 1.2f, 2.05f}), S({1.2f, 4.8f, 0.8f, 6.2f})}),
        E(U'-', 3.2f, {S({0.6f, 3, 2.6f, 3})}),
        E(U'+', 3.6f, {S({0.5f, 3, 3.1f, 3}), S({1.8f, 1.7f, 1.8f, 4.3f})}),
        E(U'=', 3.6f, {S({0.6f, 2.2f, 3, 2.2f}), S({0.6f, 3.8f, 3, 3.8f})}),
        E(U'/', 3.6f, {S({0.3f, 6, 3.3f, 0})}),
        E(U'!', 2.2f, {S({1.1f, 0, 1.1f, 4.0f}), S({1.1f, 5.4f, 1.1f, 5.55f})}),
        E(U'\'', 1.6f, {S({0.8f, 0, 0.8f, 1.3f})}),
        E(U'"', 2.6f, {S({0.6f, 0, 0.6f, 1.3f}), S({1.8f, 0, 1.8f, 1.3f})}),
        E(U'(', 2.6f, {S({2, 0, 1, 0.9f, 0.6f, 2.5f, 0.6f, 3.5f, 1, 5.1f, 2, 6})}),
        E(U')', 2.6f, {S({0.6f, 0, 1.6f, 0.9f, 2, 2.5f, 2, 3.5f, 1.6f, 5.1f, 0.6f, 6})}),
        E(U'<', 3.4f, {S({3, 0.8f, 0.6f, 3, 3, 5.2f})}),
        E(U'>', 3.4f, {S({0.6f, 0.8f, 3, 3, 0.6f, 5.2f})}),
        E(U'*', 3.4f, {S({1.7f, 1.4f, 1.7f, 3.8f}), S({0.6f, 2.1f, 2.8f, 3.1f}),
                       S({2.8f, 2.1f, 0.6f, 3.1f})}),
        E(U'%', 4.6f, {S({0.4f, 6, 3.8f, 0}),
                       S({0.4f, 0.4f, 0.4f, 2.2f, 1.2f, 2.2f, 1.2f, 0.4f, 0.4f, 0.4f}),
                       S({3, 3.8f, 3, 5.6f, 3.8f, 5.6f, 3.8f, 3.8f, 3, 3.8f})}),
        E(U'#', 4.8f, {S({1.2f, 0, 0.8f, 6}), S({3, 0, 2.6f, 6}), S({0.2f, 2, 4.2f, 2}),
                       S({0.2f, 4, 4.2f, 4})}),
        E(U'_', 4.2f, {S({0, 6, 4, 6})}),
        E(U'~', 4.2f, {S({0.3f, 3.2f, 1.1f, 2.6f, 2.1f, 3.4f, 2.9f, 2.8f, 3.9f, 3.4f})}),

        // --- Español: signos ---
        E(U'\u00A1', 2.2f, {S({1.1f, 2.0f, 1.1f, 6}), S({1.1f, 0.45f, 1.1f, 0.6f})}),  // ¡
        E(U'\u00BF', 4.0f, {S({2, 1.9f, 2, 2.7f, 3.5f, 3.8f, 3.5f, 5, 2.7f, 6, 1.3f, 6, 0.5f, 4.9f}),
                             S({2, 0.4f, 2, 0.55f})}),  // ¿
        E(U'\u00B7', 2.6f, {S({1.3f, 2.9f, 1.3f, 3.05f})}),  // · (punto medio)
    };
    return t;
}

// Acentos: se construyen a partir de la letra base y se añaden a la tabla.
std::vector<Stroke> with_acute(const Glyph& base) {
    std::vector<Stroke> out = base.strokes;
    out.push_back(S({1.0f, -1.8f, 2.2f, -0.8f}));
    return out;
}

std::vector<Stroke> with_tilde(const Glyph& base) {
    std::vector<Stroke> out = base.strokes;
    out.push_back(S({0.8f, -1.25f, 1.6f, -1.75f, 2.4f, -1.25f, 3.2f, -1.75f, 4.0f, -1.25f}));
    return out;
}

std::vector<Stroke> with_diaeresis(const Glyph& base) {
    std::vector<Stroke> out = base.strokes;
    out.push_back(S({1.4f, -1.4f, 1.4f, -1.25f}));
    out.push_back(S({3.2f, -1.4f, 3.2f, -1.25f}));
    return out;
}

const std::vector<Entry>& accented() {
    static const std::vector<Entry> t = [] {
        std::vector<Entry> out;
        const auto base = [](char32_t c) -> Glyph {
            for (const Entry& e : table()) {
                if (e.ch == c) return e.glyph;
            }
            return Glyph{};
        };
        const char32_t pairs[][2] = {{U'A', U'\u00C1'}, {U'E', U'\u00C9'}, {U'I', U'\u00CD'},
                                     {U'O', U'\u00D3'}, {U'U', U'\u00DA'}};
        for (const auto& pair : pairs) {
            const Glyph b = base(pair[0]);
            out.push_back(E(pair[1], b.advance, with_acute(b)));
        }
        {
            const Glyph b = base(U'N');
            out.push_back(E(U'\u00D1', b.advance, with_tilde(b)));  // Ñ
        }
        {
            const Glyph b = base(U'U');
            out.push_back(E(U'\u00DC', b.advance, with_diaeresis(b)));  // Ü
        }
        return out;
    }();
    return t;
}

const Glyph& space_glyph() {
    static const Glyph space = {{}, 3.0f};
    return space;
}

}  // namespace

char32_t next_codepoint(std::string_view text, std::size_t& index) {
    const unsigned char c0 = static_cast<unsigned char>(text[index]);
    if (c0 < 0x80) {
        ++index;
        return static_cast<char32_t>(c0);
    }
    if ((c0 >> 5) == 0x6 && index + 1 < text.size()) {
        const unsigned char c1 = static_cast<unsigned char>(text[index + 1]);
        index += 2;
        return static_cast<char32_t>(((c0 & 0x1F) << 6) | (c1 & 0x3F));
    }
    if ((c0 >> 4) == 0xE && index + 2 < text.size()) {
        const unsigned char c1 = static_cast<unsigned char>(text[index + 1]);
        const unsigned char c2 = static_cast<unsigned char>(text[index + 2]);
        index += 3;
        return static_cast<char32_t>(((c0 & 0x0F) << 12) | ((c1 & 0x3F) << 6) | (c2 & 0x3F));
    }
    ++index;
    return U' ';
}

const Glyph& glyph_for(char32_t cp) {
    // Normalizar a mayúscula ASCII (la fuente solo tiene mayúsculas).
    if (cp >= U'a' && cp <= U'z') cp = static_cast<char32_t>(cp - U'a' + U'A');
    for (const Entry& e : table()) {
        if (e.ch == cp) return e.glyph;
    }
    for (const Entry& e : accented()) {
        if (e.ch == cp) return e.glyph;
    }
    return space_glyph();
}

void set_scale(float s) noexcept {
    g_scale = (s > 0.5f && s < 3.0f) ? s : 1.0f;
}

float scale() noexcept {
    return g_scale;
}

float scale_for(float px) noexcept {
    return px < kUnscaledPx ? g_scale : 1.0f;
}

float scaled_px(float px) noexcept {
    return px * scale_for(px);
}

float text_width(std::string_view text, float px, float tracking) {
    const float s = scale_for(px);
    return text_width_raw(text, px * s, tracking * s);
}

float text_width_raw(std::string_view text, float px, float tracking) {
    const float unit = px * kUnitsPerPx;
    float width = 0.0f;
    int count = 0;
    std::size_t i = 0;
    while (i < text.size()) {
        const char32_t cp = next_codepoint(text, i);
        width += glyph_for(cp).advance * unit;
        ++count;
    }
    if (count > 1) width += tracking * static_cast<float>(count - 1);
    return width;
}

}  // namespace font