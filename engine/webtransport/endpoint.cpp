// The WebTransport server and client (endpoint.hpp) over ngtcp2 and picotls: the server keeps its
// connections (endpoint_conn.hpp's `Conn`) by connection id, the client has one.
//
// ge:summary The WebTransport endpoint over ngtcp2 and picotls: connections, streams, sessions
// ge:keywords webtransport quic ngtcp2 picotls connection stream datagram handshake tls
// ge:keywords certificate-hash idle-timeout connection-id
// ge:skill net
// ge:test tests/webtransport_endpoint_test.cpp
#include "webtransport/endpoint.hpp"

#include <chrono>
#include <cstring>
#include <deque>
#include <map>
#include <unordered_map>

#include "ngtcp2/ngtcp2.h"
#include "ngtcp2/ngtcp2_crypto.h"
#include "ngtcp2/ngtcp2_crypto_picotls.h"
#include "picotls.h"
#include "picotls/minicrypto.h"
#include "uECC.h"
#include "webtransport/endpoint_conn.hpp"
#include "webtransport/h3.hpp"

namespace ge::webtransport {

using namespace conn_detail;

// --- the server ---------------------------------------------------------------------------------

struct Server::Impl : Owner {
  ServerConfig config;
  Certificate cert;
  ptls_iovec_t cert_list[1]{};
  ptls_minicrypto_secp256r1sha256_sign_certificate_t signer{};
  ptls_context_t ctx{};
  net::Address local = net::ipv4(127, 0, 0, 1, 0);
  std::unordered_map<std::string, Conn*> by_cid;
  std::vector<std::unique_ptr<Conn>> conns;
  std::unordered_map<uint32_t, Conn*> by_session;
  uint32_t next_session = 1;
  std::vector<Event> events;
  uint64_t now = 0;
  bool started = false;

  void on_cid(Conn& c, const std::string& key) override { by_cid[key] = &c; }
  void on_cid_gone(Conn& c, const std::string& key) override {
    auto it = by_cid.find(key);
    if (it != by_cid.end() && it->second == &c) by_cid.erase(it);
  }
  void on_request(Conn& c, int64_t id, const std::vector<h3::Field>& fields) override {
    h3::Request req;
    std::string error;
    const bool ok = h3::read_request(fields, req, &error);
    int status = 200;
    if (!ok) {
      status = 400;
    } else if (req.path.compare(0, config.path_prefix.size(), config.path_prefix) != 0) {
      status = 404;
    } else if (c.session_open) {
      status = 429;
    }
    queue(c, id, h3::response_frame(status), status != 200);
    if (status != 200) return;
    c.session_stream = id;
    c.session_open = true;
    c.session = next_session++;
    if (next_session == 0) next_session = 1;
    c.session_path = req.path;
    c.origin = req.origin;
    by_session[c.session] = &c;
    Event e;
    e.kind = Event::Kind::opened;
    e.session = c.session;
    e.peer = c.peer;
    e.path = req.path;
    e.origin = req.origin;
    events.push_back(std::move(e));
  }
  void on_datagram(Conn& c, const uint8_t* data, size_t size) override {
    Event e;
    e.kind = Event::Kind::datagram;
    e.session = c.session;
    e.peer = c.peer;
    e.data.assign(data, data + size);
    events.push_back(std::move(e));
  }
  void on_session_end(Conn& c, const std::string& why) override {
    by_session.erase(c.session);
    Event e;
    e.kind = Event::Kind::closed;
    e.session = c.session;
    e.peer = c.peer;
    e.why = why;
    events.push_back(std::move(e));
  }

  Conn* accept(const net::Address& from, const uint8_t* data, size_t size) {
    ngtcp2_pkt_hd hd;
    if (ngtcp2_accept(&hd, data, size) != 0) return nullptr;
    if (conns.size() >= config.max_connections) return nullptr;
    auto c = std::make_unique<Conn>();
    c->owner = this;
    c->server = true;
    c->local = local;
    c->peer = from;
    c->path.set(local, from);
    ngtcp2_cid scid;
    scid.datalen = kCidSize;
    random_bytes(scid.data, scid.datalen);
    ngtcp2_settings settings;
    ngtcp2_settings_default(&settings);
    settings.initial_ts = now;
    settings.handshake_timeout = ms_to_ns(10000);
    ngtcp2_transport_params params;
    transport_params(params, config.idle_ms);
    params.original_dcid = hd.dcid;
    params.original_dcid_present = 1;
    params.stateless_reset_token_present = 1;
    random_bytes(params.stateless_reset_token, sizeof params.stateless_reset_token);
    const ngtcp2_callbacks cb = callbacks(true);
    if (ngtcp2_conn_server_new(&c->conn, &hd.scid, &scid, &c->path.path, hd.version, &cb, &settings,
                               &params, nullptr, c.get()) != 0) {
      return nullptr;
    }
    c->ref.get_conn = get_conn;
    c->ref.user_data = c.get();
    ngtcp2_crypto_picotls_ctx_init(&c->tls);
    c->tls.ptls = ptls_server_new(&ctx);
    if (!c->tls.ptls) return nullptr;
    *ptls_get_data_ptr(c->tls.ptls) = &c->ref;
    c->exts[0].type = UINT16_MAX;
    c->exts[1].type = UINT16_MAX;
    c->tls.handshake_properties.additional_extensions = c->exts;
    if (ngtcp2_crypto_picotls_configure_server_session(&c->tls) != 0) return nullptr;
    ngtcp2_conn_set_tls_native_handle(c->conn, &c->tls);
    const std::string orig(reinterpret_cast<const char*>(hd.dcid.data), hd.dcid.datalen);
    const std::string own(reinterpret_cast<const char*>(scid.data), scid.datalen);
    c->cids = {orig, own};
    by_cid[orig] = c.get();
    by_cid[own] = c.get();
    conns.push_back(std::move(c));
    return conns.back().get();
  }

  void reap() {
    for (size_t i = 0; i < conns.size();) {
      Conn& c = *conns[i];
      if (!c.dead) {
        ++i;
        continue;
      }
      end_session(c, c.why.empty() ? "the connection closed" : c.why);
      for (const std::string& key : c.cids) {
        auto it = by_cid.find(key);
        if (it != by_cid.end() && it->second == &c) by_cid.erase(it);
      }
      by_session.erase(c.session);
      conns.erase(conns.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
};

Server::Server() : impl_(std::make_unique<Impl>()) {}
Server::~Server() = default;

bool Server::start(const Certificate& cert, const ServerConfig& config, Send send,
                   std::string* error) {
  Impl& s = *impl_;
  if (cert.der.empty()) {
    if (error) *error = "webtransport: the server was given no certificate; make one first";
    return false;
  }
  uECC_set_rng(uecc_random);
  s.config = config;
  s.cert = cert;
  s.send = std::move(send);
  s.cert_list[0] = ptls_iovec_init(s.cert.der.data(), s.cert.der.size());
  if (ptls_minicrypto_init_secp256r1sha256_sign_certificate(
          &s.signer, ptls_iovec_init(s.cert.key.data(), s.cert.key.size())) != 0) {
    if (error) *error = "webtransport: the certificate's key was refused";
    return false;
  }
  s.ctx = ptls_context_t{};
  s.ctx.random_bytes = ptls_minicrypto_random_bytes;
  s.ctx.get_time = &ptls_get_time;
  s.ctx.key_exchanges = g_key_exchanges;
  s.ctx.cipher_suites = g_cipher_suites;
  s.ctx.certificates.list = s.cert_list;
  s.ctx.certificates.count = 1;
  s.ctx.sign_certificate = &s.signer.super;
  s.ctx.on_client_hello = &g_on_client_hello;
  s.ctx.require_dhe_on_psk = 1;
  if (ngtcp2_crypto_picotls_configure_server_context(&s.ctx) != 0) {
    if (error) *error = "webtransport: the TLS context could not be set up for QUIC";
    return false;
  }
  s.started = true;
  return true;
}

void Server::set_local(const net::Address& local) { impl_->local = local; }

void Server::receive(const net::Address& from, const uint8_t* data, size_t size, uint64_t now_ns) {
  Impl& s = *impl_;
  if (!s.started) return;
  s.now = now_ns;
  ngtcp2_version_cid vc;
  if (ngtcp2_pkt_decode_version_cid(&vc, data, size, kCidSize) != 0) return;
  const std::string key(reinterpret_cast<const char*>(vc.dcid), vc.dcidlen);
  Conn* c = nullptr;
  auto it = s.by_cid.find(key);
  if (it != s.by_cid.end()) {
    c = it->second;
  } else {
    c = s.accept(from, data, size);
    if (!c) return;
  }
  if (c->dead) return;
  if (from != c->peer) {  // the page's NAT moved it: QUIC validates the new path
    c->peer = from;
    c->path.set(c->local, from);
  }
  if (read_packet(*c, data, size, now_ns)) flush(*c, now_ns);
  s.reap();
}

void Server::update(uint64_t now_ns) {
  Impl& s = *impl_;
  s.now = now_ns;
  for (auto& c : s.conns) {
    if (!c->dead && run_timers(*c, now_ns)) flush(*c, now_ns);
  }
  s.reap();
}

bool Server::send(uint32_t session, const uint8_t* data, size_t size) {
  Impl& s = *impl_;
  if (size > kMaxDatagram) return false;
  auto it = s.by_session.find(session);
  if (it == s.by_session.end() || it->second->dead) return false;
  Conn& c = *it->second;
  if (c.datagrams_out.size() >= 256) c.datagrams_out.pop_front();  // the oldest is stale anyway
  std::vector<uint8_t> d;
  h3::put_datagram(d, static_cast<uint64_t>(c.session_stream), data, size);
  c.datagrams_out.push_back(std::move(d));
  return true;
}

void Server::close(uint32_t session, std::string_view why) {
  Impl& s = *impl_;
  auto it = s.by_session.find(session);
  if (it == s.by_session.end()) return;
  Conn& c = *it->second;
  flush(c, s.now);
  send_close(c, s.now, 0, true, why);
  end_session(c, std::string(why));
  c.dead = true;
  s.reap();
}

std::vector<Event> Server::take_events() {
  std::vector<Event> out;
  out.swap(impl_->events);
  return out;
}

size_t Server::connections() const { return impl_->conns.size(); }
size_t Server::sessions() const { return impl_->by_session.size(); }

// --- the client ---------------------------------------------------------------------------------

namespace {

// The handshake's signature over the transcript, checked against the certificate's key.
int verify_sign(void* verify_ctx, uint16_t algo, ptls_iovec_t data, ptls_iovec_t sign) {
  if (!data.base) return 0;  // the handshake failed before it: nothing to free
  if (algo != PTLS_SIGNATURE_ECDSA_SECP256R1_SHA256) return PTLS_ALERT_ILLEGAL_PARAMETER;
  const Conn& c = *static_cast<const Conn*>(verify_ctx);
  // DER: SEQUENCE { INTEGER r, INTEGER s } into 32 + 32 bytes.
  uint8_t rs[64] = {};
  const uint8_t* p = sign.base;
  const uint8_t* end = sign.base + sign.len;
  if (end - p < 2 || p[0] != 0x30) return PTLS_ALERT_DECRYPT_ERROR;
  p += 2;
  for (int i = 0; i < 2; ++i) {
    if (end - p < 2 || p[0] != 0x02) return PTLS_ALERT_DECRYPT_ERROR;
    size_t len = p[1];
    p += 2;
    if (static_cast<size_t>(end - p) < len) return PTLS_ALERT_DECRYPT_ERROR;
    const uint8_t* v = p;
    p += len;
    while (len > 32 && *v == 0) ++v, --len;
    if (len > 32) return PTLS_ALERT_DECRYPT_ERROR;
    std::memcpy(rs + size_t{32} * static_cast<size_t>(i) + (32 - len), v, len);
  }
  const std::array<uint8_t, 32> digest = sha256(data.base, data.len);
  return uECC_verify(c.server_key.data(), digest.data(), static_cast<unsigned>(digest.size()), rs,
                     uECC_secp256r1())
             ? 0
             : PTLS_ALERT_DECRYPT_ERROR;
}

int verify_certificate(ptls_verify_certificate_t*, ptls_t* tls, const char*,
                       int (**sign_cb)(void*, uint16_t, ptls_iovec_t, ptls_iovec_t),
                       void** sign_data, ptls_iovec_t* certs, size_t count) {
  auto* ref = static_cast<ngtcp2_crypto_conn_ref*>(*ptls_get_data_ptr(tls));
  Conn& c = *conn_of(ref->user_data);
  if (count < 1) return PTLS_ALERT_BAD_CERTIFICATE;
  if (sha256(certs[0].base, certs[0].len) != c.expect_hash) {
    c.why = "the server's certificate is not the one its hash names";
    return PTLS_ALERT_BAD_CERTIFICATE;
  }
  if (!certificate_public_key(certs[0].base, certs[0].len, c.server_key)) {
    c.why = "the server's certificate has no P-256 key";
    return PTLS_ALERT_BAD_CERTIFICATE;
  }
  *sign_cb = verify_sign;
  *sign_data = &c;
  return 0;
}

const uint16_t g_verify_algos[] = {PTLS_SIGNATURE_ECDSA_SECP256R1_SHA256, UINT16_MAX};
ptls_verify_certificate_t g_verifier = {verify_certificate, g_verify_algos};

}  // namespace

struct Client::Impl : Owner {
  ptls_context_t ctx{};
  std::unique_ptr<Conn> conn;
  State state = State::idle;
  std::string path;
  std::string why;
  uint64_t now = 0;
  ptls_iovec_t alpn[1] = {{reinterpret_cast<uint8_t*>(const_cast<char*>(kAlpn)), 2}};

  void on_settings(Conn& c) override { send_request(c); }
  void on_handshake(Conn& c) override { send_request(c); }
  void send_request(Conn& c) {
    // The CONNECT waits for both: the handshake (streams can open) and the server's SETTINGS
    // (extended CONNECT is on).
    if (c.request_sent || !c.peer_settings || !c.control_open) return;
    int64_t id = -1;
    if (ngtcp2_conn_open_bidi_stream(c.conn, &id, nullptr) != 0) {
      c.dead = true;
      c.why = "the session's stream could not be opened";
      return;
    }
    c.request_sent = true;
    c.session_stream = id;
    queue(c, id, h3::request_frame(c.authority, path, "https://localhost"), false);
  }
  void on_response(Conn& c, int status) override {
    if (status != 200) {
      c.dead = true;
      c.why = "the server answered the session's CONNECT with " + std::to_string(status);
      return;
    }
    c.session_open = true;
    state = State::open;
  }
  void on_datagram(Conn& c, const uint8_t* data, size_t size) override {
    if (c.datagrams_in.size() >= 1024) c.datagrams_in.erase(c.datagrams_in.begin());
    c.datagrams_in.emplace_back(data, data + size);
  }
  void settle() {
    if (conn && conn->dead) {
      why = conn->why.empty() ? "the connection closed" : conn->why;
      state = State::closed;
    }
  }
};

Client::Client() : impl_(std::make_unique<Impl>()) {}
Client::~Client() = default;

bool Client::connect(const net::Address& local, const net::Address& server,
                     std::string_view authority, std::string_view path,
                     const std::array<uint8_t, 32>& hash, Send send, uint64_t now_ns,
                     std::string* error) {
  Impl& s = *impl_;
  auto fail = [&](const char* what) {
    if (error) *error = what;
    s.conn.reset();
    s.state = State::closed;
    s.why = what;
    return false;
  };
  uECC_set_rng(uecc_random);
  s.send = std::move(send);
  s.path = std::string(path);
  s.now = now_ns;
  s.ctx = ptls_context_t{};
  s.ctx.random_bytes = ptls_minicrypto_random_bytes;
  s.ctx.get_time = &ptls_get_time;
  s.ctx.key_exchanges = g_key_exchanges;
  s.ctx.cipher_suites = g_cipher_suites;
  s.ctx.verify_certificate = &g_verifier;
  s.ctx.require_dhe_on_psk = 1;
  if (ngtcp2_crypto_picotls_configure_client_context(&s.ctx) != 0) {
    return fail("webtransport: the client's TLS context could not be set up for QUIC");
  }
  s.conn = std::make_unique<Conn>();
  Conn& c = *s.conn;
  c.owner = &s;
  c.server = false;
  c.local = local;
  c.peer = server;
  c.path.set(local, server);
  c.expect_hash = hash;
  c.authority = std::string(authority);
  ngtcp2_cid dcid, scid;
  dcid.datalen = kCidSize;
  scid.datalen = kCidSize;
  random_bytes(dcid.data, dcid.datalen);
  random_bytes(scid.data, scid.datalen);
  ngtcp2_settings settings;
  ngtcp2_settings_default(&settings);
  settings.initial_ts = now_ns;
  settings.handshake_timeout = ms_to_ns(10000);
  ngtcp2_transport_params params;
  transport_params(params, 30000);
  const ngtcp2_callbacks cb = callbacks(false);
  if (ngtcp2_conn_client_new(&c.conn, &dcid, &scid, &c.path.path, NGTCP2_PROTO_VER_V1, &cb,
                             &settings, &params, nullptr, &c) != 0) {
    return fail("webtransport: the QUIC connection could not be made");
  }
  c.ref.get_conn = get_conn;
  c.ref.user_data = &c;
  ngtcp2_crypto_picotls_ctx_init(&c.tls);
  c.tls.ptls = ptls_client_new(&s.ctx);
  if (!c.tls.ptls) return fail("webtransport: the TLS session could not be made");
  *ptls_get_data_ptr(c.tls.ptls) = &c.ref;
  c.exts[0].type = UINT16_MAX;
  c.exts[1].type = UINT16_MAX;
  c.tls.handshake_properties.additional_extensions = c.exts;
  if (ngtcp2_crypto_picotls_configure_client_session(&c.tls, c.conn) != 0) {
    return fail("webtransport: the TLS session could not be set up for QUIC");
  }
  c.tls.handshake_properties.client.negotiated_protocols.list = s.alpn;
  c.tls.handshake_properties.client.negotiated_protocols.count = 1;
  ptls_set_server_name(c.tls.ptls, "localhost", 9);
  ngtcp2_conn_set_tls_native_handle(c.conn, &c.tls);
  s.state = State::connecting;
  flush(c, now_ns);
  s.settle();
  return s.state != State::closed;
}

void Client::receive(const net::Address& from, const uint8_t* data, size_t size, uint64_t now_ns) {
  Impl& s = *impl_;
  if (!s.conn || s.conn->dead || from != s.conn->peer) return;
  s.now = now_ns;
  if (read_packet(*s.conn, data, size, now_ns)) flush(*s.conn, now_ns);
  s.settle();
}

void Client::update(uint64_t now_ns) {
  Impl& s = *impl_;
  if (!s.conn || s.conn->dead) return;
  s.now = now_ns;
  if (run_timers(*s.conn, now_ns)) flush(*s.conn, now_ns);
  s.settle();
}

bool Client::send(const uint8_t* data, size_t size) {
  Impl& s = *impl_;
  if (s.state != State::open || size > kMaxDatagram) return false;
  Conn& c = *s.conn;
  std::vector<uint8_t> d;
  h3::put_datagram(d, static_cast<uint64_t>(c.session_stream), data, size);
  c.datagrams_out.push_back(std::move(d));
  return true;
}

void Client::close(std::string_view why) {
  Impl& s = *impl_;
  if (!s.conn || s.conn->dead) return;
  flush(*s.conn, s.now);
  send_close(*s.conn, s.now, 0, true, why);
  s.conn->dead = true;
  s.conn->why = std::string(why);
  s.settle();
}

Client::State Client::state() const { return impl_->state; }

std::vector<std::vector<uint8_t>> Client::take_datagrams() {
  std::vector<std::vector<uint8_t>> out;
  if (impl_->conn) out.swap(impl_->conn->datagrams_in);
  return out;
}

const std::string& Client::why() const { return impl_->why; }

// --- the socket ---------------------------------------------------------------------------------

void pump(net::UdpSocket& socket, Server& server, uint64_t now_ns) {
  uint8_t buf[2048];
  net::Address from;
  for (int i = 0; i < 1024; ++i) {
    const int n = net::udp_receive(socket, buf, sizeof buf, from);
    if (n < 0) break;
    server.receive(from, buf, static_cast<size_t>(n), now_ns);
  }
  server.update(now_ns);
}

void pump(net::UdpSocket& socket, Client& client, uint64_t now_ns) {
  uint8_t buf[2048];
  net::Address from;
  for (int i = 0; i < 1024; ++i) {
    const int n = net::udp_receive(socket, buf, sizeof buf, from);
    if (n < 0) break;
    client.receive(from, buf, static_cast<size_t>(n), now_ns);
  }
  client.update(now_ns);
}

uint64_t now_ns() {
  return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                   std::chrono::steady_clock::now().time_since_epoch())
                                   .count());
}

}  // namespace ge::webtransport
