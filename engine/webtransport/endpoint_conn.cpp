// A WebTransport connection, defined (endpoint_conn.hpp): the HTTP/3 control and session streams,
// ngtcp2's callbacks, the transport parameters, sending (streams, then datagrams, then what QUIC
// wants), a packet read, the timers, a close, and the server's TLS hello.
//
// ge:summary A WebTransport connection defined: streams, callbacks, flush, read, timers, close
// ge:keywords webtransport quic ngtcp2 picotls stream datagram handshake idle-timeout connection-id
// ge:keywords control-stream settings connect capsule
// ge:skill net
// ge:test tests/webtransport_endpoint_test.cpp
#include "webtransport/endpoint_conn.hpp"

#include <chrono>
#include <unordered_map>

#include "uECC.h"

namespace ge::webtransport::conn_detail {

uint64_t ms_to_ns(uint64_t ms) { return ms * 1000000ull; }

void random_bytes(uint8_t* dest, size_t size) { ptls_minicrypto_random_bytes(dest, size); }

void on_rand(uint8_t* dest, size_t size, const ngtcp2_rand_ctx*) { random_bytes(dest, size); }

int uecc_random(uint8_t* dest, unsigned size) {
  random_bytes(dest, size);
  return 1;
}

// net::Address to and from ngtcp2's own socket address (NGTCP2_USE_GENERIC_SOCKADDR: no OS
// header here; the port is kept big-endian as the OS would).
ngtcp2_socklen to_sockaddr(const net::Address& a, ngtcp2_sockaddr_union& out) {
  std::memset(&out, 0, sizeof out);
  const uint16_t port_be = static_cast<uint16_t>((a.port >> 8) | (a.port << 8));
  if (a.family == net::Family::ipv6) {
    out.in6.sin6_family = NGTCP2_AF_INET6;
    out.in6.sin6_port = port_be;
    std::memcpy(&out.in6.sin6_addr, a.bytes, 16);  // the field's name is a macro on Windows
    return sizeof out.in6;
  }
  out.in.sin_family = NGTCP2_AF_INET;
  out.in.sin_port = port_be;
  uint8_t ip[4];
  if (a.family == net::Family::sim) {
    net::sim_to_ipv4(a, ip);
  } else {
    std::memcpy(ip, a.bytes, 4);
  }
  std::memcpy(&out.in.sin_addr, ip, 4);
  return sizeof out.in;
}

Conn* conn_of(void* user_data) { return static_cast<Conn*>(user_data); }

ngtcp2_conn* get_conn(ngtcp2_crypto_conn_ref* ref) { return conn_of(ref->user_data)->conn; }

void queue(Conn& c, int64_t id, const std::vector<uint8_t>& bytes, bool fin) {
  Stream& s = c.streams[id];
  if (s.out.size() + bytes.size() > kMaxStreamOut) {
    c.dead = true;
    c.why = "a stream's outgoing bytes passed " + std::to_string(kMaxStreamOut);
    return;
  }
  s.out.insert(s.out.end(), bytes.begin(), bytes.end());
  if (fin) s.fin = true;
}

void open_control(Conn& c) {
  if (c.control_open) return;
  int64_t id = -1;
  if (ngtcp2_conn_open_uni_stream(c.conn, &id, nullptr) != 0) {
    c.dead = true;
    c.why = "the control stream could not be opened";
    return;
  }
  c.control_open = true;
  queue(c, id, c.server ? h3::server_control_stream() : h3::client_control_stream(), false);
}

void end_session(Conn& c, const std::string& why) {
  if (c.session_open) {
    c.session_open = false;
    c.owner->on_session_end(c, why);
  }
  if (c.why.empty()) c.why = why;
}

// A unidirectional stream's bytes: its type, then (the control stream) frames.
void read_uni(Conn& c, int64_t id, Stream& s, const uint8_t* data, size_t size) {
  if (s.discard) return;
  s.in.take(data, size);
  if (!s.typed) {
    const uint8_t* p = s.in.pending.data();
    if (!h3::get_varint(p, p + s.in.pending.size(), s.uni_type)) return;
    s.in.pending.erase(s.in.pending.begin(), s.in.pending.begin() + (p - s.in.pending.data()));
    s.typed = true;
    if (s.uni_type != h3::kStreamControl) {
      s.discard = true;      // QPACK's streams carry nothing with no table; WebTransport's own
      s.in.pending.clear();  // streams are not used by the game
      return;
    }
  }
  uint64_t type = 0;
  std::vector<uint8_t> payload;
  while (s.in.next(type, payload)) {
    if (type == h3::kFrameSettings && !c.peer_settings) {
      std::vector<h3::Setting> settings;
      if (!h3::parse_settings(payload.data(), payload.size(), settings)) {
        c.dead = true;
        c.why = "the peer's SETTINGS frame is malformed";
        return;
      }
      if (h3::setting(settings, h3::kSettingH3Datagram, 0) != 1) {
        c.dead = true;
        c.why = "the peer does not take HTTP/3 datagrams";
        return;
      }
      c.peer_settings = true;
      c.owner->on_settings(c);
    }
  }
  if (s.in.failed) {
    c.dead = true;
    c.why = "a control frame on stream " + std::to_string(id) + " is too big";
  }
}

// A bidirectional stream's bytes: the session's CONNECT (server) or its answer (client); then the
// session's capsules, which this side does not need.
void read_bidi(Conn& c, int64_t id, Stream& s, const uint8_t* data, size_t size) {
  if (s.discard) return;
  s.in.take(data, size);
  if (!s.typed) {
    const uint8_t* p = s.in.pending.data();
    uint64_t first = 0;
    if (!h3::get_varint(p, p + s.in.pending.size(), first)) return;
    s.typed = true;
    if (first == h3::kSignalWebTransport) {  // a WebTransport stream: not used
      s.discard = true;
      s.in.pending.clear();
      return;
    }
  }
  uint64_t type = 0;
  std::vector<uint8_t> payload;
  while (s.in.next(type, payload)) {
    if (type != h3::kFrameHeaders) continue;
    std::vector<h3::Field> fields;
    std::string error;
    if (!h3::qpack_decode(payload.data(), payload.size(), fields, &error)) {
      c.dead = true;
      c.why = error;
      return;
    }
    if (c.server) {
      if (c.session_stream < 0 || c.session_stream == id) c.owner->on_request(c, id, fields);
    } else if (id == c.session_stream && !c.session_open) {
      c.owner->on_response(c, h3::response_status(fields));
    }
  }
  if (s.in.failed) {
    c.dead = true;
    c.why = "a frame on stream " + std::to_string(id) + " is too big";
  }
}

int on_recv_stream_data(ngtcp2_conn* conn, uint32_t flags, int64_t id, uint64_t,
                        const uint8_t* data, size_t size, void* user_data, void*) {
  Conn& c = *conn_of(user_data);
  ngtcp2_conn_extend_max_stream_offset(conn, id, size);
  ngtcp2_conn_extend_max_offset(conn, size);
  Stream& s = c.streams[id];
  if (id & 0x2) {
    read_uni(c, id, s, data, size);
  } else {
    read_bidi(c, id, s, data, size);
  }
  if ((flags & NGTCP2_STREAM_DATA_FLAG_FIN) && id == c.session_stream) {
    end_session(c, "the page closed the session");
    c.dead = true;
  }
  return 0;
}

int on_stream_close(ngtcp2_conn*, uint32_t, int64_t id, uint64_t, void* user_data, void*) {
  Conn& c = *conn_of(user_data);
  if (id == c.session_stream && c.session_open) {
    end_session(c, "the session's stream closed");
    c.dead = true;
  }
  c.streams.erase(id);
  return 0;
}

int on_stream_reset(ngtcp2_conn*, int64_t id, uint64_t, uint64_t, void* user_data, void*) {
  Conn& c = *conn_of(user_data);
  if (id == c.session_stream && c.session_open) {
    end_session(c, "the page reset the session");
    c.dead = true;
  }
  return 0;
}

int on_recv_datagram(ngtcp2_conn*, uint32_t, const uint8_t* data, size_t size, void* user_data) {
  Conn& c = *conn_of(user_data);
  uint64_t stream = 0;
  size_t offset = 0;
  if (!h3::read_datagram(data, size, stream, offset)) return 0;
  if (!c.session_open || static_cast<int64_t>(stream) != c.session_stream) return 0;
  c.owner->on_datagram(c, data + offset, size - offset);
  return 0;
}

int on_handshake_completed(ngtcp2_conn*, void* user_data) {
  Conn& c = *conn_of(user_data);
  open_control(c);
  c.owner->on_handshake(c);
  return 0;
}

int on_get_new_connection_id(ngtcp2_conn*, ngtcp2_cid* cid, uint8_t* token, size_t cidlen,
                             void* user_data) {
  Conn& c = *conn_of(user_data);
  random_bytes(cid->data, cidlen);
  cid->datalen = cidlen;
  random_bytes(token, NGTCP2_STATELESS_RESET_TOKENLEN);
  const std::string key(reinterpret_cast<const char*>(cid->data), cid->datalen);
  c.cids.push_back(key);
  c.owner->on_cid(c, key);
  return 0;
}

int on_remove_connection_id(ngtcp2_conn*, const ngtcp2_cid* cid, void* user_data) {
  Conn& c = *conn_of(user_data);
  const std::string key(reinterpret_cast<const char*>(cid->data), cid->datalen);
  c.owner->on_cid_gone(c, key);
  return 0;
}

int on_extend_max_stream_data(ngtcp2_conn*, int64_t id, uint64_t, void* user_data, void*) {
  Conn& c = *conn_of(user_data);
  auto it = c.streams.find(id);
  if (it != c.streams.end()) it->second.blocked = false;
  return 0;
}

ngtcp2_callbacks callbacks(bool server) {
  ngtcp2_callbacks cb{};
  if (server) {
    cb.recv_client_initial = ngtcp2_crypto_recv_client_initial_cb;
  } else {
    cb.client_initial = ngtcp2_crypto_client_initial_cb;
    cb.recv_retry = ngtcp2_crypto_recv_retry_cb;
  }
  cb.recv_crypto_data = ngtcp2_crypto_recv_crypto_data_cb;
  cb.encrypt = ngtcp2_crypto_encrypt_cb;
  cb.decrypt = ngtcp2_crypto_decrypt_cb;
  cb.hp_mask = ngtcp2_crypto_hp_mask_cb;
  cb.update_key = ngtcp2_crypto_update_key_cb;
  cb.delete_crypto_aead_ctx = ngtcp2_crypto_delete_crypto_aead_ctx_cb;
  cb.delete_crypto_cipher_ctx = ngtcp2_crypto_delete_crypto_cipher_ctx_cb;
  cb.get_path_challenge_data = ngtcp2_crypto_get_path_challenge_data_cb;
  cb.version_negotiation = ngtcp2_crypto_version_negotiation_cb;
  cb.rand = on_rand;
  cb.get_new_connection_id = on_get_new_connection_id;
  cb.remove_connection_id = on_remove_connection_id;
  cb.recv_stream_data = on_recv_stream_data;
  cb.stream_close = on_stream_close;
  cb.stream_reset = on_stream_reset;
  cb.recv_datagram = on_recv_datagram;
  cb.handshake_completed = on_handshake_completed;
  cb.extend_max_stream_data = on_extend_max_stream_data;
  return cb;
}

void transport_params(ngtcp2_transport_params& p, uint64_t idle_ms) {
  ngtcp2_transport_params_default(&p);
  p.initial_max_stream_data_bidi_local = uint64_t{256} * 1024;
  p.initial_max_stream_data_bidi_remote = uint64_t{256} * 1024;
  p.initial_max_stream_data_uni = uint64_t{256} * 1024;
  p.initial_max_data = uint64_t{1024} * 1024;
  p.initial_max_streams_bidi = 16;
  p.initial_max_streams_uni = 16;
  p.max_idle_timeout = ms_to_ns(idle_ms);
  p.active_connection_id_limit = 4;
  p.max_datagram_frame_size = 65535;
}

// Sends everything the connection has: streams first, then datagrams, then whatever QUIC wants
// (acknowledgements, retransmissions). False when the connection failed.
bool flush(Conn& c, uint64_t now) {
  if (c.dead || !c.conn) return false;
  uint8_t buf[kPacketSize];
  ngtcp2_pkt_info pi{};
  for (int guard = 0; guard < 256; ++guard) {
    ngtcp2_ssize n = 0;
    // A stream with bytes to send.
    int64_t id = -1;
    Stream* s = nullptr;
    for (auto& [sid, st] : c.streams) {
      if (st.blocked) continue;
      if (st.sent < st.out.size() || (st.fin && !st.fin_sent)) {
        id = sid;
        s = &st;
        break;
      }
    }
    if (s) {
      ngtcp2_vec v{s->out.data() + s->sent, s->out.size() - s->sent};
      ngtcp2_ssize taken = -1;
      const uint32_t flags = s->fin ? NGTCP2_WRITE_STREAM_FLAG_FIN : 0;
      n = ngtcp2_conn_writev_stream(c.conn, &c.path.path, &pi, buf, sizeof buf, &taken, flags, id,
                                    &v, 1, now);
      if (n == NGTCP2_ERR_STREAM_DATA_BLOCKED || n == NGTCP2_ERR_STREAM_SHUT_WR ||
          n == NGTCP2_ERR_STREAM_NOT_FOUND) {
        s->blocked = true;
        if (n != NGTCP2_ERR_STREAM_DATA_BLOCKED) s->out.clear(), s->sent = 0, s->fin = false;
        continue;
      }
      if (taken >= 0) {
        s->sent += static_cast<size_t>(taken);
        if (s->fin && s->sent == s->out.size()) s->fin_sent = true;
      }
    } else if (!c.datagrams_out.empty()) {
      const std::vector<uint8_t>& d = c.datagrams_out.front();
      ngtcp2_vec v{const_cast<uint8_t*>(d.data()), d.size()};
      int accepted = 0;
      n = ngtcp2_conn_writev_datagram(c.conn, &c.path.path, &pi, buf, sizeof buf, &accepted, 0, 0,
                                      &v, 1, now);
      if (accepted || n == NGTCP2_ERR_INVALID_ARGUMENT) c.datagrams_out.pop_front();
      if (n == NGTCP2_ERR_INVALID_ARGUMENT) continue;
    } else {
      n = ngtcp2_conn_write_pkt(c.conn, &c.path.path, &pi, buf, sizeof buf, now);
    }
    if (n < 0) {
      c.dead = true;
      if (c.why.empty()) c.why = std::string("QUIC: ") + ngtcp2_strerror(static_cast<int>(n));
      return false;
    }
    if (n == 0) break;
    c.owner->send(c.peer, buf, static_cast<size_t>(n));
  }
  ngtcp2_conn_update_pkt_tx_time(c.conn, now);
  return true;
}

// A last packet that tells the peer the connection is over (`app`: an HTTP/3 code with `reason`,
// the words the other end reports, else QUIC's own error `liberr`).
void send_close(Conn& c, uint64_t now, int liberr, bool app, std::string_view reason) {
  if (!c.conn || ngtcp2_conn_in_closing_period(c.conn) || ngtcp2_conn_in_draining_period(c.conn)) {
    return;
  }
  ngtcp2_ccerr err;
  ngtcp2_ccerr_default(&err);
  if (app) {
    reason = reason.substr(0, 200);  // a close fits one packet
    ngtcp2_ccerr_set_application_error(
        &err, kH3NoError, reinterpret_cast<const uint8_t*>(reason.data()), reason.size());
  } else if (liberr == NGTCP2_ERR_CRYPTO) {
    ngtcp2_ccerr_set_tls_alert(&err, ngtcp2_conn_get_tls_alert(c.conn), nullptr, 0);
  } else {
    ngtcp2_ccerr_set_liberr(&err, liberr, nullptr, 0);
  }
  uint8_t buf[kPacketSize];
  ngtcp2_pkt_info pi{};
  const ngtcp2_ssize n =
      ngtcp2_conn_write_connection_close(c.conn, &c.path.path, &pi, buf, sizeof buf, &err, now);
  if (n > 0) c.owner->send(c.peer, buf, static_cast<size_t>(n));
}

// Reads one packet; false when the connection is over (`dead` set, a close sent when owed).
bool read_packet(Conn& c, const uint8_t* data, size_t size, uint64_t now) {
  ngtcp2_pkt_info pi{};
  const int rv = ngtcp2_conn_read_pkt(c.conn, &c.path.path, &pi, data, size, now);
  if (rv != 0) {
    if (rv != NGTCP2_ERR_DRAINING && rv != NGTCP2_ERR_DROP_CONN) send_close(c, now, rv, false);
    c.dead = true;
    // The peer closed: its own words, when it gave any.
    const ngtcp2_ccerr* peer = rv == NGTCP2_ERR_DRAINING ? ngtcp2_conn_get_ccerr(c.conn) : nullptr;
    if (c.why.empty() && peer != nullptr && peer->reasonlen > 0)
      c.why.assign(reinterpret_cast<const char*>(peer->reason), peer->reasonlen);
    if (c.why.empty()) c.why = std::string("QUIC: ") + ngtcp2_strerror(rv);
    return false;
  }
  return !c.dead;
}

bool run_timers(Conn& c, uint64_t now) {
  if (ngtcp2_conn_get_expiry(c.conn) > now) return true;
  const int rv = ngtcp2_conn_handle_expiry(c.conn, now);
  if (rv != 0) {
    if (rv != NGTCP2_ERR_IDLE_CLOSE) send_close(c, now, rv, false);
    c.dead = true;
    if (c.why.empty()) {
      c.why = rv == NGTCP2_ERR_IDLE_CLOSE ? "the connection was silent too long"
                                          : std::string("QUIC: ") + ngtcp2_strerror(rv);
    }
    return false;
  }
  return true;
}

int on_client_hello(ptls_on_client_hello_t*, ptls_t* tls, ptls_on_client_hello_parameters_t* p) {
  for (size_t i = 0; i < p->negotiated_protocols.count; ++i) {
    const ptls_iovec_t& proto = p->negotiated_protocols.list[i];
    if (proto.len == 2 && std::memcmp(proto.base, kAlpn, 2) == 0) {
      return ptls_set_negotiated_protocol(tls, kAlpn, 2) == 0 ? 0 : -1;
    }
  }
  return PTLS_ALERT_NO_APPLICATION_PROTOCOL;
}

ptls_on_client_hello_t g_on_client_hello = {on_client_hello};

ptls_key_exchange_algorithm_t* g_key_exchanges[] = {&ptls_minicrypto_x25519,
                                                    &ptls_minicrypto_secp256r1, nullptr};
ptls_cipher_suite_t* g_cipher_suites[] = {&ptls_minicrypto_aes128gcmsha256,
                                          &ptls_minicrypto_aes256gcmsha384,
                                          &ptls_minicrypto_chacha20poly1305sha256, nullptr};

}  // namespace ge::webtransport::conn_detail
