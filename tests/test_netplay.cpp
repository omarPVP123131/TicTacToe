// ============================================================================
//  Pruebas de NETPLAY: dos instancias REALES (dos procesos, dos sockets UDP)
//  jugando una partida completa por la red local:
//    descubrimiento -> handshake -> reparto de roles (X/O) -> jugadas MOVE ->
//    fin de partida -> BYE -> vuelta al menú.
//
//  Se usa el MISMO netplay::Netplay que usa el frontend SDL (no una copia):
//  si este test pasa, el juego online del frontend está verificado de extremo
//  a extremo. El padre lanza dos hijos con fork() y comprueba que ambos
//  terminen con código 0.
// ============================================================================
#include "netplay.hpp"

#include "domain/board.hpp"
#include "game/session.hpp"

#if defined(_WIN32)
#include <windows.h>
#else
#include <sys/wait.h>
#include <unistd.h>
#endif

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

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

// Identificador del proceso (para elegir puertos libres distintos en cada
// ejecución). En Windows se usa la API del sistema.
unsigned int process_id() {
#if defined(_WIN32)
    return static_cast<unsigned int>(::GetCurrentProcessId());
#else
    return static_cast<unsigned int>(::getpid());
#endif
}

// Milisegundos monótonos (mismo reloj que usa el frontend).
std::uint32_t now_ms() {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

// Recolecta mensajes durante `max_ms` (o hasta que `*stop` sea true) y llama
// a `each` con los eventos. Salir antes ahorra segundos en cada ejecución.
template <typename Each>
void pump(netplay::Netplay& np, game::Session& game, int max_ms, Each each, bool* stop = nullptr) {
    const std::uint32_t start = now_ms();
    while (now_ms() - start < static_cast<std::uint32_t>(max_ms)) {
        const netplay::Events ev = np.poll(game, now_ms());
        each(ev);
        if (stop && *stop) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

// Ejecuta una instancia completa del juego online (la que se ejecuta en el
// frontend). `join_port` > 0 => esta instancia se conecta a 127.0.0.1.
#if defined(_WIN32)
// En Windows no hay fork(): la prueba con dos procesos no aplica. La lógica
// de netplay se cubre igualmente con el escenario determinista del mismo
// proceso (dos sockets UDP reales en 127.0.0.1).
[[maybe_unused]] int run_instance(const char*, std::uint16_t, std::uint16_t) { return 0; }
#else
int run_instance(const char* name, std::uint16_t port, std::uint16_t join_port) {
    std::printf("[%s] instancia arrancando: escucha en %u%s%s\n", name, port,
                join_port ? " y se conecta a 127.0.0.1:" : "",
                join_port ? std::to_string(join_port).c_str() : "");
    netplay::Netplay np;
    game::Session game;
    const std::string join_host = join_port ? "127.0.0.1" : "";
    if (!np.start(port, join_host, join_port ? join_port : net::kDefaultPort)) {
        std::printf("[%s] FALLO: no se pudo abrir el socket\n", name);
        return 1;
    }

    // 1) Esperar a que ambos peers se descubran (handshake bidireccional).
    bool started = false;
    pump(np, game, 5000, [&](const netplay::Events& ev) {
        if (ev.started) started = true;
    }, &started);
    if (!started) {
        std::printf("[%s] FALLO: no hubo handshake en 5 s\n", name);
        np.shutdown();
        return 1;
    }
    const domain::Player role = np.role();
    std::printf("[%s] listo: soy %c, mi puerto %u, rival %s:%u\n", name, role,
                np.local_port(), np.peer_host().c_str(), np.peer_port());
    if (!game.is_over() && game.turn() != role) {
        // La X abre siempre; si soy O, espero a que la X mueva.
        std::printf("[%s] espero la primera jugada de la X...\n", name);
    }

    // 2) Jugar la partida: X gana en la fila superior (0,1,2); O responde 3,4.
    const int my_moves_x[] = {0, 1, 2};
    const int my_moves_o[] = {3, 4};
    int step = 0;
    int moves_made = 0;
    const std::uint32_t play_start = now_ms();
    while (!game.is_over() && now_ms() - play_start < 8000) {
        const netplay::Events ev = np.poll(game, now_ms());
        if (ev.peer_left) {
            std::printf("[%s] FALLO: el rival se fue a mitad de partida\n", name);
            np.shutdown();
            return 1;
        }
        if (ev.move_applied) {
            std::printf("[%s] recibí jugada del rival: celda %d\n", name, ev.move_cell);
        }
        if (!game.is_over() && game.turn() == role) {
            // Es mi turno: jugar (primero la celda planificada, luego la primera libre).
            int cell = -1;
            if (role == domain::PLAYER_X && step < 3) cell = my_moves_x[step];
            else if (role == domain::PLAYER_O && step < 2) cell = my_moves_o[step];
            if (cell < 0 || !game.board().is_free(cell)) {
                for (int i = 0; i < game.board().cell_count(); ++i) {
                    if (game.board().is_free(i)) {
                        cell = i;
                        break;
                    }
                }
            }
            if (cell >= 0 && game.play(cell)) {
                ++step;
                ++moves_made;
                const bool sent = np.send_move(cell);
                std::printf("[%s] jugué celda %d (envío=%s)\n", name, cell, sent ? "ok" : "FALLO");
                if (!sent) {
                    np.shutdown();
                    return 1;
                }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    if (!game.is_over()) {
        std::printf("[%s] FALLO: la partida no terminó en 8 s\n", name);
        np.shutdown();
        return 1;
    }
    if (game.state() != domain::State::XWins) {
        std::printf("[%s] FALLO: resultado inesperado (no ganó la X)\n", name);
        np.shutdown();
        return 1;
    }
    std::printf("[%s] partida terminada: gana la X (hice %d jugadas)\n", name, moves_made);

    // 3) BYE: la O se despide; la X debe recibirlo y volver al menú.
    if (role == domain::PLAYER_O) {
        np.shutdown();  // envía BYE al rival y cierra
        std::printf("[%s] envié BYE y cerré la conexión\n", name);
    } else {
        bool bye_seen = false;
        pump(np, game, 3000, [&](const netplay::Events& ev) {
            if (ev.peer_left) bye_seen = true;
        }, &bye_seen);
        if (!bye_seen) {
            std::printf("[%s] FALLO: no recibí el BYE del rival\n", name);
            np.shutdown();
            return 1;
        }
        std::printf("[%s] recibí BYE del rival -> vuelvo al menú\n", name);
        np.shutdown();
    }

    std::printf("[%s] OK\n", name);
    return 0;
}

#endif  // !_WIN32

// ----------------------------------------------------------------------------
//  Escenario determinista EN UN SOLO PROCESO con reloj falso: dos instancias
//  reales (dos sockets UDP en 127.0.0.1) y un reloj que avanzamos nosotros.
//  Así se prueban sin dormir: handshake, ACK, reintento con deduplicado,
//  timeout y reconexión automática.
// ----------------------------------------------------------------------------
int scenario_deterministic() {
    const std::uint16_t base = static_cast<std::uint16_t>(47800 + (process_id() % 100));
    const std::uint16_t port_a = base;
    const std::uint16_t port_b = static_cast<std::uint16_t>(base + 1);

    netplay::Netplay a, b;
    game::Session ga(domain::PLAYER_X, 3, 3);
    game::Session gb(domain::PLAYER_X, 3, 3);
    if (!a.start(port_a)) {
        std::printf("  FALLO: no se pudo abrir el puerto %u\n", port_a);
        return 1;
    }
    if (!b.start(port_b, "127.0.0.1", port_a)) {
        std::printf("  FALLO: no se pudo abrir el puerto %u\n", port_b);
        a.shutdown();
        return 1;
    }

    std::uint32_t now = 1000;
    bool a_started = false, b_started = false;
    bool a_acked = false, b_acked = false;
    bool a_restarted = false, b_restarted = false;
    auto step = [&](int n) {
        for (int i = 0; i < n; ++i) {
            const netplay::Events ea = a.poll(ga, now);
            a_started = a_started || ea.started;
            a_acked = a_acked || ea.acked;
            a_restarted = a_restarted || ea.peer_restarted;
            const netplay::Events eb = b.poll(gb, now);
            b_started = b_started || eb.started;
            b_acked = b_acked || eb.acked;
            b_restarted = b_restarted || eb.peer_restarted;
            now += 16;
        }
    };

    // 1) Handshake: ambos anuncios + HELLO_ACK (un periodo de 400 ms basta).
    step(30);
    CHECK(a_started);
    CHECK(b_started);
    CHECK(a.role() != b.role());
    CHECK(a.role() == domain::opposite(b.role()));

    // Alias por rol: la X abre; la O espera.
    const bool a_is_x = (a.role() == domain::PLAYER_X);
    netplay::Netplay& np_x = a_is_x ? a : b;
    netplay::Netplay& np_o = a_is_x ? b : a;
    game::Session& g_x = a_is_x ? ga : gb;
    game::Session& g_o = a_is_x ? gb : ga;

    auto play_move = [&](netplay::Netplay& np, game::Session& g, int cell) {
        if (!g.play(cell)) return;
        (void)np.send_move(cell);
    };

    // 2) La X juega la celda 0: la O la aplica y confirma con ACK.
    play_move(np_x, g_x, 0);
    step(4);
    CHECK(g_x.history().size() == 1);
    CHECK(g_o.history().size() == 1);
    CHECK(a_acked || b_acked);  // la X recibió el ACK de su jugada

    // 3) Se pierde el ACK de la jugada de la O: debe reenviarse y la X no
    //    puede aplicarla dos veces (deduplicado).
    np_o.debug_drop_acks(1);
    play_move(np_o, g_o, 4);
    step(4);
    CHECK(g_x.history().size() == 2);
    CHECK(g_o.history().size() == 2);
    CHECK(np_o.retransmits() == 0);  // aún no toca reenviar (400 ms)

    step(30);  // ~480 ms: la O reenvía la jugada pendiente de ACK
    CHECK(np_o.retransmits() == 1);
    CHECK(g_x.history().size() == 2);  // la jugada duplicada NO se aplica otra vez

    step(40);  // el ACK del duplicado llega: se cierra la jugada pendiente
    CHECK(np_o.retransmits() == 1);  // no hay bucles de reenvío

    // 4) Se congela la O: la X debe detectar el silencio y volver a buscar.
    np_o.debug_mute(true);
    now += netplay::kPeerTimeoutMs + 50;
    const netplay::Events ex = np_x.poll(g_x, now);
    CHECK(ex.peer_left);
    CHECK(ex.peer_timed_out);
    CHECK(np_x.disconnects() == 1);
    CHECK(np_x.is_searching());

    // 5) La O despierta: ambos renegocian y `started` vuelve a salir.
    np_o.debug_mute(false);
    a_started = false;
    b_started = false;
    step(40);
    CHECK(a_started);
    CHECK(b_started);
    CHECK(np_x.is_ready());
    CHECK(np_o.is_ready());
    CHECK(np_x.disconnects() == 1);  // ya no se pierde otra vez
    // Aquí los dos estaban "buscando" a la vez: el cambio de sesión se
    // absorbe sin eventos (no había partida que perder).

    // 6) El O "se reinicia" (misma máquina, sesión nueva) mientras la X sigue
    //    jugando: la X lo nota (peer_restarted), ambos renegocian y la partida
    //    continúa con los dos tableros sincronizados.
    a_restarted = false;
    b_restarted = false;
    np_o.debug_restart_session();
    step(40);
    CHECK(a_restarted || b_restarted);
    CHECK(np_x.is_ready());
    CHECK(np_o.is_ready());

    // 7) Tras la reconexión la partida sigue funcionando: jugada nueva, ACK,
    //    y los dos tableros coinciden.
    const std::size_t before_x = g_x.history().size();
    const std::size_t before_o = g_o.history().size();
    CHECK(before_x == before_o);
    const domain::Player my_turn = g_x.turn();
    if (my_turn == domain::PLAYER_X) play_move(np_x, g_x, 8);
    else play_move(np_o, g_o, 8);
    step(4);
    CHECK(g_x.history().size() == before_x + 1);
    CHECK(g_o.history().size() == before_o + 1);

    np_x.shutdown();
    np_o.shutdown();
    return 0;
}

}  // namespace

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // hijos sin buffer
#if defined(_WIN32)
    std::printf("==== Pruebas de NETPLAY (Windows: sin fork, escenario determinista) ====\n");
#else
    std::printf("==== Pruebas de NETPLAY (dos instancias reales) ====\n");
#endif

    // Dos procesos hijos: A escucha en `base`, B escucha en `base+1` y se
    // conecta a A (127.0.0.1:base). Distintos puertos: en la misma máquina
    // dos sockets UDP no pueden compartir puerto para unicast.
#if !defined(_WIN32)
    bool ok = false;
    for (int attempt = 0; attempt < 10 && !ok; ++attempt) {
        const std::uint16_t base = static_cast<std::uint16_t>(47100 + (process_id() % 200) * 4 +
                                                             attempt * 2);
        const std::uint16_t port_a = base;
        const std::uint16_t port_b = static_cast<std::uint16_t>(base + 1);

        std::fflush(stdout);
        const pid_t pa = fork();
        if (pa == 0) {
            // Hijo A: anfitrión (escucha y espera).
            std::fflush(stdout);
            _exit(run_instance("A", port_a, 0));
        }
        const pid_t pb = fork();
        if (pb == 0) {
            // Hijo B: se une a A por 127.0.0.1.
            std::fflush(stdout);
            _exit(run_instance("B", port_b, port_a));
        }

        int status_a = 0;
        int status_b = 0;
        waitpid(pa, &status_a, 0);
        waitpid(pb, &status_b, 0);
        const bool a_ok = WIFEXITED(status_a) && WEXITSTATUS(status_a) == 0;
        const bool b_ok = WIFEXITED(status_b) && WEXITSTATUS(status_b) == 0;
        std::printf("resultado: A=%s B=%s (puerto base %u)\n", a_ok ? "ok" : "FALLO",
                    b_ok ? "ok" : "FALLO", port_a);
        ok = a_ok && b_ok;
        if (!ok) {
            std::printf("  reintento con otro puerto...\n");
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
    }
    CHECK(ok);
#else
    std::printf("[win] se omite la prueba con dos procesos (fork no existe en Windows)\n");
#endif

    // Escenario determinista (reloj falso, un solo proceso): ACK, reintento,
    // deduplicado, timeout y reconexión automática.
    std::printf("--- escenario determinista (reloj falso, un proceso) ---\n");
    CHECK(scenario_deterministic() == 0);

    // Comprobaciones unitarias del estado de netplay (sin red).
    {
        netplay::Netplay np;
        CHECK(!np.is_online());
        CHECK(!np.is_ready());
        CHECK(!np.send_move(0));  // sin red no envía
        game::Session game(domain::PLAYER_X, 4, 4);
        np.restart_round(game);
        CHECK(game.board().free_count() == 16);
    }

    std::printf("==== NETPLAY: %d checks, %d fallos ====\n", checks, failures);
    return failures == 0 ? 0 : 1;
}