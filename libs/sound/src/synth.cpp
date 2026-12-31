// ============================================================================
//  synth.cpp — sintetizador de efectos de sonido.
//  Genera ondas seno/cuadrada con envolvente de decaimiento y las empaqueta
//  como WAV PCM 16 bits. Sin E/S: todo es cálculo puro y determinista.
// ============================================================================
#include "sound/synth.hpp"

#include <cmath>

namespace sound {

namespace {

constexpr int kSampleRate = 44100;
constexpr double kPi = 3.14159265358979323846;

// Frecuencia, duración (s), amplitud y forma de onda. Acumula muestras en
// `out`. El envolvente exponencial evita clics al empezar/terminar el tono.
void add_tone(std::vector<float>& out, double freq, double duration_s, double amp,
              bool square) {
    const int n = static_cast<int>(duration_s * kSampleRate);
    for (int i = 0; i < n; ++i) {
        const double t = static_cast<double>(i) / kSampleRate;
        // Decaimiento exponencial: atac instantáneo y fade suave al final.
        const double env = std::exp(-3.0 * t / duration_s);
        double s = std::sin(2.0 * kPi * freq * t);
        if (square) s = (s > 0.0) ? 1.0 : -1.0;
        out.push_back(static_cast<float>(amp * env * s));
    }
}

// Empaqueta una cadena de muestras (float -1..1) como WAV PCM 16 bits little-endian.
// El encabezado de 44 bytes es el estándar RIFF/WAVE.
std::vector<std::uint8_t> to_wav(const std::vector<float>& samples) {
    const int channels = 1;
    const int data_size = static_cast<int>(samples.size() * 2);
    const int total = 44 + data_size;
    std::vector<std::uint8_t> wav(static_cast<std::size_t>(total), 0);

    auto write16 = [&](int off, std::uint16_t v) {
        wav[static_cast<std::size_t>(off)] = static_cast<std::uint8_t>(v & 0xFF);
        wav[static_cast<std::size_t>(off + 1)] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
    };
    auto write32 = [&](int off, std::uint32_t v) {
        for (int k = 0; k < 4; ++k)
            wav[static_cast<std::size_t>(off + k)] = static_cast<std::uint8_t>((v >> (8 * k)) & 0xFF);
    };

    // Encabezado RIFF.
    write32(0, 0x46464952);            // "RIFF"
    write32(4, static_cast<std::uint32_t>(total - 8));
    write32(8, 0x45564157);            // "WAVE"
    write32(12, 0x20746D66);           // "fmt "
    write32(16, 16);                   // tamaño de subchunk fmt
    write16(20, 1);                    // formato: PCM
    write16(22, static_cast<std::uint16_t>(channels));
    write32(24, static_cast<std::uint32_t>(kSampleRate));
    write32(28, static_cast<std::uint32_t>(kSampleRate * channels * 2));  // byte rate
    write16(32, static_cast<std::uint16_t>(channels * 2));  // block align
    write16(34, 16);                                     // bits por muestra
    write32(36, 0x61746164);           // "data"
    write32(40, static_cast<std::uint32_t>(data_size));

    // Datos PCM: clamp a [-1,1] y convierte a int16.
    for (std::size_t i = 0; i < samples.size(); ++i) {
        float v = samples[i];
        if (v > 1.0f) v = 1.0f;
        if (v < -1.0f) v = -1.0f;
        const std::int16_t s = static_cast<std::int16_t>(v * 32767.0f);
        write16(44 + static_cast<int>(i * 2), s);
    }
    return wav;
}

std::vector<float> tick_samples() {
    std::vector<float> s;
    add_tone(s, 660.0, 0.09, 0.35, false);   // tono medio, breve
    return s;
}

std::vector<float> click_samples() {
    std::vector<float> s;
    add_tone(s, 1300.0, 0.05, 0.25, true);  // cuadrado agudo, muy breve
    return s;
}

std::vector<float> victory_samples() {
    std::vector<float> s;
    add_tone(s, 523.25, 0.16, 0.30, false);  // C5
    add_tone(s, 659.25, 0.16, 0.30, false);  // E5
    add_tone(s, 783.99, 0.28, 0.30, false);  // G5
    return s;
}

std::vector<float> draw_samples() {
    std::vector<float> s;
    add_tone(s, 440.0, 0.18, 0.28, false);   // A4
    add_tone(s, 329.63, 0.30, 0.28, false);  // E4
    return s;
}

}  // namespace

std::vector<std::uint8_t> tick() { return to_wav(tick_samples()); }
std::vector<std::uint8_t> click() { return to_wav(click_samples()); }
std::vector<std::uint8_t> victory() { return to_wav(victory_samples()); }
std::vector<std::uint8_t> draw() { return to_wav(draw_samples()); }

}  // namespace sound
