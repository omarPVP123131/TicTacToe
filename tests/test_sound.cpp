// ============================================================================
//  Pruebas de SOUND: WAV válido, determinista y con la forma esperada.
// ============================================================================
#include "sound/synth.hpp"

#include <cstdint>
#include <cstdio>

namespace {
int failures = 0;
int checks = 0;
#define CHECK(cond)                                                   \
    do {                                                              \
        ++checks;                                                     \
        if (!(cond)) {                                                \
            ++failures;                                               \
            std::printf("  FALLO %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                             \
    } while (0)

// Devuelve true si los 4 primeros bytes son la magia RIFF y los siguientes WAVE.
bool has_riff_wave(const std::vector<std::uint8_t>& wav) {
    return wav.size() > 12 &&
           wav[0] == 'R' && wav[1] == 'I' && wav[2] == 'F' && wav[3] == 'F' &&
           wav[8] == 'W' && wav[9] == 'A' && wav[10] == 'V' && wav[11] == 'E';
}

// Lee un uint16 little-endian del encabezado.
std::uint16_t rd16(const std::vector<std::uint8_t>& wav, int off) {
    return static_cast<std::uint16_t>(wav[off] | (wav[off + 1] << 8));
}
}  // namespace

int main() {
    std::printf("==== Pruebas de SOUND ====\n");

    const std::vector<std::uint8_t> tick = sound::tick();
    const std::vector<std::uint8_t> click = sound::click();
    const std::vector<std::uint8_t> victory = sound::victory();
    const std::vector<std::uint8_t> draw = sound::draw();

    // Todos deben ser WAV con encabezado válido y datos de audio.
    CHECK(has_riff_wave(tick));
    CHECK(has_riff_wave(click));
    CHECK(has_riff_wave(victory));
    CHECK(has_riff_wave(draw));
    CHECK(tick.size() > 44);
    CHECK(click.size() > 44);

    // El formato debe ser PCM 16 bits, 1 canal, 44100 Hz (offsets del encabezado).
    CHECK(rd16(tick, 20) == 1);            // formato PCM
    CHECK(rd16(tick, 22) == 1);            // 1 canal
    CHECK(rd16(tick, 34) == 16);           // 16 bits por muestra

    // victory debe ser más larga que tick (arpegio de 3 notas).
    CHECK(victory.size() > tick.size());

    // Determinismo: generar dos veces da bytes idénticos.
    CHECK(sound::tick() == tick);
    CHECK(sound::victory() == victory);
    CHECK(sound::draw() == draw);

    std::printf("==== SOUND: %d checks, %d fallos ====\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
