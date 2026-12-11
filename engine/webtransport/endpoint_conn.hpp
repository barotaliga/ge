// A WebTransport connection's insides, shared by the endpoint's files: one `Conn` per QUIC
// connection (the library's state, its streams' bytes, the HTTP/3 session on it), the `Owner` it
// calls back into (the server or the client), and the calls that feed and drain it. Defined in
// endpoint_conn.cpp; only engine/webtransport's endpoint files include it.
//
// ge:summary A WebTransport connection's insides: Conn, Owner, streams, flush, read, timers, TLS
// ge:keywords webtransport quic ngtcp2 picotls connection stream datagram flush callbacks internal
// ge:skill net
// ge:test tests/webtransport_endpoint_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "ngtcp2/ngtcp2.h"
#include "ngtcp2/ngtcp2_crypto.h"
#include "ngtcp2/ngtcp2_crypto_picotls.h"
#include "picotls.h"
#include "picotls/minicrypto.h"
#include "webtransport/endpoint.hpp"
#include "webtransport/h3.hpp"

namespace ge::webtransport::conn_detail {

inline constexpr size_t kCidSize = 18;
inline constexpr size_t kPacketSize = 1452;
inline constexpr uint64_t kH3NoError = 0x100;
inline constexpr uint64_t kMaxStreamOut = uint64_t{64} * 1024;  // a stream's bytes we keep to send
inline const char kAlpn[] = "h3";
uint64_t ms_to_ns(uint64_t ms);
void random_bytes(uint8_t* dest, size_t size);
void on_rand(uint8_t* dest, size_t size, const ngtcp2_rand_ctx*);
int uecc_random(uint8_t* dest, unsigned size);
// net::Address to and from ngtcp2's own socket address (NGTCP2_USE_GENERIC_SOCKADDR: no OS
// header here; the port is kept big-endian as the OS would).
ngtcp2_socklen to_sockaddr(const net::Address& a, ngtcp2_sockaddr_union& out);

struct Path {
  ngtcp2_sockaddr_union local{}, remote{};
  ngtcp2_path path{};
  void set(const net::Address& l, const net::Address& r) {
    path.local.addrlen = to_sockaddr(l, local);
    path.local.addr = &local.sa;
    path.remote.addrlen = to_sockaddr(r, remote);
    path.remote.addr = &remote.sa;
    path.user_data = nullptr;
  }
};

struct Stream {
  std::vector<uint8_t> out;  // everything this side sends on it, kept until the stream ends
  size_t sent = 0;
  bool fin = false;  // `out` ends the stream
  bool fin_sent = false;
  bool blocked = false;
  h3::FrameReader in;
  bool typed = false;  // a unidirectional stream's type has been read
  uint64_t uni_type = 0;
  bool discard = false;  // a stream this side ignores
};

struct Owner;

// One QUIC connection and the one WebTransport session on it.
struct Conn {
  Owner* owner = nullptr;
  bool server = true;
  ngtcp2_conn* conn = nullptr;
  ngtcp2_crypto_conn_ref ref{};
  ngtcp2_crypto_picotls_ctx tls{};
  ptls_raw_extension_t exts[2]{};
  Path path;
  net::Address local, peer;
  std::map<int64_t, Stream> streams;
  std::deque<std::vector<uint8_t>> datagrams_out;
  std::vector<std::string> cids;  // the ids the owner finds it by
  bool dead = false;              // to be removed after the current call
  std::string why;
  bool control_open = false;
  bool peer_settings = false;
  int64_t session_stream = -1;
  bool session_open = false;
  uint32_t session = 0;
  std::string session_path, origin;
  // Client: the expected certificate and the server's key from it.
  std::array<uint8_t, 32> expect_hash{};
  std::array<uint8_t, 64> server_key{};
  std::string authority;
  bool request_sent = false;
  std::vector<std::vector<uint8_t>> datagrams_in;  // client: payloads not yet taken

  ~Conn() {
    if (tls.ptls) {
      ngtcp2_crypto_picotls_deconfigure_session(&tls);
      ptls_free(tls.ptls);
    }
    if (conn) ngtcp2_conn_del(conn);
  }
};

// What a Conn calls back into: the server or the client.
struct Owner {
  Send send;
  virtual ~Owner() = default;
  virtual void on_cid(Conn&, const std::string&) {}
  virtual void on_cid_gone(Conn&, const std::string&) {}
  virtual void on_request(Conn&, int64_t, const std::vector<h3::Field>&) {}
  virtual void on_response(Conn&, int) {}
  virtual void on_datagram(Conn&, const uint8_t*, size_t) {}
  virtual void on_session_end(Conn&, const std::string&) {}
  virtual void on_handshake(Conn&) {}
  virtual void on_settings(Conn&) {}
};
Conn* conn_of(void* user_data);
ngtcp2_conn* get_conn(ngtcp2_crypto_conn_ref* ref);
void queue(Conn& c, int64_t id, const std::vector<uint8_t>& bytes, bool fin);
void open_control(Conn& c);
void end_session(Conn& c, const std::string& why);
// A unidirectional stream's bytes: its type, then (the control stream) frames.
void read_uni(Conn& c, int64_t id, Stream& s, const uint8_t* data, size_t size);
// A bidirectional stream's bytes: the session's CONNECT (server) or its answer (client); then the
// session's capsules, which this side does not need.
void read_bidi(Conn& c, int64_t id, Stream& s, const uint8_t* data, size_t size);
int on_recv_stream_data(ngtcp2_conn* conn, uint32_t flags, int64_t id, uint64_t,
                        const uint8_t* data, size_t size, void* user_data, void*);
int on_stream_close(ngtcp2_conn*, uint32_t, int64_t id, uint64_t, void* user_data, void*);
int on_stream_reset(ngtcp2_conn*, int64_t id, uint64_t, uint64_t, void* user_data, void*);
int on_recv_datagram(ngtcp2_conn*, uint32_t, const uint8_t* data, size_t size, void* user_data);
int on_handshake_completed(ngtcp2_conn*, void* user_data);
int on_get_new_connection_id(ngtcp2_conn*, ngtcp2_cid* cid, uint8_t* token, size_t cidlen,
                             void* user_data);
int on_remove_connection_id(ngtcp2_conn*, const ngtcp2_cid* cid, void* user_data);
int on_extend_max_stream_data(ngtcp2_conn*, int64_t id, uint64_t, void* user_data, void*);
ngtcp2_callbacks callbacks(bool server);
void transport_params(ngtcp2_transport_params& p, uint64_t idle_ms);
// Sends everything the connection has: streams first, then datagrams, then whatever QUIC wants
// (acknowledgements, retransmissions). False when the connection failed.
bool flush(Conn& c, uint64_t now);
// A last packet that tells the peer the connection is over (`app`: an HTTP/3 code with `reason`,
// the words the other end reports, else QUIC's own error `liberr`).
void send_close(Conn& c, uint64_t now, int liberr, bool app, std::string_view reason = {});
// Reads one packet; false when the connection is over (`dead` set, a close sent when owed).
bool read_packet(Conn& c, const uint8_t* data, size_t size, uint64_t now);
bool run_timers(Conn& c, uint64_t now);
int on_client_hello(ptls_on_client_hello_t*, ptls_t* tls, ptls_on_client_hello_parameters_t* p);
extern ptls_on_client_hello_t g_on_client_hello;
extern ptls_key_exchange_algorithm_t* g_key_exchanges[3];
extern ptls_cipher_suite_t* g_cipher_suites[4];

}  // namespace ge::webtransport::conn_detail
