// THE LAB'S INGEST BEHIND A REAL SOCKET: this machine's loopback, with TLS by a certificate made
// on the spot, one publisher at a time, stepped by its caller. What a stream's whole path (the
// name, the socket, TLS, RTMP) is tried against, and the only thing it is ever tried against here.
//
// ge:summary The lab's ingest listening on loopback with TLS, one connection at a time
// ge:keywords ingest server loopback tls listener self-signed lab broadcast
// ge:skill replay labs
// ge:test tests/broadcast_stream_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "broadcast/ingest.hpp"
#include "net/tcp_socket.hpp"
#include "net/tls_stream.hpp"

namespace ge::broadcast {

class IngestServer {
 public:
  IngestServer() = default;
  IngestServer(const IngestServer&) = delete;
  IngestServer& operator=(const IngestServer&) = delete;
  ~IngestServer();

  // Listen on 127.0.0.1, at any free port.
  bool open(const IngestRules& rules, bool tls, std::string& error);
  // Where a stream is sent to reach it.
  Ingest address() const;
  // The certificate a client is to trust, as PEM.
  const std::string& certificate() const { return cert_; }
  // `read`: the most bytes taken from the socket this step, a narrow line's stand-in.
  void step(int64_t now_ms, size_t read = SIZE_MAX);
  void hang_up();
  void reset();  // the connection and the record forgotten
  const IngestRecord& record() const { return record_; }

 private:
  IngestRules rules_;
  IngestRecord record_;
  std::string cert_, key_pem_;
  bool tls_on_ = false;
  net::TcpListener listener_;
  net::TcpStream stream_;
  std::shared_ptr<net::TlsStream> tls_;
  std::optional<LabIngest> ingest_;
  std::vector<uint8_t> wire_, plain_, said_;
};

}  // namespace ge::broadcast
