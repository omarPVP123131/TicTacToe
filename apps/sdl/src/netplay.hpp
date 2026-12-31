// ============================================================================
//  netplay.hpp — lógica del juego en red LAN (sin dibujo, sin SDL).
//  Traduce mensajes de libs/net a jugadas de la partida. UDP no garantiza
//  entrega ni orden, así que esta capa añade lo que hace falta para que la
//  partida sea fiable:
//    · Descubrimiento: HELLO broadcast (o directo a --join IP) + HELLO_ACK.
//    · Rol: el peer con el id mayor juega la X (ambos calculan lo mismo).
//    · Fiabilidad: cada jugada lleva número de secuencia y se reenvía cada
//      kRetryMs hasta que el rival contesta ACK (con un tope de reintentos).
//    · Deduplicado: una jugada repetida no se aplica dos veces (la celda ya
//      está ocupada), pero sí se confirma para que el rival deje de reenviar.
//    · Desconexión: si el rival manda BYE o deja de contestar durante
//      kPeerTimeoutMs, la sesión vuelve a "buscar rival" sin cerrar el socket:
//      si el rival vuelve a abrir el juego, la partida se reconecta sola.
//    · Despedida: BYE al volver al menú / salir; BYE recibido -> vuelta al menú.
//  No tiene E/S de archivos ni SDL: se prueba con dos procesos reales en
//  tests/test_netplay.cpp.
// ============================================================================
#pragma once

#include "domain/board.hpp"
#include "game/session.hpp"
#include "net/lan.hpp"

#include <cstdint>
#include <memory>
#include <string>

namespace netplay {

/// Intervalo entre anuncios HELLO (ms). No hace falta más: la red es local.
inline constexpr std::uint32_t kAnnounceMs = 400;

/// Cada cuánto se reenvía una jugada que aún no tiene ACK (ms).
inline constexpr std::uint32_t kRetryMs = 400;

/// Tiempo sin noticias del rival antes de darlo por desconectado (ms).
inline constexpr std::uint32_t kPeerTimeoutMs = 3000;

/// Reintentos de una jugada antes de asumir que el rival se perdió.
inline constexpr int kMaxRetries = 5;

/// Lo que ocurrió en un frame de red.
struct Events {
    bool started = false;       // ambos peers detectados: la partida puede empezar
    bool move_applied = false;  // llegó una jugada del rival y se aplicó
    int move_cell = -1;         // celda que jugó el rival
    bool acked = false;         // el rival confirmó nuestra última jugada
    bool peer_left = false;      // el rival se fue (BYE), dejó de contestar o se reinició
    bool peer_timed_out = false; // se perdió por silencio (no por BYE)
    bool peer_restarted = false; // cambió su sesión: se reinició el rival
};

/// Motivo por el que se pierde al rival.
enum class Loss { Bye, Timeout, Restart };

class Netplay {
public:
    /// Abre el socket y empieza a buscar rival. `port` es el puerto UDP local
    /// (por defecto 37777). `join_host` opcional: envía HELLO directo a esa IP
    /// (útil cuando el broadcast está bloqueado o hay dos instancias en la
    /// misma máquina, que necesitan puertos distintos).
    [[nodiscard]] bool start(std::uint16_t port = net::kDefaultPort,
                             const std::string& join_host = "",
                             std::uint16_t join_port = net::kDefaultPort);

    /// Envía BYE al rival (si lo hay) y cierra el socket. Queda inactivo.
    void shutdown();

    /// Procesa un frame de red: anuncio periódico, handshake, mensajes,
    /// reintentos de jugadas sin ACK y detección de desconexión.
    /// `now_ms` es el reloj monótono del frontend (para el throttle).
    [[nodiscard]] Events poll(game::Session& game, std::uint32_t now_ms);

    /// Envía la jugada local al rival (solo si hay partida y rival conocido).
    /// La jugada queda "pendiente" y se reenvía hasta recibir su ACK.
    [[nodiscard]] bool send_move(int cell);

    /// Reinicio de ronda (revancha / nueva partida): ambos tableros vuelven
    /// a vacío y la X abre. No hace falta mensaje: los dos reinician igual.
    void restart_round(game::Session& game);

    [[nodiscard]] bool is_online() const noexcept { return online_; }
    [[nodiscard]] bool is_ready() const noexcept { return ready_; }
    [[nodiscard]] bool is_searching() const noexcept { return online_ && !peer_known_; }
    [[nodiscard]] domain::Player role() const noexcept { return role_; }
    [[nodiscard]] const std::string& peer_host() const noexcept { return peer_host_; }
    [[nodiscard]] std::uint16_t peer_port() const noexcept { return peer_port_; }
    [[nodiscard]] bool has_peer() const noexcept { return peer_known_; }
    [[nodiscard]] std::uint16_t local_port() const noexcept { return lan_ ? lan_->port() : 0; }
    [[nodiscard]] const std::string& status() const noexcept { return status_; }
    [[nodiscard]] bool has_join() const noexcept { return !join_host_.empty(); }
    [[nodiscard]] int retransmits() const noexcept { return retransmits_; }  // jugadas reenviadas
    [[nodiscard]] int disconnects() const noexcept { return disconnects_; }  // veces que se perdió al rival
    void set_status(std::string text) { status_ = std::move(text); }

    /// Solo pruebas: descarta los próximos `n` ACK que lleguen del rival, para
    /// comprobar que la jugada se reenvía y se aplica una sola vez.
    void debug_drop_acks(int n) noexcept { drop_acks_ += n; }

    /// Solo pruebas: deja de enviar y de escuchar (simula un peer congelado)
    /// para comprobar el timeout y la reconexión.
    void debug_mute(bool muted) noexcept { muted_ = muted; }

    /// Solo pruebas: cambia la sesión sin cerrar el socket (simula un rival que
    /// se reinició sin despedirse) para comprobar la renegociación.
    void debug_restart_session() noexcept {
        if (lan_) lan_->new_session();
    }

private:
    void reply_hello();
    void adopt_peer(const std::string& host, std::uint16_t port, std::uint32_t peer_id,
                    std::uint32_t peer_session);
    void lose_peer(Events& ev, Loss why, std::uint32_t now);
    [[nodiscard]] bool pending_move(const std::uint16_t seq) const noexcept {
        return pending_ && pending_seq_ == seq;
    }

    std::unique_ptr<net::Lan> lan_;  // se crea con el puerto pedido en start()
    std::string join_host_{};
    std::uint16_t join_port_ = net::kDefaultPort;
    std::string status_{};
    std::string peer_host_{};
    std::uint16_t peer_port_ = 0;
    std::uint32_t peer_id_ = 0;
    std::uint32_t peer_session_ = 0;
    bool online_ = false;
    bool peer_known_ = false;
    bool ready_ = false;
    bool hello_ack_seen_ = false;  // el rival confirmó nuestro id
    bool sent_bye_ = false;
    std::uint32_t last_announce_ms_ = 0;
    std::uint32_t now_ms_ = 0;
    std::uint32_t last_seen_ms_ = 0;
    domain::Player role_ = domain::PLAYER_X;

    // --- Jugada pendiente de ACK (fiabilidad sobre UDP) ---
    bool pending_ = false;
    std::uint8_t pending_cell_ = 0;
    std::uint16_t pending_seq_ = 0;
    std::uint32_t pending_sent_ms_ = 0;
    int pending_retries_ = 0;
    std::uint16_t send_seq_ = 0;
    int retransmits_ = 0;
    int disconnects_ = 0;
    int drop_acks_ = 0;
    bool muted_ = false;
};

}  // namespace netplay