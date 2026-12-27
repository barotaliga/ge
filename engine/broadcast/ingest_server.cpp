// The lab's ingest behind a socket (ingest_server.hpp).
//
// ge:summary The loopback ingest: accept, TLS, bytes to and from the ingest
// ge:keywords ingest server loopback tls accept
// ge:skill replay labs
// ge:test tests/broadcast_stream_test.cpp
#include "broadcast/ingest_server.hpp"

namespace ge::broadcast {

IngestServer::~IngestServer() {
  net::tcp_close(stream_);
  net::tcp_close_listener(listener_);
}

bool IngestServer::open(const IngestRules& rules, bool tls, std::string& error) {
  rules_ = rules;
  tls_on_ = tls;
  if (tls && !net::tls_self_signed("localhost", cert_, key_pem_)) {
    error = "the lab's certificate could not be made: this build has no TLS";
    return false;
  }
  net::Address at;
  if (!net::parse_address("127.0.0.1:0", at)) {
    error = "127.0.0.1:0 did not parse as an address";
    return false;
  }
  return net::tcp_listen(listener_, at, &error);
}

Ingest IngestServer::address() const { return {tls_on_, "localhost", listener_.local.port, "app"}; }

void IngestServer::hang_up() {
  net::tcp_close(stream_);
  tls_.reset();
  ingest_.reset();
}

void IngestServer::reset() {
  hang_up();
  record_ = {};
}

void IngestServer::step(int64_t now_ms, size_t read) {
  if (!ingest_) {
    if (!net::tcp_accept(listener_, stream_)) return;
    ingest_.emplace(rules_, record_);
    if (tls_on_) {
      std::string ignored;
      tls_ = net::tls_server(cert_, key_pem_, &ignored);
    }
  }
  stream_.read_budget = read;
  net::tcp_pump(stream_);
  wire_.clear();
  plain_.clear();
  net::tcp_take_bytes(stream_, wire_);
  if (tls_) {
    if (!wire_.empty()) net::tls_put_wire(*tls_, wire_.data(), wire_.size());
    net::tls_step(*tls_, plain_);
  } else {
    plain_.swap(wire_);
  }
  if (!plain_.empty()) ingest_->put(plain_, now_ms);
  plain_.clear();
  said_.clear();
  ingest_->take(said_);
  if (tls_) {
    if (!said_.empty()) net::tls_write(*tls_, said_.data(), said_.size());
    net::tls_step(*tls_, plain_);
    said_.clear();
    net::tls_take_wire(*tls_, said_);
    if (!plain_.empty()) ingest_->put(plain_, now_ms);
  }
  if (!said_.empty()) net::tcp_send_bytes(stream_, said_.data(), said_.size());
  net::tcp_pump(stream_);
  if (stream_.closed || (ingest_->closing() && stream_.out.size() == stream_.out_head)) hang_up();
}

}  // namespace ge::broadcast
