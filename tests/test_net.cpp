// ============================================================================
//  Pruebas de NET: empaquetado, decode y comunicación loopback (sockets reales).
// ============================================================================
#include "net/lan.hpp"

#include <cstdio>

#if defined(_WIN32)
#include <chrono>
#include <thread>
#else
#include <unistd.h>
#endif

namespace {

// Espera de `ms` milisegundos (POSIX usa usleep; Windows, sleep_for).
void sleep_ms(int ms) {
#if defined(_WIN32)
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
#else
    ::usleep(static_cast<unsigned>(ms) * 1000u);
#endif
}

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
}  // namespace

int main() {
    std::printf("==== Pruebas de NET ====\n");

    {
        // Encode: tamaño fijo (16 bytes) y bytes esperados.
        net::Message m;
        m.type = net::MessageType::Move;
        m.id = 0x01020304UL;
        m.cell = 7;
        m.seq = 0x1234;
        m.peer_id = 0xaabbccddUL;
        m.session = 0x11223344UL;
        const net::Bytes b = net::encode(m);
        CHECK(b.size() == 16);
        CHECK(net::kMessageSize == 16);
        CHECK(b[0] == static_cast<std::uint8_t>(net::MessageType::Move));
        CHECK(b[1] == 7);    // celda
        CHECK(b[2] == 0x12); // seq alto
        CHECK(b[3] == 0x34); // seq bajo
        CHECK(b[4] == 0x01); // id 0x01020304
        CHECK(b[5] == 0x02);
        CHECK(b[6] == 0x03);
        CHECK(b[7] == 0x04);
        CHECK(b[8] == 0xaa);  // peer_id 0xaabbccdd
        CHECK(b[11] == 0xdd);
        CHECK(b[12] == 0x11); // session 0x11223344
        CHECK(b[15] == 0x44);
    }

    {
        // Decode: round-trip de todos los tipos del protocolo v2.
        for (net::MessageType t : {net::MessageType::Hello, net::MessageType::HelloAck,
                                   net::MessageType::Move, net::MessageType::Ack,
                                   net::MessageType::Bye}) {
            net::Message src;
            src.type = t;
            src.id = 0xdeadbeefUL;
            src.peer_id = 0x0badf00dUL;
            src.session = 0x55667788UL;
            src.seq = 77;
            src.cell = 3;
            const net::Bytes b = net::encode(src);
            net::Message dst;
            CHECK(net::decode(b, dst));
            CHECK(dst.type == t);
            CHECK(dst.id == src.id);
            CHECK(dst.peer_id == src.peer_id);
            CHECK(dst.session == src.session);
            CHECK(dst.seq == 77);
            CHECK(dst.cell == src.cell);
        }
    }

    {
        // Decode rechaza bloques inválidos (tamaño o tipo).
        net::Message out;
        net::Bytes bad(4, 0);
        CHECK(!net::decode(bad, out));
        bad.assign(16, 0);
        bad[0] = 0xff;  // tipo inválido
        CHECK(!net::decode(bad, out));
        bad[0] = static_cast<std::uint8_t>(net::MessageType::HelloAck);
        bad[1] = 0;
        CHECK(net::decode(bad, out));  // ahora válido
    }

    {
        // generate_id: dos ids distintos (probable) y en rango uint32.
        const std::uint32_t a = net::generate_id();
        const std::uint32_t b = net::generate_id();
        CHECK(a != 0);
        CHECK(b != 0);
    }

    {
        // Loopback real: dos sockets en el mismo puerto, uno envía MOVE y el
        // otro recibe. Simula la comunicación entre dos peers en la LAN.
        net::Lan a(0);  // puerto 0 = el sistema asigna uno libre
        CHECK(a.open());
        CHECK(a.is_open());
        CHECK(a.port() != 0);  // el sistema asigna un puerto real

        net::Lan b(0);  // puerto propio distinto: evita ambigüedad loopback
        CHECK(b.open());
        CHECK(b.port() != a.port());

        // b envía un MOVE (con número de secuencia) a la dirección de a.
        CHECK(b.send_move("127.0.0.1", a.port(), 5, 42));

        // El socket es no bloqueante: se reintenta con una pequeña espera hasta
        // que llegue el paquete (UDP loopback no es instantáneo).
        net::Message m;
        std::string host;
        std::uint16_t port = 0;
        bool got = false;
        for (int i = 0; i < 50 && !got; ++i) {
            if (a.receive(m, host, port)) got = true;
            else sleep_ms(20);
        }
        CHECK(got);
        CHECK(m.type == net::MessageType::Move);
        CHECK(m.cell == 5);
        CHECK(m.seq == 42);
        CHECK(m.id == b.id());
        CHECK(host == "127.0.0.1");
        CHECK(port == b.port());

        // b envía un ACK y a lo recibe con el mismo número de secuencia.
        net::Message ack;
        ack.type = net::MessageType::Ack;
        ack.id = b.id();
        ack.seq = 42;
        CHECK(b.send_to("127.0.0.1", a.port(), ack));
        bool got_ack = false;
        for (int i = 0; i < 50 && !got_ack; ++i) {
            if (a.receive(m, host, port) && m.type == net::MessageType::Ack) got_ack = true;
            else sleep_ms(20);  // (antes: ::usleep, que no existe en Windows)
        }
        CHECK(got_ack);
        CHECK(m.type == net::MessageType::Ack);
        CHECK(m.seq == 42);
        CHECK(m.id == b.id());

        a.close();
        b.close();
        CHECK(!a.is_open());
    }

    std::printf("==== NET: %d checks, %d fallos ====\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
