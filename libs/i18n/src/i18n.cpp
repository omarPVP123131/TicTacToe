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
    const char* pt;
};

// La tabla completa. Mismo orden que las claves usadas en view.cpp, app.cpp y
// apps/console/src/main.cpp. test_i18n falla si alguna clave no tiene texto
// en los tres idiomas.
const Entry kTable[] = {
    // --- App / comunes ---
    {"app.title", "TRES EN RAYA", "TRES EN RAYA", "TRES EN RAYA"},
    {"common.on", "SI", "YES", "SIM"},
    {"common.off", "NO", "NO", "NÃO"},
    {"common.back", "VOLVER", "BACK", "VOLTAR"},

    // --- Menú ---
    {"menu.pick_mode", "ELIGE UN MODO DE JUEGO", "CHOOSE A GAME MODE", "ESCOLHE UM MODO DE JOGO"},
    {"menu.mode_ai", "1 JUGADOR", "1 PLAYER", "1 JOGADOR"},
    {"menu.mode_ai_desc", "VS LA MAQUINA", "VS THE COMPUTER", "CONTRA A MÁQUINA"},
    {"menu.mode_two", "2 JUGADORES", "2 PLAYERS", "2 JOGADORES"},
    {"menu.mode_two_desc", "MISMO TECLADO", "SAME KEYBOARD", "MESMO TECLADO"},
    {"menu.mode_online", "ONLINE (LAN)", "ONLINE (LAN)", "ONLINE (LAN)"},
    {"menu.mode_online_desc", "DOS EQUIPOS", "TWO TEAMS", "DUAS EQUIPES"},
    {"menu.mode_daily", "RETO DIARIO", "DAILY CHALLENGE", "DESAFIO DIÁRIO"},
    {"menu.daily_todo", "HOY: PENDIENTE", "TODAY: OPEN", "HOJE: PENDENTE"},
    {"menu.daily_done", "HOY: HECHO", "TODAY: DONE", "HOJE: FEITO"},
    {"menu.daily_streak", "RACHA: ", "STREAK: ", "SEQUÊNCIA: "},
    {"menu.daily_days", " DIAS", " DAYS", " DIAS"},
    {"menu.mode_puzzle", "PUZLE DIARIO", "DAILY PUZZLE", "QUEBRA-CABEÇA DIÁRIO"},
    {"menu.puzzle_todo", "HOY: PENDIENTE", "TODAY: OPEN", "HOJE: PENDENTE"},
    {"menu.puzzle_done", "HOY: HECHO", "TODAY: DONE", "HOJE: FEITO"},
    {"menu.puzzle_done_free", "HOY: HECHO  ·  O: OTRO", "TODAY: DONE  ·  O: ANOTHER", "HOJE: FEITO  ·  O: OUTRO"},
    {"menu.mode_spectator", "IA VS IA", "AI VS AI", "IA VS IA"},
    {"menu.mode_spectator_desc", "MODO EPECTADOR", "SPECTATOR MODE", "MODO ESPECTADOR"},
    {"menu.help", "COMO JUGAR", "HOW TO PLAY", "COMO JOGAR"},
    {"menu.level", "NIVEL", "LEVEL", "NÍVEL"},
    {"level.easy", "FACIL", "EASY", "FÁCIL"},
    {"level.normal", "NORMAL", "NORMAL", "NORMAL"},
    {"level.invincible", "INVINCIBLE", "UNBEATABLE", "INVINCIVEL"},
    {"menu.theme", "TEMA", "THEME", "TEMA"},
    {"theme.dark", "OSCURO", "DARK", "ESCURO"},
    {"theme.light", "CLARO", "LIGHT", "CLARO"},
    {"theme.retro", "RETRO", "RETRO", "RETRO"},
    {"theme.contrast", "CONTRASTE", "CONTRAST", "CONTRASTE"},
    {"menu.board", "TABLERO", "BOARD", "TABULEIRO"},
    {"menu.settings", "CONFIGURACION", "SETTINGS", "CONFIGURAÇÕES"},
    {"menu.stats", "ESTADISTICAS", "STATISTICS", "ESTATÍSTICAS"},
    {"menu.hint", "CLIC PARA JUGAR  ·  H: COMO JUGAR  ·  ESC: SALIR", "CLICK TO PLAY  ·  H: HOW TO PLAY  ·  ESC: QUIT", "CLIQUE PARA JOGAR  ·  H: COMO JOGAR  ·  ESC: SAIR"},
    {"menu.footer", "V2  ·  NxN CON K EN LINEA  ·  NETPLAY LAN  ·  FUENTE VECTORIAL", "V2  ·  NxN WITH K IN A ROW  ·  LAN NETPLAY  ·  VECTOR FONT", "V2  ·  NxN COM K EM LINHA  ·  NETPLAY LAN  ·  FONTE VETORIAL"},
    {"menu.language_button", "IDIOMA", "LANGUAGE", "IDIOMA"},
    {"menu.continue", "CONTINUAR", "RESUME", "CONTINUAR"},

    // --- Partida ---
    {"playing.score_x", "VICTORIAS X", "X WINS", "VITÓRIAS X"},
    {"playing.score_o", "VICTORIAS O", "O WINS", "VITÓRIAS O"},
    {"playing.draws", "EMPATES", "DRAWS", "EMPATES"},
    {"playing.turn_you", "TU TURNO", "YOUR TURN", "SUA VEZ"},
    {"playing.turn_waiting", "ESPERANDO AL RIVAL", "WAITING FOR OPPONENT", "ESPERANDO O RIVAL"},
    {"playing.turn_of", "TURNO DE ", "TURN: ", "VEZ DE "},
    {"playing.nodes", "NODOS EVALUADOS: ", "NODES SEARCHED: ", "NÓS AVALIADOS: "},
    {"playing.new", "NUEVA", "NEW", "NOVA"},
    {"playing.undo", "DESHACER", "UNDO", "DESFAZER"},
    {"playing.menu", "MENU", "MENU", "MENU"},
    {"playing.hint", "1-9 JUGAR  ·  FLECHAS  ·  Z DESHACER  ·  N NUEVA  ·  P PAUSA  ·  ESC MENU", "1-9 PLAY  ·  ARROWS  ·  Z UNDO  ·  N NEW  ·  P PAUSE  ·  ESC MENU", "1-9 JOGAR  ·  SETAS  ·  Z DESFAZER  ·  N NOVA  ·  P PAUSA  ·  ESC MENU"},
    {"playing.daily", "RETO DIARIO  ·  ", "DAILY CHALLENGE  ·  ", "DESAFIO DIÁRIO  ·  "},
    {"playing.puzzle", "PUZLE DIARIO  ·  ", "DAILY PUZZLE  ·  ", "QUEBRA-CABEÇA  ·  "},
    {"playing.puzzle_free", "PUZLE LIBRE  ·  ", "FREE PUZZLE  ·  ", "QUEBRA-CABEÇA LIVRE  ·  "},
    {"playing.puzzle_yesterday", "PUZLE DE AYER  ·  ", "YESTERDAY'S PUZZLE  ·  ", "QUEBRA-CABEÇA DE ONTEM  ·  "},
    {"playing.hint_btn", "PISTA", "HINT", "DICA"},
    {"playing.paused", "PAUSA", "PAUSED", "PAUSA"},
    {"playing.paused_hint", "P O ESC PARA CONTINUAR", "P OR ESC TO RESUME", "P OU ESC PARA CONTINUAR"},
    {"playing.spectator", "MODO EPECTADOR  ·  IA VS IA", "SPECTATOR MODE  ·  AI VS AI", "MODO ESPECTADOR  ·  IA VS IA"},
    {"playing.thinking", "IA PIENSA", "AI THINKS", "IA PENSA"},
    {"playing.hint_online", "CLIC EN UNA CELDA  ·  FLECHAS + ENTER  ·  ESC SALIR (ENVIA BYE)", "CLICK A CELL  ·  ARROWS + ENTER  ·  ESC QUIT (SENDS BYE)", "CLIQUE NUMA CASA  ·  SETAS + ENTER  ·  ESC SAIR (ENVIA BYE)"},

    // --- Online ---
    {"online.you_are", "ONLINE  ·  ERES ", "ONLINE  ·  YOU ARE ", "ONLINE  ·  VOCÊ É "},
    {"online.rival", "  ·  RIVAL ", "  ·  RIVAL ", "  ·  RIVAL "},
    {"online.searching", "BUSCANDO RIVAL EN LA LAN...", "LOOKING FOR AN OPPONENT ON THE LAN...", "PROCURANDO RIVAL NA LAN..."},
    {"online.connecting", "CONECTANDO CON ", "CONNECTING TO ", "CONECTANDO A "},
    {"online.no_port", "NO SE PUDO ABRIR EL PUERTO ", "COULD NOT OPEN PORT ", "NÃO FOI POSSÍVEL ABRIR A PORTA "},
    {"online.browser", "ONLINE NO DISPONIBLE EN EL NAVEGADOR", "ONLINE NOT AVAILABLE IN THE BROWSER", "ONLINE INDISPONÍVEL NO NAVEGADOR"},
    {"online.peer_restarted", "EL RIVAL SE REINICIO: BUSCANDO RIVAL...", "OPPONENT RESTARTED: LOOKING FOR AN OPPONENT...", "O RIVAL REINICIOU: PROCURANDO RIVAL..."},
    {"online.peer_lost", "SE PERDIO LA CONEXION CON EL RIVAL...", "LOST CONNECTION TO THE OPPONENT...", "A CONEXÃO COM O RIVAL CAIU..."},

    // --- Resultado ---
    {"result.title", "RESULTADO", "RESULT", "RESULTADO"},
    {"result.x_wins", "¡GANA LA X!", "X WINS!", "¡X VENCE!"},
    {"result.o_wins", "¡GANA LA O!", "O WINS!", "¡O VENCE!"},
    {"result.draw", "EMPATE", "DRAW", "EMPATE"},
    {"result.in_progress", "EN CURSO", "IN PROGRESS", "EM CURSO"},
    {"result.move_one", " JUGADA", " MOVE", " JOGADA"},
    {"result.move_many", " JUGADAS", " MOVES", " JOGADAS"},
    {"result.board_full", "TABLERO LLENO", "BOARD FULL", "TABULEIRO CHEIO"},
    {"result.draws_short", "EMPATES", "DRAWS", "EMPATES"},
    {"result.rematch", "REVANCHA", "REMATCH", "REVANCHE"},
    {"result.menu", "MENU", "MENU", "MENU"},
    {"result.stats", "ESTADISTICAS", "STATISTICS", "ESTATÍSTICAS"},
    {"result.hint", "ENTER: REVANCHA  ·  V: REPETICION  ·  ESC: MENU", "ENTER: REMATCH  ·  V: REPLAY  ·  ESC: MENU", "ENTER: REVANCHE  ·  V: REPETIÇÃO  ·  ESC: MENU"},

    // --- Estadísticas ---
    {"stats.title", "ESTADISTICAS", "STATISTICS", "ESTATÍSTICAS"},
    {"stats.subtitle", "HISTORIAL DE PARTIDAS CONTRA LA MAQUINA", "GAME HISTORY AGAINST THE COMPUTER", "HISTÓRICO DE PARTIDAS CONTRA A MÁQUINA"},
    {"stats.w", "G ", "W ", "V "},
    {"stats.l", "P ", "L ", "D "},
    {"stats.d", "E ", "D ", "E "},
    {"stats.game_one", " PARTIDA", " GAME", " PARTIDA"},
    {"stats.game_many", " PARTIDAS", " GAMES", " PARTIDAS"},
    {"stats.win_pct", "% VICTORIAS", "% WINS", "% VITÓRIAS"},
    {"stats.no_data", "SIN DATOS", "NO DATA", "SEM DADOS"},
    {"stats.total", "TOTAL: ", "TOTAL: ", "TOTAL: "},
    {"stats.win_pct_total", "% DE VICTORIAS", "% WINS", "% DE VITÓRIAS"},
    {"stats.recent", "ULTIMAS PARTIDAS", "RECENT GAMES", "ÚLTIMAS PARTIDAS"},
    {"stats.week", "ACTIVIDAD · 7 DIAS", "ACTIVITY · 7 DAYS", "ATIVIDADE · 7 DIAS"},
    {"stats.subtitle2", "RESUMEN POR MODO Y CALENDARIO DE 28 DIAS", "MODE SUMMARY AND 28-DAY CALENDAR", "RESUMO POR MODO E CALENDÁRIO DE 28 DIAS"},
    {"stats.by_mode", "POR MODO", "BY MODE", "POR MODO"},
    {"stats.mode_ai", "CONTRA LA IA", "VS THE AI", "CONTRA A IA"},
    {"stats.mode_daily", "RETO DIARIO", "DAILY CHALLENGE", "DESAFIO DIÁRIO"},
    {"stats.mode_puzzle", "PUZLE DIARIO", "DAILY PUZZLE", "QUEBRA-CABEÇA DIÁRIO"},
    {"stats.w_short", "G", "W", "V"},
    {"stats.l_short", "P", "L", "D"},
    {"stats.d_short", "E", "D", "E"},
    {"stats.calendar", "ULTIMOS 28 DIAS", "LAST 28 DAYS", "ÚLTIMOS 28 DIAS"},
    {"stats.cal_won", "GANADO", "WON", "GANHO"},
    {"stats.cal_played", "JUGADO", "PLAYED", "JOGADO"},
    {"stats.cal_none", "SIN JUGAR", "NOT PLAYED", "SEM JOGAR"},
    {"stats.page_hint", "FLECHAS + ENTER EN < >: CAMBIAR DE PAGINA", "ARROWS + ENTER ON < >: SWITCH PAGE", "SETAS + ENTER EM < >: TROCAR DE PÁGINA"},
    {"stats.subtitle3", "LOGROS DESBLOQUEADOS", "UNLOCKED ACHIEVEMENTS", "CONQUISTAS DESBLOQUEADAS"},
    {"stats.ach_title", "LOGROS", "ACHIEVEMENTS", "CONQUISTAS"},
    {"ach.first_win", "PRIMERA VICTORIA", "FIRST WIN", "PRIMEIRA VITÓRIA"},
    {"ach.first_win_d", "GANA 1 PARTIDA", "WIN 1 GAME", "GANHE 1 PARTIDA"},
    {"ach.ten_wins", "DIEZ VICTORIAS", "TEN WINS", "DEZ VITÓRIAS"},
    {"ach.ten_wins_d", "GANA 10 PARTIDAS", "WIN 10 GAMES", "GANHE 10 PARTIDAS"},
    {"ach.win_normal", "A POR TI", "COME AND GET ME", "VEM SE PUDER"},
    {"ach.win_normal_d", "GANA A LA IA NORMAL", "BEAT THE NORMAL AI", "VENÇA A IA NORMAL"},
    {"ach.win_invincible", "NO ERA TAN DURO", "NOT SO TOUGH", "NÃO ERA TÃO DIFÍCIL"},
    {"ach.win_invincible_d", "GANA A LA INVENCIBLE", "BEAT THE UNBEATABLE", "VENÇA A INVENCÍVEL"},
    {"ach.draw_invincible", "TABLAS CON LA MAQUINA", "DRAW WITH THE MACHINE", "EMPATE COM A MÁQUINA"},
    {"ach.draw_invincible_d", "EMPATA CON LA INVENCIBLE", "DRAW THE UNBEATABLE", "EMPATE COM A INVENCÍVEL"},
    {"ach.daily_one", "RETO DEL DIA", "DAILY CHALLENGE", "DESAFIO DO DIA"},
    {"ach.daily_one_d", "RESUELVE 1 RETO DIARIO", "SOLVE 1 DAILY CHALLENGE", "RESOLVA 1 DESAFIO DIÁRIO"},
    {"ach.streak_3", "TRES SEGUIDOS", "HAT TRICK", "TRÊS SEGUIDOS"},
    {"ach.streak_3_d", "RACHA DE 3 DIARIOS", "3-DAY DAILY STREAK", "SEQUÊNCIA DE 3 DIÁRIOS"},
    {"ach.streak_7", "SEMANA PERFECTA", "PERFECT WEEK", "SEMANA PERFEITA"},
    {"ach.streak_7_d", "RACHA DE 7 DIARIOS", "7-DAY DAILY STREAK", "SEQUÊNCIA DE 7 DIÁRIOS"},
    {"ach.puzzle_one", "PUZLE RESUELTO", "PUZZLE SOLVED", "QUEBRA-CABEÇA RESOLVIDO"},
    {"ach.puzzle_one_d", "RESUELVE 1 PUZLE", "SOLVE 1 PUZZLE", "RESOLVA 1 QUEBRA-CABEÇA"},
    {"ach.puzzle_five", "CINCO PUZLES", "FIVE PUZZLES", "CINCO QUEBRA-CABEÇAS"},
    {"ach.puzzle_five_d", "RESUELVE 5 PUZLES", "SOLVE 5 PUZZLES", "RESOLVA 5 QUEBRA-CABEÇAS"},
    {"ach.big_board", "A LO GRANDE", "GO BIG", "MIRA GRANDE"},
    {"ach.big_board_d", "JUEGA EN 5x5", "PLAY ON 5x5", "JOGUE EM 5x5"},
    {"ach.all_levels", "TRES NIVELES", "THREE LEVELS", "TRÊS NÍVEIS"},
    {"ach.all_levels_d", "PRUEBA LOS 3 NIVELES", "TRY ALL 3 LEVELS", "EXPERIMENTE OS 3 NÍVEIS"},
    {"ach.veteran", "VETERANO", "VETERAN", "VETERANO"},
    {"ach.veteran_d", "50 PARTIDAS JUGADAS", "50 GAMES PLAYED", "50 PARTIDAS JOGADAS"},
    {"stats.no_games", "SIN PARTIDAS TODAVIA", "NO GAMES YET", "AINDA SEM PARTIDAS"},
    {"stats.back", "VOLVER", "BACK", "VOLTAR"},
    {"stats.clear", "BORRAR", "CLEAR", "APAGAR"},
    {"stats.clear_confirm", "¿SEGURO?", "SURE?", "CERTEZA?"},
    {"stats.back_hint", "ESC O CLIC PARA VOLVER", "ESC OR CLICK TO GO BACK", "ESC OU CLIQUE PARA VOLTAR"},
    {"stats.result_win", "VICTORIA", "WIN", "VITÓRIA"},
    {"stats.result_loss", "DERROTA", "LOSS", "DERROTA"},
    {"stats.result_draw", "EMPATE", "DRAW", "EMPATE"},
    {"stats.recent_hint", "CLIC EN UNA PARTIDA PARA REPETIRLA", "CLICK A GAME TO REPLAY IT", "CLIQUE NUMA PARTIDA PARA REPETI-LA"},
    {"stats.daily_today", "RETO DE HOY: HECHO", "TODAY'S CHALLENGE: DONE", "DESAFIO DE HOJE: FEITO"},
    {"stats.daily_today_todo", "RETO DE HOY: PENDIENTE", "TODAY'S CHALLENGE: OPEN", "DESAFIO DE HOJE: PENDENTE"},
    {"stats.daily_streak", "RACHA DIARIA: ", "DAILY STREAK: ", "SEQUÊNCIA DIÁRIA: "},
    {"stats.daily_days", " DIAS", " DAYS", " DIAS"},
    {"stats.puzzle_today", "PUZLE: RESUELTO", "PUZZLE: SOLVED", "QUEBRA-CABEÇA: RESOLVIDO"},
    {"stats.puzzle_today_todo", "PUZLE: PENDIENTE", "PUZZLE: OPEN", "QUEBRA-CABEÇA: PENDENTE"},
    {"stats.puzzle_failed", "PUZLE: FALLADO", "PUZZLE: FAILED", "QUEBRA-CABEÇA: FALHOU"},

    // --- Configuración ---
    {"settings.title", "CONFIGURACION", "SETTINGS", "CONFIGURAÇÕES"},
    {"settings.subtitle", "AJUSTES DE LA INTERFAZ GRAFICA", "GRAPHICAL INTERFACE SETTINGS", "AJUSTES DA INTERFACE GRÁFICA"},
    {"settings.theme", "TEMA", "THEME", "TEMA"},
    {"settings.background", "FONDO", "BACKGROUND", "FUNDO"},
    {"settings.animations", "ANIMACIONES", "ANIMATIONS", "ANIMAÇÕES"},
    {"settings.quality", "CALIDAD", "QUALITY", "QUALIDADE"},
    {"settings.nodes", "NODOS DE LA IA", "AI NODES", "NÓS DA IA"},
    {"settings.sound", "SONIDO", "SOUND", "SOM"},
    {"settings.board", "TABLERO", "BOARD", "TABULEIRO"},
    {"settings.k", "K EN LINEA", "K IN A ROW", "K EM LINHA"},
    {"settings.language", "IDIOMA", "LANGUAGE", "IDIOMA"},
    {"settings.language_es", "ESPAÑOL", "SPANISH", "ESPANHOL"},
    {"settings.language_en", "ENGLISH", "ENGLISH", "INGLÊS"},
    {"settings.language_pt", "PORTUGUÊS", "PORTUGUESE", "PORTUGUÊS"},
    {"settings.text", "TEXTO", "TEXT SIZE", "TEXTO"},
    {"settings.text_normal", "NORMAL", "NORMAL", "NORMAL"},
    {"settings.text_big", "GRANDE", "LARGE", "GRANDE"},
    {"settings.animated", "ANIMADO", "ANIMATED", "ANIMADO"},
    {"settings.static", "ESTATICO", "STATIC", "ESTÁTICO"},
    {"settings.high", "ALTA", "HIGH", "ALTA"},
    {"settings.back", "VOLVER AL MENU", "BACK TO MENU", "VOLTAR AO MENU"},
    {"settings.reset", "POR DEFECTO", "DEFAULTS", "PADRÃO"},
    {"settings.hint", "LOS CAMBIOS SE APLICAN AL INSTANTE Y SE GUARDAN SOLOS", "CHANGES APPLY INSTANTLY AND SAVE AUTOMATICALLY", "AS MUDANÇAS VALEM NA HORA E SÃO SALVAS SOZINHAS"},

    // --- Pantalla: CÓMO JUGAR ---
    {"help.title", "COMO JUGAR", "HOW TO PLAY", "COMO JOGAR"},
    {"help.subtitle", "REGLAS, MODOS Y ATAJOS", "RULES, MODES AND SHORTCUTS", "REGRAS, MODOS E ATALHOS"},
    {"help.rules", "REGLAS", "RULES", "REGRAS"},
    {"help.r1", "GANA quien consigue K fichas en linea: horizontal,", "WIN by getting K marks in a row: horizontally,", "VENCE quem junta K peças em linha: horizontal,"},
    {"help.r2", "vertical o diagonal. El tablero es NxN (de 3x3 a 5x5).", "vertically or diagonally. The board is NxN (3x3 to 5x5).", "vertical ou diagonal. O tabuleiro é NxN (3x3 a 5x5)."},
    {"help.r3", "La X abre la partida. En 1 jugador, la X eres tu.", "X moves first. In 1-player mode, X is you.", "O X abre a partida. Em 1 jogador, o X é você."},
    {"help.modes", "MODOS", "MODES", "MODOS"},
    {"help.m1", "1 JUGADOR · 2 JUGADORES · ONLINE (LAN, en escritorio)", "1 PLAYER · 2 PLAYERS · ONLINE (LAN, on desktop)", "1 JOGADOR · 2 JOGADORES · ONLINE (LAN, no desktop)"},
    {"help.m2", "RETO Y PUZLE DIARIO: un reto nuevo cada dia, igual para todos.", "DAILY CHALLENGE AND PUZZLE: a new challenge every day, the same for everyone.", "DESAFIO E QUEBRA-CABEÇA DIÁRIO: um novo por dia, igual para todos."},
    {"help.m3", "IA VS IA: las dos maquinas juegan (modo espectador).", "AI VS AI: both machines play (spectator mode).", "IA VS IA: as duas máquinas jogam (modo espectador)."},
    {"help.keys", "ATAJOS", "SHORTCUTS", "ATALHOS"},
    {"help.k1", "Flechas + Enter o 1-9: jugar · Z: deshacer · N: nueva", "Arrows + Enter or 1-9: play · Z: undo · N: new", "Setas + Enter ou 1-9: jogar · Z: desfazer · N: nova"},
    {"help.k2", "P: pausa · V: repeticion · C: compartir · L: idioma · ESC: menu", "P: pause · V: replay · C: share · L: language · ESC: menu", "P: pausa · V: repetição · C: partilhar · L: idioma · ESC: menu"},
    {"help.k3", "Menu: D reto · P puzle · A IA vs IA · C seguir · H ayuda", "Menu: D daily · P puzzle · A AI vs AI · C resume · H help", "Menu: D desafio · P quebra-cabeça · A IA vs IA · C seguir · H ajuda"},
    {"help.k4", "Puzle: O libre (al azar) · Y el de ayer · H pista", "Puzzle: O free (random) · Y yesterday's · H hint", "Quebra-cabeça: O livre (aleatório) · Y o de ontem · H dica"},
    {"help.web", "EN EL NAVEGADOR", "IN THE BROWSER", "NO NAVEGADOR"},
    {"help.p1", "La web es una PWA: se instala como app (icono o menu).", "The web version is a PWA: install it as an app (icon or menu).", "A web é um PWA: instala-se como app (ícone ou menu)."},
    {"help.p2", "Se juega sin conexion: los ficheros se guardan en cache.", "It plays offline: the game files are cached.", "Joga-se sem ligação: os ficheiros ficam em cache."},
    {"help.p3", "Los ajustes y el historial se guardan en el navegador.", "Settings and history are saved in the browser.", "As opções e o histórico ficam guardados no navegador."},
    {"a11y.menu", "Menú principal", "Main menu", "Menu principal"},
    {"a11y.turn", "Turno de ", "Turn: ", "Vez de "},
    {"a11y.last", "Última jugada: celda ", "Last move: cell ", "Última jogada: casa "},
    {"a11y.paused", "Pausa", "Paused", "Pausa"},
    {"a11y.result", "Resultado: ", "Result: ", "Resultado: "},
    {"a11y.moves", " jugadas", " moves", " jogadas"},
    {"a11y.attract", "Modo demostración: la IA juega contra sí misma", "Demo mode: the AI plays against itself", "Modo demonstração: a IA joga contra si mesma"},
    {"share.title", "COMPARTIR", "SHARE", "PARTILHAR"},
    {"share.daily", "RETO DIARIO ", "DAILY CHALLENGE ", "DESAFIO DIÁRIO "},
    {"share.puzzle", "PUZLE DIARIO ", "DAILY PUZZLE ", "QUEBRA-CABEÇA DIÁRIO "},
    {"share.puzzle_free", "PUZLE LIBRE", "FREE PUZZLE", "QUEBRA-CABEÇA LIVRE"},
    {"share.puzzle_yesterday", "PUZLE DE AYER", "YESTERDAY'S PUZZLE", "QUEBRA-CABEÇA DE ONTEM"},
    {"share.win", "GANA LA X EN ", "X WINS IN ", "X VENCE EM "},
    {"share.loss", "PIERDE LA X EN ", "X LOSES IN ", "X PERDE EM "},
    {"share.draw", "EMPATE EN ", "DRAW IN ", "EMPATE EM "},
    {"share.moves", " JUGADAS", " MOVES", " JOGADAS"},
    {"share.level", "  ·  IA ", "  ·  AI ", "  ·  IA "},
    {"share.copied", "COPIADO AL PORTAPAPELES", "COPIED TO CLIPBOARD", "COPIADO PARA A ÁREA DE TRANSFERÊNCIA"},
    {"share.sent", "ENVIADO AL SISTEMA", "SHARED WITH THE SYSTEM", "ENVIADO PARA O SISTEMA"},
    {"svg.saved", "SVG GUARDADO: ", "SVG SAVED: ", "SVG GUARDADO: "},
    {"svg.failed", "NO SE PUDO GUARDAR EL SVG", "COULD NOT SAVE THE SVG", "NÃO FOI POSSÍVEL GUARDAR O SVG"},
    {"svg.x_wins", "GANA LA X", "X WINS", "X VENCE"},
    {"svg.o_wins", "GANA LA O", "O WINS", "O VENCE"},
    {"svg.draw", "EMPATE", "DRAW", "EMPATE"},
    {"svg.turn", "TURNO DE ", "TURN OF ", "VEZ DE "},
    {"share.manual", "TEXTO PARA COPIAR", "TEXT TO COPY", "TEXTO PARA COPIAR"},
    {"share.close", "CERRAR", "CLOSE", "FECHAR"},
    {"share.hint", "C: COMPARTIR RESULTADO", "C: SHARE RESULT", "C: PARTILHAR RESULTADO"},
    {"attract.title", "MODO DEMO · IA VS IA", "DEMO MODE · AI VS AI", "MODO DEMO · IA VS IA"},
    {"attract.thinking", "LA IA PIENSA", "THE AI IS THINKING", "A IA PENSA"},
    {"attract.hint", "PULSA CUALQUIER TECLA O TOCA PARA VOLVER AL MENÚ", "PRESS ANY KEY OR TAP TO RETURN TO THE MENU", "PRIMA QUALQUER TECLA OU TOQUE PARA VOLTAR AO MENU"},
    {"help.back", "VOLVER", "BACK", "VOLTAR"},
    {"help.back_hint", "ESC O CLIC PARA VOLVER", "ESC OR CLICK TO GO BACK", "ESC OU CLIQUE PARA VOLTAR"},

    // --- Pantalla: REPETICIÓN ---
    {"replay.title", "REPETICION", "REPLAY", "REPETIÇÃO"},
    {"replay.subtitle", "PARTIDA GUARDADA", "SAVED GAME", "PARTIDA GUARDADA"},
    {"replay.move", "JUGADA ", "MOVE ", "JOGADA "},
    {"replay.of", " DE ", " OF ", " DE "},
    {"replay.empty", "SIN JUGADAS GUARDADAS", "NO SAVED MOVES", "SEM JOGADAS GUARDADAS"},
    {"replay.hint", "FLECHAS: PASO  ·  ESPACIO: AUTO  ·  ESC: SALIR", "ARROWS: STEP  ·  SPACE: AUTO  ·  ESC: EXIT", "SETAS: PASSO  ·  ESPAÇO: AUTO  ·  ESC: SAIR"},

    // --- Consola ---
    {"console.title", "==== TRES EN RAYA ====", "==== TRES EN RAYA ====", "==== TRES EN RAYA ===="},
    {"console.instructions", "Celdas (1 a ", "Cells (1 to ", "Casas (1 a "},
    {"console.instructions_tail", ") en orden de lectura:\n", ") in reading order:\n", ") em ordem de leitura:\n"},
    {"console.choose_cell", "Elige una celda del 1 al ", "Choose a cell from 1 to ", "Escolhe uma casa de 1 a "},
    {"console.cell_range", ".\n", ".\n", ".\n"},
    {"console.cell_busy", "Esa celda no está disponible. Elige otra.\n", "That cell is taken. Choose another.\n", "Essa casa não está livre. Escolhe outra.\n"},
    {"console.machine_played", "La computadora juega en la celda ", "The computer plays at cell ", "O computador joga na casa "},
    {"console.machine_played_tail", ".\n", ".\n", ".\n"},
    {"console.saved", "Partida guardada en ", "Game saved to ", "Partida guardada em "},
    {"console.save_failed", "No se pudo guardar la partida.\n", "Could not save the game.\n", "Não foi possível guardar a partida.\n"},
    {"console.no_saved", "No hay partida guardada para reproducir.\n", "No saved game to replay.\n", "Não há partida guardada para reproduzir.\n"},
    {"console.corrupt", "La partida guardada está corrupta o es de otra versión.\n", "The saved game is corrupt or from another version.\n", "A partida guardada está corrompida ou é de outra versão.\n"},
    {"console.replay_failed", "La partida guardada no reproduce: es incompatible.\n", "The saved game cannot be replayed: incompatible.\n", "A partida guardada não repete: é incompatível.\n"},
    {"console.replaying", "Reproduciendo la partida guardada (", "Replaying the saved game (", "Reproduzindo a partida guardada ("},
    {"console.replaying_tail", ")...\n", ")...\n", ")...\n"},
    {"console.result", "Resultado final: ", "Final result: ", "Resultado final: "},
    {"console.menu_ai", "1) Jugar contra la IA\n", "1) Play against the AI\n", "1) Jogar contra a IA\n"},
    {"console.menu_two", "2) Dos jugadores\n", "2) Two players\n", "2) Dois jogadores\n"},
    {"console.menu_replay", "3) Reproducir partida guardada\n", "3) Replay saved game\n", "3) Reproduzir partida guardada\n"},
    {"console.menu_language", "5) Idioma: ", "5) Language: ", "5) Idioma: "},
    {"console.menu_exit", "4) Salir\n", "4) Exit\n", "4) Sair\n"},
    {"console.choose_option", "Elige una opción: ", "Choose an option: ", "Escolhe uma opção: "},
    {"console.invalid_option", "Opción no válida.\n", "Invalid option.\n", "Opção inválida.\n"},
    {"console.exiting", "\nSaliendo.\n", "\nExiting.\n", "\nA sair.\n"},
    {"console.level", "Nivel de la IA: 1=Fácil, 2=Normal, 3=Invencible (por defecto 3): ", "AI level: 1=Easy, 2=Normal, 3=Unbeatable (default 3): ", "Nível da IA: 1=Fácil, 2=Normal, 3=Invencível (padrão 3): "},
    {"console.again", "¿Otra partida? (1=sí, 2=no): ", "Another game? (1=yes, 2=no): ", "Outra partida? (1=sim, 2=não): "},
    {"console.thanks", "Gracias por jugar. ¡Hasta pronto!\n", "Thanks for playing. See you soon!\n", "Obrigado por jogar. Até à próxima!\n"},
    {"console.board", "Tablero ", "Board ", "Tabuleiro "},
    {"console.in_line", " en línea\n", " in a row\n", " em linha\n"},
    {"console.turn", " | Turno: ", " | Turn: ", " | Vez: "},
    {"console.state_in_progress", "En curso", "In progress", "Em curso"},
    {"console.state_x", "¡Gana la X!", "X wins!", "¡X vence!"},
    {"console.state_o", "¡Gana la O!", "O wins!", "¡O vence!"},
    {"console.state_draw", "Empate", "Draw", "Empate"},
    {"console.lang_name_es", "ESPAÑOL", "SPANISH", "ESPANHOL"},
    {"console.lang_name_en", "ENGLISH", "ENGLISH", "INGLÊS"},
    {"console.lang_name_pt", "PORTUGUÊS", "PORTUGUESE", "PORTUGUÊS"},
};

constexpr std::size_t kEntryCount = sizeof(kTable) / sizeof(kTable[0]);

// Idioma activo del proceso. Se inicializa en español (valor por defecto).
Language g_language = Language::Spanish;

}  // namespace

const char* language_code(Language lang) noexcept {
    switch (lang) {
        case Language::English: return "en";
        case Language::Portuguese: return "pt";
        default: return "es";
    }
}

Language language_from_code(std::string_view code) noexcept {
    if (code == "en" || code == "EN" || code == "english") return Language::English;
    if (code == "pt" || code == "PT" || code == "portuguese" || code == "português") {
        return Language::Portuguese;
    }
    return Language::Spanish;
}

Language language() noexcept {
    return g_language;
}

void set_language(Language lang) noexcept {
    switch (lang) {
        case Language::English: g_language = Language::English; break;
        case Language::Portuguese: g_language = Language::Portuguese; break;
        default: g_language = Language::Spanish; break;
    }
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
            if (g_language == Language::English) return e.en;
            if (g_language == Language::Portuguese) return e.pt;
            return e.es;
        }
    }
    return "?";
}

}  // namespace i18n