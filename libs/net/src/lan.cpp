#include "net/lan.hpp"

#include <cstring>
#include <random>

// Sockets: POSIX (Linux/macOS) y Winsock2 (Windows). El resto del módulo no
// sabe cuál de los dos hay debajo: todo lo específico está en las funciones
// de abajo, con el mismo nombre en ambas plataformas.
#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <fcntl.h>
#include <cerrno>
#endif

namespace net {

namespace {

// Codificación fija v2 (16 bytes):
//   [0]      tipo
//   [1]      celda (solo Move)
//   [2..3]   número de secuencia, big-endian
//   [4..7]   id del remitente, big-endian
//   [8..11]  id del destinatario (solo HelloAck), big-endian
//   [12..15] sesión aleatoria del remitente, big-endian
constexpr std::size_t kHeaderSize = 16;

// --- Abstracción mínima de sockets -------------------------------------------
#if defined(_WIN32)
using Socket = SOCKET;
constexpr Socket kInvalidSocket = INVALID_SOCKET;

bool sockets_ready() {
    // WSAStartup se llama una vez por proceso (los tests y el juego pueden
    // abrir varios sockets).
    static const bool ok = [] {
        WSADATA data{};
        return ::WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    return ok;
}

void close_socket(Socket s) {
    if (s != INVALID_SOCKET) ::closesocket(s);
}

int set_non_blocking(Socket s) {
    u_long one = 1;
    return ::ioctlsocket(s, FIONBIO, &one);
}

#else
using Socket = int;
constexpr Socket kInvalidSocket = -1;

bool sockets_ready() { return true; }

void close_socket(Socket s) {
    if (s >= 0) ::close(s);
}

int set_non_blocking(Socket s) {
    const int flags = ::fcntl(s, F_GETFL, 0);
    if (flags < 0) return -1;
    return ::fcntl(s, F_SETFL, flags | O_NONBLOCK);
}

#endif

}  // namespace

std::uint32_t generate_id() noexcept {
    static thread_local std::mt19937 rng(std::random_device{}());
    return rng();
}

Bytes encode(const Message& msg) {
    Bytes out(kHeaderSize, 0);
    out[0] = static_cast<std::uint8_t>(msg.type);
    out[1] = msg.cell;
    out[2] = static_cast<std::uint8_t>((msg.seq >> 8) & 0xff);
    out[3] = static_cast<std::uint8_t>(msg.seq & 0xff);
    out[4] = static_cast<std::uint8_t>((msg.id >> 24) & 0xff);
    out[5] = static_cast<std::uint8_t>((msg.id >> 16) & 0xff);
    out[6] = static_cast<std::uint8_t>((msg.id >> 8) & 0xff);
    out[7] = static_cast<std::uint8_t>(msg.id & 0xff);
    out[8] = static_cast<std::uint8_t>((msg.peer_id >> 24) & 0xff);
    out[9] = static_cast<std::uint8_t>((msg.peer_id >> 16) & 0xff);
    out[10] = static_cast<std::uint8_t>((msg.peer_id >> 8) & 0xff);
    out[11] = static_cast<std::uint8_t>(msg.peer_id & 0xff);
    out[12] = static_cast<std::uint8_t>((msg.session >> 24) & 0xff);
    out[13] = static_cast<std::uint8_t>((msg.session >> 16) & 0xff);
    out[14] = static_cast<std::uint8_t>((msg.session >> 8) & 0xff);
    out[15] = static_cast<std::uint8_t>(msg.session & 0xff);
    return out;
}

bool decode(const Bytes& bytes, Message& out) {
    if (bytes.size() != kHeaderSize) return false;
    const std::uint8_t type = bytes[0];
    if (type < static_cast<std::uint8_t>(MessageType::Hello) ||
        type > static_cast<std::uint8_t>(MessageType::Bye)) {
        return false;
    }
    out.type = static_cast<MessageType>(type);
    out.cell = bytes[1];
    out.seq = static_cast<std::uint16_t>((static_cast<std::uint16_t>(bytes[2]) << 8) |
                                         static_cast<std::uint16_t>(bytes[3]));
    out.id = (static_cast<std::uint32_t>(bytes[4]) << 24) |
             (static_cast<std::uint32_t>(bytes[5]) << 16) |
             (static_cast<std::uint32_t>(bytes[6]) << 8) |
             static_cast<std::uint32_t>(bytes[7]);
    out.peer_id = (static_cast<std::uint32_t>(bytes[8]) << 24) |
                  (static_cast<std::uint32_t>(bytes[9]) << 16) |
                  (static_cast<std::uint32_t>(bytes[10]) << 8) |
                  static_cast<std::uint32_t>(bytes[11]);
    out.session = (static_cast<std::uint32_t>(bytes[12]) << 24) |
                  (static_cast<std::uint32_t>(bytes[13]) << 16) |
                  (static_cast<std::uint32_t>(bytes[14]) << 8) |
                  static_cast<std::uint32_t>(bytes[15]);
    return true;
}

struct Lan::Impl {
    Socket sock = kInvalidSocket;
};

bool Lan::open() {
    if (open_) return true;
    if (!sockets_ready()) return false;
    impl_ = new Impl();

    // Socket UDP.
    impl_->sock = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (impl_->sock == kInvalidSocket) {
        delete impl_;
        impl_ = nullptr;
        return false;
    }

    // Permitir el broadcast (necesario para el descubrimiento LAN).
    int yes = 1;
    ::setsockopt(impl_->sock, SOL_SOCKET, SO_BROADCAST, reinterpret_cast<const char*>(&yes),
                 sizeof(yes));

    // Reutilizar la dirección local (evitar "ya está en uso" al reiniciar).
    ::setsockopt(impl_->sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes),
                 sizeof(yes));

    // Modo no bloqueante para receive() (poll).
    (void)set_non_blocking(impl_->sock);

    // Bind a cualquier interfaz en el puerto.
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port_);
    if (::bind(impl_->sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
        close_socket(impl_->sock);
        delete impl_;
        impl_ = nullptr;
        return false;
    }

    // Si se pidió puerto 0, el sistema asigna uno libre: se captura el real.
    if (port_ == 0) {
        sockaddr_in bound{};
#if defined(_WIN32)
        int bound_len = static_cast<int>(sizeof(bound));
#else
        socklen_t bound_len = sizeof(bound);
#endif
        if (::getsockname(impl_->sock, reinterpret_cast<sockaddr*>(&bound), &bound_len) == 0) {
            port_ = ntohs(bound.sin_port);
        }
    }

    id_ = generate_id();
    session_ = generate_id();
    open_ = true;
    return true;
}

void Lan::close() {
    if (!open_) return;
    if (impl_) {
        close_socket(impl_->sock);
        delete impl_;
        impl_ = nullptr;
    }
    open_ = false;
}

bool Lan::announce() {
    if (!open_) return false;
    Message msg;
    msg.type = MessageType::Hello;
    msg.id = id_;
    msg.session = session_;
    msg.cell = 0;
    return send_to("255.255.255.255", port_, msg);
}

bool Lan::send_to(const std::string& peer_host, std::uint16_t peer_port,
                  const Message& msg) {
    if (!open_ || !impl_) return false;
    const Bytes data = encode(msg);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(peer_port);
    if (::inet_pton(AF_INET, peer_host.c_str(), &addr.sin_addr) != 1) {
        return false;  // dirección inválida
    }

    const int sent = static_cast<int>(::sendto(
        impl_->sock, reinterpret_cast<const char*>(data.data()), static_cast<int>(data.size()), 0,
        reinterpret_cast<sockaddr*>(&addr), sizeof(addr)));
    return sent == static_cast<int>(data.size());
}

bool Lan::send_move(const std::string& peer_host, std::uint16_t peer_port,
                    std::uint8_t cell, std::uint16_t seq) {
    Message msg;
    msg.type = MessageType::Move;
    msg.id = id_;
    msg.session = session_;
    msg.cell = cell;
    msg.seq = seq;
    return send_to(peer_host, peer_port, msg);
}

bool Lan::receive(Message& out, std::string& from_host, std::uint16_t& from_port) {
    if (!open_ || !impl_) return false;

    sockaddr_in from{};
#if defined(_WIN32)
    int from_len = static_cast<int>(sizeof(from));
#else
    socklen_t from_len = sizeof(from);
#endif
    std::uint8_t buffer[64];
    const int n = static_cast<int>(::recvfrom(
        impl_->sock, reinterpret_cast<char*>(buffer), static_cast<int>(sizeof(buffer)), 0,
        reinterpret_cast<sockaddr*>(&from), &from_len));
    if (n <= 0) return false;  // sin datos (no bloqueante) o error

    Bytes data(buffer, buffer + n);
    if (!decode(data, out)) return false;

    char host[INET_ADDRSTRLEN] = {0};
    ::inet_ntop(AF_INET, &from.sin_addr, host, sizeof(host));
    from_host = host;
    from_port = ntohs(from.sin_port);
    return true;
}

}  // namespace net