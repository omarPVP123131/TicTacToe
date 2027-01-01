// ============================================================================
//  view.cpp — dibujo de la interfaz gráfica (escenas).
//  Consume ui::UiState y game::Session y pinta con gfx::Canvas. No tiene lógica
//  de eventos ni de juego: solo presentación. Cada pantalla tiene su función.
//
//  Todos los textos salen de la librería i18n (español / inglés) y se cambian
//  en caliente. El dibujo es 100 % vectorial: no hay ni un bitmap, solo
//  primitivas geométricas (rectángulos redondeados, cápsulas, arcos, círculos
//  con halo, destellos) y la fuente de trazos propia.
// ============================================================================
#include "view.hpp"

#include <optional>

#include "font.hpp"
#include "gfx.hpp"
#include "i18n/i18n.hpp"
#include "ui.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace view {

namespace {

using gfx::Align;
using gfx::Canvas;
using gfx::Icon;
using ui::Palette;

constexpr float kPi = 3.14159265358979f;

// Posición vertical del texto para que quede centrado en un rectángulo.
float centered_y(float top, float height, float px) {
    px = font::scaled_px(px);  // el texto se dibuja escalado: se centra a su alto real
    return top + (height - px) * 0.5f + px * 0.02f;
}


// --- Utilidades de maquetación de texto ---------------------------------------
// «Texto grande» escala la fuente, pero las cajas no crecen. Cuando un texto no
// cabe en su hueco se encoge lo justo (`fit_px`) o se parte en varias líneas
// (`wrap_text`). Con la escala a 1.0 nada cambia: el hueco nunca es más pequeño
// que el ancho que el texto ya tenía a tamaño normal.

// Tamaño de un texto para que quepa en `max_w` (sin bajar de su ancho normal).
float fit_px(std::string_view s, float px, float max_w, float tracking = 0.0f) {
    const float base = font::text_width_raw(s, px, tracking);
    const float w = font::text_width(s, px, tracking);
    const float limit = std::max(base, max_w);
    if (w <= limit || w <= 0.001f) return px;
    return px * limit / w;
}

// Parte un texto en líneas que quepan en `max_w`, cortando por espacios.
std::vector<std::string> wrap_text(std::string_view s, float px, float max_w, float tracking) {
    std::vector<std::string> out;
    std::string line;
    std::size_t i = 0;
    while (i < s.size()) {
        std::size_t j = s.find(' ', i);
        if (j == std::string_view::npos) j = s.size();
        const std::string word(s.substr(i, j - i));
        i = j + 1;
        if (word.empty()) continue;
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && font::text_width(candidate, px, tracking) > max_w) {
            out.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

// Onda suave 0..1 (seno): sirve para pulsos, brillos y destellos. El tiempo
// viene de ui.anim_now (reloj monótono del frontend), así que todo es
// determinista: la misma captura sale igual en cualquier máquina.
float wave(Uint32 now_ms, float period_ms, float phase = 0.0f) {
    return 0.5f + 0.5f * std::sin(2.0f * kPi * (static_cast<float>(now_ms) / period_ms + phase));
}

// Restringe un valor a 0..1.
float clamp01(float v) {
    return std::min(1.0f, std::max(0.0f, v));
}

// --- Fondo ---------------------------------------------------------------------
void draw_scanlines(Canvas& cv) {
    for (int y = 0; y < ui::kScreenHeight; y += 4) {
        cv.quad(0.0f, static_cast<float>(y), static_cast<float>(ui::kScreenWidth), 1.3f,
                SDL_Color{0, 0, 0, 26});
    }
}

void draw_background(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    cv.gradient_rect(0.0f, 0.0f, static_cast<float>(ui::kScreenWidth),
                     static_cast<float>(ui::kScreenHeight), p.bg_top, p.bg_bottom);

    if (ui.settings.background) {
        // Halos grandes que flotan lentamente (senos: determinista, sin rng).
        // Con el movimiento reducido (o las animaciones apagadas) el fondo
        // se queda quieto: no hay nada que se mueva en pantalla.
        const float t = motion_ok(ui) ? static_cast<float>(ui.anim_now) / 1000.0f : 0.0f;
        const float ax = 130.0f + 46.0f * std::sin(t * 0.35f);
        const float ay = 190.0f + 34.0f * std::cos(t * 0.28f);
        cv.soft_circle(ax, ay, 230.0f, p.blob_a, 52);
        const float bx = 420.0f + 52.0f * std::sin(t * 0.22f + 1.7f);
        const float by = 540.0f + 44.0f * std::cos(t * 0.31f + 0.6f);
        cv.soft_circle(bx, by, 260.0f, p.blob_b, 36);
        const float cx = 300.0f + 70.0f * std::sin(t * 0.18f + 3.1f);
        const float cy = 750.0f + 24.0f * std::cos(t * 0.25f + 2.2f);
        cv.soft_circle(cx, cy, 210.0f, p.blob_c, 30);

        // Dos órbitas punteadas que giran despacio detrás de todo (muy tenues).
        if (motion_ok(ui)) {
            for (int i = 0; i < 4; ++i) {
                const float a0 = t * 0.16f + i * (2.0f * kPi / 4.0f);
                cv.arc(ui::kScreenWidth * 0.5f, 400.0f, 300.0f, 2.0f, a0, a0 + 0.9f,
                       ui::with_alpha(p.accent, 16));
                cv.arc(ui::kScreenWidth * 0.5f, 400.0f, 232.0f, 1.6f, -a0, -a0 + 0.7f,
                       ui::with_alpha(p.blob_c, 18));
            }
        }

        // Partículas flotantes (semillas fijas: mismo dibujo en cada frame).
        for (int i = 0; i < 20; ++i) {
            const float seed = static_cast<float>(i) * 12.9898f + 1.3f;
            const float px = std::fmod(seed * 37.0f, 560.0f);
            const float speed = 7.0f + std::fmod(seed * 13.0f, 13.0f);
            const float span = 830.0f;
            float py = std::fmod(810.0f - std::fmod(t * speed + seed * 97.0f, span), span) - 20.0f;
            if (py < -20.0f) py += span;
            const float r = 1.1f + std::fmod(seed * 7.0f, 1.5f);
            SDL_Color c = (i % 3 == 0) ? p.player_x : ((i % 3 == 1) ? p.accent : p.blob_b);
            cv.circle(px, py, r, ui::with_alpha(c, 80));
        }

        // Estrellas de cuatro puntas que titilan (destellos vectoriales).
        if (motion_ok(ui)) {
            for (int i = 0; i < 9; ++i) {
                const float seed = static_cast<float>(i) * 5.71f + 0.4f;
                const float px = std::fmod(seed * 89.0f + 31.0f, 540.0f) + 10.0f;
                const float py = std::fmod(seed * 53.0f + 17.0f, 760.0f) + 10.0f;
                const float tw = wave(ui.anim_now, 1400.0f + i * 130.0f, i * 0.37f);
                cv.sparkle(px, py, 4.0f + 5.0f * tw, p.text, static_cast<Uint8>(40 + 120 * tw));
            }
        }

        // Viñeta: cuatro halos oscuros en las esquinas (profundidad).
        cv.soft_circle(0.0f, 0.0f, 300.0f, SDL_Color{0, 0, 0, 255}, 90);
        cv.soft_circle(560.0f, 0.0f, 300.0f, SDL_Color{0, 0, 0, 255}, 90);
        cv.soft_circle(0.0f, 780.0f, 300.0f, SDL_Color{0, 0, 0, 255}, 90);
        cv.soft_circle(560.0f, 780.0f, 300.0f, SDL_Color{0, 0, 0, 255}, 90);
    }
    if (p.scanlines) draw_scanlines(cv);
}

// --- Efectos comunes ---------------------------------------------------------------
// Barrido de luz que viaja por el borde superior de una tarjeta (efecto vidrio).
// Va de izquierda a derecha en bucle y se apaga al llegar a los extremos.
void draw_edge_sheen(Canvas& cv, float x, float y, float w, float radius, const ui::UiState& ui,
                     SDL_Color color, float phase) {
    if (!motion_ok(ui)) return;
    const float t = std::fmod(static_cast<float>(ui.anim_now) / 2800.0f + phase, 1.0f);
    const float fade = std::sin(kPi * clamp01(t));
    if (fade <= 0.02f) return;
    const float x0 = x + radius;
    const float x1 = x + w - radius;
    if (x1 - x0 < 30.0f) return;
    const float span = 96.0f;
    const float cx = x0 + (x1 - x0 + span) * t - span;
    const float xa = std::max(x0, cx - span * 0.5f);
    const float xb = std::min(x1, cx + span * 0.5f);
    if (xb - xa < 2.0f) return;
    const float yy = y + 1.9f;
    cv.capsule(xa, yy, xb, yy, 7.0f, ui::with_alpha(color, static_cast<Uint8>(30 * fade)));
    cv.capsule(xa, yy, xb, yy, 3.6f, ui::with_alpha(color, static_cast<Uint8>(85 * fade)));
    cv.capsule(xa, yy, xb, yy, 1.4f,
               ui::with_alpha(SDL_Color{255, 255, 255, 255}, static_cast<Uint8>(150 * fade)));
    cv.soft_circle(std::min(xb, cx), yy, 10.0f, color, static_cast<Uint8>(90 * fade));
}

// --- Botones -----------------------------------------------------------------------
enum class BtnKind { Primary, Secondary, Ghost, Pill };

void draw_button(Canvas& cv, const SDL_Rect& r, std::string_view label, BtnKind kind,
                 const ui::UiState& ui, bool hover, bool pressed, bool selected, Icon icon_id,
                 bool has_icon, const Palette& p) {
    float x = static_cast<float>(r.x);
    float y = static_cast<float>(r.y);
    float w = static_cast<float>(r.w);
    float h = static_cast<float>(r.h);
    if (pressed) {
        x += 1.5f;
        y += 1.5f;
        w -= 3.0f;
        h -= 3.0f;
    } else if (hover && kind != BtnKind::Pill) {
        y -= 1.5f;
    }
    const float radius = (kind == BtnKind::Pill) ? h * 0.5f : std::min(16.0f, h * 0.30f);
    const float px = std::min(22.0f, std::max(10.0f, h * 0.34f));
    const float stroke = std::max(1.0f, px * 0.135f);
    SDL_Color text_color = p.text;

    // Halo exterior pulsante en hover (vectorial: tres anillos concéntricos).
    if (hover && !pressed) {
        const float glow = 0.6f + 0.4f * wave(ui.anim_now, 1500.0f);
        cv.glow_round_rect(x, y, w, h, radius, 9.0f, p.accent, static_cast<Uint8>(70 * glow));
    }

    switch (kind) {
        case BtnKind::Primary: {
            cv.soft_shadow(x, y, w, h, radius, 9.0f, 80);
            if (hover) {
                cv.gradient_rect(x, y, w, h, ui::lighten(p.accent, 0.20f),
                                 ui::lighten(p.accent2, 0.20f));
            } else {
                cv.gradient_rect(x, y, w, h, p.accent, p.accent2);
            }
            // Brillo superior: una franja clara con alfa baja (efecto vidrio).
            cv.round_rect(x + 2.0f, y + 2.0f, w - 4.0f, h * 0.42f, radius * 0.8f,
                          SDL_Color{255, 255, 255, 26});
            // Barrido de luz sobre el borde superior.
            draw_edge_sheen(cv, x, y, w, radius, ui, SDL_Color{255, 255, 255, 255}, 0.0f);
            text_color = p.on_accent;
            break;
        }
        case BtnKind::Secondary: {
            cv.soft_shadow(x, y, w, h, radius, 7.0f, 55);
            cv.round_rect(x, y, w, h, radius, hover ? p.card_hi : p.card);
            cv.round_rect_ring(x, y, w, h, radius, 1.5f,
                               hover ? ui::mix(p.border, p.accent, 0.75f) : p.border);
            if (hover) draw_edge_sheen(cv, x, y, w, radius, ui, p.accent2, 0.35f);
            break;
        }
        case BtnKind::Ghost: {
            cv.round_rect(x, y, w, h, radius, SDL_Color{p.card.r, p.card.g, p.card.b, 0});
            cv.round_rect_ring(x, y, w, h, radius, 1.3f,
                               hover ? ui::mix(p.border, p.accent, 0.6f) : ui::with_alpha(p.border, 190));
            if (hover) {
                cv.round_rect(x, y, w, h, radius, ui::with_alpha(p.card_hi, 150));
            }
            text_color = p.text_dim;
            break;
        }
        case BtnKind::Pill: {
            if (selected) {
                cv.gradient_rect(x, y, w, h, p.accent, p.accent2);
                draw_edge_sheen(cv, x, y, w, radius, ui, SDL_Color{255, 255, 255, 255}, 0.5f);
                text_color = p.on_accent;
            } else if (hover) {
                cv.round_rect(x, y, w, h, radius, p.card_hi);
                cv.round_rect_ring(x, y, w, h, radius, 1.4f,
                                   ui::mix(p.border, p.accent, 0.7f));
            } else {
                cv.round_rect(x, y, w, h, radius, ui::with_alpha(p.card, 140));
                cv.round_rect_ring(x, y, w, h, radius, 1.2f, ui::with_alpha(p.border, 200));
                text_color = p.text_dim;
            }
            break;
        }
    }

    // Contenido: icono + etiqueta centrados como grupo. Si la etiqueta no cabe
    // (por ejemplo "UNBEATABLE" o "SPANISH" en inglés), se encoge el texto en
    // vez de recortarlo: el inglés suele tener palabras más largas.
    const float icon_size = std::min(h * 0.52f, 26.0f);
    const float gap = has_icon ? 10.0f : 0.0f;
    float label_px = px;
    float text_w = font::text_width(label, label_px, 0.6f);
    const float avail = w - 14.0f - (has_icon ? icon_size + gap : 0.0f);
    if (text_w > avail && text_w > 0.001f) {
        label_px = px * avail / text_w;
        text_w = font::text_width(label, label_px, 0.6f);
    }
    const float total = text_w + gap + (has_icon ? icon_size : 0.0f);
    const float start_x = x + w * 0.5f - total * 0.5f;
    if (has_icon) {
        gfx::icon(cv, icon_id, start_x + icon_size * 0.5f, y + h * 0.5f, icon_size, text_color,
                  stroke * 0.95f);
    }
    cv.text(label, start_x + gap + (has_icon ? icon_size : 0.0f), centered_y(y, h, label_px),
            label_px, text_color, gfx::kLeft, 0.6f);
}

void draw_icon_button(Canvas& cv, const SDL_Rect& r, Icon icon_id, const ui::UiState& ui, bool hover,
                      bool pressed, bool active, const Palette& p) {
    float x = static_cast<float>(r.x);
    float y = static_cast<float>(r.y);
    float w = static_cast<float>(r.w);
    float h = static_cast<float>(r.h);
    if (pressed) {
        x += 1.0f;
        y += 1.0f;
        w -= 2.0f;
        h -= 2.0f;
    }
    if (hover && !pressed) {
        cv.glow_round_rect(x, y, w, h, 14.0f, 8.0f, p.accent,
                           static_cast<Uint8>(70 * (0.6f + 0.4f * wave(ui.anim_now, 1500.0f))));
    }
    cv.round_rect(x, y, w, h, 14.0f, hover ? p.card_hi : p.card);
    cv.round_rect_ring(x, y, w, h, 14.0f, 1.4f,
                       hover ? ui::mix(p.border, p.accent, 0.8f) : p.border);
    const SDL_Color c = active ? p.accent : (hover ? p.text : ui::mix(p.text_dim, p.text, 0.4f));
    gfx::icon(cv, icon_id, x + w * 0.5f, y + h * 0.5f, 22.0f, c, 2.2f);
}

// Botón de idioma: muestra "ES" o "EN" y cambia el juego en caliente.
void draw_language_button(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    const SDL_Rect r = ui::language_icon_rect();
    const bool hover = ui.hover == ui::kHoverLanguage;
    const bool pressed = ui::is_pressed(ui, ui::kHoverLanguage);
    float x = static_cast<float>(r.x);
    float y = static_cast<float>(r.y);
    float w = static_cast<float>(r.w);
    float h = static_cast<float>(r.h);
    if (pressed) {
        x += 1.0f;
        y += 1.0f;
        w -= 2.0f;
        h -= 2.0f;
    }
    if (hover && !pressed) {
        cv.glow_round_rect(x, y, w, h, 14.0f, 8.0f, p.accent,
                           static_cast<Uint8>(70 * (0.6f + 0.4f * wave(ui.anim_now, 1500.0f))));
    }
    cv.round_rect(x, y, w, h, 14.0f, hover ? p.card_hi : p.card);
    cv.round_rect_ring(x, y, w, h, 14.0f, 1.4f, hover ? ui::mix(p.border, p.accent, 0.8f) : p.border);
    const char* code = i18n::language() == i18n::Language::English
                           ? "EN"
                           : (i18n::language() == i18n::Language::Portuguese ? "PT" : "ES");
    cv.text(code, x + w * 0.5f, centered_y(y, h, 15.0f), 15.0f,
            hover ? p.text : ui::mix(p.text_dim, p.text, 0.45f), gfx::kCenter, 1.0f);
}

// --- Fichas (X y O) -----------------------------------------------------------------
void draw_x(Canvas& cv, float cx, float cy, float radius, SDL_Color top, SDL_Color bottom,
            float width) {
    const float dx = radius * 0.62f;
    // Sombra suave bajo la ficha.
    cv.capsule(cx - dx + 2.0f, cy - dx + 3.0f, cx + dx + 2.0f, cy + dx + 3.0f, width,
               SDL_Color{0, 0, 0, 70});
    cv.capsule(cx + dx + 2.0f, cy - dx + 3.0f, cx - dx + 2.0f, cy + dx + 3.0f, width,
               SDL_Color{0, 0, 0, 70});
    const float s1[4] = {cx - dx, cy - dx, cx + dx, cy + dx};
    const float s2[4] = {cx + dx, cy - dx, cx - dx, cy + dx};
    cv.add_polyline_geometry(s1, 2, width, false, top, top, bottom, cy - dx, 2.0f * dx, true);
    cv.add_polyline_geometry(s2, 2, width, false, top, top, bottom, cy - dx, 2.0f * dx, true);
}

void draw_o(Canvas& cv, float cx, float cy, float radius, SDL_Color top, SDL_Color bottom,
            float width) {
    const float rr = radius * 0.82f;
    cv.circle(cx + 2.0f, cy + 3.0f, rr, SDL_Color{0, 0, 0, 60});
    // Anillo con degradado: se dibuja como polilínea cerrada de 48 puntos.
    float pts[48 * 2];
    for (int i = 0; i < 48; ++i) {
        const float a = 2.0f * kPi * static_cast<float>(i) / 48.0f;
        pts[i * 2 + 0] = cx + rr * std::cos(a);
        pts[i * 2 + 1] = cy + rr * std::sin(a);
    }
    cv.add_polyline_geometry(pts, 48, width, true, top, top, bottom, cy - rr, 2.0f * rr, true);
}

// --- Tablero ------------------------------------------------------------------------
void draw_board(Canvas& cv, const game::Session& game, const ui::UiState& ui, const Palette& p,
                bool allow_play, float shake) {
    const domain::Board& board = game.board();
    const int n = board.side();
    const int gap = ui::board_gap(n);

    // Marco del tablero: una tarjeta redondeada que envuelve las celdas.
    const SDL_Rect br = ui::board_rect(n);
    const float pad = gap * 0.75f;
    const float fx = static_cast<float>(br.x - pad);
    const float fy = static_cast<float>(br.y - pad + shake);
    const float fw = static_cast<float>(br.w + 2 * pad);
    const float fh = static_cast<float>(br.h + 2 * pad);
    // Halo pulsante del marco (más fuerte cuando es el turno del jugador).
    const float frame_glow = allow_play ? 0.55f + 0.45f * wave(ui.anim_now, 1800.0f) : 0.35f;
    cv.glow_round_rect(fx, fy, fw, fh, 26.0f, 14.0f, p.accent, static_cast<Uint8>(46 * frame_glow));
    cv.soft_shadow(fx, fy, fw, fh, 26.0f, 12.0f, 70);
    cv.round_rect(fx, fy, fw, fh, 26.0f, ui::with_alpha(p.card, 235));
    cv.round_rect_ring(fx, fy, fw, fh, 26.0f, 1.5f, ui::with_alpha(p.border, 220));
    draw_edge_sheen(cv, fx, fy, fw, 26.0f, ui, p.accent2, 0.15f);

    const double appear = ui::appear_scale(ui);
    const double win_pulse = (ui.win_time >= 0) ? 0.75 + 0.25 * std::sin(ui.anim_now / 90.0) : 1.0;
    const bool line_visible = board.winning_line().has_value();

    // Aparición escalonada de las celdas al entrar a la partida (solo en la
    // pantalla de juego: en el resultado el tablero ya está "asentado").
    const bool staggered = ui.screen == ui::Screen::Playing && motion_ok(ui);
    const double since_screen = static_cast<double>(ui.anim_now - ui.screen_time);

    for (int i = 0; i < board.cell_count(); ++i) {
        const SDL_Rect r = ui::cell_rect(i, n);
        const float w = static_cast<float>(r.w);
        const float h = static_cast<float>(r.h);
        float x = static_cast<float>(r.x);
        float y = static_cast<float>(r.y + shake);
        const float radius = std::min(18.0f, w * 0.16f);
        const bool hovered = ui.hover == i && board.is_free(i) && allow_play;

        // Aparición escalonada: cada celda entra con un pequeño retraso.
        double reveal = 1.0;
        if (staggered) {
            const double start = static_cast<double>(i) * 7.0;
            if (since_screen < start + 220.0) {
                reveal = ui::ease_out((since_screen - start) / 220.0);
                if (reveal <= 0.02) continue;
            }
        }
        if (reveal < 0.999) {
            // Escala alrededor del centro de la celda.
            const float s = static_cast<float>(0.86 + 0.14 * reveal);
            const float cx0 = static_cast<float>(r.x) + w * 0.5f;
            const float cy0 = static_cast<float>(r.y + shake) + h * 0.5f;
            x = cx0 - w * 0.5f * s;
            y = cy0 - h * 0.5f * s;
        }
        const float rw = (reveal < 0.999) ? w * static_cast<float>(0.86 + 0.14 * reveal) : w;
        const float rh = (reveal < 0.999) ? h * static_cast<float>(0.86 + 0.14 * reveal) : h;
        const Uint8 cell_alpha = static_cast<Uint8>(255.0 * reveal);

        // Celda: tarjeta interior con borde sutil.
        cv.round_rect(x, y, rw, rh, radius,
                      ui::with_alpha(hovered ? p.card_hi : ui::mix(p.card, p.bg_bottom, 0.35f),
                                     cell_alpha));
        cv.round_rect_ring(x, y, rw, rh, radius, 1.3f,
                           ui::with_alpha(hovered ? ui::mix(p.border, p.accent, 0.85f)
                                                  : ui::with_alpha(p.border, 190),
                                          cell_alpha));
        if (hovered) {
            // Pulso del anillo en la celda bajo el cursor.
            const float hp = 0.6f + 0.4f * wave(ui.anim_now, 900.0f);
            cv.glow_round_rect(x, y, rw, rh, radius, 7.0f, p.accent, static_cast<Uint8>(60 * hp));
        }

        const domain::Player mark = board.at(i);
        const float cx = x + rw * 0.5f;
        const float cy = y + rh * 0.5f;
        const float base_r = std::min(w, h) * 0.30f;

        if (mark == domain::PLAYER_X || mark == domain::PLAYER_O) {
            const bool is_last = (i == ui.last_move_cell);
            const double scale = is_last ? appear : 1.0;
            const float rr = static_cast<float>(base_r * scale);
            const float width = std::max(5.0f, w * 0.105f);
            const SDL_Color top = ui::lighten(mark == domain::PLAYER_X ? p.player_x : p.player_o, 0.28f);
            const SDL_Color bottom = mark == domain::PLAYER_X ? p.player_x : p.player_o;
            // Halo suave detrás de la ficha (efecto neón).
            cv.soft_circle(cx, cy, rr * 1.9f, mark == domain::PLAYER_X ? p.player_x : p.player_o,
                           static_cast<Uint8>(46 * reveal));
            if (mark == domain::PLAYER_X) draw_x(cv, cx, cy, rr, top, bottom, width);
            else draw_o(cv, cx, cy, rr, top, bottom, width);

            // Onda expansiva en la ficha recién colocada.
            if (is_last && motion_ok(ui)) {
                const Uint32 elapsed = ui.anim_now - ui.last_move_time;
                if (elapsed < 420) {
                    const double t = static_cast<double>(elapsed) / 420.0;
                    const float ring_r = static_cast<float>(base_r * (1.2 + t * 1.1));
                    const Uint8 a = static_cast<Uint8>(120 * (1.0 - t));
                    cv.ring(cx, cy, ring_r, 2.5f, ui::with_alpha(top, a));
                }
            }
        } else if (hovered) {
            // Insinuación: la ficha que se colocaría, en fantasma (con pulso).
            const float gp = 0.5f + 0.5f * wave(ui.anim_now, 1000.0f);
            const SDL_Color ghost = ui::with_alpha(game.turn() == domain::PLAYER_X ? p.player_x
                                                                                     : p.player_o,
                                                   static_cast<Uint8>(62 + 26 * gp));
            const float gs = 1.0f + 0.05f * (gp - 0.5f);
            if (game.turn() == domain::PLAYER_X) draw_x(cv, cx, cy, base_r * gs, ghost, ghost, 5.0f);
            else draw_o(cv, cx, cy, base_r * gs, ghost, ghost, 5.0f);
        }

        // Número de celda en tableros grandes (ayuda a jugar con teclado 1-9).
        if (n > 3 && mark == domain::EMPTY && i < 9) {
            cv.text(std::to_string(i + 1), x + 8.0f, y + 5.0f, 9.0f,
                    ui::with_alpha(p.text_dim, static_cast<Uint8>(120 * reveal)), gfx::kLeft);
        }
    }

    // Línea ganadora: cápsula con brillo, por encima de las fichas.
    const std::optional<domain::Line> win_line = board.winning_line();
    if (line_visible && win_line.has_value()) {
        const domain::Line& line = *win_line;  // copia estable (no un temporal)
        const int k = board.win_length();
        const int first = line[0];
        const int last = line[static_cast<std::size_t>(k - 1)];
        const float x0 = static_cast<float>(ui::cell_center_x(first, n));
        const float y0 = static_cast<float>(ui::cell_center_y(first, n) + shake);
        const float x1 = static_cast<float>(ui::cell_center_x(last, n));
        const float y1 = static_cast<float>(ui::cell_center_y(last, n) + shake);
        const float width = std::min(ui::board_cell(n) * 0.16f, 20.0f);
        cv.soft_circle((x0 + x1) * 0.5f, (y0 + y1) * 0.5f, width * 3.2f, p.highlight, 50);
        cv.capsule(x0, y0, x1, y1, width,
                   ui::with_alpha(p.highlight, static_cast<Uint8>(210 * win_pulse)));
        cv.capsule(x0, y0, x1, y1, width * 0.42f, ui::with_alpha(SDL_Color{255, 255, 255, 255}, 150));
        // Destello que recorre la línea ganadora de punta a punta.
        if (motion_ok(ui)) {
            const float t = std::fmod(static_cast<float>(ui.anim_now) / 900.0f, 1.0f);
            const float sx = x0 + (x1 - x0) * t;
            const float sy = y0 + (y1 - y0) * t;
            cv.soft_circle(sx, sy, width * 1.6f, p.highlight, 120);
            cv.sparkle(sx, sy, width * 0.9f, SDL_Color{255, 255, 255, 255}, 210);
        }
    }
}

// --- Marcador (chips) -----------------------------------------------------------------
void draw_score_chips(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    const int y = ui::kPlayingChipsY;
    struct Chip {
        SDL_Rect rect;
        const char* label;
        int value;
        SDL_Color color;
        bool draw_mark;
        int mark;
    };
    const Chip chips[3] = {
        {{55, y, 150, 50}, i18n::t("playing.score_x"), ui.score_x, p.player_x, true, 'X'},
        {{215, y, 150, 50}, i18n::t("playing.score_o"), ui.score_o, p.player_o, true, 'O'},
        {{375, y, 130, 50}, i18n::t("playing.draws"), ui.draws, p.text, false, 0},
    };
    for (const Chip& c : chips) {
        const SDL_Rect& r = c.rect;
        const float x = static_cast<float>(r.x);
        const float yf = static_cast<float>(r.y);
        const float w = static_cast<float>(r.w);
        const float h = static_cast<float>(r.h);
        cv.round_rect(x, yf, w, h, 16.0f, ui::with_alpha(p.card, 225));
        cv.round_rect_ring(x, yf, w, h, 16.0f, 1.3f, ui::with_alpha(p.border, 200));
        draw_edge_sheen(cv, x, yf, w, 16.0f, ui, c.color, static_cast<float>(r.x) * 0.0007f);
        cv.text(c.label, x + 14.0f, yf + 8.0f, 9.5f, p.text_dim, gfx::kLeft, 0.4f);
        const float value_x = x + w - 14.0f;
        cv.text(std::to_string(c.value), value_x, yf + 12.0f, 24.0f, c.color, gfx::kRight);
        if (c.draw_mark) {
            const float mx = x + 26.0f;
            const float my = yf + 31.0f;
            if (c.mark == 'X') draw_x(cv, mx, my, 8.0f, c.color, c.color, 3.6f);
            else draw_o(cv, mx, my, 8.0f, c.color, c.color, 3.6f);
        } else {
            cv.circle(x + 26.0f, yf + 31.0f, 3.2f, c.color);
        }
    }
}

void draw_turn_pill(Canvas& cv, const ui::UiState& ui, const game::Session& game, const Palette& p) {
    // Píldora con el estado del turno: "TU TURNO", "ESPERANDO AL RIVAL"...
    std::string text = ui.status;
    if (text.empty()) {
        if (ui.online) {
            text = (game.turn() == static_cast<domain::Player>(ui.my_role)) ? i18n::t("playing.turn_you")
                                                                            : i18n::t("playing.turn_waiting");
        } else if (ui.spectator) {
            text = i18n::t("playing.spectator");
        } else {
            text = std::string(i18n::t("playing.turn_of")) + std::string(1, game.turn());
        }
    }
    // Puntos animados mientras la máquina "piensa".
    if (ui.machine_thinking) {
        const int dots = 1 + static_cast<int>((ui.anim_now / 280) % 3);
        text.append(static_cast<std::size_t>(dots), '.');
    }
    const float px = 13.0f;
    const float tw = font::text_width(text, px, 0.8f);
    const float w = std::min(440.0f, tw + 54.0f);
    const float x = (ui::kScreenWidth - w) * 0.5f;
    const float y = static_cast<float>(ui::kPlayingTurnY);
    const float h = 30.0f;
    cv.round_rect(x, y, w, h, 15.0f, ui::with_alpha(p.card, 220));
    cv.round_rect_ring(x, y, w, h, 15.0f, 1.3f, ui::with_alpha(p.border, 200));
    SDL_Color dot = ui::with_alpha(p.text_dim, 255);
    if (ui.status_tone == 1) dot = p.accent;
    else if (ui.online && !ui.online_ready) dot = p.highlight;
    else if (game.is_over()) dot = p.highlight;
    else if (game.turn() == domain::PLAYER_X) dot = p.player_x;
    else dot = p.player_o;
    // Halo pulsante del punto de estado.
    const float dp = 0.5f + 0.5f * wave(ui.anim_now, 1200.0f);
    cv.soft_circle(x + 18.0f, y + h * 0.5f, 10.0f + 4.0f * dp, dot, static_cast<Uint8>(50 + 50 * dp));
    cv.circle(x + 18.0f, y + h * 0.5f, 4.5f, dot);
    cv.text(text, x + w * 0.5f + 8.0f, centered_y(y, h, px), px,
            (ui.status_tone == 1) ? p.accent : p.text, gfx::kCenter, 0.8f);
}

// --- Pantalla: MENÚ ---------------------------------------------------------------------
void draw_menu_logo(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    const float lx = static_cast<float>(ui::kMenuLogoX);
    const float ly = static_cast<float>(ui::kMenuLogoY);
    const float ls = static_cast<float>(ui::kMenuLogoSize);
    const float cx = lx + ls * 0.5f;
    const float cy = ly + ls * 0.5f;
    const float t = static_cast<float>(ui.anim_now) / 1000.0f;
    const float pulse = wave(ui.anim_now, 2200.0f);

    // Halo pulsante detrás del logotipo.
    cv.soft_circle(cx, cy, ls * (1.35f + 0.12f * pulse), p.accent,
                   static_cast<Uint8>(38 + 26 * pulse));

    // Órbita punteada que gira despacio alrededor del logotipo.
    if (motion_ok(ui)) {
        const float rr = ls * 0.74f;
        for (int i = 0; i < 3; ++i) {
            const float a0 = t * 0.9f + i * (2.0f * kPi / 3.0f);
            cv.arc(cx, cy, rr, 2.2f, a0, a0 + 1.05f, ui::with_alpha(p.accent2, 150));
            const float tw = wave(ui.anim_now, 900.0f, i * 0.33f);
            cv.sparkle(cx + rr * std::cos(a0 + 0.55f), cy + rr * std::sin(a0 + 0.55f),
                       4.5f + 3.0f * tw, p.highlight, static_cast<Uint8>(120 + 110 * tw));
        }
    }

    cv.soft_shadow(lx, ly, ls, ls, 18.0f, 10.0f, 90);
    cv.glow_round_rect(lx, ly, ls, ls, 18.0f, 10.0f, p.accent, static_cast<Uint8>(50 + 40 * pulse));
    cv.gradient_rect(lx, ly, ls, ls, p.accent, p.accent2);
    draw_edge_sheen(cv, lx, ly, ls, 18.0f, ui, SDL_Color{255, 255, 255, 255}, 0.25f);
    cv.round_rect_ring(lx, ly, ls, ls, 18.0f, 1.5f, ui::with_alpha(SDL_Color{255, 255, 255, 255}, 70));
    draw_x(cv, cx - 9.0f, cy - 3.0f, 10.0f, p.on_accent, p.on_accent, 3.6f);
    draw_o(cv, cx + 10.0f, cy + 8.0f, 9.0f, p.on_accent, p.on_accent, 3.4f);
}

void draw_menu(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    draw_menu_logo(cv, ui, p);

    // Título con degradado y sombra, con un leve vaivén.
    const float t = static_cast<float>(ui.anim_now) / 1000.0f;
    const float bob = motion_ok(ui) ? 1.6f * std::sin(t * 1.5f) : 0.0f;
    const float title_y = static_cast<float>(ui::kMenuTitleY) + bob;
    const float cx = static_cast<float>(ui::kScreenWidth) * 0.5f;
    // Destellos a los lados del título.
    if (motion_ok(ui)) {
        for (int i = 0; i < 2; ++i) {
            const float side = (i == 0) ? -1.0f : 1.0f;
            const float tw = wave(ui.anim_now, 1300.0f, i * 0.5f);
            cv.sparkle(cx + side * 172.0f, title_y + 22.0f + 4.0f * std::sin(t * 1.2f + i),
                       6.0f + 4.0f * tw, p.highlight, static_cast<Uint8>(90 + 130 * tw));
        }
    }
    // El titular mide 42 px (38 con «texto grande», cuyo subtítulo es más
    // alto) y arranca en y=96: con 46 px y y=106 su sombra y su halo pisaban
    // la línea «ELIGE UN MODO DE JUEGO» (y=152). El logotipo sube a y=24 para
    // dejar aire arriba; el resto de la pantalla no se mueve.
    const float title_px = ui.settings.big_text ? 38.0f : 42.0f;
    cv.text_shadow(i18n::t("app.title"), cx, title_y, title_px, p.accent, gfx::kCenter, 2.5f, 3.0f,
                   90);
    cv.text_gradient(i18n::t("app.title"), cx, title_y, title_px, ui::lighten(p.accent, 0.15f),
                     p.player_x, gfx::kCenter);
    cv.text(i18n::t("menu.pick_mode"), cx, static_cast<float>(ui::kMenuSubtitleY), 12.0f,
            p.text_dim, gfx::kCenter, 1.6f);

    // Botones de modo (tarjetas con icono, título y descripción).
    std::string daily_desc;
    if (ui.daily_streak > 0) {
        daily_desc = std::string(i18n::t("menu.daily_streak")) + std::to_string(ui.daily_streak) +
                     std::string(i18n::t("menu.daily_days"));
    } else {
        daily_desc = i18n::t(ui.daily_today_done ? "menu.daily_done" : "menu.daily_todo");
    }
    const std::string puzzle_desc = i18n::t(ui.puzzle_today_state == 1
                                               ? "menu.puzzle_done_free"
                                               : "menu.puzzle_todo");
    struct Mode {
        const char* title;
        std::string desc;
        Icon icon;
        int hover_id;
    };
    const Mode modes[ui::kMenuModes] = {
        {i18n::t("menu.mode_ai"), i18n::t("menu.mode_ai_desc"), Icon::Ai, ui::kHoverVsAi},
        {i18n::t("menu.mode_two"), i18n::t("menu.mode_two_desc"), Icon::Players,
         ui::kHoverTwoPlayers},
        {i18n::t("menu.mode_online"), i18n::t("menu.mode_online_desc"), Icon::Online,
         ui::kHoverOnline},
        {i18n::t("menu.mode_daily"), daily_desc, Icon::Calendar, ui::kHoverDaily},
        {i18n::t("menu.mode_spectator"), i18n::t("menu.mode_spectator_desc"), Icon::Eye,
         ui::kHoverSpectator},
        {i18n::t("menu.mode_puzzle"), puzzle_desc, Icon::Puzzle, ui::kHoverPuzzle},
    };
    for (int i = 0; i < ui::kMenuModes; ++i) {
        const SDL_Rect r = ui::menu_mode_rect(i);
        const bool hover = ui.hover == modes[i].hover_id;
        const bool pressed = ui::is_pressed(ui, modes[i].hover_id);
        draw_button(cv, r, modes[i].title, BtnKind::Secondary, ui, hover, pressed, false,
                    modes[i].icon, true, p);
        // La descripción va a la derecha del título (que va centrado con su
        // icono). Si «texto grande» los agranda, la descripción se encoge al
        // hueco que queda entre el título y el borde de la tarjeta.
        const float h = static_cast<float>(r.h);
        const float w = static_cast<float>(r.w);
        const float btn_px = std::min(22.0f, std::max(10.0f, h * 0.34f));
        const float icon_size = std::min(h * 0.52f, 26.0f);
        const float gap = 10.0f;
        float title_w = font::text_width(modes[i].title, btn_px, 0.6f);
        const float avail = w - 14.0f - (icon_size + gap);
        if (title_w > avail) title_w = avail;
        const float title_right =
            static_cast<float>(r.x) + w * 0.5f + (title_w + gap + icon_size) * 0.5f;
        const float desc_slot =
            std::max(60.0f, static_cast<float>(r.x + r.w - 18) - title_right - 10.0f);
        cv.text(modes[i].desc, static_cast<float>(r.x + r.w - 18.0f),
                centered_y(static_cast<float>(r.y), static_cast<float>(r.h), 10.0f),
                fit_px(modes[i].desc, 10.0f, desc_slot, 0.5f),
                hover ? ui::mix(p.text_dim, p.text, 0.5f) : p.text_dim, gfx::kRight, 0.5f);
        // La tarjeta del reto diario indica si hoy ya está hecho y la racha.
    }

    // Tarjeta de ajustes rápidos.
    {
        const SDL_Rect card{40, ui::kMenuCardY, 480, ui::kMenuCardH};
        const float x = static_cast<float>(card.x);
        const float y = static_cast<float>(card.y);
        const float w = static_cast<float>(card.w);
        const float h = static_cast<float>(card.h);
        cv.glow_round_rect(x, y, w, h, 22.0f, 12.0f, p.accent,
                           static_cast<Uint8>(30 + 20 * wave(ui.anim_now, 2600.0f)));
        cv.round_rect(x, y, w, h, 22.0f, ui::with_alpha(p.card, 210));
        cv.round_rect_ring(x, y, w, h, 22.0f, 1.4f, ui::with_alpha(p.border, 210));
        draw_edge_sheen(cv, x, y, w, 22.0f, ui, p.accent2, 0.0f);

        // Fila 0: NIVEL.
        cv.text(i18n::t("menu.level"), 64.0f,
                centered_y(static_cast<float>(ui::menu_quick_row_y(0)), 36.0f, 11.0f), 11.0f,
                p.text_dim, gfx::kLeft, 0.8f);
        const char* levels[3] = {i18n::t("level.easy"), i18n::t("level.normal"),
                                 i18n::t("level.invincible")};
        for (int c = 0; c < 3; ++c) {
            const SDL_Rect r = ui::menu_quick_pill(0, c);
            const int hid = ui::kHoverQuickLevel - c;
            draw_button(cv, r, levels[c], BtnKind::Pill, ui, ui.hover == hid, ui::is_pressed(ui, hid),
                        ui.level_index == c, Icon::Grid, false, p);
        }
        // Fila 1: TEMA.
        cv.text(i18n::t("menu.theme"), 64.0f,
                centered_y(static_cast<float>(ui::menu_quick_row_y(1)), 36.0f, 11.0f), 11.0f,
                p.text_dim, gfx::kLeft, 0.8f);
        const char* themes[4] = {i18n::t("theme.dark"),  i18n::t("theme.light"),
                                 i18n::t("theme.retro"), i18n::t("theme.contrast")};
        for (int c = 0; c < 4; ++c) {
            const SDL_Rect r = ui::menu_quick_theme_pill(c);
            const int hid = ui::kHoverQuickTheme - c;
            draw_button(cv, r, themes[c], BtnKind::Pill, ui, ui.hover == hid, ui::is_pressed(ui, hid),
                        ui.settings.theme == c, Icon::Grid, false, p);
        }
        // Fila 2: TABLERO (4 preajustes).
        cv.text(i18n::t("menu.board"), 64.0f,
                centered_y(static_cast<float>(ui::menu_quick_row_y(2)), 36.0f, 11.0f), 11.0f,
                p.text_dim, gfx::kLeft, 0.8f);
        struct Preset {
            int side, k;
            const char* label;
        };
        const Preset presets[4] = {{3, 3, "3x3 K3"}, {4, 4, "4x4 K4"}, {5, 4, "5x5 K4"},
                                   {5, 5, "5x5 K5"}};
        for (int c = 0; c < 4; ++c) {
            const SDL_Rect r = ui::menu_quick_board_pill(c);
            const int hid = ui::kHoverQuickBoard - c;
            const bool selected = ui.settings.side == presets[c].side && ui.settings.k == presets[c].k;
            draw_button(cv, r, presets[c].label, BtnKind::Pill, ui, ui.hover == hid,
                        ui::is_pressed(ui, hid), selected, Icon::Grid, false, p);
        }
    }

    // Icono «?» arriba a la izquierda: cómo jugar.
    draw_icon_button(cv, ui::help_icon_rect(), Icon::Help, ui, ui.hover == ui::kHoverHelp,
                     ui::is_pressed(ui, ui::kHoverHelp), false, p);

    // Iconos de la esquina superior derecha: idioma, sonido y ajustes.
    draw_language_button(cv, ui, p);
    draw_icon_button(cv, {424, 24, 44, 44}, ui.settings.sound ? Icon::SoundOn : Icon::SoundOff, ui,
                     ui.hover == ui::kHoverSound, ui::is_pressed(ui, ui::kHoverSound), false, p);
    draw_icon_button(cv, {476, 24, 44, 44}, Icon::Settings, ui, ui.hover == ui::kHoverGear,
                     ui::is_pressed(ui, ui::kHoverGear), false, p);

    // Botones inferiores.
    draw_button(cv, ui::menu_bottom_rect(0), i18n::t("menu.settings"), BtnKind::Secondary, ui,
                ui.hover == ui::kHoverSettings, ui::is_pressed(ui, ui::kHoverSettings), false,
                Icon::Settings, true, p);
    draw_button(cv, ui::menu_bottom_rect(1), i18n::t("menu.stats"), BtnKind::Secondary, ui,
                ui.hover == ui::kHoverStats, ui::is_pressed(ui, ui::kHoverStats), false, Icon::Trophy,
                true, p);

    // Pie: botón CONTINUAR si hay una partida a medias; si no, la pista fija o
    // un aviso puntual (por ejemplo, "NO SE PUDO ABRIR EL PUERTO").
    if (ui.can_continue) {
        draw_button(cv, ui::menu_continue_rect(), i18n::t("menu.continue"), BtnKind::Primary, ui,
                    ui.hover == ui::kHoverContinue, ui::is_pressed(ui, ui::kHoverContinue), false,
                    Icon::Play, true, p);
    } else if (!ui.status.empty()) {
        const SDL_Color sc = (ui.status_tone == 2) ? p.text_dim
                             : (ui.status_tone == 1 ? p.accent : p.text);
        cv.text(ui.status, cx, 694.0f, 11.0f, sc, gfx::kCenter, 0.8f);
    } else {
        cv.text(i18n::t("menu.hint"), cx, 694.0f, 10.0f, p.text_dim, gfx::kCenter, 1.2f);
    }
    cv.text(i18n::t("menu.footer"), cx, 716.0f, 8.5f, ui::with_alpha(p.text_dim, 150), gfx::kCenter,
            0.8f);
}

// --- Pantalla: MODO DEMOSTRACIÓN (la IA contra sí misma, tras el menú) ---------------
void draw_attract(Canvas& cv, const game::Session& game, const ui::UiState& ui, const Palette& p) {
    // Píldora superior con un punto que late.
    const std::string title = i18n::t("attract.title");
    const float px = 10.0f;
    const float w = font::text_width(title, px, 1.0f) + 48.0f;
    const float x = (ui::kScreenWidth - w) * 0.5f;
    cv.round_rect(x, 44.0f, w, 28.0f, 14.0f, ui::with_alpha(p.card, 225));
    cv.round_rect_ring(x, 44.0f, w, 28.0f, 14.0f, 1.3f, ui::with_alpha(p.accent2, 225));
    const double pulse = 0.5 + 0.5 * std::sin(static_cast<double>(ui.anim_now) / 260.0);
    cv.circle(x + 17.0f, 58.0f, 3.6f,
              ui::with_alpha(p.accent2, static_cast<Uint8>(140 + 110 * pulse)));
    cv.text(title, x + w * 0.5f + 9.0f, centered_y(44.0f, 28.0f, px), px, p.text, gfx::kCenter,
            1.0f);

    // La partida de la IA contra sí misma (nadie puede jugar aquí).
    draw_board(cv, game, ui, p, false, 0.0f);

    // Estado: quién piensa o cómo ha acabado la partida de demostración.
    std::string status;
    SDL_Color tone = p.text_dim;
    if (game.is_over()) {
        const domain::State st = game.state();
        status = i18n::t(st == domain::State::XWins   ? "result.x_wins"
                        : st == domain::State::OWins ? "result.o_wins"
                                                     : "result.draw");
        tone = st == domain::State::XWins ? p.player_x
             : st == domain::State::OWins ? p.player_o
                                          : p.text;
    } else {
        status = std::string(i18n::t("attract.thinking")) + " " +
                 std::string(1, game.turn() == domain::PLAYER_X ? 'X' : 'O');
    }
    cv.text(status, ui::kScreenWidth * 0.5f, 640.0f, 13.0f, tone, gfx::kCenter, 1.4f);
    cv.text(i18n::t("attract.hint"), ui::kScreenWidth * 0.5f, 700.0f, 9.5f,
            ui::with_alpha(p.text_dim, 200), gfx::kCenter, 1.0f);
}

// --- Pantalla: PARTIDA -------------------------------------------------------------------
void draw_playing(Canvas& cv, const game::Session& game, const ui::UiState& ui, const Palette& p) {
    // Barra superior: título pequeño + iconos.
    cv.text(i18n::t("app.title"), static_cast<float>(ui::kPlayingTitleX),
            static_cast<float>(ui::kPlayingTitleY), 17.0f, p.text_dim, gfx::kLeft, 1.0f);
    draw_language_button(cv, ui, p);
    draw_icon_button(cv, ui::playing_pause_rect(), ui.paused ? Icon::Play : Icon::Pause, ui,
                     ui.hover == ui::kHoverPause, ui::is_pressed(ui, ui::kHoverPause), false, p);
    draw_icon_button(cv, ui::playing_icon_rect(0), ui.settings.sound ? Icon::SoundOn : Icon::SoundOff,
                     ui, ui.hover == ui::kHoverSound, ui::is_pressed(ui, ui::kHoverSound), false, p);
    draw_icon_button(cv, ui::playing_icon_rect(1), Icon::Settings, ui, ui.hover == ui::kHoverGear,
                     ui::is_pressed(ui, ui::kHoverGear), false, p);
    // En el puzle, un botón «pista» marca la casilla de la solución.
    if (ui.puzzle && !game.is_over()) {
        draw_button(cv, ui::playing_hint_rect(), i18n::t("playing.hint_btn"), BtnKind::Pill, ui,
                    ui.hover == ui::kHoverHint, ui::is_pressed(ui, ui::kHoverHint), false,
                    Icon::Puzzle, false, p);
    }

    if (ui.online || ui.daily || ui.puzzle) {
        // Píldora superior: en online, rol + rival; en el reto diario, la
        // fecha (el reto es el mismo para todo el mundo).
        std::string info;
        bool ready = true;
        if (ui.online) {
            info = std::string(i18n::t("online.you_are")) + std::string(1, ui.my_role) +
                   (ui.online_ready && !ui.peer.empty()
                        ? std::string(i18n::t("online.rival")) + ui.peer
                        : std::string());
            ready = ui.online_ready;
        } else if (ui.puzzle) {
            info = std::string(i18n::t(ui.puzzle_yesterday   ? "playing.puzzle_yesterday"
                                      : (ui.puzzle_free ? "playing.puzzle_free" : "playing.puzzle"))) +
                   ui.puzzle_date;
        } else {
            info = std::string(i18n::t("playing.daily")) + ui.daily_date;
        }
        const float px = 9.5f;
        const float w = font::text_width(info, px, 0.8f) + 30.0f;
        const float x = (ui::kScreenWidth - w) * 0.5f;
        cv.round_rect(x, 74.0f, w, 22.0f, 11.0f, ui::with_alpha(p.card, 215));
        cv.round_rect_ring(x, 74.0f, w, 22.0f, 11.0f, 1.2f,
                           ui::with_alpha(ready ? p.accent2 : p.border, 220));
        cv.circle(x + 12.0f, 85.0f, 3.0f, ready ? p.accent2 : p.highlight);
        cv.text(info, x + w * 0.5f + 6.0f, centered_y(74.0f, 22.0f, px), px,
                ready ? p.text : p.text_dim, gfx::kCenter, 0.8f);
    }

    draw_score_chips(cv, ui, p);
    draw_turn_pill(cv, ui, game, p);

    const double shake = ui::shake_offset_y(ui);
    const bool my_turn = !ui.online || (ui.online_ready && game.turn() == static_cast<domain::Player>(ui.my_role));
    const bool allow_play = !game.is_over() && !ui.machine_thinking && my_turn && !ui.spectator &&
                            !(ui.online && !ui.online_ready);
    draw_board(cv, game, ui, p, allow_play, static_cast<float>(shake));

    // Pista del puzle: un aro que late alrededor de la casilla de la solución.
    if (ui.hint_cell >= 0 && ui.hint_cell < game.board().cell_count() &&
        game.board().is_free(ui.hint_cell)) {
        const SDL_Rect hr = ui::cell_rect(ui.hint_cell, game.board().side());
        const float pulse =
            motion_ok(ui) ? (0.5f + 0.5f * std::sin(static_cast<float>(ui.anim_now) / 170.0))
                          : 0.6f;
        const float grow = 3.0f + 3.0f * pulse;
        cv.round_rect_ring(static_cast<float>(hr.x) - grow, static_cast<float>(hr.y) - grow,
                           static_cast<float>(hr.w) + 2.0f * grow,
                           static_cast<float>(hr.h) + 2.0f * grow, 16.0f + grow, 2.4f,
                           ui::with_alpha(p.highlight, static_cast<Uint8>(150 + 100 * pulse)));
        cv.sparkle(static_cast<float>(ui::cell_center_x(ui.hint_cell, game.board().side())),
                   static_cast<float>(hr.y) - 12.0f, 7.0f + 3.0f * pulse, p.highlight,
                   static_cast<Uint8>(140 + 100 * pulse));
    }

    if (ui.settings.show_nodes && ui.nodes_searched > 0 && !ui.online) {
        cv.text(std::string(i18n::t("playing.nodes")) + std::to_string(ui.nodes_searched),
                ui::kScreenWidth * 0.5f, static_cast<float>(ui::kPlayingNodesY), 9.5f,
                ui::with_alpha(p.text_dim, 190), gfx::kCenter, 0.6f);
    }

    // Botones inferiores.
    draw_button(cv, ui::playing_button_rect(0), i18n::t("playing.new"), BtnKind::Secondary, ui,
                ui.hover == ui::kHoverNew, ui::is_pressed(ui, ui::kHoverNew), false, Icon::New, true,
                p);
    const bool undo_ok = ui.can_undo && !ui.online;
    draw_button(cv, ui::playing_button_rect(1), i18n::t("playing.undo"), BtnKind::Secondary, ui,
                ui.hover == ui::kHoverUndo && undo_ok, ui::is_pressed(ui, ui::kHoverUndo), false,
                Icon::Undo, true, p);
    if (!undo_ok) {
        // Deshabilitado: velo tenue encima.
        const SDL_Rect r = ui::playing_button_rect(1);
        cv.round_rect(static_cast<float>(r.x), static_cast<float>(r.y), static_cast<float>(r.w),
                      static_cast<float>(r.h), 14.0f, ui::with_alpha(p.bg_top, 120));
    }
    draw_button(cv, ui::playing_button_rect(2), i18n::t("playing.menu"), BtnKind::Secondary, ui,
                ui.hover == ui::kHoverMenuPlaying, ui::is_pressed(ui, ui::kHoverMenuPlaying), false,
                Icon::Menu, true, p);

    std::string hint = i18n::t("playing.hint");
    if (ui.online) hint = i18n::t("playing.hint_online");
    cv.text(hint, ui::kScreenWidth * 0.5f, static_cast<float>(ui::kPlayingHintY), 8.5f,
            ui::with_alpha(p.text_dim, 170), gfx::kCenter, 0.7f);

    // Pausa: velo oscuro y tarjeta con el aviso. Mientras está en pausa no se
    // puede jugar ni la máquina mueve; P o ESC (o el botón) continúan.
    if (ui.paused) {
        cv.quad(0.0f, 0.0f, static_cast<float>(ui::kScreenWidth),
                static_cast<float>(ui::kScreenHeight), ui::with_alpha(p.bg_top, 180));
        const SDL_Rect card{70, 296, 420, 180};
        const float cx = static_cast<float>(card.x);
        const float cy = static_cast<float>(card.y);
        const float cw = static_cast<float>(card.w);
        const float ch = static_cast<float>(card.h);
        const float mid = ui::kScreenWidth * 0.5f;
        cv.glow_round_rect(cx, cy, cw, ch, 26.0f, 14.0f, p.accent, 70);
        cv.soft_shadow(cx, cy, cw, ch, 26.0f, 14.0f, 120);
        cv.round_rect(cx, cy, cw, ch, 26.0f, ui::with_alpha(p.card, 246));
        cv.round_rect_ring(cx, cy, cw, ch, 26.0f, 1.5f,
                           ui::with_alpha(ui::mix(p.border, p.accent, 0.4f), 235));
        draw_edge_sheen(cv, cx, cy, cw, 26.0f, ui, p.accent2, 0.3f);
        gfx::icon(cv, Icon::Pause, mid, cy + 46.0f, 36.0f, p.accent, 3.4f);
        cv.text_shadow(i18n::t("playing.paused"), mid, cy + 92.0f, 26.0f, p.accent,
                       gfx::kCenter, 1.8f, 2.4f, 70);
        cv.text_gradient(i18n::t("playing.paused"), mid, cy + 92.0f, 26.0f,
                         ui::lighten(p.accent, 0.18f), p.accent2, gfx::kCenter);
        cv.text(i18n::t("playing.paused_hint"), mid, cy + 138.0f, 10.5f, p.text_dim,
                gfx::kCenter, 1.2f);
    }
}

// --- Pantalla: RESULTADO ------------------------------------------------------------------
void draw_confetti(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    if (!motion_ok(ui) || ui.win_time < 0) return;
    const Uint32 elapsed = ui.anim_now - static_cast<Uint32>(ui.win_time);
    if (elapsed > 1800) return;
    const float t = static_cast<float>(elapsed) / 1000.0f;
    const SDL_Color colors[4] = {p.accent, p.player_x, p.player_o, p.highlight};
    for (int i = 0; i < 44; ++i) {
        const float seed = static_cast<float>(i) * 7.31f + 0.7f;
        const float x = std::fmod(seed * 91.0f, 560.0f) + 18.0f * std::sin(t * 3.0f + seed);
        const float speed = 90.0f + std::fmod(seed * 13.0f, 120.0f);
        const float y = -20.0f + speed * t * 1.4f;
        const float size = 3.5f + std::fmod(seed * 5.0f, 4.0f);
        const float rot = t * 6.0f + seed;
        const float dx = size * std::cos(rot);
        const float dy = size * std::sin(rot);
        const Uint8 alpha = static_cast<Uint8>(235 * std::max(0.0, 1.0 - t / 1.8f));
        SDL_Color c = ui::with_alpha(colors[i % 4], alpha);
        cv.capsule(x - dx, y - dy, x + dx, y + dy, 2.6f, c);
    }
    // Destellos que estallan y se apagan (brillos de cuatro puntas).
    for (int i = 0; i < 14; ++i) {
        const float seed = static_cast<float>(i) * 4.13f + 0.3f;
        const float x = std::fmod(seed * 127.0f, 520.0f) + 20.0f;
        const float y = std::fmod(seed * 71.0f, 420.0f) + 40.0f;
        const float tw = 0.5f + 0.5f * std::sin(t * 9.0f + seed);
        const float size = (4.0f + 6.0f * tw) * (1.0f - t / 1.8f);
        if (size <= 0.5f) continue;
        cv.sparkle(x, y, size, SDL_Color{255, 255, 255, 255},
                   static_cast<Uint8>(200 * std::max(0.0, 1.0 - t / 1.8f)));
    }
}

void draw_result(Canvas& cv, const game::Session& game, const ui::UiState& ui, const Palette& p) {
    // Tablero de fondo (sin botones) y velo oscuro encima.
    draw_background(cv, ui, p);
    draw_board(cv, game, ui, p, false, 0.0f);
    cv.quad(0.0f, 0.0f, static_cast<float>(ui::kScreenWidth), static_cast<float>(ui::kScreenHeight),
            ui::with_alpha(p.bg_top, 130));
    draw_confetti(cv, ui, p);

    // Tarjeta de resultado.
    const SDL_Rect card{ui::kResultCardX, ui::kResultCardY, ui::kResultCardW, ui::kResultCardH};
    const float cx = static_cast<float>(card.x);
    const float cy = static_cast<float>(card.y);
    const float cw = static_cast<float>(card.w);
    const float ch = static_cast<float>(card.h);
    // La barra de acento crece desde el centro al entrar (animación de entrada).
    const double since = static_cast<double>(ui.anim_now - ui.screen_time);
    const double bar_t = motion_ok(ui) ? ui::ease_out(since / 320.0) : 1.0;
    cv.glow_round_rect(cx, cy, cw, ch, 28.0f, 18.0f, p.accent,
                       static_cast<Uint8>(34 + 18 * wave(ui.anim_now, 2400.0f)));
    cv.soft_shadow(cx, cy, cw, ch, 28.0f, 16.0f, 110);
    cv.round_rect(cx, cy, cw, ch, 28.0f, ui::with_alpha(p.card, 250));
    cv.round_rect_ring(cx, cy, cw, ch, 28.0f, 1.6f,
                       ui::with_alpha(ui::mix(p.border, p.accent, 0.35f), 240));
    draw_edge_sheen(cv, cx, cy, cw, 28.0f, ui, p.accent2, 0.0f);
    // Barra superior de acento.
    const float bar_w = static_cast<float>((cw - 48.0) * bar_t);
    if (bar_w > 4.0f) {
        const float bar_x = cx + (cw - 48.0f) * 0.5f - bar_w * 0.5f;
        cv.round_rect(bar_x, cy - 3.0f, bar_w, 6.0f, 3.0f, p.accent);
        if (bar_w > 12.0f) {
            cv.round_rect(bar_x, cy - 3.0f, bar_w * 0.5f, 6.0f, 3.0f, p.accent2);
        }
    }

    cv.text(i18n::t("result.title"), ui::kScreenWidth * 0.5f, cy + 22.0f, 10.0f, p.text_dim,
            gfx::kCenter, 1.8f);

    // Frase grande con degradado.
    std::string big;
    std::string sub;
    SDL_Color accent_top = ui::lighten(p.accent, 0.15f);
    SDL_Color accent_bottom = p.accent2;
    switch (game.state()) {
        case domain::State::XWins:
            big = i18n::t("result.x_wins");
            accent_top = ui::lighten(p.player_x, 0.2f);
            accent_bottom = p.player_x;
            break;
        case domain::State::OWins:
            big = i18n::t("result.o_wins");
            accent_top = ui::lighten(p.player_o, 0.2f);
            accent_bottom = p.player_o;
            break;
        case domain::State::Draw:
            big = i18n::t("result.draw");
            accent_top = ui::lighten(p.text, 0.2f);
            accent_bottom = p.text;
            break;
        default:
            big = i18n::t("result.in_progress");
            break;
    }
    const int total_moves =
        std::max(0, static_cast<int>(game.history().size()) - ui.preset_moves);
    sub = std::to_string(total_moves) +
          std::string(total_moves == 1 ? i18n::t("result.move_one") : i18n::t("result.move_many"));
    if (game.state() == domain::State::Draw) sub = i18n::t("result.board_full");

    cv.text_shadow(big, ui::kScreenWidth * 0.5f, cy + 46.0f, 36.0f, p.accent, gfx::kCenter, 2.0f,
                   3.0f, 80);
    cv.text_gradient(big, ui::kScreenWidth * 0.5f, cy + 46.0f, 36.0f, accent_top, accent_bottom,
                     gfx::kCenter);
    // Destellos junto a la frase del resultado.
    if (motion_ok(ui)) {
        for (int i = 0; i < 2; ++i) {
            const float side = (i == 0) ? -1.0f : 1.0f;
            const float tw = wave(ui.anim_now, 1100.0f, i * 0.5f);
            cv.sparkle(ui::kScreenWidth * 0.5f + side * 150.0f, cy + 62.0f, 7.0f + 5.0f * tw,
                       p.highlight, static_cast<Uint8>(110 + 120 * tw));
        }
    }
    cv.text(sub, ui::kScreenWidth * 0.5f, cy + 100.0f, 11.0f, p.text_dim, gfx::kCenter, 1.4f);

    // Marcador de la sesión.
    const std::string score = "X " + std::to_string(ui.score_x) + "   ·   O " +
                              std::to_string(ui.score_o) + "   ·   " + i18n::t("result.draws_short") +
                              " " + std::to_string(ui.draws);
    cv.text(score, ui::kScreenWidth * 0.5f, cy + 136.0f, 14.0f, p.text, gfx::kCenter, 0.8f);

    // En reto/puzle diario: botón para copiar el resultado y compartirlo.
    if (ui.daily || ui.puzzle) {
        draw_button(cv, ui::result_share_rect(), i18n::t("share.title"), BtnKind::Pill, ui,
                    ui.hover == ui::kHoverShare, ui::is_pressed(ui, ui::kHoverShare), false,
                    Icon::Share, true, p);
    }

    // Botones.
    draw_button(cv, ui::result_button_rect(0), i18n::t("result.rematch"), BtnKind::Primary, ui,
                ui.hover == ui::kHoverRevancha, ui::is_pressed(ui, ui::kHoverRevancha), false,
                Icon::New, true, p);
    draw_button(cv, ui::result_button_rect(1), i18n::t("result.menu"), BtnKind::Secondary, ui,
                ui.hover == ui::kHoverMenuResult, ui::is_pressed(ui, ui::kHoverMenuResult), false,
                Icon::Menu, true, p);
    draw_button(cv, ui::result_button_rect(2), i18n::t("result.stats"), BtnKind::Secondary, ui,
                ui.hover == ui::kHoverStatsResult, ui::is_pressed(ui, ui::kHoverStatsResult), false,
                Icon::Trophy, true, p);

    // Pista de pie; si acaba de exportarse el tablero, el aviso ocupa su lugar.
    if (ui.status.empty()) {
        cv.text(i18n::t("result.hint"), ui::kScreenWidth * 0.5f, cy + ch - 34.0f, 9.0f,
                ui::with_alpha(p.text_dim, 190), gfx::kCenter, 0.9f);
    } else {
        cv.text(ui.status, ui::kScreenWidth * 0.5f, cy + ch - 34.0f, 9.0f,
                ui.status_tone == 1 ? p.accent : ui::with_alpha(p.text_dim, 220), gfx::kCenter,
                0.9f);
    }
}

// --- Panel: COMPARTIR (texto del reto/puzle listo para pegar) ------------------------
void draw_share(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    cv.quad(0.0f, 0.0f, static_cast<float>(ui::kScreenWidth),
            static_cast<float>(ui::kScreenHeight), ui::with_alpha(p.bg_top, 185));
    const SDL_Rect card{ui::kShareCardX, ui::kShareCardY, ui::kShareCardW, ui::kShareCardH};
    const float cx = static_cast<float>(card.x);
    const float cy = static_cast<float>(card.y);
    const float cw = static_cast<float>(card.w);
    const float ch = static_cast<float>(card.h);
    const float mid = cx + cw * 0.5f;
    cv.glow_round_rect(cx, cy, cw, ch, 28.0f, 18.0f, p.accent,
                       static_cast<Uint8>(34 + 18 * wave(ui.anim_now, 2400.0f)));
    cv.soft_shadow(cx, cy, cw, ch, 28.0f, 16.0f, 110);
    cv.round_rect(cx, cy, cw, ch, 28.0f, ui::with_alpha(p.card, 252));
    cv.round_rect_ring(cx, cy, cw, ch, 28.0f, 1.6f,
                       ui::with_alpha(ui::mix(p.border, p.accent, 0.35f), 240));
    draw_edge_sheen(cv, cx, cy, cw, 28.0f, ui, p.accent2, 0.0f);

    cv.text_shadow(i18n::t("share.title"), mid, cy + 34.0f, 22.0f, p.accent, gfx::kCenter, 2.0f,
                   2.5f, 80);
    cv.text_gradient(i18n::t("share.title"), mid, cy + 34.0f, 22.0f,
                     ui::lighten(p.accent, 0.15f), p.accent2, gfx::kCenter);

    // Líneas del texto (las mismas que van al portapapeles, sin emojis: la
    // fuente vectorial no los dibuja). Si una línea no cabe a lo ancho de la
    // tarjeta (típico con «texto grande») se parte y el interlineado se aprieta.
    const float share_inner = cw - 30.0f;
    float line_px = 13.0f;
    float spacing = 30.0f;
    std::vector<std::string> lines;
    for (int attempt = 0; attempt < 4; ++attempt) {
        lines.clear();
        for (const std::string& line : ui.share_lines) {
            const std::vector<std::string> parts = wrap_text(line, line_px, share_inner, 0.8f);
            lines.insert(lines.end(), parts.begin(), parts.end());
        }
        const int n = static_cast<int>(lines.size());
        spacing = n > 1 ? (100.0f - line_px) / static_cast<float>(n - 1) : 30.0f;
        spacing = std::min(30.0f, spacing);
        const float drawn = line_px * font::scale_for(line_px);
        if (n <= 1 || spacing >= drawn * 1.4f) break;
        line_px *= 0.9f;
    }
    float y = cy + 96.0f;
    for (const std::string& line : lines) {
        cv.text(line, mid, y, line_px, p.text, gfx::kCenter, 0.8f);
        y += spacing;
    }
    cv.quad(cx + 40.0f, cy + 196.0f, cw - 80.0f, 1.0f, ui::with_alpha(p.border, 150));
    const bool sent = ui.share_sheet || ui.share_copied;
    cv.text(i18n::t(ui.share_sheet ? "share.sent"
                                  : (ui.share_copied ? "share.copied" : "share.manual")),
            mid, cy + 222.0f, 10.0f, sent ? p.accent2 : p.text_dim, gfx::kCenter, 1.2f);

    draw_button(cv, ui::share_close_rect(), i18n::t("share.close"), BtnKind::Primary, ui,
                ui.hover == ui::kHoverShareClose, ui::is_pressed(ui, ui::kHoverShareClose), false,
                Icon::Back, true, p);
    cv.text(i18n::t("share.hint"), mid, static_cast<float>(ui::kShareHintY), 9.0f,
            ui::with_alpha(p.text_dim, 190), gfx::kCenter, 1.0f);
}

// --- Pantalla: ESTADÍSTICAS ----------------------------------------------------------------
// Página 3 de ESTADÍSTICAS: logros. Cada fila lleva su marca (llena si está
// desbloqueado), el nombre, la descripción y el progreso (3/10).
void draw_stats_achievements(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    static const char* kNames[stats::kAchievements] = {
        "ach.first_win",  "ach.ten_wins",       "ach.win_normal",   "ach.win_invincible",
        "ach.draw_invincible", "ach.daily_one", "ach.streak_3",     "ach.streak_7",
        "ach.puzzle_one", "ach.puzzle_five",    "ach.big_board",    "ach.all_levels",
        "ach.veteran"};
    static const char* kDescs[stats::kAchievements] = {
        "ach.first_win_d",  "ach.ten_wins_d",       "ach.win_normal_d",   "ach.win_invincible_d",
        "ach.draw_invincible_d", "ach.daily_one_d", "ach.streak_3_d",     "ach.streak_7_d",
        "ach.puzzle_one_d", "ach.puzzle_five_d",    "ach.big_board_d",    "ach.all_levels_d",
        "ach.veteran_d"};

    int unlocked = 0;
    for (int i = 0; i < stats::kAchievements; ++i) unlocked += ui.ach_unlocked[i] ? 1 : 0;
    cv.text(std::string(i18n::t("stats.ach_title")) + "  " + std::to_string(unlocked) + "/" +
                std::to_string(stats::kAchievements),
            56.0f, 136.0f, 9.0f, p.text_dim, gfx::kLeft, 1.4f);

    const float x0 = 60.0f;
    const float right = 504.0f;
    const float row_h = 24.0f;
    const float y0 = 152.0f;
    for (int i = 0; i < stats::kAchievements; ++i) {
        const float y = y0 + static_cast<float>(i) * row_h;
        const bool on = ui.ach_unlocked[i] != 0;
        // Marca: cuadradito lleno si está desbloqueado, hueco si no.
        cv.round_rect(x0, y + 4.0f, 13.0f, 13.0f, 4.0f,
                      on ? p.accent : ui::with_alpha(p.bg_top, 190));
        cv.round_rect_ring(x0, y + 4.0f, 13.0f, 13.0f, 4.0f, 1.1f,
                           ui::with_alpha(on ? p.accent : p.border, on ? 255 : 190));
        if (on) {
            // Tick dentro del cuadradito (dos trazos).
            const float tx = x0 + 3.2f;
            const float ty = y + 10.6f;
            const float t1[4] = {tx, ty, tx + 2.4f, ty + 2.6f};
            const float t2[4] = {tx + 2.4f, ty + 2.6f, tx + 7.0f, ty - 2.6f};
            cv.polyline(t1, 2, 1.7f, ui::with_alpha(p.bg_top, 255), false);
            cv.polyline(t2, 2, 1.7f, ui::with_alpha(p.bg_top, 255), false);
        }
        cv.text(i18n::t(kNames[i]), x0 + 22.0f, y + 3.0f, 9.5f, on ? p.text : p.text_dim,
                gfx::kLeft, 0.7f);
        // Con «texto grande» la descripción se coloca detrás de la columna de
        // nombres (manda la más ancha) para tener sitio hasta el progreso.
        float desc_x = 300.0f;
        if (ui.settings.big_text) {
            float name_w = 0.0f;
            for (int k = 0; k < stats::kAchievements; ++k) {
                name_w = std::max(name_w, font::text_width(i18n::t(kNames[k]), 9.5f, 0.7f));
            }
            desc_x = std::min(300.0f, x0 + 22.0f + name_w + 12.0f);
        }
        cv.text(i18n::t(kDescs[i]), desc_x, y + 4.0f,
                fit_px(i18n::t(kDescs[i]), 8.0f, right - desc_x - 44.0f, 0.4f),
                ui::with_alpha(p.text_dim, on ? 215 : 150), gfx::kLeft, 0.4f);
        const int target = ui.ach_target[i] > 0 ? ui.ach_target[i] : 1;
        const int progress = ui.ach_progress[i];
        cv.text(std::to_string(progress) + "/" + std::to_string(target), right, y + 3.0f, 8.5f,
                on ? p.accent2 : ui::with_alpha(p.text_dim, 190), gfx::kRight, 0.5f);
    }
}

// Página 1 de ESTADÍSTICAS: niveles, totales, reto y puzle de hoy, actividad de
// los últimos 7 días y últimas partidas.
void draw_stats_levels(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    struct Row {
        const char* name;
        std::uint64_t w, l, d;
    };
    const Row rows[3] = {
        {i18n::t("level.easy"), ui.stats_easy_w, ui.stats_easy_l, ui.stats_easy_d},
        {i18n::t("level.normal"), ui.stats_normal_w, ui.stats_normal_l, ui.stats_normal_d},
        {i18n::t("level.invincible"), ui.stats_inv_w, ui.stats_inv_l, ui.stats_inv_d},
    };
    std::uint64_t total_all = 0, wins_all = 0;
    for (int i = 0; i < 3; ++i) {
        const SDL_Rect r = ui::stats_row_rect(i);
        const float x = static_cast<float>(r.x);
        const float y = static_cast<float>(r.y);
        const float w = static_cast<float>(r.w);
        const std::uint64_t total = rows[i].w + rows[i].l + rows[i].d;
        total_all += total;
        wins_all += rows[i].w;

        cv.text(rows[i].name, x, y + 2.0f, 15.0f, p.text, gfx::kLeft, 1.0f);
        // Números W / L / D alineados a la derecha.
        const float right = x + w;
        cv.text(std::string(i18n::t("stats.w")) + std::to_string(rows[i].w), right - 230.0f,
                y + 4.0f, 14.0f, p.player_x, gfx::kRight);
        cv.text(std::string(i18n::t("stats.l")) + std::to_string(rows[i].l), right - 170.0f,
                y + 4.0f, 14.0f, p.player_o, gfx::kRight);
        cv.text(std::string(i18n::t("stats.d")) + std::to_string(rows[i].d), right - 110.0f,
                y + 4.0f, 14.0f, p.text, gfx::kRight);
        cv.text(std::to_string(total) +
                    std::string(total == 1 ? i18n::t("stats.game_one") : i18n::t("stats.game_many")),
                right, y + 4.0f, 10.5f, p.text_dim, gfx::kRight, 0.5f);

        // Barra de victorias.
        const float bar_y = y + 44.0f;
        const float bar_h = 9.0f;
        cv.round_rect(x, bar_y, w, bar_h, 4.5f, ui::with_alpha(p.bg_top, 200));
        cv.round_rect_ring(x, bar_y, w, bar_h, 4.5f, 1.0f, ui::with_alpha(p.border, 180));
        if (total > 0) {
            const float frac = static_cast<float>(static_cast<double>(rows[i].w) / static_cast<double>(total));
            if (frac > 0.02f) {
                cv.gradient_rect(x, bar_y, std::max(9.0f, w * frac), bar_h, p.accent, p.accent2);
                // Brillo que recorre la barra de victorias.
                if (motion_ok(ui)) {
                    const float t = std::fmod(static_cast<float>(ui.anim_now) / 2200.0f + i * 0.3f, 1.0f);
                    const float bx = x + std::max(9.0f, w * frac) * t;
                    cv.soft_circle(bx, bar_y + bar_h * 0.5f, 9.0f, SDL_Color{255, 255, 255, 255},
                                   static_cast<Uint8>(110 * std::sin(kPi * t)));
                }
            }
            const int pct = static_cast<int>(std::lround(100.0 * static_cast<double>(rows[i].w) /
                                                         static_cast<double>(total)));
            cv.text(std::to_string(pct) + i18n::t("stats.win_pct"), right, bar_y + 14.0f, 9.5f,
                    p.text_dim, gfx::kRight, 0.6f);
        } else {
            cv.text(i18n::t("stats.no_data"), right, bar_y + 14.0f, 9.5f,
                    ui::with_alpha(p.text_dim, 160), gfx::kRight, 0.6f);
        }
        if (i < 2) {
            const float ly = y + r.h - 4.0f;
            cv.quad(x, ly, w, 1.0f, ui::with_alpha(p.border, 130));
        }
    }

    // Totales.
    {
        const float y = 384.0f;
        cv.quad(56.0f, y - 12.0f, 448.0f, 1.0f, ui::with_alpha(p.border, 150));
        const int pct = total_all > 0 ? static_cast<int>(std::lround(100.0 * static_cast<double>(wins_all) / static_cast<double>(total_all))) : 0;
        cv.text(std::string(i18n::t("stats.total")) + std::to_string(total_all) +
                    std::string(total_all == 1 ? i18n::t("stats.game_one") : i18n::t("stats.game_many")),
                56.0f, y, 11.0f, p.text, gfx::kLeft, 0.8f);
        cv.text(std::to_string(pct) + i18n::t("stats.win_pct_total"), 504.0f, y, 11.0f,
                total_all > 0 ? p.accent : p.text_dim, gfx::kRight, 0.8f);
    }

    // Reto diario: si hoy ya está hecho y la racha de días seguidos ganados.
    {
        const float y = 402.0f;
        // Tres textos en una línea: cada uno tiene su hueco y se encoge si
        // «texto grande» lo saca de él (con la escala a 1.0 no se tocan).
        const char* reto = i18n::t(ui.daily_today_done ? "stats.daily_today" : "stats.daily_today_todo");
        cv.text(reto, 56.0f, y, fit_px(reto, 9.5f, 150.0f, 0.6f),
                ui.daily_today_done ? p.accent : p.text_dim, gfx::kLeft, 0.6f);
        const std::string streak = std::string(i18n::t("stats.daily_streak")) +
                                   std::to_string(ui.daily_streak) +
                                   std::string(i18n::t("stats.daily_days"));
        cv.text(streak, 504.0f, y, fit_px(streak, 9.5f, 158.0f, 0.6f),
                ui.daily_streak > 0 ? p.accent2 : p.text_dim, gfx::kRight, 0.6f);
        // Puzle de hoy: resuelto, pendiente o fallado (en el centro de la
        // línea). Con «texto grande» no caben tres textos en la fila: el
        // estado del puzle se ve en la tarjeta del menú y en su pantalla.
        if (!ui.settings.big_text) {
            const char* pz = ui.puzzle_today_state == 1   ? "stats.puzzle_today"
                             : ui.puzzle_today_state == 2 ? "stats.puzzle_failed"
                                                          : "stats.puzzle_today_todo";
            cv.text(i18n::t(pz), 280.0f, y, 9.5f,
                    ui.puzzle_today_state == 1 ? p.accent
                    : ui.puzzle_today_state == 2 ? ui::with_alpha(p.text_dim, 200)
                                                 : p.text_dim,
                    gfx::kCenter, 0.6f);
        }
    }

    // Mini-gráfico de actividad: una barra por día de los últimos 7 días.
    // La parte de abajo (acento) son victorias y la de arriba (tenue) el resto
    // de partidas; el carril de hoy lleva un aro.
    {
        cv.text(i18n::t("stats.week"), 56.0f, 418.0f, 8.5f, p.text_dim, gfx::kLeft, 1.2f);
        int max_games = 3;
        for (int i = 0; i < ui::UiState::kWeekDays; ++i) {
            max_games = std::max(max_games, ui.week_games[i]);
        }
        const float base_y = 462.0f;
        const float max_h = 32.0f;
        const float bw = 40.0f;
        const float gap = 24.0f;
        const float x0 = 68.0f;
        for (int i = 0; i < ui::UiState::kWeekDays; ++i) {
            const float x = x0 + static_cast<float>(i) * (bw + gap);
            const int g = ui.week_games[i];
            const int w = ui.week_wins[i];
            const bool today = (i == ui::UiState::kWeekDays - 1);
            cv.round_rect(x, base_y - max_h, bw, max_h, 6.0f, ui::with_alpha(p.bg_top, 170));
            if (today) {
                cv.round_rect_ring(x, base_y - max_h, bw, max_h, 6.0f, 1.1f,
                                   ui::with_alpha(p.accent2, 210));
            }
            if (g > 0) {
                const float h_all = std::max(4.0f, max_h * static_cast<float>(g) /
                                                       static_cast<float>(max_games));
                const float h_win = h_all * static_cast<float>(w) / static_cast<float>(g);
                cv.round_rect(x, base_y - h_all, bw, h_all, 6.0f, ui::with_alpha(p.text_dim, 150));
                if (h_win > 0.5f) {
                    cv.round_rect(x, base_y - h_win, bw, h_win, 5.0f, p.accent);
                }
            }
            if (ui.week_day[i] > 0) {
                cv.text(std::to_string(ui.week_day[i]), x + bw * 0.5f, base_y + 3.0f, 8.0f,
                        today ? p.accent : p.text_dim, gfx::kCenter, 0.4f);
            }
        }
    }

    // Últimas partidas.
    cv.text(i18n::t("stats.recent"), 56.0f, static_cast<float>(ui::kStatsRecentY - 26.0f), 10.0f,
            p.text_dim, gfx::kLeft, 1.4f);
    bool any_replayable = false;
    for (std::size_t i = 0; i < ui.recent.size() && i < 4; ++i) {
        if (i < ui.recent_can_replay.size() && ui.recent_can_replay[i]) any_replayable = true;
    }
    if (any_replayable) {
        // La pista va a la derecha del título: con «texto grande» se encoge
        // para no pisarlo (el hueco es lo que queda entre los dos).
        cv.text(i18n::t("stats.recent_hint"), 504.0f,
                static_cast<float>(ui::kStatsRecentY - 26.0f),
                fit_px(i18n::t("stats.recent_hint"), 8.5f, 288.0f, 0.6f),
                ui::with_alpha(p.text_dim, 210), gfx::kRight, 0.6f);
    }
    if (ui.recent.empty()) {
        cv.text(i18n::t("stats.no_games"), 56.0f, static_cast<float>(ui::kStatsRecentY), 11.0f,
                ui::with_alpha(p.text_dim, 170), gfx::kLeft, 0.8f);
    } else {
        for (std::size_t i = 0; i < ui.recent.size() && i < 4; ++i) {
            const float y = static_cast<float>(ui::kStatsRecentY) + static_cast<float>(i) * 27.0f;
            // Las entradas con jugadas guardadas se pueden abrir: un clic (o
            // Enter tras enfocarlas) las reproduce en la pantalla de repetición.
            const bool can = i < ui.recent_can_replay.size() && ui.recent_can_replay[i];
            const bool hover = can && ui.hover == ui::kHoverRecentBase - static_cast<int>(i);
            cv.round_rect(56.0f, y - 4.0f, 448.0f, 23.0f, 10.0f,
                          ui::with_alpha(hover ? p.card_hi : p.card, hover ? 235 : 170));
            if (hover) {
                cv.round_rect_ring(56.0f, y - 4.0f, 448.0f, 23.0f, 10.0f, 1.1f,
                                   ui::with_alpha(ui::mix(p.border, p.accent, 0.85f), 230));
            }
            cv.text(ui.recent[i], 70.0f, y, 10.5f, p.text, gfx::kLeft, 0.6f);
            if (can) {
                // Marca de «se puede repetir»: un triangulito a la derecha.
                const float tri[6] = {482.0f, y + 0.5f, 482.0f, y + 11.5f, 493.0f, y + 6.0f};
                cv.polyline(tri, 3, 1.7f, hover ? p.accent : ui::with_alpha(p.text_dim, 200), true);
            }
        }
    }

}

// Página 2 de ESTADÍSTICAS: cuántas partidas de cada tipo y un calendario de
// los últimos 28 días (4 semanas) para ver de un vistazo qué días se jugó.
void draw_stats_modes(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    const float x0 = 56.0f;
    const float right = 504.0f;
    const float inner = right - x0;
    cv.text(i18n::t("stats.by_mode"), x0, 136.0f, 9.0f, p.text_dim, gfx::kLeft, 1.4f);
    const char* names[ui::kStatsModes] = {i18n::t("stats.mode_ai"), i18n::t("stats.mode_daily"),
                                          i18n::t("stats.mode_puzzle")};
    for (int i = 0; i < ui::kStatsModes; ++i) {
        // Con «texto grande» las filas respiran un poco más: la línea de
        // «N partidas» crece y, si no, se pegaría a la fila siguiente.
        const float y = 158.0f + static_cast<float>(i) * (ui.settings.big_text ? 44.0f : 40.0f);
        const int total = ui.mode_total[i];
        cv.text(names[i], x0, y, 13.0f, p.text, gfx::kLeft, 0.9f);
        cv.text(std::to_string(ui.mode_won[i]) + i18n::t("stats.w_short") + " " +
                    std::to_string(ui.mode_lost[i]) + i18n::t("stats.l_short") + " " +
                    std::to_string(ui.mode_draw[i]) + i18n::t("stats.d_short"),
                right, y + 1.0f, 11.0f, p.text, gfx::kRight, 0.6f);
        // Barra de victorias del modo.
        const float bar_y = y + 20.0f;
        cv.round_rect(x0, bar_y, inner, 7.0f, 3.5f, ui::with_alpha(p.bg_top, 200));
        cv.round_rect_ring(x0, bar_y, inner, 7.0f, 3.5f, 1.0f, ui::with_alpha(p.border, 170));
        if (total > 0) {
            const float frac = static_cast<float>(ui.mode_won[i]) / static_cast<float>(total);
            if (frac > 0.01f) {
                cv.gradient_rect(x0, bar_y, std::max(7.0f, inner * frac), 7.0f, p.accent, p.accent2);
            }
        }
        cv.text(std::to_string(total) +
                    std::string(total == 1 ? i18n::t("stats.game_one") : i18n::t("stats.game_many")),
                right, bar_y + 9.0f, 8.5f, p.text_dim, gfx::kRight, 0.5f);
    }

    // Calendario de 28 días: 4 filas de 7, de la semana más antigua a hoy.
    cv.text(i18n::t("stats.calendar"), x0, 296.0f, 9.0f, p.text_dim, gfx::kLeft, 1.4f);
    const float cw = 56.0f;
    const float ch = 24.0f;
    const float gap = 10.0f;
    const float gx0 = 58.0f;
    const float gy0 = 310.0f;
    for (int i = 0; i < ui::kStatsCalendarDays; ++i) {
        const int col = i % 7;
        const int row = i / 7;
        const float x = gx0 + static_cast<float>(col) * (cw + gap);
        const float y = gy0 + static_cast<float>(row) * (ch + gap);
        const int v = ui.streak_day[i];
        cv.round_rect(x, y, cw, ch, 6.0f, ui::with_alpha(p.bg_top, 170));
        if (v == 2) {
            cv.gradient_rect(x, y, cw, ch, p.accent, p.accent2);
        } else if (v == 1) {
            cv.round_rect(x, y, cw, ch, 6.0f, ui::with_alpha(p.accent2, 120));
        }
        cv.round_rect_ring(x, y, cw, ch, 6.0f, 1.0f,
                           ui::with_alpha(v == 0 ? p.border : p.accent2, v == 0 ? 150 : 200));
        if (i == ui::kStatsCalendarDays - 1) {
            cv.round_rect_ring(x, y, cw, ch, 6.0f, 1.3f, ui::with_alpha(p.text, 220));
        }
    }
    // Leyenda.
    const float ly = 450.0f;
    struct Chip {
        const char* label;
        SDL_Color color;
        bool ring;
    };
    const Chip chips[3] = {
        {i18n::t("stats.cal_won"), p.accent, false},
        {i18n::t("stats.cal_played"), ui::with_alpha(p.accent2, 150), false},
        {i18n::t("stats.cal_none"), ui::with_alpha(p.bg_top, 200), true},
    };
    float lx = x0;
    for (int i = 0; i < 3; ++i) {
        cv.round_rect(lx, ly, 12.0f, 12.0f, 4.0f, chips[i].color);
        if (chips[i].ring) {
            cv.round_rect_ring(lx, ly, 12.0f, 12.0f, 4.0f, 1.0f, ui::with_alpha(p.border, 190));
        }
        cv.text(chips[i].label, lx + 17.0f, ly - 1.0f, 8.5f, p.text_dim, gfx::kLeft, 0.6f);
        lx += 17.0f + font::text_width(chips[i].label, 8.5f, 0.6f) + 18.0f;
    }
}

void draw_stats(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    cv.text_shadow(i18n::t("stats.title"), ui::kScreenWidth * 0.5f, 44.0f, 30.0f, p.accent,
                   gfx::kCenter, 2.0f, 3.0f, 80);
    cv.text_gradient(i18n::t("stats.title"), ui::kScreenWidth * 0.5f, 44.0f, 30.0f,
                     ui::lighten(p.accent, 0.15f), p.accent2, gfx::kCenter);
    const char* subtitulo = ui.stats_page == 2 ? "stats.subtitle3"
                            : (ui.stats_page == 1 ? "stats.subtitle2" : "stats.subtitle");
    // El subtítulo va entre las dos flechas de página: si «texto grande» lo
    // ensancha, se encoge lo justo para no pisarlas.
    cv.text(i18n::t(subtitulo), ui::kScreenWidth * 0.5f, 86.0f,
            fit_px(i18n::t(subtitulo), 10.5f, 376.0f, 1.4f), p.text_dim, gfx::kCenter, 1.4f);

    // Tarjeta con las tres filas de niveles.
    const SDL_Rect card{40, ui::kStatsCardY, 480, ui::kStatsCardH};
    const float cx = static_cast<float>(card.x);
    const float cy = static_cast<float>(card.y);
    const float cw = static_cast<float>(card.w);
    const float ch = static_cast<float>(card.h);
    cv.glow_round_rect(cx, cy, cw, ch, 24.0f, 12.0f, p.accent,
                       static_cast<Uint8>(28 + 18 * wave(ui.anim_now, 2600.0f)));
    cv.round_rect(cx, cy, cw, ch, 24.0f, ui::with_alpha(p.card, 215));
    cv.round_rect_ring(cx, cy, cw, ch, 24.0f, 1.4f, ui::with_alpha(p.border, 210));
    draw_edge_sheen(cv, cx, cy, cw, 24.0f, ui, p.accent2, 0.2f);

    if (ui.stats_page == 1) {
        draw_stats_modes(cv, ui, p);
    } else if (ui.stats_page == 2) {
        draw_stats_achievements(cv, ui, p);
    } else {
        draw_stats_levels(cv, ui, p);
    }

    // Cambio de página: dos flechas en la cabecera (también con las teclas < >).
    draw_button(cv, ui::stats_prev_rect(), "", BtnKind::Pill, ui, ui.hover == ui::kHoverStatsPrev,
                ui::is_pressed(ui, ui::kHoverStatsPrev), false, Icon::Prev, true, p);
    draw_button(cv, ui::stats_next_rect(), "", BtnKind::Pill, ui, ui.hover == ui::kHoverStatsNext,
                ui::is_pressed(ui, ui::kHoverStatsNext), false, Icon::Next, true, p);

    draw_button(cv, ui::stats_back_rect(), i18n::t("stats.back"), BtnKind::Primary, ui,
                ui.hover == ui::kHoverStatsBack, ui::is_pressed(ui, ui::kHoverStatsBack), false,
                Icon::Back, true, p);
    // Borrar el historial es irreversible: el primer clic arma el botón
    // («¿SEGURO?») y solo el segundo borra. ESC lo desarma.
    const bool armed = ui.confirm_clear;
    draw_button(cv, ui::stats_clear_rect(),
                i18n::t(armed ? "stats.clear_confirm" : "stats.clear"),
                armed ? BtnKind::Primary : BtnKind::Secondary, ui, ui.hover == ui::kHoverStatsClear,
                ui::is_pressed(ui, ui::kHoverStatsClear), false, Icon::Trash, true, p);
    cv.text(i18n::t(ui.stats_page == 1 ? "stats.page_hint" : "stats.back_hint"),
            ui::kScreenWidth * 0.5f, 716.0f, 9.0f, ui::with_alpha(p.text_dim, 180), gfx::kCenter,
            1.0f);
}

// --- Pantalla: CONFIGURACIÓN ------------------------------------------------------------------
void draw_settings(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    cv.text_shadow(i18n::t("settings.title"), ui::kScreenWidth * 0.5f, 44.0f, 30.0f, p.accent,
                   gfx::kCenter, 2.0f, 3.0f, 80);
    cv.text_gradient(i18n::t("settings.title"), ui::kScreenWidth * 0.5f, 44.0f, 30.0f,
                     ui::lighten(p.accent, 0.15f), p.accent2, gfx::kCenter);
    cv.text(i18n::t("settings.subtitle"), ui::kScreenWidth * 0.5f, 86.0f, 10.5f, p.text_dim,
            gfx::kCenter, 1.4f);

    struct Row {
        const char* label;
        const char* options[4];
        int count;
    };
    const Row rows[ui::kSettingsRows] = {
        {i18n::t("settings.theme"),
         {i18n::t("theme.dark"), i18n::t("theme.light"), i18n::t("theme.retro"),
          i18n::t("theme.contrast")},
         4},
        {i18n::t("settings.background"), {i18n::t("settings.animated"), i18n::t("settings.static"), ""}, 2},
        {i18n::t("settings.animations"), {i18n::t("common.on"), i18n::t("common.off"), ""}, 2},
        {i18n::t("settings.quality"), {i18n::t("level.normal"), i18n::t("settings.high"), ""}, 2},
        {i18n::t("settings.nodes"), {i18n::t("common.on"), i18n::t("common.off"), ""}, 2},
        {i18n::t("settings.sound"), {i18n::t("common.on"), i18n::t("common.off"), ""}, 2},
        {i18n::t("settings.board"), {"3", "4", "5"}, 3},
        {i18n::t("settings.k"), {"3", "4", "5"}, 3},
        {i18n::t("settings.language"),
         {i18n::t("settings.language_es"), i18n::t("settings.language_en"),
          i18n::t("settings.language_pt")},
         3},
        {i18n::t("settings.text"),
         {i18n::t("settings.text_normal"), i18n::t("settings.text_big"), ""},
         2},
    };
    const ui::Settings& s = ui.settings;

    for (int row = 0; row < ui::kSettingsRows; ++row) {
        const float row_y = static_cast<float>(ui::kSettingsRowY0 + row * ui::kSettingsRowH);
        const bool row_hover = ui.hover >= ui::kHoverSetBase - row * 10 - 2 &&
                               ui.hover <= ui::kHoverSetBase - row * 10;
        cv.text(rows[row].label, 56.0f, centered_y(row_y, static_cast<float>(ui::kSettingsRowH), 13.0f),
                13.0f, row_hover ? p.text : ui::mix(p.text, p.text_dim, 0.35f), gfx::kLeft, 0.9f);
        for (int col = 0; col < rows[row].count; ++col) {
            const SDL_Rect r = ui::settings_pill(row, col, rows[row].count);
            const int hid = ui::kHoverSetBase - row * 10 - col;
            bool selected = false;
            bool disabled = false;
            switch (row) {
                case 0: selected = s.theme == col; break;
                case 1: selected = (col == 0) == s.background; break;
                case 2: selected = (col == 0) == s.animations; break;
                case 3:
                    selected = (ui.low_perf ? 0 : s.quality) == col;
                    disabled = ui.low_perf && col == 1;  // sin GPU no hay supersampling
                    break;
                case 4: selected = (col == 0) == s.show_nodes; break;
                case 5: selected = (col == 0) == s.sound; break;
                case 6: selected = s.side == 3 + col; break;
                case 7:
                    selected = s.k == 3 + col;
                    disabled = (3 + col) > s.side;  // K no puede superar N
                    break;
                case 8: selected = s.language == col; break;
                case 9: selected = (col == 1) == s.big_text; break;
            }
            const bool hover = ui.hover == hid && !disabled;
            draw_button(cv, r, rows[row].options[col], BtnKind::Pill, ui, hover,
                        ui::is_pressed(ui, hid) && !disabled, selected, Icon::Grid, false, p);
            if (disabled) {
                cv.round_rect(static_cast<float>(r.x), static_cast<float>(r.y),
                              static_cast<float>(r.w), static_cast<float>(r.h),
                              static_cast<float>(r.h) * 0.5f, ui::with_alpha(p.bg_top, 130));
            }
        }
        if (row < ui::kSettingsRows - 1) {
            const float ly = row_y + static_cast<float>(ui::kSettingsRowH) - 4.0f;
            cv.quad(56.0f, ly, 448.0f, 1.0f, ui::with_alpha(p.border, 90));
        }
    }

    draw_button(cv, ui::settings_back_rect(), i18n::t("settings.back"), BtnKind::Primary, ui,
                ui.hover == ui::kHoverSettingsBack, ui::is_pressed(ui, ui::kHoverSettingsBack), false,
                Icon::Back, true, p);
    draw_button(cv, ui::settings_reset_rect(), i18n::t("settings.reset"), BtnKind::Secondary, ui,
                ui.hover == ui::kHoverSettingsReset,
                ui::is_pressed(ui, ui::kHoverSettingsReset), false, Icon::Undo, true, p);
    cv.text(i18n::t("settings.hint"), ui::kScreenWidth * 0.5f, 716.0f, 9.0f,
            ui::with_alpha(p.text_dim, 190), gfx::kCenter, 0.9f);
}

// --- Pantalla: REPETICIÓN -------------------------------------------------------
// Repasa una partida guardada jugada a jugada. El tablero es el mismo que en
// la partida (draw_board); aquí solo cambia lo que hay debajo: progreso y
// controles (anterior, reproducir/pausa, siguiente, salir).
void draw_replay(Canvas& cv, const game::Session& session, const ui::UiState& ui,
                 const Palette& p) {
    cv.text_shadow(i18n::t("replay.title"), ui::kScreenWidth * 0.5f, 44.0f, 30.0f, p.accent,
                   gfx::kCenter, 2.0f, 3.0f, 80);
    cv.text_gradient(i18n::t("replay.title"), ui::kScreenWidth * 0.5f, 44.0f, 30.0f,
                     ui::lighten(p.accent, 0.15f), p.accent2, gfx::kCenter);

    // Subtítulo: fecha · resultado · nivel.
    const char* result = ui.replay.result == 0
                             ? i18n::t("stats.result_win")
                             : (ui.replay.result == 1 ? i18n::t("stats.result_loss")
                                                      : i18n::t("stats.result_draw"));
    const char* level = ui.replay.level == 0
                            ? i18n::t("level.easy")
                            : (ui.replay.level == 1 ? i18n::t("level.normal")
                                                    : i18n::t("level.invincible"));
    const std::string sub = ui.replay.date + "  ·  " + result + "  ·  " + level;
    cv.text(sub, ui::kScreenWidth * 0.5f, 86.0f, 10.5f, p.text_dim, gfx::kCenter, 1.2f);

    // Tablero reconstruido hasta la jugada actual (sin hover ni entrada).
    draw_board(cv, session, ui, p, false, 0.0f);

    // Píldora de progreso: «JUGADA 3 DE 9».
    {
        const int idx = ui.replay.index;
        const int total = ui.replay.total;
        const std::string text = std::string(i18n::t("replay.move")) + std::to_string(idx) +
                                 std::string(i18n::t("replay.of")) + std::to_string(total);
        const float px = 13.0f;
        const float tw = font::text_width(text, px, 0.8f);
        const float w = std::min(440.0f, tw + 54.0f);
        const float x = (ui::kScreenWidth - w) * 0.5f;
        const float y = static_cast<float>(ui::kPlayingTurnY);
        const float h = 30.0f;
        cv.round_rect(x, y, w, h, 15.0f, ui::with_alpha(p.card, 220));
        cv.round_rect_ring(x, y, w, h, 15.0f, 1.3f, ui::with_alpha(p.border, 200));
        const bool at_end = total > 0 && idx >= total;
        const SDL_Color dot = at_end ? p.highlight : (ui.replay.playing ? p.accent2 : p.player_x);
        cv.circle(x + 18.0f, y + h * 0.5f, 4.5f, dot);
        cv.text(text, x + w * 0.5f + 8.0f, centered_y(y, h, px), px, p.text, gfx::kCenter, 0.8f);

        // Barra de progreso bajo la píldora.
        const float bx = 60.0f;
        const float bw = 440.0f;
        const float by = y + 40.0f;
        const float bh = 7.0f;
        cv.round_rect(bx, by, bw, bh, 3.5f, ui::with_alpha(p.bg_top, 210));
        cv.round_rect_ring(bx, by, bw, bh, 3.5f, 1.0f, ui::with_alpha(p.border, 170));
        const float frac = total > 0 ? static_cast<float>(idx) / static_cast<float>(total) : 0.0f;
        if (frac > 0.02f) {
            cv.gradient_rect(bx, by, std::max(7.0f, bw * frac), bh, p.accent, p.accent2);
        }
    }

    // Controles.
    draw_button(cv, ui::replay_button_rect(0), "", BtnKind::Secondary, ui,
                ui.hover == ui::kHoverReplayPrev, ui::is_pressed(ui, ui::kHoverReplayPrev), false,
                Icon::Prev, true, p);
    draw_button(cv, ui::replay_button_rect(1), "", BtnKind::Primary, ui,
                ui.hover == ui::kHoverReplayPlay, ui::is_pressed(ui, ui::kHoverReplayPlay), false,
                ui.replay.playing ? Icon::Pause : Icon::Play, true, p);
    draw_button(cv, ui::replay_button_rect(2), "", BtnKind::Secondary, ui,
                ui.hover == ui::kHoverReplayNext, ui::is_pressed(ui, ui::kHoverReplayNext), false,
                Icon::Next, true, p);
    draw_button(cv, ui::replay_button_rect(3), i18n::t("stats.back"), BtnKind::Secondary, ui,
                ui.hover == ui::kHoverReplayExit, ui::is_pressed(ui, ui::kHoverReplayExit), false,
                Icon::Back, true, p);
    cv.text(i18n::t("replay.hint"), ui::kScreenWidth * 0.5f,
            static_cast<float>(ui::kReplayHintY), 8.5f, ui::with_alpha(p.text_dim, 175),
            gfx::kCenter, 0.7f);
}

// --- Pantalla: CÓMO JUGAR -----------------------------------------------------------
// Cuatro tarjetas: reglas, modos, atajos y notas de la versión web. Todo el
// texto sale de i18n, así que cambia de idioma en caliente como el resto.
void draw_help(Canvas& cv, const ui::UiState& ui, const Palette& p) {
    cv.text_shadow(i18n::t("help.title"), ui::kScreenWidth * 0.5f, 44.0f, 30.0f, p.accent,
                   gfx::kCenter, 2.0f, 3.0f, 80);
    cv.text_gradient(i18n::t("help.title"), ui::kScreenWidth * 0.5f, 44.0f, 30.0f,
                     ui::lighten(p.accent, 0.15f), p.accent2, gfx::kCenter);
    cv.text(i18n::t("help.subtitle"), ui::kScreenWidth * 0.5f, 86.0f, 10.5f, p.text_dim,
            gfx::kCenter, 1.4f);

    struct Section {
        const char* title;
        const char* lines[4];
    };
    const Section sections[ui::kHelpCards] = {
        {i18n::t("help.rules"),
         {i18n::t("help.r1"), i18n::t("help.r2"), i18n::t("help.r3"), ""}},
        {i18n::t("help.modes"),
         {i18n::t("help.m1"), i18n::t("help.m2"), i18n::t("help.m3"), ""}},
        {i18n::t("help.keys"),
         {i18n::t("help.k1"), i18n::t("help.k2"), i18n::t("help.k3"), i18n::t("help.k4")}},
        {i18n::t("help.web"),
         {i18n::t("help.p1"), i18n::t("help.p2"), i18n::t("help.p3"), ""}},
    };
    for (int i = 0; i < ui::kHelpCards; ++i) {
        const SDL_Rect r = ui::help_card_rect(i);
        const float x = static_cast<float>(r.x);
        const float y = static_cast<float>(r.y);
        const float w = static_cast<float>(r.w);
        const float h = static_cast<float>(r.h);
        cv.glow_round_rect(x, y, w, h, 20.0f, 10.0f, p.accent, 26);
        cv.round_rect(x, y, w, h, 20.0f, ui::with_alpha(p.card, 205));
        cv.round_rect_ring(x, y, w, h, 20.0f, 1.3f, ui::with_alpha(p.border, 200));
        draw_edge_sheen(cv, x, y, w, 20.0f, ui, p.accent2, 0.15f * static_cast<float>(i));
        cv.text(sections[i].title, x + 18.0f, y + 10.0f, 10.0f, p.accent, gfx::kLeft, 1.4f);
        // Cuerpo de la tarjeta: cada línea se parte si no cabe a lo ancho (con
        // «texto grande» o en idiomas de frases más largas, como el inglés) y
        // el interlineado se ajusta para que todo quepa dentro de la tarjeta.
        const float inner = w - 36.0f;
        float body_px = 10.5f;
        float spacing = 20.0f;
        std::vector<std::string> lines;
        for (int attempt = 0; attempt < 4; ++attempt) {
            lines.clear();
            for (int l = 0; l < 4; ++l) {
                if (sections[i].lines[l][0] == '\0') continue;
                const std::vector<std::string> parts =
                    wrap_text(sections[i].lines[l], body_px, inner, 0.4f);
                lines.insert(lines.end(), parts.begin(), parts.end());
            }
            const int n = static_cast<int>(lines.size());
            spacing = n > 1 ? (80.0f - body_px) / static_cast<float>(n - 1) : 20.0f;
            spacing = std::min(20.0f, spacing);
            // El interlineado nunca baja de 1.4 veces el alto real del texto
            // (con la escala aplicada): si no cabe, se encoge un paso y se
            // vuelve a partir.
            const float drawn = body_px * font::scale_for(body_px);
            if (n <= 1 || spacing >= drawn * 1.4f) break;
            body_px *= 0.88f;
        }
        for (std::size_t l = 0; l < lines.size(); ++l) {
            cv.text(lines[l], x + 18.0f, y + 32.0f + static_cast<float>(l) * spacing, body_px,
                    p.text, gfx::kLeft, 0.4f);
        }
    }

    draw_button(cv, ui::help_back_rect(), i18n::t("help.back"), BtnKind::Primary, ui,
                ui.hover == ui::kHoverHelpBack, ui::is_pressed(ui, ui::kHoverHelpBack), false,
                Icon::Back, true, p);
    cv.text(i18n::t("help.back_hint"), ui::kScreenWidth * 0.5f,
            static_cast<float>(ui::kHelpHintY), 9.0f, ui::with_alpha(p.text_dim, 190),
            gfx::kCenter, 0.9f);
}

}  // namespace

// ---------------------------------------------------------------------------------
void render(SDL_Renderer* r, const game::Session& game, const ui::UiState& ui,
            const game::Session* replay, const game::Session* attract) {
    const Palette p = ui::palette_for(ui.settings.theme);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

    Canvas cv;
    cv.renderer = r;
    cv.scale = (ui.low_perf || ui.settings.quality == 0) ? 1.0f : 2.0f;
    cv.begin();

    switch (ui.screen) {
        case ui::Screen::Menu:
            draw_background(cv, ui, p);
            if (ui.attract && attract) draw_attract(cv, *attract, ui, p);
            else draw_menu(cv, ui, p);
            break;
        case ui::Screen::Playing:
            draw_background(cv, ui, p);
            draw_playing(cv, game, ui, p);
            break;
        case ui::Screen::Result:
            draw_result(cv, game, ui, p);
            if (ui.share_open) draw_share(cv, ui, p);
            break;
        case ui::Screen::Stats:
            draw_background(cv, ui, p);
            draw_stats(cv, ui, p);
            break;
        case ui::Screen::Settings:
            draw_background(cv, ui, p);
            draw_settings(cv, ui, p);
            break;
        case ui::Screen::Replay:
            draw_background(cv, ui, p);
            if (replay) draw_replay(cv, *replay, ui, p);
            break;
        case ui::Screen::Help:
            draw_background(cv, ui, p);
            draw_help(cv, ui, p);
            break;
    }

    // Fundido de entrada de pantalla: un velo del color del fondo que se aclara.
    const double fade = ui::screen_fade(ui);
    if (fade < 1.0) {
        cv.quad(0.0f, 0.0f, static_cast<float>(ui::kScreenWidth),
                static_cast<float>(ui::kScreenHeight),
                ui::with_alpha(p.bg_top, static_cast<Uint8>(255 * (1.0 - fade))));
    }

    cv.flush();
}
}  // namespace view
