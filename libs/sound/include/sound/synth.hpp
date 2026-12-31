// ============================================================================
//  sound :: synth
//  Módulo SONIDO. Responsabilidad única: sintetizar efectos de sonido
//  (tick, click, victory, draw) como datos WAV en memoria, sin E/S.
//
//  ¿Por qué sintetizar y no descargar fx o usar SDL_mixer? Porque SDL_mixer y
//  los ficheros de audio son dependencias del sistema difíciles de instalar
//  en Codespaces/Windows (la restricción real del autor: no tiene PC). Al
//  generar los tonos en código, el juego sigue siendo autocontenido, compila
//  igual en cualquier plataforma y la reproducibilidad no se rompe.
//
//  Cada función devuelve bytes WAV (PCM 16 bits, 44100 Hz, mono) listos para
//  reproducir. El frontend los reproduce con la API de audio de SDL2 (sin
//  extras).
// ============================================================================
#pragma once

#include <cstdint>
#include <vector>

namespace sound {

/// Genera el efecto "tick" (tic): tono breve de una ficha al colocarse.
[[nodiscard]] std::vector<std::uint8_t> tick();

/// Genera el efecto "click" (clic): tono breve y agudo para pulsaciones de botones.
[[nodiscard]] std::vector<std::uint8_t> click();

/// Genera el efecto "victory" (victoria): arpegio ascendente de tres notas.
[[nodiscard]] std::vector<std::uint8_t> victory();

/// Genera el efecto "draw" (empate): dos notas descendentes, más largas.
[[nodiscard]] std::vector<std::uint8_t> draw();

}  // namespace sound
