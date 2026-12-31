// ============================================================================
//  player.cpp — implementación del reproductor de efectos de sonido.
//  Usa SDL_OpenAudio + SDL_QueueAudio para reproducir PCM sin dependencias
//  extra (no SDL_mixer). Los bytes WAV generados por sound::synth incluyen
//  encabezado de 44 bytes; aquí se despeja para enviar solo el PCM.
// ============================================================================
#include "player.hpp"

#include <cstdio>

namespace player {

void SoundPlayer::open() {
    if (device_ != 0) return;
    SDL_AudioSpec spec = {};
    spec.freq = 44100;
    spec.format = AUDIO_S16SYS;  // coincide con el PCM 16 bits de synth
    spec.channels = 1;
    spec.samples = 2048;
    // API legacy: SDL_OpenAudio devuelve el id del dispositivo (1 si hay audio).
    const int dev = SDL_OpenAudio(&spec, nullptr);
    if (dev == 0) {
        // Sin audio disponible: queda en silencio, sin fallar el juego.
        std::fprintf(stderr, "Advertencia: audio no disponible: %s\n", SDL_GetError());
        enabled_ = false;
        return;
    }
    device_ = static_cast<SDL_AudioDeviceID>(dev);
    SDL_PauseAudio(0);  // inicia la reproducción (API legacy, sin device)
}

void SoundPlayer::close() noexcept {
    if (device_ != 0) {
        SDL_CloseAudio();  // API legacy: opera sobre el dispositivo 1
        device_ = 0;
    }
}

void SoundPlayer::play(const std::vector<std::uint8_t>& wav) {
    if (!enabled_ || device_ == 0) return;
    // El encabezado WAV es de 44 bytes; el resto es PCM 16 bits little-endian.
    if (wav.size() <= 44) return;
    SDL_LockAudio();  // API legacy
    SDL_QueueAudio(device_, wav.data() + 44, static_cast<Uint32>(wav.size() - 44));
    SDL_UnlockAudio();  // API legacy
}

}  // namespace player
