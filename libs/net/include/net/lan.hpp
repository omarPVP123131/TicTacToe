// ============================================================================
//  net :: lan
//  Módulo RED. Responsabilidad única: descubrimiento y comunicación entre dos
//  instancias del juego en una red local (LAN) sin servidor. Depende de nada
//  del dominio: solo encapsula mensajes UDP y una bound socket. La lógica del
//  juego no sabe que existe la red: el frontend traduce mensajes a jugadas.
//
//  Protocolo v2 (UDP, pequeño y determinista). UDP no garantiza entrega, así
//  que los mensajes que importan llevan número de secuencia y se confirman, y
//  cada mensaje lleva un `session` (número aleatorio de la instancia) para
//  detectar que el rival se reinició:
//    HELLO     — "aquí estoy" (broadcast o directo a --join IP). Se reenvía
//                periódicamente hasta encontrar rival.
//    HELLO_ACK — "te escuché": confirma el handshake con el id del remitente.
//    MOVE      — una jugada (celda) con su número de secuencia.
//    ACK       — "recibí tu mensaje con este número de secuencia".
//    BYE       — desconexión/cierre.
//  Un MOVE se reenvía cada kRetryMs hasta recibir ACK; si el rival deja de
//  contestar, la sesión se da por perdida y se vuelve a buscar rival. Si el
//  rival vuelve con otra `session` (lo reinició), ambos lados lo notan y
//  empiezan una partida nueva sin quedarse desincronizados.
// ============================================================================
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace net {

/// Puerto UDP por defecto para el descubrimiento y la transmisión.
inline constexpr std::uint16_t kDefaultPort = 37777;

/// Tipos de mensaje de la red local.
enum class MessageType : std::uint8_t {
    Hello = 1,      // anuncio de presence (descubrimiento)
    HelloAck = 2,   // confirmación del handshake
    Move = 3,       // jugada (celda) con número de secuencia
    Ack = 4,        // confirmación de recepción (seq del mensaje confirmado)
    Bye = 5,        // desconexión/cierre
};

/// Un mensaje de red: tipo, identificador de origen, peer confirmado,
/// número de secuencia (Move/Ack), celda (solo Move) y sesión del remitente.
struct Message {
    MessageType type = MessageType::Hello;
    std::uint32_t id = 0;       // identificador del remitente (descubrimiento)
    std::uint32_t peer_id = 0;  // id del destinatario (solo HelloAck)
    std::uint32_t session = 0;  // sesión aleatoria del remitente (reinicios)
    std::uint16_t seq = 0;      // número de secuencia (Move y Ack)
    std::uint8_t cell = 0;      // celda 0..224 (solo Move)
};

using Bytes = std::vector<std::uint8_t>;

/// Tamaño fijo del mensaje en bytes: tipo(1) + celda(1) + seq(2) + id(4) +
/// peer_id(4) + session(4) = 16 bytes, todo en big-endian.
inline constexpr std::size_t kMessageSize = 16;

/// Empaqueta un mensaje en bytes (formato pequeño y determinista).
[[nodiscard]] Bytes encode(const Message& msg);

/// Reconstruye un mensaje de bytes. Devuelve false si el bloque es inválido
/// (tamaño o tipo desconocidos).
[[nodiscard]] bool decode(const Bytes& bytes, Message& out);

/// Identificador único de esta instancia (para el descubrimiento). Se fija al
/// crear la Lan y se usa en los HELLO para reconocer al peer.
[[nodiscard]] std::uint32_t generate_id() noexcept;

/// Conexión UDP para el juego en red local. Tiene E/S (sockets); no toca la
/// lógica del juego. Se usa así:
///   Lan lan(port);
///   lan.open();            // abre el socket y recibe broadcast
///   lan.announce();        // anuncia este peer (HELLO broadcast)
///   lan.send_to(peer, msg);  // HELLO_ACK, MOVE, ACK o BYE
///   lan.receive(m, host, port);  // poll no bloqueante
class Lan {
public:
    explicit Lan(std::uint16_t port = kDefaultPort) : port_(port) {}

    /// Abre el socket UDP y lo prepara para recibir broadcast/direcciones.
    [[nodiscard]] bool open();
    void close();

    /// Anuncia este peer con un HELLO broadcast (para el descubrimiento).
    [[nodiscard]] bool announce();

    /// Envia un mensaje a `peer` (dirección UDP). Devuelve false si no se pudo.
    [[nodiscard]] bool send_to(const std::string& peer_host, std::uint16_t peer_port,
                               const Message& msg);

    /// Envia una jugada (MOVE) al rival con su número de secuencia.
    [[nodiscard]] bool send_move(const std::string& peer_host, std::uint16_t peer_port,
                                 std::uint8_t cell, std::uint16_t seq);

    /// Recibe un mensaje si hay alguno pendiente (no bloqueante). Devuelve
    /// false si no hay datos o el mensaje es inválido. En `from_host`/`from_port`
    /// se escribe la dirección del remitente.
    [[nodiscard]] bool receive(Message& out, std::string& from_host,
                               std::uint16_t& from_port);

    [[nodiscard]] std::uint16_t port() const noexcept { return port_; }
    [[nodiscard]] std::uint32_t id() const noexcept { return id_; }
    /// Sesión actual de esta instancia (cambia cuando se pierde al rival, para
    /// que el otro lado note el reinicio y renegocie).
    [[nodiscard]] std::uint32_t session() const noexcept { return session_; }
    void new_session() noexcept { session_ = generate_id(); }
    [[nodiscard]] bool is_open() const noexcept { return open_; }

private:
    std::uint16_t port_;
    std::uint32_t id_ = 0;
    std::uint32_t session_ = 0;
    bool open_ = false;
    // El socket y su contexto de plataforma se guardan en el .cpp (opaco).
    struct Impl;
    Impl* impl_ = nullptr;
};

}  // namespace net