// THE LINK UNDER A STREAM: bytes to a server and back, over TCP with TLS (`TcpLink`) or, in a
// trial, over a pretend line whose width changes on a schedule (trial.hpp). A link says how much it
// has not sent yet; the stream gives it little at a time, so what waits, waits where it can be
// counted and dropped, not in a socket's buffer.
//
// The name is looked up when the link opens, which blocks for as long as the system's resolver
// takes: a stream runs on its own thread (live_stream.hpp).
//
// ge:summary The byte link under a stream: TCP with TLS, its unsent bytes counted
// ge:keywords link tcp tls rtmps socket send-buffer broadcast
// ge:skill replay net
// ge:test tests/broadcast_stream_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "broadcast/stream_key.hpp"
#include "net/tcp_socket.hpp"
#include "net/tls_stream.hpp"

namespace ge::broadcast {

enum class LinkState : uint8_t { kOpening, kUp, kDown };

class Link {
 public:
  Link() = default;
  Link(const Link&) = delete;
  Link& operator=(const Link&) = delete;
  virtual ~Link() = default;

  virtual bool open(const Ingest& to, std::string& error) = 0;
  // Bytes move both ways; `now_ms` is the stream's clock.
  virtual void pump(int64_t now_ms) = 0;
  virtual LinkState state() const = 0;
  virtual std::string why() const = 0;  // kDown: the reason
  virtual void put(std::span<const uint8_t> bytes) = 0;
  virtual void pull(std::vector<uint8_t>& into) = 0;
  virtual size_t unsent() const = 0;  // put and not yet taken by the line
  virtual uint64_t sent() const = 0;  // taken by the line, ever
  virtual void close() = 0;
};

class TcpLink final : public Link {
 public:
  // `trust`: how the server's certificate is checked; the default is the system's roots.
  explicit TcpLink(net::TlsOptions trust = {}) : trust_(std::move(trust)) {}
  ~TcpLink() override { TcpLink::close(); }

  bool open(const Ingest& to, std::string& error) override;
  void pump(int64_t now_ms) override;
  LinkState state() const override { return state_; }
  std::string why() const override { return why_; }
  void put(std::span<const uint8_t> bytes) override;
  void pull(std::vector<uint8_t>& into) override;
  size_t unsent() const override;
  uint64_t sent() const override { return sent_; }
  void close() override;

 private:
  void down(const std::string& why);

  net::TlsOptions trust_;
  net::TcpStream stream_;
  std::shared_ptr<net::TlsStream> tls_;
  std::vector<uint8_t> wire_;  // for the socket, not yet in its backlog, from `wire_at_`
  size_t wire_at_ = 0;
  std::vector<uint8_t> in_;     // plain, not yet pulled
  std::vector<uint8_t> chunk_;  // the socket's bytes on their way through TLS
  uint64_t sent_ = 0;
  LinkState state_ = LinkState::kDown;
  std::string why_;
};

}  // namespace ge::broadcast
