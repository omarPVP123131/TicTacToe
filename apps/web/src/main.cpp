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
bool g_software = false;  // renderer por software (sin GPU): toca ir sin supersampling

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
            // Partida a medias: si ya no hay archivo, se borra la copia.
            var save = window.TTT_fsRead('partida.txt');
            if (save !== null) localStorage.setItem('ttt_save', save);
            else localStorage.removeItem('ttt_save');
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
            var save = localStorage.getItem('ttt_save');
            if (save) window.TTT_fsWrite('partida.txt', save);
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
           std::to_string(app.history.entries().size()) + "," +
           std::to_string(app.ui.can_continue ? 1 : 0) + "," +
           std::to_string(app.game.history().size());
}

// Espejo accesible: una frase corta con el estado del juego, para el
// aria-live del HTML (un lector de pantalla no puede leer el canvas). Se
// recalcula en cada frame y solo se manda al DOM cuando cambia de texto.
std::string accessible_status(const app::App& app) {
    const ui::UiState& ui = app.ui;
    switch (ui.screen) {
        case ui::Screen::Menu: return ui.attract ? i18n::t("a11y.attract") : i18n::t("a11y.menu");
        case ui::Screen::Help: return i18n::t("help.title");
        case ui::Screen::Stats: return i18n::t("stats.title");
        case ui::Screen::Settings: return i18n::t("settings.title");
        case ui::Screen::Replay: return i18n::t("replay.title");
        case ui::Screen::Result: {
            std::string s = i18n::t("a11y.result");
            const domain::State st = app.game.state();
            if (st == domain::State::XWins) s += i18n::t("result.x_wins");
            else if (st == domain::State::OWins) s += i18n::t("result.o_wins");
            else if (st == domain::State::Draw) s += i18n::t("result.draw");
            else s += i18n::t("result.in_progress");
            s += std::to_string(app.game.history().size());
            s += i18n::t("a11y.moves");
            return s;
        }
        case ui::Screen::Playing: {
            std::string s = i18n::t("a11y.turn");
            s += (app.game.turn() == domain::PLAYER_X) ? "X" : "O";
            if (ui.last_move_cell >= 0) {
                s += i18n::t("a11y.last");
                s += std::to_string(ui.last_move_cell + 1);
            }
            if (ui.paused) s += std::string(" · ") + i18n::t("a11y.paused");
            return s;
        }
    }
    return std::string();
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

    // La calidad puede cambiar en vivo desde la configuración (o la impone el
    // modo de bajo rendimiento, ui.low_perf).
    const int want = (g_app.ui.low_perf || g_app.ui.settings.quality == 0) ? 1 : 2;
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

    // Marca del primer frame presentado: la lee tools/medir_web.py para
    // medir cuánto tarda la página en enseñar algo.
    static bool first_frame_done = false;
    if (!first_frame_done) {
        first_frame_done = true;
        EM_ASM({ window.TTT_first_frame_ms = performance.now(); });
    }

    // Espejo accesible (aria-live): se envía al DOM solo cuando cambia.
    static std::string last_status;
    const std::string status = accessible_status(g_app);
    if (status != last_status) {
        last_status = status;
        EM_ASM({ if (window.TTT_setStatus) window.TTT_setStatus(UTF8ToString($0)); },
               last_status.c_str());
    }

    // Vigilante de rendimiento: con la calidad ALTA, si los frames tardan
    // demasiado (GPU modesta, o WebGL emulado por software) se baja a calidad
    // normal en pleno juego. Se mide el intervalo real entre frames (lo que
    // nota quien juega), no el coste de pintar: con WebGL por software el
    // trabajo va al proceso de GPU y el tiempo de CPU en wasm engaña. Se
    // descartan los primeros 15 frames (calentamiento de shaders y de wasm) y
    // los parones de más de 250 ms (pestaña en segundo plano). A 10 fps
    // reacciona en unos 4 segundos.
    if (!g_app.ui.low_perf && g_ss > 1) {
        static int frames = 0;
        static double total_ms = 0.0;
        static double last_ms = 0.0;
        const double now_ms = emscripten_get_now();
        const double dt = last_ms > 0.0 ? now_ms - last_ms : 0.0;
        last_ms = now_ms;
        ++frames;
        if (dt > 250.0) {
            frames = 0;
            total_ms = 0.0;
        } else if (frames > 15) {
            total_ms += dt;
        }
        if (frames >= 45) {
            const double avg = total_ms / 30.0;
            if (avg > 45.0) {
                g_app.ui.low_perf = true;
                std::printf("Rendimiento: %.0f ms por frame; bajo a calidad normal\n", avg);
            }
            frames = 0;
            total_ms = 0.0;
        }
    }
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
    // Renderer acelerado por WebGL (SDL2 en Emscripten trae el backend
    // opengles2) con respaldo en el renderer por software. El software
    // también funciona en el navegador, pero rasteriza cada frame en CPU con
    // WebAssembly y a 560x780 (y al doble con la calidad ALTA) va a 1-10 fps:
    // el acelerado es el que da 60 fps.
    g_renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED |
                                                  SDL_RENDERER_PRESENTVSYNC);
    if (!g_renderer) {
        std::printf("Renderer acelerado no disponible (%s); uso software\n", SDL_GetError());
        g_renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!g_renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer falló: %s\n", SDL_GetError());
        return 1;
    }
    {
        // El nombre del backend se muestra en la consola (stdout = console.log)
        // para poder comprobar de un vistazo si el navegador está usando WebGL.
        SDL_RendererInfo info{};
        const bool known = SDL_GetRendererInfo(g_renderer, &info) == 0;
        g_software = known && std::strcmp(info.name, "software") == 0;
        std::printf("Renderer: %s%s\n", known ? info.name : "?",
                    g_software ? " (sin GPU: calidad forzada a normal)" : "");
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

    // Sin GPU el rasterizado va por CPU en WebAssembly: a 560x780 y con el
    // supersampling 2x (4 veces más píxeles) no llega a 10 fps, así que en ese
    // caso se fuerza la calidad normal (sin supersampling) desde el arranque.
    if (g_software) g_app.ui.low_perf = true;

    // Accesibilidad: si el sistema pide movimiento reducido
    // (prefers-reduced-motion), el juego apaga las animaciones decorativas
    // (las fichas aparecen sin rebote, no hay barridos ni confeti).
    g_app.ui.reduced_motion = EM_ASM_INT({ return window.TTT_reduced_motion ? 1 : 0; }) != 0;

    // Pruebas E2E: con ?e2e=1 el reloj de animación se congela en un instante
    // fijo. La partida se juega igual (la lógica usa el reloj real), pero lo
    // que se dibuja no depende del instante: las capturas son deterministas.
    if (EM_ASM_INT({ return window.TTT_e2e ? 1 : 0; }) != 0) {
        g_app.ui.anim_frozen = true;
        g_app.ui.anim_freeze_ms = 8000;
        // El vigilante de rendimiento cambia el supersampling en mitad de una
        // partida (2x -> 1x) según lo lenta que vaya la máquina, y eso cambia
        // el suavizado de las letras: las capturas dejarían de ser
        // comparables. En modo E2E se fija la calidad normal desde el
        // arranque y el vigilante queda desactivado.
        g_app.ui.low_perf = true;
        // El modo demostración arranca tras un rato de menú sin tocar nada y
        // se comería la primera tecla de la prueba: en E2E, desactivado.
        g_app.ui.attract_enabled = false;
    }

    g_ss = (g_app.ui.low_perf || g_app.ui.settings.quality == 0) ? 1 : 2;
    g_ss_tex = make_ss(g_ss);

    // Bucle principal gestionado por Emscripten. fps=0 pide requestAnimationFrame
    // (sincronizado con el refresco del navegador); un valor fijo usa setTimeout.
    emscripten_set_main_loop(game_loop, 0, 0);
    return 0;
}
