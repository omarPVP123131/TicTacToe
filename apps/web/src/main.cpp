// ============================================================================
//  Frontend WEB (WebAssembly con Emscripten): solo el armazón.
//
//  El controlador (app.hpp), el dibujo (view.cpp) y el sonido (player.cpp) son
//  los mismos que en el frontend SDL: lo único distinto es el bucle principal,
//  que Emscripten gestiona con emscripten_set_main_loop (no hay while bloqueante
//  en un navegador), y dos detalles de navegador:
//    · Persistencia: el MEMFS de Emscripten se borra al recargar, así que los
//      dos ficheros de datos (configuracion.txt e historial.txt) se espejan en
//      localStorage (los lee al arrancar y se guardan cuando cambian).
//    · Táctil: SDL_HINT_TOUCH_MOUSE_EVENTS hace que un dedo genere los mismos
//      eventos de ratón que el juego ya entiende (sin código extra).
//  El modo online no aplica en el navegador (no hay sockets UDP): el propio
//  controlador lo avisa al pulsar «ONLINE (LAN)».
// ============================================================================
#include <SDL.h>
#include <emscripten.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "app.hpp"
#include "i18n/i18n.hpp"
#include "ui.hpp"
#include "view.hpp"

namespace {

app::App g_app;
SDL_Renderer* g_renderer = nullptr;
int g_ss = 1;
SDL_Texture* g_ss_tex = nullptr;
SDL_Texture* g_scene_tex = nullptr;

// Textura de supersampling (calidad ALTA): se dibuja al doble y se reduce.
SDL_Texture* make_ss(int ss) {
    if (ss <= 1) return nullptr;
    SDL_Texture* tex = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888,
                                         SDL_TEXTUREACCESS_TARGET, ui::kScreenWidth * ss,
                                         ui::kScreenHeight * ss);
    if (!tex) {
        std::fprintf(stderr, "No se pudo crear la textura de supersampling: %s\n", SDL_GetError());
        return nullptr;
    }
#if SDL_VERSION_ATLEAST(2, 0, 12)
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeLinear);
#endif
    return tex;
}

// Presenta la escena (con o sin supersampling) en la textura lógica 560x780
// y luego en la ventana. Igual que en el frontend SDL (present_frame), para
// que el resultado sea idéntico en ambas plataformas.
void present(int ss) {
    const bool use_ss = g_ss_tex && ss > 1;
    SDL_SetRenderTarget(g_renderer, use_ss ? g_ss_tex : g_scene_tex);
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);
    g_app.render(g_renderer);
    if (use_ss) {
        SDL_SetRenderTarget(g_renderer, g_scene_tex);
        SDL_RenderClear(g_renderer);
        const SDL_Rect full{0, 0, ui::kScreenWidth, ui::kScreenHeight};
        SDL_RenderCopy(g_renderer, g_ss_tex, nullptr, &full);
    }
    SDL_SetRenderTarget(g_renderer, nullptr);
    SDL_SetRenderDrawColor(g_renderer, 0, 0, 0, 255);
    SDL_RenderClear(g_renderer);
    SDL_RenderCopy(g_renderer, g_scene_tex, nullptr, nullptr);
}

// --- Persistencia en el navegador (localStorage) -----------------------------
// Los ficheros del MEMFS son volátiles: se copian a localStorage y se
// restauran al arrancar. La clave y los nombres son los del juego de escritorio
// (configuracion.txt, historial.txt), así que el formato no cambia.
void save_browser_state() {
    // Los ficheros del MEMFS se copian a localStorage. La lectura usa las
    // primitivas síncronas de Emscripten (TTT_fsRead, en shell.html) porque
    // Emscripten 7 ya no expone FS.readFileSync.
    EM_ASM({
        try {
            var cfg = window.TTT_fsRead('configuracion.txt');
            if (cfg !== null) localStorage.setItem('ttt_config', cfg);
            var hist = window.TTT_fsRead('historial.txt');
            if (hist !== null) localStorage.setItem('ttt_history', hist);
        } catch (e) {
            /* sin localStorage (modo privado) o sin fichero todavía: se ignora */
        }
    });
}

void load_browser_state() {
    EM_ASM({
        try {
            var cfg = localStorage.getItem('ttt_config');
            if (cfg) window.TTT_fsWrite('configuracion.txt', cfg);
            var hist = localStorage.getItem('ttt_history');
            if (hist) window.TTT_fsWrite('historial.txt', hist);
        } catch (e) {
            /* sin localStorage: se empieza con los valores por defecto */
        }
    });
}

// Huella barata del estado que se persiste: si cambia, se guarda.
std::string state_signature(const app::App& app) {
    const ui::Settings& s = app.ui.settings;
    return std::to_string(s.theme) + "," + std::to_string(s.side) + "," + std::to_string(s.k) +
           "," + std::to_string(s.quality) + "," + std::to_string(s.sound ? 1 : 0) + "," +
           std::to_string(s.language) + "," + std::to_string(app.ui.level_index) + "," +
           std::to_string(app.history.entries().size());
}

// Sincroniza el HTML de la página (título, pista, pie, lang) con el idioma
// activo del juego. shell.html define window.TTT_setLang.
void sync_dom_language() {
    EM_ASM({ if (typeof window.TTT_setLang === 'function') window.TTT_setLang($0); },
           static_cast<int>(i18n::language()));
}

// Un frame: eventos -> actualización -> dibujo. Lo llama el bucle de Emscripten.
void game_loop() {
    SDL_Event ev;
    while (SDL_PollEvent(&ev) != 0) g_app.handle_event(ev);

    const Uint32 now = SDL_GetTicks();
    g_app.update(now);

    // La calidad puede cambiar en vivo desde la configuración.
    const int want = g_app.ui.settings.quality > 0 ? 2 : 1;
    if (want != g_ss) {
        if (g_ss_tex) SDL_DestroyTexture(g_ss_tex);
        g_ss_tex = make_ss(want);
        g_ss = want;
    }

    // Persistencia: solo se escribe en localStorage cuando algo cambió.
    static std::string last_sig;
    static Uint32 last_save = 0;
    const std::string sig = state_signature(g_app);
    if (sig != last_sig && now - last_save > 400) {
        last_sig = sig;
        last_save = now;
        save_browser_state();
    }

    // El HTML acompaña al canvas cuando cambia el idioma (botón ES/EN o tecla L).
    static int last_lang = -1;
    const int lang = static_cast<int>(i18n::language());
    if (lang != last_lang) {
        last_lang = lang;
        sync_dom_language();
    }

    present(g_ss);
    SDL_RenderPresent(g_renderer);
}

}  // namespace

int main() {
    // Un dedo se traduce a eventos de ratón: el juego ya sabe manejarlos.
#ifdef SDL_HINT_TOUCH_MOUSE_EVENTS
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        std::fprintf(stderr, "SDL_Init falló: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    SDL_Window* window = SDL_CreateWindow("Tres en Raya", SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED, ui::kScreenWidth,
                                          ui::kScreenHeight, SDL_WINDOW_SHOWN);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow falló: %s\n", SDL_GetError());
        return 1;
    }
    g_renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!g_renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer falló: %s\n", SDL_GetError());
        return 1;
    }

    g_scene_tex = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_ARGB8888,
                                    SDL_TEXTUREACCESS_TARGET, ui::kScreenWidth,
                                    ui::kScreenHeight);
    if (!g_scene_tex) {
        std::fprintf(stderr, "No se pudo crear la textura de escena: %s\n", SDL_GetError());
        return 1;
    }
#if SDL_VERSION_ATLEAST(2, 0, 12)
    SDL_SetTextureScaleMode(g_scene_tex, SDL_ScaleModeLinear);
#endif

    // Ajustes e historial: vienen de localStorage (si hay) y se guardan ahí.
    load_browser_state();
    g_app.use_config_file = true;
    g_app.init();

    g_ss = g_app.ui.settings.quality > 0 ? 2 : 1;
    g_ss_tex = make_ss(g_ss);

    // Bucle principal gestionado por Emscripten (60 fps).
    emscripten_set_main_loop(game_loop, 60, 0);
    return 0;
}