// A web server on loopback for the TV's demo source tests: each request is answered by the
// handler from its first line, then the connection closes. A machine with no loopback socket (a
// sandbox) skips.
//
// ge:summary Test helper: a loopback HTTP server whose answers come from a handler
// ge:keywords test tv http loopback server demo source
// ge:skill net testing
#pragma once

#include <algorithm>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/http_fetch.hpp"
#include "net/tcp_socket.hpp"

namespace ge::test {

struct WebServer {
  net::TcpListener listener;
  std::vector<net::TcpStream> streams;
  std::vector<std::string> asked;  // every request's head
  // The request's head in, the whole answer (status line, headers, body) out.
  std::function<std::string(const std::string& head)> answer;

  bool open() {
    std::string err;
    if (!net::tcp_listen(listener, net::loopback_v4(0), &err)) {
      skip("no loopback TCP socket here: " + err);
      return false;
    }
    return true;
  }

  [[nodiscard]] std::string url(const std::string& path) const {
    return "http://127.0.0.1:" + std::to_string(listener.local.port) + path;
  }

  void serve() {
    for (net::TcpStream in; net::tcp_accept(listener, in); in = {}) {
      streams.push_back(in);
      asked.emplace_back();
    }
    for (size_t i = 0; i < streams.size(); ++i) {
      net::TcpStream& t = streams[i];
      if (t.handle == -1) continue;
      net::tcp_pump(t);
      std::vector<uint8_t> got;
      net::tcp_take_bytes(t, got);
      asked[i].append(got.begin(), got.end());
      if (asked[i].find("\r\n\r\n") == std::string::npos) continue;
      const std::string reply = answer(asked[i]);
      net::tcp_send_bytes(t, reinterpret_cast<const uint8_t*>(reply.data()), reply.size());
      for (int k = 0; k < 100000 && !t.out.empty(); ++k) net::tcp_pump(t);
      net::tcp_close(t);
    }
  }

  void close() {
    for (net::TcpStream& t : streams) net::tcp_close(t);
    net::tcp_close_listener(listener);
  }

  // Runs `step` (true once over) with the server answering; the clock moves 1 ms a turn.
  bool run(const std::function<bool(double now_s)>& step, double& now_s, int turns = 400000) {
    for (int i = 0; i < turns; ++i) {
      serve();
      now_s += 0.001;
      if (step(now_s)) return true;
    }
    return false;
  }
};

inline std::string http_reply(int status, const std::string& body, const std::string& extra = {}) {
  return "HTTP/1.1 " + net::http_status_text(status) +
         "\r\nContent-Length: " + std::to_string(body.size()) + "\r\n" + extra + "\r\n" + body;
}

// The `Range: bytes=a-b` a request asks, or false.
inline bool asked_range(const std::string& head, long long& from, long long& to) {
  const size_t at = head.find("Range: bytes=");
  if (at == std::string::npos) return false;
  return std::sscanf(head.c_str() + at, "Range: bytes=%lld-%lld", &from, &to) == 2;
}

// `file` answered as a 206 piece when the request asks a range, else whole.
inline std::string serve_file(const std::string& head, const std::string& file) {
  long long from = 0, to = 0;
  if (!asked_range(head, from, to)) return http_reply(200, file);
  to = std::min<long long>(to, static_cast<long long>(file.size()) - 1);
  const std::string piece =
      file.substr(static_cast<size_t>(from), static_cast<size_t>(to - from + 1));
  return http_reply(206, piece,
                    "Content-Range: bytes " + std::to_string(from) + "-" + std::to_string(to) +
                        "/" + std::to_string(file.size()) + "\r\n");
}

}  // namespace ge::test
