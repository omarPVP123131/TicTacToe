// ============================================================================
//  i18n.cpp — tabla de textos (español / inglés) y idioma activo.
//
//  Todas las claves están en inglés; el texto de cada idioma vive aquí, así
//  que traducir el juego es tocar un solo archivo. `t()` hace una búsqueda
//  lineal: la tabla tiene ~90 entradas y se llama unas pocas veces por frame,
//  así que es más barato que un mapa y no necesita asignar memoria.
// ============================================================================
#include "i18n/i18n.hpp"

#include <cstddef>

namespace i18n {

namespace {

struct Entry {
    const char* key;
    const char* es;
    const char* en;
};

// La tabla completa. Mismo orden que las claves usadas en view.cpp, app.cpp y
// apps/console/src/main.cpp. test_i18n falla si alguna clave no tiene texto
// en los dos idiomas.
const Entry kTable[] = {
    // --- App / comunes ---
    {"app.title", "TRES EN RAYA", "TRES EN RAYA"},
    {"common.on", "SI", "YES"},
    {"common.off", "NO", "NO"},
    {"common.back", "VOLVER", "BACK"},

    // --- Menú ---
    {"menu.pick_mode", "ELIGE UN MODO DE JUEGO", "CHOOSE A GAME MODE"},
    {"menu.mode_ai", "1 JUGADOR", "1 PLAYER"},
    {"menu.mode_ai_desc", "VS LA MAQUINA", "VS THE COMPUTER"},
    {"menu.mode_two", "2 JUGADORES", "2 PLAYERS"},
    {"menu.mode_two_desc", "MISMO TECLADO", "SAME KEYBOARD"},
    {"menu.mode_online", "ONLINE (LAN)", "ONLINE (LAN)"},
    {"menu.mode_online_desc", "DOS EQUIPOS", "TWO TEAMS"},
    {"menu.mode_daily", "RETO DIARIO", "DAILY CHALLENGE"},
    {"menu.daily_todo", "HOY: PENDIENTE", "TODAY: OPEN"},
    {"menu.daily_done", "HOY: HECHO", "TODAY: DONE"},
    {"menu.daily_streak", "RACHA: ", "STREAK: "},
    {"menu.daily_days", " DIAS", " DAYS"},
    {"menu.mode_puzzle", "PUZLE DIARIO", "DAILY PUZZLE"},
    {"menu.puzzle_todo", "HOY: PENDIENTE", "TODAY: OPEN"},
    {"menu.puzzle_done", "HOY: HECHO", "TODAY: DONE"},
    {"menu.puzzle_done_free", "HOY: HECHO  ·  O: OTRO", "TODAY: DONE  ·  O: ANOTHER"},
    {"menu.mode_spectator", "IA VS IA", "AI VS AI"},
    {"menu.mode_spectator_desc", "MODO EPECTADOR", "SPECTATOR MODE"},
    {"menu.help", "COMO JUGAR", "HOW TO PLAY"},
    {"menu.level", "NIVEL", "LEVEL"},
    {"level.easy", "FACIL", "EASY"},
    {"level.normal", "NORMAL", "NORMAL"},
    {"level.invincible", "INVINCIBLE", "UNBEATABLE"},
    {"menu.theme", "TEMA", "THEME"},
    {"theme.dark", "OSCURO", "DARK"},
    {"theme.light", "CLARO", "LIGHT"},
    {"theme.retro", "RETRO", "RETRO"},
    {"theme.contrast", "CONTRASTE", "CONTRAST"},
    {"menu.board", "TABLERO", "BOARD"},
    {"menu.settings", "CONFIGURACION", "SETTINGS"},
    {"menu.stats", "ESTADISTICAS", "STATISTICS"},
    {"menu.hint", "CLIC PARA JUGAR  ·  H: COMO JUGAR  ·  ESC: SALIR",
     "CLICK TO PLAY  ·  H: HOW TO PLAY  ·  ESC: QUIT"},
    {"menu.footer", "V2  ·  NxN CON K EN LINEA  ·  NETPLAY LAN  ·  FUENTE VECTORIAL",
     "V2  ·  NxN WITH K IN A ROW  ·  LAN NETPLAY  ·  VECTOR FONT"},
    {"menu.language_button", "IDIOMA", "LANGUAGE"},
    {"menu.continue", "CONTINUAR", "RESUME"},

    // --- Partida ---
    {"playing.score_x", "VICTORIAS X", "X WINS"},
    {"playing.score_o", "VICTORIAS O", "O WINS"},
    {"playing.draws", "EMPATES", "DRAWS"},
    {"playing.turn_you", "TU TURNO", "YOUR TURN"},
    {"playing.turn_waiting", "ESPERANDO AL RIVAL", "WAITING FOR OPPONENT"},
    {"playing.turn_of", "TURNO DE ", "TURN: "},
    {"playing.nodes", "NODOS EVALUADOS: ", "NODES SEARCHED: "},
    {"playing.new", "NUEVA", "NEW"},
    {"playing.undo", "DESHACER", "UNDO"},
    {"playing.menu", "MENU", "MENU"},
    {"playing.hint", "1-9 JUGAR  ·  FLECHAS  ·  Z DESHACER  ·  N NUEVA  ·  P PAUSA  ·  ESC MENU",
     "1-9 PLAY  ·  ARROWS  ·  Z UNDO  ·  N NEW  ·  P PAUSE  ·  ESC MENU"},
    {"playing.daily", "RETO DIARIO  ·  ", "DAILY CHALLENGE  ·  "},
    {"playing.puzzle", "PUZLE DIARIO  ·  ", "DAILY PUZZLE  ·  "},
    {"playing.puzzle_free", "PUZLE LIBRE  ·  ", "FREE PUZZLE  ·  "},
    {"playing.puzzle_yesterday", "PUZLE DE AYER  ·  ", "YESTERDAY'S PUZZLE  ·  "},
    {"playing.hint_btn", "PISTA", "HINT"},
    {"playing.paused", "PAUSA", "PAUSED"},
    {"playing.paused_hint", "P O ESC PARA CONTINUAR", "P OR ESC TO RESUME"},
    {"playing.spectator", "MODO EPECTADOR  ·  IA VS IA", "SPECTATOR MODE  ·  AI VS AI"},
    {"playing.thinking", "IA PIENSA", "AI THINKS"},
    {"playing.hint_online", "CLIC EN UNA CELDA  ·  FLECHAS + ENTER  ·  ESC SALIR (ENVIA BYE)",
     "CLICK A CELL  ·  ARROWS + ENTER  ·  ESC QUIT (SENDS BYE)"},

    // --- Online ---
    {"online.you_are", "ONLINE  ·  ERES ", "ONLINE  ·  YOU ARE "},
    {"online.rival", "  ·  RIVAL ", "  ·  RIVAL "},
    {"online.searching", "BUSCANDO RIVAL EN LA LAN...", "LOOKING FOR AN OPPONENT ON THE LAN..."},
    {"online.connecting", "CONECTANDO CON ", "CONNECTING TO "},
    {"online.no_port", "NO SE PUDO ABRIR EL PUERTO ", "COULD NOT OPEN PORT "},
    {"online.browser", "ONLINE NO DISPONIBLE EN EL NAVEGADOR", "ONLINE NOT AVAILABLE IN THE BROWSER"},
    {"online.peer_restarted", "EL RIVAL SE REINICIO: BUSCANDO RIVAL...",
     "OPPONENT RESTARTED: LOOKING FOR AN OPPONENT..."},
    {"online.peer_lost", "SE PERDIO LA CONEXION CON EL RIVAL...",
     "LOST CONNECTION TO THE OPPONENT..."},

    // --- Resultado ---
    {"result.title", "RESULTADO", "RESULT"},
    {"result.x_wins", "¡GANA LA X!", "X WINS!"},
    {"result.o_wins", "¡GANA LA O!", "O WINS!"},
    {"result.draw", "EMPATE", "DRAW"},
    {"result.in_progress", "EN CURSO", "IN PROGRESS"},
    {"result.move_one", " JUGADA", " MOVE"},
    {"result.move_many", " JUGADAS", " MOVES"},
    {"result.board_full", "TABLERO LLENO", "BOARD FULL"},
    {"result.draws_short", "EMPATES", "DRAWS"},
    {"result.rematch", "REVANCHA", "REMATCH"},
    {"result.menu", "MENU", "MENU"},
    {"result.stats", "ESTADISTICAS", "STATISTICS"},
    {"result.hint", "ENTER: REVANCHA  ·  V: REPETICION  ·  ESC: MENU",
     "ENTER: REMATCH  ·  V: REPLAY  ·  ESC: MENU"},

    // --- Estadísticas ---
    {"stats.title", "ESTADISTICAS", "STATISTICS"},
    {"stats.subtitle", "HISTORIAL DE PARTIDAS CONTRA LA MAQUINA",
     "GAME HISTORY AGAINST THE COMPUTER"},
    {"stats.w", "G ", "W "},
    {"stats.l", "P ", "L "},
    {"stats.d", "E ", "D "},
    {"stats.game_one", " PARTIDA", " GAME"},
    {"stats.game_many", " PARTIDAS", " GAMES"},
    {"stats.win_pct", "% VICTORIAS", "% WINS"},
    {"stats.no_data", "SIN DATOS", "NO DATA"},
    {"stats.total", "TOTAL: ", "TOTAL: "},
    {"stats.win_pct_total", "% DE VICTORIAS", "% WINS"},
    {"stats.recent", "ULTIMAS PARTIDAS", "RECENT GAMES"},
    {"stats.week", "ACTIVIDAD · 7 DIAS", "ACTIVITY · 7 DAYS"},
    {"stats.subtitle2", "RESUMEN POR MODO Y CALENDARIO DE 28 DIAS",
     "MODE SUMMARY AND 28-DAY CALENDAR"},
    {"stats.by_mode", "POR MODO", "BY MODE"},
    {"stats.mode_ai", "CONTRA LA IA", "VS THE AI"},
    {"stats.mode_daily", "RETO DIARIO", "DAILY CHALLENGE"},
    {"stats.mode_puzzle", "PUZLE DIARIO", "DAILY PUZZLE"},
    {"stats.w_short", "G", "W"},
    {"stats.l_short", "P", "L"},
    {"stats.d_short", "E", "D"},
    {"stats.calendar", "ULTIMOS 28 DIAS", "LAST 28 DAYS"},
    {"stats.cal_won", "GANADO", "WON"},
    {"stats.cal_played", "JUGADO", "PLAYED"},
    {"stats.cal_none", "SIN JUGAR", "NOT PLAYED"},
    {"stats.page_hint", "FLECHAS + ENTER EN < >: CAMBIAR DE PAGINA",
     "ARROWS + ENTER ON < >: SWITCH PAGE"},
    {"stats.no_games", "SIN PARTIDAS TODAVIA", "NO GAMES YET"},
    {"stats.back", "VOLVER", "BACK"},
    {"stats.clear", "BORRAR", "CLEAR"},
    {"stats.clear_confirm", "¿SEGURO?", "SURE?"},
    {"stats.back_hint", "ESC O CLIC PARA VOLVER", "ESC OR CLICK TO GO BACK"},
    {"stats.result_win", "VICTORIA", "WIN"},
    {"stats.result_loss", "DERROTA", "LOSS"},
    {"stats.result_draw", "EMPATE", "DRAW"},
    {"stats.recent_hint", "CLIC EN UNA PARTIDA PARA REPETIRLA", "CLICK A GAME TO REPLAY IT"},
    {"stats.daily_today", "RETO DE HOY: HECHO", "TODAY'S CHALLENGE: DONE"},
    {"stats.daily_today_todo", "RETO DE HOY: PENDIENTE", "TODAY'S CHALLENGE: OPEN"},
    {"stats.daily_streak", "RACHA DIARIA: ", "DAILY STREAK: "},
    {"stats.daily_days", " DIAS", " DAYS"},
    {"stats.puzzle_today", "PUZLE: RESUELTO", "PUZZLE: SOLVED"},
    {"stats.puzzle_today_todo", "PUZLE: PENDIENTE", "PUZZLE: OPEN"},
    {"stats.puzzle_failed", "PUZLE: FALLADO", "PUZZLE: FAILED"},

    // --- Configuración ---
    {"settings.title", "CONFIGURACION", "SETTINGS"},
    {"settings.subtitle", "AJUSTES DE LA INTERFAZ GRAFICA", "GRAPHICAL INTERFACE SETTINGS"},
    {"settings.theme", "TEMA", "THEME"},
    {"settings.background", "FONDO", "BACKGROUND"},
    {"settings.animations", "ANIMACIONES", "ANIMATIONS"},
    {"settings.quality", "CALIDAD", "QUALITY"},
    {"settings.nodes", "NODOS DE LA IA", "AI NODES"},
    {"settings.sound", "SONIDO", "SOUND"},
    {"settings.board", "TABLERO", "BOARD"},
    {"settings.k", "K EN LINEA", "K IN A ROW"},
    {"settings.language", "IDIOMA", "LANGUAGE"},
    {"settings.language_es", "ESPAÑOL", "SPANISH"},
    {"settings.language_en", "ENGLISH", "ENGLISH"},
    {"settings.animated", "ANIMADO", "ANIMATED"},
    {"settings.static", "ESTATICO", "STATIC"},
    {"settings.high", "ALTA", "HIGH"},
    {"settings.back", "VOLVER AL MENU", "BACK TO MENU"},
    {"settings.reset", "POR DEFECTO", "DEFAULTS"},
    {"settings.hint", "LOS CAMBIOS SE APLICAN AL INSTANTE Y SE GUARDAN SOLOS",
     "CHANGES APPLY INSTANTLY AND SAVE AUTOMATICALLY"},

    // --- Pantalla: CÓMO JUGAR ---
    {"help.title", "COMO JUGAR", "HOW TO PLAY"},
    {"help.subtitle", "REGLAS, MODOS Y ATAJOS", "RULES, MODES AND SHORTCUTS"},
    {"help.rules", "REGLAS", "RULES"},
    {"help.r1", "GANA quien consigue K fichas en linea: horizontal,", "WIN by getting K marks in a row: horizontally,"},
    {"help.r2", "vertical o diagonal. El tablero es NxN (de 3x3 a 5x5).", "vertically or diagonally. The board is NxN (3x3 to 5x5)."},
    {"help.r3", "La X abre la partida. En 1 jugador, la X eres tu.", "X moves first. In 1-player mode, X is you."},
    {"help.modes", "MODOS", "MODES"},
    {"help.m1", "1 JUGADOR · 2 JUGADORES · ONLINE (LAN, en escritorio)", "1 PLAYER · 2 PLAYERS · ONLINE (LAN, on desktop)"},
    {"help.m2", "RETO Y PUZLE DIARIO: un reto nuevo cada dia, igual para todos.", "DAILY CHALLENGE AND PUZZLE: a new challenge every day, the same for everyone."},
    {"help.m3", "IA VS IA: las dos maquinas juegan (modo espectador).", "AI VS AI: both machines play (spectator mode)."},
    {"help.keys", "ATAJOS", "SHORTCUTS"},
    {"help.k1", "Flechas + Enter o 1-9: jugar · Z: deshacer · N: nueva", "Arrows + Enter or 1-9: play · Z: undo · N: new"},
    {"help.k2", "P: pausa · V: repeticion · C: compartir · L: idioma · ESC: menu", "P: pause · V: replay · C: share · L: language · ESC: menu"},
    {"help.k3", "Menu: D reto · P puzle · A IA vs IA · C seguir · H ayuda",
     "Menu: D daily · P puzzle · A AI vs AI · C resume · H help"},
    {"help.k4", "Puzle: O libre (al azar) · Y el de ayer · H pista",
     "Puzzle: O free (random) · Y yesterday's · H hint"},
    {"help.web", "EN EL NAVEGADOR", "IN THE BROWSER"},
    {"help.p1", "La web es una PWA: se instala como app (icono o menu).",
     "The web version is a PWA: install it as an app (icon or menu)."},
    {"help.p2", "Se juega sin conexion: los ficheros se guardan en cache.",
     "It plays offline: the game files are cached."},
    {"help.p3", "Los ajustes y el historial se guardan en el navegador.",
     "Settings and history are saved in the browser."},
    {"a11y.menu", "Menú principal", "Main menu"},
    {"a11y.turn", "Turno de ", "Turn: "},
    {"a11y.last", "Última jugada: celda ", "Last move: cell "},
    {"a11y.paused", "Pausa", "Paused"},
    {"a11y.result", "Resultado: ", "Result: "},
    {"a11y.moves", " jugadas", " moves"},
    {"a11y.attract", "Modo demostración: la IA juega contra sí misma", "Demo mode: the AI plays against itself"},
    {"share.title", "COMPARTIR", "SHARE"},
    {"share.daily", "RETO DIARIO ", "DAILY CHALLENGE "},
    {"share.puzzle", "PUZLE DIARIO ", "DAILY PUZZLE "},
    {"share.puzzle_free", "PUZLE LIBRE", "FREE PUZZLE"},
    {"share.puzzle_yesterday", "PUZLE DE AYER", "YESTERDAY'S PUZZLE"},
    {"share.win", "GANA LA X EN ", "X WINS IN "},
    {"share.loss", "PIERDE LA X EN ", "X LOSES IN "},
    {"share.draw", "EMPATE EN ", "DRAW IN "},
    {"share.moves", " JUGADAS", " MOVES"},
    {"share.level", "  ·  IA ", "  ·  AI "},
    {"share.copied", "COPIADO AL PORTAPAPELES", "COPIED TO CLIPBOARD"},
    {"share.sent", "ENVIADO AL SISTEMA", "SHARED WITH THE SYSTEM"},
    {"svg.saved", "SVG GUARDADO: ", "SVG SAVED: "},
    {"svg.failed", "NO SE PUDO GUARDAR EL SVG", "COULD NOT SAVE THE SVG"},
    {"svg.x_wins", "GANA LA X", "X WINS"},
    {"svg.o_wins", "GANA LA O", "O WINS"},
    {"svg.draw", "EMPATE", "DRAW"},
    {"svg.turn", "TURNO DE ", "TURN OF "},
    {"share.manual", "TEXTO PARA COPIAR", "TEXT TO COPY"},
    {"share.close", "CERRAR", "CLOSE"},
    {"share.hint", "C: COMPARTIR RESULTADO", "C: SHARE RESULT"},
    {"attract.title", "MODO DEMO · IA VS IA", "DEMO MODE · AI VS AI"},
    {"attract.thinking", "LA IA PIENSA", "THE AI IS THINKING"},
    {"attract.hint", "PULSA CUALQUIER TECLA O TOCA PARA VOLVER AL MENÚ",
     "PRESS ANY KEY OR TAP TO RETURN TO THE MENU"},
    {"help.back", "VOLVER", "BACK"},
    {"help.back_hint", "ESC O CLIC PARA VOLVER", "ESC OR CLICK TO GO BACK"},

    // --- Pantalla: REPETICIÓN ---
    {"replay.title", "REPETICION", "REPLAY"},
    {"replay.subtitle", "PARTIDA GUARDADA", "SAVED GAME"},
    {"replay.move", "JUGADA ", "MOVE "},
    {"replay.of", " DE ", " OF "},
    {"replay.empty", "SIN JUGADAS GUARDADAS", "NO SAVED MOVES"},
    {"replay.hint", "FLECHAS: PASO  ·  ESPACIO: AUTO  ·  ESC: SALIR",
     "ARROWS: STEP  ·  SPACE: AUTO  ·  ESC: EXIT"},

    // --- Consola ---
    {"console.title", "==== TRES EN RAYA ====", "==== TRES EN RAYA ===="},
    {"console.instructions", "Celdas (1 a ", "Cells (1 to "},
    {"console.instructions_tail", ") en orden de lectura:\n", ") in reading order:\n"},
    {"console.choose_cell", "Elige una celda del 1 al ", "Choose a cell from 1 to "},
    {"console.cell_range", ".\n", ".\n"},
    {"console.cell_busy", "Esa celda no está disponible. Elige otra.\n",
     "That cell is taken. Choose another.\n"},
    {"console.machine_played", "La computadora juega en la celda ", "The computer plays at cell "},
    {"console.machine_played_tail", ".\n", ".\n"},
    {"console.saved", "Partida guardada en ", "Game saved to "},
    {"console.save_failed", "No se pudo guardar la partida.\n", "Could not save the game.\n"},
    {"console.no_saved", "No hay partida guardada para reproducir.\n",
     "No saved game to replay.\n"},
    {"console.corrupt", "La partida guardada está corrupta o es de otra versión.\n",
     "The saved game is corrupt or from another version.\n"},
    {"console.replay_failed", "La partida guardada no reproduce: es incompatible.\n",
     "The saved game cannot be replayed: incompatible.\n"},
    {"console.replaying", "Reproduciendo la partida guardada (", "Replaying the saved game ("},
    {"console.replaying_tail", ")...\n", ")...\n"},
    {"console.result", "Resultado final: ", "Final result: "},
    {"console.menu_ai", "1) Jugar contra la IA\n", "1) Play against the AI\n"},
    {"console.menu_two", "2) Dos jugadores\n", "2) Two players\n"},
    {"console.menu_replay", "3) Reproducir partida guardada\n", "3) Replay saved game\n"},
    {"console.menu_language", "5) Idioma: ", "5) Language: "},
    {"console.menu_exit", "4) Salir\n", "4) Exit\n"},
    {"console.choose_option", "Elige una opción: ", "Choose an option: "},
    {"console.invalid_option", "Opción no válida.\n", "Invalid option.\n"},
    {"console.exiting", "\nSaliendo.\n", "\nExiting.\n"},
    {"console.level", "Nivel de la IA: 1=Fácil, 2=Normal, 3=Invencible (por defecto 3): ",
     "AI level: 1=Easy, 2=Normal, 3=Unbeatable (default 3): "},
    {"console.again", "¿Otra partida? (1=sí, 2=no): ", "Another game? (1=yes, 2=no): "},
    {"console.thanks", "Gracias por jugar. ¡Hasta pronto!\n", "Thanks for playing. See you soon!\n"},
    {"console.board", "Tablero ", "Board "},
    {"console.in_line", " en línea\n", " in a row\n"},
    {"console.turn", " | Turno: ", " | Turn: "},
    {"console.state_in_progress", "En curso", "In progress"},
    {"console.state_x", "¡Gana la X!", "X wins!"},
    {"console.state_o", "¡Gana la O!", "O wins!"},
    {"console.state_draw", "Empate", "Draw"},
    {"console.lang_name_es", "ESPAÑOL", "SPANISH"},
    {"console.lang_name_en", "ENGLISH", "ENGLISH"},
};

constexpr std::size_t kEntryCount = sizeof(kTable) / sizeof(kTable[0]);

// Idioma activo del proceso. Se inicializa en español (valor por defecto).
Language g_language = Language::Spanish;

}  // namespace

const char* language_code(Language lang) noexcept {
    return lang == Language::English ? "en" : "es";
}

Language language_from_code(std::string_view code) noexcept {
    return (code == "en" || code == "EN" || code == "english") ? Language::English
                                                                : Language::Spanish;
}

Language language() noexcept {
    return g_language;
}

void set_language(Language lang) noexcept {
    g_language = (lang == Language::English) ? Language::English : Language::Spanish;
}

const char* t(const char* key) noexcept {
    if (key == nullptr) return "?";
    for (std::size_t i = 0; i < kEntryCount; ++i) {
        const Entry& e = kTable[i];
        // Comparación directa de cadenas (clave corta, sin asignar memoria).
        const char* a = e.key;
        const char* b = key;
        while (*a != '\0' && *a == *b) {
            ++a;
            ++b;
        }
        if (*a == '\0' && *b == '\0') {
            return (g_language == Language::English) ? e.en : e.es;
        }
    }
    return "?";
}

}  // namespace i18n