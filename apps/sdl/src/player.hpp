// ============================================================================
//  player.hpp — reproductor de efectos de sonido para el frontend SDL.
//  Encapsula la API de audio de SDL2 y reproduce los bytes WAV que genera la
//  librería sound. Permite silenciar/activar. Es responsabilidad de E/S: vive
//  en el frontend, no en las librerías de dominio.
// ============================================================================
#pragma once

#include <SDL.h>

#include <cstdint>
#include <vector>

namespace player {

class SoundPlayer {
public:
    // Inicia el dispositivo de audio. Si falla, queda en modo silencioso y no
    // lanza: el juego sigue funcionando sin sonido.
    void open();
    // Cierra el dispositivo de audio.
    void close() noexcept;

    // Reproduce un efecto WAV (PCM 16 bits, 44100 Hz, mono). Silenciado si el
    // usuario lo ha activado. Es seguro llamarle antes de open().
    void play(const std::vector<std::uint8_t>& wav);

    // Toggle de silencio. Devuelve el estado nuevo (true = sonido activo).
    bool toggle_mute() noexcept {
        enabled_ = !enabled_;
        return enabled_;
    }
    // Fija el estado del sonido (true = activo). Lo usa la configuración.
    void set_enabled(bool on) noexcept { enabled_ = on; }
    [[nodiscard]] bool is_enabled() const noexcept { return enabled_; }

private:
    SDL_AudioDeviceID device_ = 0;
    bool enabled_ = true;
};

}  // namespace player