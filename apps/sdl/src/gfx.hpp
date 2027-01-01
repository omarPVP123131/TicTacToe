// ============================================================================
//  gfx.hpp — CAJA DE HERRAMIENTAS DE DIBUJO VECTORIAL.
//  Primitivas modernas para SDL2 (sin dependencias): rectángulos redondeados,
//  trazos redondeados, círculos con halo radial, degradados y texto con la
//  fuente vectorial propia. Todo se dibuja en coordenadas lógicas (560×780) y
//  se multiplica por `scale` (supersampling) al emitir los vértices.
//
//  Todo pasa por un LOTE de vértices (SDL_RenderGeometry): la pantalla
//  completa se pinta en unas pocas llamadas, que es lo que permite el
//  supersampling 2× a 60 fps incluso con el renderer software.
// ============================================================================
#pragma once

#include <SDL.h>

#include <string_view>
#include <vector>

namespace gfx {

enum Align { kLeft = 0, kCenter = 1, kRight = 2 };

struct Canvas {
    SDL_Renderer* renderer = nullptr;
    float scale = 2.0f;  // píxeles por unidad lógica

    std::vector<SDL_Vertex> verts;
    std::vector<int> idx;

    void begin();
    void flush();

    // --- Primitivas sólidas ---
    void quad(float x, float y, float w, float h, SDL_Color c);
    void gradient_rect(float x, float y, float w, float h, SDL_Color top, SDL_Color bottom);
    void round_rect(float x, float y, float w, float h, float radius, SDL_Color c);
    void round_rect_ring(float x, float y, float w, float h, float radius, float width,
                         SDL_Color c);
    void circle(float cx, float cy, float r, SDL_Color c);
    void ring(float cx, float cy, float r, float width, SDL_Color c);
    void soft_circle(float cx, float cy, float r, SDL_Color c, Uint8 alpha);  // halo radial
    void capsule(float x1, float y1, float x2, float y2, float width, SDL_Color c);
    void polyline(const float* pts, int count, float width, SDL_Color c, bool closed);
    void arc(float cx, float cy, float r, float width, float a0, float a1, SDL_Color c);

    // --- Efectos vectoriales (comentados en gfx.cpp) ---
    void sparkle(float cx, float cy, float r, SDL_Color c, Uint8 alpha);  // destello de 4 puntas
    void star(float cx, float cy, float r_out, float r_in, int points, SDL_Color c);
    void glow_round_rect(float x, float y, float w, float h, float radius, float spread,
                         SDL_Color c, Uint8 alpha);  // halo exterior por capas
    void soft_shadow(float x, float y, float w, float h, float radius, float spread,
                     Uint8 alpha);

    // --- Texto (fuente vectorial) ---
    void text(std::string_view s, float x, float y, float px, SDL_Color c, int align,
              float tracking = 0.0f);
    void text_gradient(std::string_view s, float x, float y, float px, SDL_Color top,
                       SDL_Color bottom, int align, float tracking = 0.0f);
    void text_shadow(std::string_view s, float x, float y, float px, SDL_Color c, int align,
                     float dx, float dy, Uint8 alpha);

    // --- API de bajo nivel (usada por las primitivas de arriba) ---
    void vertex(float x, float y, SDL_Color c);
    void add_tri(int a, int b, int c);
    void add_polyline_geometry(const float* pts, int count, float width, bool closed,
                               SDL_Color c, SDL_Color top, SDL_Color bottom, float grad_y0,
                               float grad_h, bool gradient);
    void add_circle_fan(float cx, float cy, float r, SDL_Color c, int segments);
};

// --- Iconos vectoriales (trazo), en un cuadrado de lado `size` centrado -------
enum class Icon {
    Ai,
    Players,
    Online,
    Undo,
    New,
    Menu,
    Settings,
    Stats,
    SoundOn,
    SoundOff,
    Back,
    Trophy,
    Grid,
    Play,
    Pause,
    Prev,
    Next,
    Calendar,
    Eye,
    Help,
    Puzzle,
    Share,
    Trash,
};

void icon(Canvas& cv, Icon id, float cx, float cy, float size, SDL_Color c, float stroke);

}  // namespace gfx