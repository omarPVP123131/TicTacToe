// ============================================================================
//  netplay.cpp — implementación de netplay.hpp (protocolo v2: ACK, sesión y
//  reconexión automática).
// ============================================================================
#include "netplay.hpp"

#include "i18n/i18n.hpp"

#include <utility>

namespace netplay {

namespace {

// Constructores de mensajes (el id y la sesión de origen son siempre los
// nuestros: `net::Lan::id()` y la sesión aleatoria de esta instancia).
net::Message hello_msg(std::uint32_t id, std::uint32_t session) {
    net::Message m;
    m.type = net::MessageType::Hello;
    m.id = id;
    m.session = session;
    return m;
}

net::Message hello_ack_msg(std::uint32_t id, std::uint32_t session, std::uint32_t peer_id) {
    net::Message m;
    m.type = net::MessageType::HelloAck;
    m.id = id;
    m.session = session;
    m.peer_id = peer_id;
    return m;
}

net::Message move_msg(std::uint32_t id, std::uint32_t session, std::uint8_t cell,
                      std::uint16_t seq) {
    net::Message m;
    m.type = net::MessageType::Move;
    m.id = id;
    m.session = session;
    m.cell = cell;
    m.seq = seq;
    return m;
}

net::Message ack_msg(std::uint32_t id, std::uint32_t session, std::uint16_t seq) {
    net::Message m;
    m.type = net::MessageType::Ack;
    m.id = id;
    m.session = session;
    m.seq = seq;
    return m;
}

net::Message bye_msg(std::uint32_t id, std::uint32_t session) {
    net::Message m;
    m.type = net::MessageType::Bye;
    m.id = id;
    m.session = session;
    return m;
}

// ¿El remitente (host, port) es nuestro rival ya establecido?
bool is_peer(const std::string& peer_host, std::uint16_t peer_port, const std::string& host,
             std::uint16_t port) {
    return host == peer_host && port == peer_port;
}

}  // namespace

bool Netplay::start(std::uint16_t port, const std::string& join_host,
                    std::uint16_t join_port) {
    if (online_) return true;
    lan_ = std::make_unique<net::Lan>(port);
    if (!lan_->open()) {
        status_ = std::string(i18n::t("online.no_port")) + std::to_string(port);
        return false;
    }
    online_ = true;
    ready_ = false;
    peer_known_ = false;
    hello_ack_seen_ = false;
    peer_host_.clear();
    peer_port_ = 0;
    peer_id_ = 0;
    peer_session_ = 0;
    join_host_ = join_host;
    join_port_ = join_port;
    sent_bye_ = false;
    last_announce_ms_ = 0;
    now_ms_ = 0;
    last_seen_ms_ = 0;
    pending_ = false;
    pending_retries_ = 0;
    send_seq_ = 0;
    retransmits_ = 0;
    disconnects_ = 0;
    drop_acks_ = 0;
    muted_ = false;
    role_ = domain::PLAYER_X;
    status_ = join_host_.empty() ? std::string(i18n::t("online.searching"))
                                 : std::string(i18n::t("online.connecting")) + join_host_ + "...";
    (void)lan_->announce();
    if (!join_host_.empty()) {
        (void)lan_->send_to(join_host_, join_port_, hello_msg(lan_->id(), lan_->session()));
    }
    return true;
}

void Netplay::shutdown() {
    // Sin socket abierto (o con el puerto ya cerrado) no hay nada que mandar.
    if (online_ && peer_known_ && !sent_bye_ && lan_) {
        (void)lan_->send_to(peer_host_, peer_port_, bye_msg(lan_->id(), lan_->session()));
        sent_bye_ = true;
    }
    if (lan_) {
        lan_->close();
        lan_.reset();
    }
    online_ = false;
    ready_ = false;
    peer_known_ = false;
    hello_ack_seen_ = false;
    peer_host_.clear();
    peer_port_ = 0;
    peer_id_ = 0;
    peer_session_ = 0;
    join_host_.clear();
    join_port_ = net::kDefaultPort;
    pending_ = false;
    pending_retries_ = 0;
    status_.clear();
}

void Netplay::reply_hello() {
    // HELLO_ACK: "te escuché, este es mi id". El rival lo necesita para dar el
    // handshake por bueno (los HELLO son periódicos, así que se recupera solo
    // si este ACK se pierde).
    if (!peer_known_ || !online_ || !lan_) return;
    (void)lan_->send_to(peer_host_, peer_port_, hello_ack_msg(lan_->id(), lan_->session(), peer_id_));
}

void Netplay::adopt_peer(const std::string& host, std::uint16_t port, std::uint32_t peer_id,
                         std::uint32_t peer_session) {
    peer_host_ = host;
    peer_port_ = port;
    peer_id_ = peer_id;
    peer_session_ = peer_session;
    peer_known_ = true;
    role_ = (lan_->id() > peer_id) ? domain::PLAYER_X : domain::PLAYER_O;
}

void Netplay::lose_peer(Events& ev, Loss why, std::uint32_t now) {
    ev.peer_left = true;
    ev.peer_timed_out = (why == Loss::Timeout);
    ev.peer_restarted = (why == Loss::Restart);
    ++disconnects_;
    peer_known_ = false;
    ready_ = false;
    hello_ack_seen_ = false;
    peer_host_.clear();
    peer_port_ = 0;
    peer_id_ = 0;
    peer_session_ = 0;
    pending_ = false;
    pending_retries_ = 0;
    last_seen_ms_ = 0;
    // Sesión nueva: si el rival nos vuelve a ver, nota el cambio y renegocia
    // desde cero (así los dos tableros vuelven a estar sincronizados).
    lan_->new_session();
    status_ = join_host_.empty() ? std::string(i18n::t("online.searching"))
                                 : std::string(i18n::t("online.connecting")) + join_host_ + "...";
    // Seguimos en línea: volvemos a buscar rival ya mismo (sin cerrar el
    // socket), para reconectar si el rival vuelve a abrir el juego.
    last_announce_ms_ = now;
    (void)lan_->announce();
    if (!join_host_.empty()) {
        (void)lan_->send_to(join_host_, join_port_, hello_msg(lan_->id(), lan_->session()));
    }
}

Events Netplay::poll(game::Session& game, std::uint32_t now_ms) {
    Events ev;
    if (!online_ || !lan_ || muted_) return ev;
    now_ms_ = now_ms;

    // --- 1) Anuncio periódico -------------------------------------------------
    // Broadcast (descubrimiento LAN) + HELLO directo al rival o a la IP
    // indicada con --unir (por si el broadcast está bloqueado).
    const std::uint32_t elapsed = now_ms - last_announce_ms_;
    if (last_announce_ms_ == 0 || elapsed >= kAnnounceMs) {
        last_announce_ms_ = now_ms;
        (void)lan_->announce();
        if (peer_known_) {
            (void)lan_->send_to(peer_host_, peer_port_, hello_msg(lan_->id(), lan_->session()));
        } else if (!join_host_.empty()) {
            (void)lan_->send_to(join_host_, join_port_, hello_msg(lan_->id(), lan_->session()));
        }
    }

    // --- 2) Reenvío de la jugada que aún no tiene ACK -------------------------
    if (pending_ && peer_known_) {
        if (now_ms - pending_sent_ms_ >= kRetryMs) {
            if (pending_retries_ >= kMaxRetries) {
                // Nadie confirma: el rival no está escuchando.
                lose_peer(ev, Loss::Timeout, now_ms);
            } else {
                ++pending_retries_;
                ++retransmits_;
                (void)lan_->send_to(peer_host_, peer_port_,
                                    move_msg(lan_->id(), lan_->session(), pending_cell_, pending_seq_));
                pending_sent_ms_ = now_ms;
            }
        }
    }

    // --- 3) Silencio del rival ------------------------------------------------
    if (peer_known_ && ready_ && now_ms - last_seen_ms_ >= kPeerTimeoutMs) {
        lose_peer(ev, Loss::Timeout, now_ms);
    }

    // --- 4) Mensajes entrantes ------------------------------------------------
    net::Message m;
    std::string host;
    std::uint16_t port = 0;
    while (lan_->receive(m, host, port)) {
        if (m.id == lan_->id()) continue;  // eco de nuestro propio mensaje

        if (m.type == net::MessageType::Hello) {
            if (!peer_known_) {
                // Primer HELLO de un rival: fijamos peer y rol (id mayor = X).
                adopt_peer(host, port, m.id, m.session);
                last_seen_ms_ = now_ms;
                reply_hello();
            } else if (is_peer(peer_host_, peer_port_, host, port)) {
                if (m.session != peer_session_) {
                    // El rival se reinició. Si ya estábamos jugando, avisamos
                    // (ambos lados empiezan una partida nueva); si aún nos
                    // estábamos saludando, basta con adoptar su sesión nueva.
                    if (ready_) lose_peer(ev, Loss::Restart, now_ms);
                    adopt_peer(host, port, m.id, m.session);
                }
                // Su anuncio periódico: confirma que sigue ahí y nos da el pie
                // para confirmar el handshake otra vez (HELLO_ACK).
                last_seen_ms_ = now_ms;
                reply_hello();
            }
            continue;  // de un desconocido, cuando ya tenemos rival: se ignora
        }

        if (!peer_known_ || !is_peer(peer_host_, peer_port_, host, port)) continue;
        if (m.session != peer_session_) {
            // Mensaje de una sesión antigua del rival (o de un reinicio que aún
            // no nos ha llegado por HELLO): si jugábamos, se avisa y se suelta
            // al rival; si no, el mensaje se descarta.
            if (ready_) lose_peer(ev, Loss::Restart, now_ms);
            continue;
        }
        last_seen_ms_ = now_ms;

        switch (m.type) {
            case net::MessageType::HelloAck:
                if (m.peer_id == lan_->id() && !hello_ack_seen_) {
                    hello_ack_seen_ = true;
                    if (!ready_) {
                        ready_ = true;
                        ev.started = true;
                        status_.clear();
                    }
                }
                break;

            case net::MessageType::Move:
                // ACK siempre (aunque la jugada sea duplicada o llegue fuera
                // de turno): así el rival deja de reenviar.
                (void)lan_->send_to(peer_host_, peer_port_, ack_msg(lan_->id(), lan_->session(), m.seq));
                // Solo aplicamos jugadas del rival y cuando es su turno.
                if (ready_ && !game.is_over()) {
                    const domain::Player expected = domain::opposite(role_);
                    if (game.turn() == expected && game.play(m.cell)) {
                        ev.move_applied = true;
                        ev.move_cell = m.cell;
                    }
                }
                break;

            case net::MessageType::Ack:
                if (drop_acks_ > 0) {  // simulación de pérdida (solo pruebas)
                    --drop_acks_;
                    break;
                }
                if (pending_move(m.seq)) {
                    pending_ = false;
                    pending_retries_ = 0;
                    ev.acked = true;
                }
                break;

            case net::MessageType::Bye:
                // Despedida explícita: el rival se va. La sesión vuelve a
                // buscar (por si reinicia) y el frontend decide qué mostrar.
                lose_peer(ev, Loss::Bye, now_ms);
                break;

            default:
                break;
        }
    }
    return ev;
}

bool Netplay::send_move(int cell) {
    if (!online_ || !ready_ || !peer_known_ || !lan_) return false;
    if (cell < 0 || cell >= domain::kMaxCells) return false;
    // Cada jugada lleva su número de secuencia y queda pendiente hasta que el
    // rival la confirme con ACK (si el ACK se pierde, se reenvía en poll()).
    const std::uint16_t seq = ++send_seq_;
    pending_ = true;
    pending_cell_ = static_cast<std::uint8_t>(cell);
    pending_seq_ = seq;
    pending_sent_ms_ = now_ms_;
    pending_retries_ = 0;
    return lan_->send_move(peer_host_, peer_port_, static_cast<std::uint8_t>(cell), seq);
}

void Netplay::restart_round(game::Session& game) {
    // Ambos peers reinician a tablero vacío con la X de turno: no hace falta
    // sincronizar más (la X abre; la O espera su jugada). Se descarta cualquier
    // jugada pendiente de la ronda anterior.
    pending_ = false;
    pending_retries_ = 0;
    game.reset(domain::PLAYER_X);
}

}  // namespace netplay