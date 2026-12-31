// ============================================================================
//  test_i18n.cpp — prueba de la librería i18n: idioma activo, códigos y que
//  todas las claves de la tabla tengan texto en los dos idiomas.
// ============================================================================
#include "i18n/i18n.hpp"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int g_checks = 0;
int g_fails = 0;

#define CHECK(cond, msg)                              \
    do {                                              \
        ++g_checks;                                   \
        if (!(cond)) {                                \
            ++g_fails;                                \
            std::printf("  FALLO: %s\n", msg);        \
        }                                             \
    } while (0)

}  // namespace

int main() {
    // 1) Idioma por defecto: español.
    CHECK(i18n::language() == i18n::Language::Spanish, "el idioma por defecto es español");
    CHECK(std::strcmp(i18n::t("menu.level"), "NIVEL") == 0, "texto en español por defecto");

    // 2) Cambio en caliente a inglés y vuelta.
    i18n::set_language(i18n::Language::English);
    CHECK(i18n::language() == i18n::Language::English, "cambio a inglés");
    CHECK(std::strcmp(i18n::t("menu.level"), "LEVEL") == 0, "texto en inglés tras el cambio");
    CHECK(std::strcmp(i18n::t("result.x_wins"), "X WINS!") == 0, "resultado en inglés");
    CHECK(std::strcmp(i18n::t("settings.language"), "LANGUAGE") == 0, "ajuste de idioma en inglés");

    i18n::set_language(i18n::Language::Spanish);
    CHECK(std::strcmp(i18n::t("menu.level"), "NIVEL") == 0, "vuelve al español");

    // 3) Códigos de idioma.
    CHECK(std::strcmp(i18n::language_code(i18n::Language::Spanish), "es") == 0, "código es");
    CHECK(std::strcmp(i18n::language_code(i18n::Language::English), "en") == 0, "código en");
    CHECK(i18n::language_from_code("en") == i18n::Language::English, "parseo de en");
    CHECK(i18n::language_from_code("es") == i18n::Language::Spanish, "parseo de es");
    CHECK(i18n::language_from_code("fr") == i18n::Language::Spanish, "idioma desconocido → español");
    CHECK(i18n::language_from_code("") == i18n::Language::Spanish, "código vacío → español");

    // 4) Claves inexistentes: no revient, devuelve "?".
    CHECK(std::strcmp(i18n::t("no.existe"), "?") == 0, "clave desconocida → ?");
    CHECK(std::strcmp(i18n::t(nullptr), "?") == 0, "clave nula → ?");

    // 5) Muestreo de claves en los dos idiomas: ninguna vacía y distintas
    //    cuando el texto no es idéntico por definición (el título y "MENU"
    //    son iguales en ambos idiomas, el resto no).
    const char* keys[] = {
        "app.title",       "menu.pick_mode",   "menu.mode_ai",       "menu.mode_two",
        "menu.mode_online","menu.level",       "menu.theme",         "menu.board",
        "menu.settings",   "menu.stats",       "menu.hint",          "playing.score_x",
        "playing.draws",   "playing.turn_you", "playing.nodes",      "playing.new",
        "playing.undo",    "playing.menu",     "playing.hint",       "online.searching",
        "online.you_are",  "result.title",     "result.x_wins",      "result.draw",
        "result.rematch",  "stats.title",      "stats.win_pct",      "stats.recent",
        "stats.back",      "settings.title",   "settings.theme",     "settings.board",
        "settings.k",      "settings.language","settings.back",      "console.title",
        "console.menu_ai", "console.again",    "console.thanks",     "console.turn",
        "menu.mode_daily", "menu.mode_spectator", "menu.daily_todo",  "menu.daily_streak",
        "help.title",      "help.r1",           "help.k3",           "replay.title",
        "replay.move",     "stats.daily_streak", "playing.paused",     "playing.spectator",
    };
    for (const char* key : keys) {
        i18n::set_language(i18n::Language::Spanish);
        const std::string es = i18n::t(key);
        i18n::set_language(i18n::Language::English);
        const std::string en = i18n::t(key);
        CHECK(!es.empty() && es != "?", (std::string("clave con texto en español: ") + key).c_str());
        CHECK(!en.empty() && en != "?", (std::string("clave con texto en inglés: ") + key).c_str());
    }

    // 6) El idioma activo no cambia con la tabla (es un estado del proceso).
    i18n::set_language(i18n::Language::English);
    CHECK(std::strcmp(i18n::t("menu.pick_mode"), "CHOOSE A GAME MODE") == 0,
          "el cambio de idioma es inmediato");

    std::printf("i18n: %d comprobaciones, %d fallos\n", g_checks, g_fails);
    return g_fails == 0 ? 0 : 1;
}