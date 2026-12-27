// The TCP and TLS link (link.hpp).
//
// ge:summary TcpLink: the name looked up, the socket, TLS over it, the bytes held between
// ge:keywords link tcp tls handshake resolve send-buffer
// ge:skill replay net
// ge:test tests/broadcast_stream_test.cpp
#include "broadcast/link.hpp"

#include <algorithm>
#include <utility>

#include "net/udp_socket.hpp"

namespace ge::broadcast {

namespace {

// What the system may hold of the stream: a quarter of a second at 8 Mbit/s, and enough in flight
// for that over a 100 ms round trip with the doubling a system does.
constexpr int kSendBuffer = 256 * 1024;
constexpr size_t kPiece = size_t{32} * 1024;

}  // namespace

bool TcpLink::open(const Ingest& to, std::string& error) {
  close();
  why_.clear();
  sent_ = 0;
  net::Address at;
  std::string why;
  if (!net::resolve_ipv4(to.host, to.port, at, &why)) {
    error = "the server " + to.host + " was not found";
    return false;
  }
  if (!net::tcp_connect(stream_, at, &why)) {
    error = "no connection to " + to.host + ": " + why;
    return false;
  }
  net::tcp_set_send_buffer(stream_, kSendBuffer);
  if (to.tls) tls_ = net::tls_client(to.host, trust_);
  state_ = LinkState::kOpening;
  return true;
}

void TcpLink::down(const std::string& why) {
  net::tcp_close(stream_);
  state_ = LinkState::kDown;
  why_ = why;
}

void TcpLink::put(std::span<const uint8_t> bytes) {
  if (state_ == LinkState::kDown || bytes.empty()) return;
  if (tls_) {
    net::tls_write(*tls_, bytes.data(), bytes.size());
    std::vector<uint8_t> plain;
    net::tls_step(*tls_, plain);
    in_.insert(in_.end(), plain.begin(), plain.end());
    net::tls_take_wire(*tls_, wire_);
  } else {
    wire_.insert(wire_.end(), bytes.begin(), bytes.end());
  }
}

size_t TcpLink::unsent() const {
  return wire_.size() - wire_at_ + stream_.out.size() - stream_.out_head;
}

void TcpLink::pump(int64_t /*now_ms*/) {
  if (state_ == LinkState::kDown) return;
  chunk_.clear();
  net::tcp_pump(stream_);
  net::tcp_take_bytes(stream_, chunk_);
  if (tls_) {
    if (!chunk_.empty()) net::tls_put_wire(*tls_, chunk_.data(), chunk_.size());
    const net::TlsState s = net::tls_step(*tls_, in_);
    net::tls_take_wire(*tls_, wire_);
    if (s == net::TlsState::failed) {
      down("the secure connection failed: " + net::tls_error(*tls_));
      return;
    }
    if (s == net::TlsState::closed) {
      down("the server closed the connection");
      return;
    }
    if (s == net::TlsState::open) state_ = LinkState::kUp;
  } else {
    in_.insert(in_.end(), chunk_.begin(), chunk_.end());
    if (!stream_.connecting) state_ = LinkState::kUp;
  }
  while (wire_at_ < wire_.size()) {
    const size_t n = std::min(kPiece, wire_.size() - wire_at_);
    if (!net::tcp_send_bytes(stream_, wire_.data() + wire_at_, n)) break;
    wire_at_ += n;
  }
  if (wire_at_ == wire_.size()) {
    wire_.clear();
    wire_at_ = 0;
  }
  net::tcp_pump(stream_);
  sent_ = stream_.sent;
  // What came before the end is still pulled: a server says why it closes and then closes.
  if (stream_.closed) down("the server closed the connection");
}

void TcpLink::pull(std::vector<uint8_t>& into) {
  into.insert(into.end(), in_.begin(), in_.end());
  in_.clear();
}

void TcpLink::close() {
  if (tls_ || stream_.handle != -1) net::tcp_close(stream_);
  tls_.reset();
  wire_.clear();
  wire_at_ = 0;
  in_.clear();
  state_ = LinkState::kDown;
}

}  // namespace ge::broadcast
