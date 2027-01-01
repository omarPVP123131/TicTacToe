// ============================================================================
//  view.hpp — interfaz de dibujo de la interfaz gráfica.
//  Todas las funciones que pintan usan el modelo de ui.hpp y el estado del
//  juego (game::Session). No contiene lógica de eventos ni de juego.
// ============================================================================
#pragma once

#include <SDL.h>

#include "domain/board.hpp"
#include "game/session.hpp"
#include "ui.hpp"

namespace view {

// Renderiza la pantalla completa según ui.screen. El llamador ya llamó a
// SDL_RenderClear; esta funcion pinta todo el contenido de una sola vez.
// `replay` es la sesión que se está repitiendo (solo en la pantalla REPETICIÓN;
// nullptr en el resto) y `attract` la partida de la IA contra sí misma que se
// dibuja tras el menú cuando está activo el modo demostración.
void render(SDL_Renderer* r, const game::Session& game, const ui::UiState& ui,
            const game::Session* replay = nullptr, const game::Session* attract = nullptr);

}  // namespace view
