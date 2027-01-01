// The hub's HTTP, defined: the request head parsed, responses and events written, the server loop.
//
// ge:summary The hub's HTTP defined: the head parsed, responses and events written, the loop
// ge:keywords hub http parse response sse event loop accept close
// ge:skill net
// ge:test tests/hub_http_test.cpp
#include "hub/http.hpp"

#include <algorithm>
#include <filesystem>
#include <limits>
#include <utility>

#include "core/json_write.hpp"
#include "hub/account_page.hpp"
#include "hub/busy_strip.hpp"
#include "hub/content.hpp"
#include "hub/games.hpp"
#include "hub/lock.hpp"
#include "hub/pages.hpp"
#include "hub/skin.hpp"
#include "hub/stats_page.hpp"
#include "net/demo_upload.hpp"
#include "web/lock.hpp"

namespace ge::hub {

namespace gn = ge::net;

namespace {

std::string lower_ascii(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

const char* reason(int code) {
  switch (code) {
    case 200:
      return "OK";
    case 202:
      return "Accepted";
    case 204:
      return "No Content";
    case 206:
      return "Partial Content";
    case 304:
      return "Not Modified";
    case 401:
      return "Unauthorized";
    case 403:
      return "Forbidden";
    case 307:
      return "Temporary Redirect";
    case 400:
      return "Bad Request";
    case 404:
      return "Not Found";
    case 405:
      return "Method Not Allowed";
    case 413:
      return "Content Too Large";
    case 416:
      return "Range Not Satisfiable";
    case 431:
      return "Request Header Fields Too Large";
    case 503:
      return "Service Unavailable";
    default:
      return "Error";
  }
}

constexpr size_t kFeedPiece = size_t{64} * 1024;  // an answer goes to the stream this much at once

// As much of the answer's bytes as the stream's backlog takes now (a viewer's file or a pack is
// megabytes: the rest goes as the client reads it, over the next updates).
void feed(HttpConn& c) {
  for (;;) {
    while (c.out_at < c.out.size()) {
      const size_t n = std::min(kFeedPiece, c.out.size() - c.out_at);
      if (!gn::tcp_send_bytes(c.stream, reinterpret_cast<const uint8_t*>(c.out.data() + c.out_at),
                              n))
        return;
      c.out_at += n;
    }
    c.out.clear();
    c.out_at = 0;
    if (c.file_left <= 0) return;
    // A film's next piece: read only once the last has gone, so a film takes this much memory.
    c.out.resize(static_cast<size_t>(std::min<int64_t>(kFeedPiece, c.file_left)));
    if (!c.file.read(c.out.data(), static_cast<std::streamsize>(c.out.size()))) {
      c.out.clear();  // cut shorter since the answer's head said its length
      c.file_left = 0;
      c.stream.closed = true;
      return;
    }
    c.file_left -= static_cast<int64_t>(c.out.size());
    if (c.file_left == 0) c.file.close();
  }
}

void send(HttpConn& c, const std::string& bytes) {
  c.out += bytes;
  feed(c);
}

// An answer whose body lies in a file (Answer::file); false when the file cannot be opened.
bool send_file(HttpConn& c, const Answer& a, bool head_only) {
  if (!head_only) {
    c.file.open(std::filesystem::path(std::u8string(a.file.begin(), a.file.end())),
                std::ios::binary);
    if (!c.file.seekg(a.file_at)) return false;
    c.file_left = a.file_size;
  }
  send(c, http_response(a, head_only));
  return true;
}

// A forwarded address, written with or without its port.
bool forwarded_address(std::string_view text, gn::Address& out) {
  return gn::parse_address(text, out) || gn::parse_address(std::string(text) + ":0", out) ||
         gn::parse_address("[" + std::string(text) + "]:0", out);
}

// Who sent it, as a throttle counts them (net::host_key: no port, which a sender changes at will):
// the operator's proxy's word for it when the hub sits behind one on this machine.
std::string sender(const HttpConn& c, const HttpRequest& req) {
  gn::Address a = c.stream.peer;
  if (loopback(a) && !req.forwarded_for.empty() && !forwarded_address(req.forwarded_for, a))
    return req.forwarded_for;
  return gn::host_key(a);
}

// Whose keys are counted (lock.hpp): "" for this machine itself, and so for a proxy on it that
// does not say who asked.
std::string counted_sender(const HttpConn& c, const HttpRequest& req) {
  return loopback(c.stream.peer) && req.forwarded_for.empty() ? std::string() : sender(c, req);
}

// The address the nearest proxies vouch for in an `X-Forwarded-For`: each adds the one it was
// asked from at the end, so what stands before is the sender's own word. The last public one, the
// operator's own machines passed over; the last when none is public.
std::string forwarded_sender(std::string_view list) {
  std::string last;
  while (!list.empty()) {
    const size_t comma = list.rfind(',');
    std::string_view one = comma == std::string_view::npos ? list : list.substr(comma + 1);
    list = comma == std::string_view::npos ? std::string_view() : list.substr(0, comma);
    while (!one.empty() && one.front() == ' ') one.remove_prefix(1);
    while (!one.empty() && one.back() == ' ') one.remove_suffix(1);
    if (one.empty()) continue;
    gn::Address a;
    const bool read = forwarded_address(one, a);
    if (last.empty()) last = std::string(one);
    if (!read || !gn::private_host(a)) return std::string(one);
  }
  return last;
}

// A demo master's upload (upload.hpp): the head judged once, then the body read as it comes, then
// judged and kept. True while it is still coming.
bool upload_step(HttpServer& s, HttpConn& c, const HttpRequest& req, int64_t now_us) {
  if (!c.uploading) {
    c.from = sender(c, req);
    if (s.uploads == nullptr) {
      UploadVerdict v;
      v.code = 503;
      v.what = "this hub takes no demos";
      v.next = "ask its operator for --archive and --demo-servers, or send elsewhere";
      send(c, upload_response(v));
      return false;
    }
    UploadVerdict v = upload_head(*s.uploads, s.store, req.upload_server, req.upload_claim,
                                  req.upload_signature, c.from, s.unix_s);
    if (v.code == 0 && static_cast<int64_t>(req.content_length) != v.claim.size) {
      upload_release(*s.uploads, v, c.from);
      v.code = 400;
      v.what = "Content-Length is not the claim's size";
      v.next = "send the whole file the claim names";
    }
    if (v.code != 0) {
      send(c, upload_response(v));
      return false;
    }
    c.uploading = true;
    c.upload = std::move(v);
    c.last_byte_us = now_us;
    if (req.expect_continue) send(c, "HTTP/1.1 100 Continue\r\n\r\n");
  }
  const size_t want = req.head_size + static_cast<size_t>(c.upload.claim.size);
  if (c.in.size() < want) return true;
  const std::span<const uint8_t> body(reinterpret_cast<const uint8_t*>(c.in.data()) + req.head_size,
                                      static_cast<size_t>(c.upload.claim.size));
  const UploadVerdict v = upload_body(*s.uploads, *s.store, c.upload, body, c.from, s.unix_s);
  c.uploading = false;
  c.in.clear();
  c.in.shrink_to_fit();
  send(c, upload_response(v));
  return false;
}

// Where the content the lock names lies.
std::string kept_in(const HttpServer& s) {
  Site site;
  site.archive = s.archive;
  site.free_dir = s.free_dir;
  return content_dir(site);
}

// What the request's answer draws from.
Site site_of(const HttpServer& s, const HttpRequest& req) {
  return {s.archive,         s.unix_s,   req.host,      s.viewer_dir, req.gzip,
          s.stills,          s.relays,   s.relay_demos, s.games,      s.finer,
          s.lock != nullptr, s.free_dir, req.have,      s.picks,      s.content};
}

// A page that draws gives its ticket to itself, asked for its head alone (web/unlock.hpp).
void give_ticket(const HttpServer& s, const HttpRequest& req, Answer& a) {
  const size_t from = a.body.find(web::kDrawsFrom);
  if (req.method == "HEAD" && req.same_origin && from != std::string::npos)
    a.ticket = s.lock->ticket(std::string_view(a.body).substr(from + web::kDrawsFrom.size(), 64),
                              s.unix_s);
}

bool drained(const HttpConn& c) {
  return c.file_left <= 0 && c.out_at >= c.out.size() && c.stream.out_head >= c.stream.out.size();
}

}  // namespace

HttpParse http_parse(std::string_view data, HttpRequest& out) {
  const size_t end = data.find("\r\n\r\n");
  if (end == std::string_view::npos) {
    return data.size() > kMaxRequest ? HttpParse::too_big : HttpParse::more;
  }
  if (end + 4 > kMaxRequest) return HttpParse::too_big;
  const std::string_view line = data.substr(0, data.find("\r\n"));
  const size_t a = line.find(' ');
  const size_t b = a == std::string_view::npos ? a : line.find(' ', a + 1);
  if (b == std::string_view::npos) return HttpParse::bad;
  out.method = std::string(line.substr(0, a));
  out.target = std::string(line.substr(a + 1, b - a - 1));
  out.version = std::string(line.substr(b + 1));
  out.head_size = end + 4;
  if (out.target.empty() || out.target[0] != '/' || out.version.rfind("HTTP/1.", 0) != 0) {
    return HttpParse::bad;
  }
  out.host.clear();
  out.content_length = 0;
  out.forwarded_https = false;
  out.forwarded_for.clear();
  out.gzip = false;
  out.upload_server.clear();
  out.upload_claim.clear();
  out.upload_signature.clear();
  out.expect_continue = false;
  out.cookies.clear();
  out.visitor.clear();
  out.ticket.clear();
  out.have.clear();
  out.range.clear();
  out.if_range.clear();
  out.same_origin = false;
  const std::string_view head = data.substr(0, end);
  for (size_t at = head.find("\r\n"); at != std::string_view::npos && at < head.size();) {
    const size_t from = at + 2;
    const size_t eol = std::min(head.find("\r\n", from), head.size());
    const std::string_view h = head.substr(from, eol - from);
    if (h.size() > 5 && (h[0] == 'H' || h[0] == 'h') &&
        (h.substr(1, 4) == "ost:" || h.substr(1, 4) == "OST:")) {
      std::string_view v = h.substr(5);
      while (!v.empty() && v.front() == ' ') v.remove_prefix(1);
      while (!v.empty() && v.back() == ' ') v.remove_suffix(1);
      out.host = std::string(v);
    }
    if (const size_t colon = h.find(':'); colon != std::string_view::npos) {
      // The Account page's posts: the body's length, and what the operator's proxy says.
      std::string name(h.substr(0, colon));
      for (char& ch : name) ch = static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
      std::string_view v = h.substr(colon + 1);
      while (!v.empty() && v.front() == ' ') v.remove_prefix(1);
      while (!v.empty() && v.back() == ' ') v.remove_suffix(1);
      if (name == "content-length") {
        // Counted in 64 bits and capped at 2^40 or what size_t holds, whichever is less (a
        // 32-bit build), so a long run of digits never wraps.
        constexpr uint64_t kMost =
            std::min<uint64_t>(uint64_t{1} << 40, (std::numeric_limits<size_t>::max)() / 10 - 9);
        uint64_t n = 0;
        for (const char ch : v) {
          if (ch < '0' || ch > '9' || n > kMost) return HttpParse::bad;
          n = n * 10 + static_cast<uint64_t>(ch - '0');
        }
        out.content_length = static_cast<size_t>(n);
      } else if (name == "expect") {
        out.expect_continue = lower_ascii(v) == "100-continue";
      } else if (name == "cookie") {
        out.cookies = std::string(v);
      } else if (name == web::kVisitHeader) {
        out.visitor = std::string(v);
      } else if (name == web::kTicketHeader) {
        out.ticket = std::string(v);
      } else if (name == "if-none-match") {
        out.have = std::string(v);
      } else if (name == "range") {
        out.range = std::string(v);
      } else if (name == "if-range") {
        out.if_range = std::string(v);
      } else if (name == "sec-fetch-site") {
        out.same_origin = v == "same-origin";
      } else if (name == "x-ge-server") {
        out.upload_server = std::string(v);
      } else if (name == "x-ge-claim") {
        out.upload_claim = std::string(v);
      } else if (name == "x-ge-signature") {
        out.upload_signature = std::string(v);
      } else if (name == "x-forwarded-proto") {
        out.forwarded_https = v == "https" || v == "HTTPS";
      } else if (name == "x-forwarded-for") {
        out.forwarded_for = forwarded_sender(v);
      }
    }
    if (h.size() > 16 && lower_ascii(h.substr(0, 16)) == "accept-encoding:" &&
        lower_ascii(h.substr(16)).find("gzip") != std::string::npos) {
      out.gzip = true;
    }
    at = eol;
  }
  return HttpParse::ok;
}

std::string http_response(const Answer& a, bool head_only) {
  std::string r = "HTTP/1.1 " + std::to_string(a.code) + " " + reason(a.code) + "\r\n";
  const bool text = a.type.rfind("text/", 0) == 0 || a.type == "application/json";
  r += "Content-Type: " + a.type + (text ? "; charset=utf-8\r\n" : "\r\n");
  const int64_t length = a.file.empty() ? static_cast<int64_t>(a.body.size()) : a.file_size;
  if (a.code != 204 && a.code != 304) r += "Content-Length: " + std::to_string(length) + "\r\n";
  if (a.ranges) r += "Accept-Ranges: bytes\r\n";
  if (!a.content_range.empty()) r += "Content-Range: " + a.content_range + "\r\n";
  if (!a.encoding.empty()) r += "Content-Encoding: " + a.encoding + "\r\nVary: Accept-Encoding\r\n";
  if (a.whole > 0) r += "X-Ge-Size: " + std::to_string(a.whole) + "\r\n";
  if (!a.etag.empty()) r += "ETag: " + a.etag + "\r\n";
  r += !a.etag.empty()   ? std::string("Cache-Control: no-cache\r\n")
       : a.max_age_s > 0 ? "Cache-Control: public, max-age=" + std::to_string(a.max_age_s) + "\r\n"
                         : std::string("Cache-Control: no-store\r\n");
  if (a.vary_cookie) r += "Vary: Cookie\r\n";
  if (!a.cookie.empty()) r += "Set-Cookie: " + a.cookie + "\r\n";
  if (!a.ticket.empty()) r += "X-Ge-Ticket: " + a.ticket + "\r\n";
  if (!a.own_page) r += "Access-Control-Allow-Origin: *\r\n";
  r += "Connection: close\r\n\r\n";
  if (!head_only) r += a.body;
  return r;
}

std::string http_redirect(std::string_view location) {
  return "HTTP/1.1 307 Temporary Redirect\r\nLocation: " + std::string(location) +
         "\r\nContent-Length: 0\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
}

std::string local_host(std::string_view host) {
  for (const std::string_view any : {"0.0.0.0", "[::]", "[::0]"}) {
    if (host.substr(0, any.size()) != any) continue;
    const std::string_view rest = host.substr(any.size());
    if (rest.empty() || rest.front() == ':') return "localhost" + std::string(rest);
  }
  return {};
}

void name_own_machine(Answer& page, std::string_view host) {
  if (page.type != "text/html") return;
  host = host.substr(0, host.find(':'));
  const bool plain = std::all_of(host.begin(), host.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' ||
           c == '-';
  });
  if (host.empty() || !plain || host == "localhost" || host.substr(0, 4) == "127.") return;
  constexpr std::string_view kOwn = "127.0.0.1:";
  for (const std::string_view before : {"://join/", "://spectate/", "<code>", "--join=https://"}) {
    const std::string from = std::string(before) + std::string(kOwn);
    const std::string to = std::string(before) + std::string(host) + ":";
    for (size_t at = page.body.find(from); at != std::string::npos;
         at = page.body.find(from, at + to.size()))
      page.body.replace(at, from.size(), to);
  }
}

std::string http_error(int code, std::string_view what, std::string_view next) {
  Answer a;
  a.code = code;
  a.body =
      ge::core::json_obj({{"error", ge::core::json_str(what)}, {"next", ge::core::json_str(next)}});
  return http_response(a, false);
}

std::string sse_head() {
  return "HTTP/1.1 200 OK\r\nContent-Type: text/event-stream; charset=utf-8\r\n"
         "Cache-Control: no-store\r\nAccess-Control-Allow-Origin: *\r\nConnection: "
         "keep-alive\r\n\r\n";
}

std::string sse_event(std::string_view name, std::string_view data, uint64_t id) {
  std::string e = "id: " + std::to_string(id) + "\nevent: " + std::string(name) + "\n";
  size_t at = 0;
  while (at <= data.size()) {  // one data line per line of the payload
    const size_t nl = data.find('\n', at);
    e +=
        "data: " + std::string(data.substr(at, nl == std::string_view::npos ? nl : nl - at)) + "\n";
    if (nl == std::string_view::npos) break;
    at = nl + 1;
  }
  return e + "\n";
}

bool http_open(HttpServer& s, const gn::Address& bind, std::string& error) {
  std::string why;
  if (!gn::tcp_listen(s.listener, bind, &why)) {
    error = "the hub cannot listen for HTTP on " + gn::to_string(bind) + ": " + why +
            "; next: pass another --http port, or stop what holds this one";
    return false;
  }
  return true;
}

void http_close(HttpServer& s) {
  for (HttpConn& c : s.conns) gn::tcp_close(c.stream);
  s.conns.clear();
  carry_close(s.carry);
  gn::tcp_close_listener(s.listener);
}

namespace {
int open_films(const HttpServer& s) {
  int n = 0;
  for (const HttpConn& c : s.conns) n += c.file_left > 0 ? 1 : 0;
  return n;
}
int open_streams(const HttpServer& s) {
  int n = 0;
  for (const HttpConn& c : s.conns) n += c.events ? 1 : 0;
  return n;
}
}  // namespace

void http_update(HttpServer& s, const Poller& p, const HubSpec& spec, int64_t now_us) {
  for (;;) {
    HttpConn c;
    if (!gn::tcp_accept(s.listener, c.stream)) break;
    s.stats.accepted++;
    if (static_cast<int>(s.conns.size()) >= kMaxConnections) {
      s.stats.refused++;
      send(c, http_error(503, "the hub has too many open connections", "try again in a moment"));
      gn::tcp_pump(c.stream);
      gn::tcp_close(c.stream);
      continue;
    }
    c.opened_us = c.gone_us = now_us;
    s.conns.push_back(std::move(c));
  }

  for (HttpConn& c : s.conns) {
    gn::tcp_pump(c.stream);
    feed(c);
    std::vector<uint8_t> bytes;
    if (gn::tcp_take_bytes(c.stream, bytes) > 0 && !c.answered && !c.events) {
      c.in.append(reinterpret_cast<const char*>(bytes.data()), bytes.size());
      c.last_byte_us = now_us;
    }
    if (!c.answered && !c.events) {
      HttpRequest req;
      const HttpParse r = http_parse(c.in, req);
      if (r == HttpParse::more) {
        if (now_us - c.opened_us > kRequestTimeoutUs) c.stream.closed = true;
        continue;
      }
      const bool post = r == HttpParse::ok && req.method == "POST";
      if (post && target_path(req.target) == gn::kUploadPath) {
        if (upload_step(s, c, req, now_us)) {
          if (now_us - c.last_byte_us > kUploadStallUs) c.stream.closed = true;
          continue;  // the body is still coming
        }
        c.answered = true;
        s.stats.answered++;
        gn::tcp_pump(c.stream);
        continue;
      }
      if (post && req.content_length <= kMaxForm &&
          c.in.size() < req.head_size + req.content_length) {
        if (now_us - c.opened_us > kRequestTimeoutUs) c.stream.closed = true;
        continue;  // the form's body is still coming
      }
      c.answered = true;
      if (r == HttpParse::ok && s.games != nullptr)
        req.target = remembered_target(*s.games, req.target, req.cookies);
      const std::string path = r == HttpParse::ok ? target_path(req.target) : std::string();
      const bool account_path = path == "/account" || path.rfind("/account/", 0) == 0;
      if (r == HttpParse::ok && account_path && req.content_length <= kMaxForm) {
        AccountAsk ask;
        ask.method = req.method;
        ask.path = path;
        if (post) ask.body = c.in.substr(req.head_size, req.content_length);
        const bool local = loopback(c.stream.peer);
        ask.secure = local || req.forwarded_https;
        ask.from = sender(c, req);
        ask.unix_us = s.unix_s * 1000000;
        Answer a;
        account_answer(spec, s.accounts, ask, a);
        dress_page(a, p, spec, s.stills, req.target);
        show_busy(a, shown_jobs());
        if (!ask.body.empty()) ge::net::wipe(c.in.data(), c.in.size());  // the form held secrets
        s.stats.answered++;
        send(c, http_response(a, req.method == "HEAD"));
        gn::tcp_pump(c.stream);
        continue;
      }
      if (r != HttpParse::ok) {
        s.stats.errors++;
        send(c, r == HttpParse::too_big
                    ? http_error(431, "the request's head is over 8 KB", "send a shorter request")
                    : http_error(400, "the request line is not 'GET /path HTTP/1.1'",
                                 "send a GET for / or a path under /v1"));
      } else if (post && account_path) {
        s.stats.errors++;
        send(c, http_error(413, "a form is at most 2 KB", "send a shorter form"));
      } else if (req.method != "GET" && req.method != "HEAD") {
        s.stats.errors++;
        send(c, http_error(405, "the hub answers GET and HEAD, and POST to /account and /v1/upload",
                           "send a GET"));
      } else if (const std::string to = local_host(req.host); !to.empty()) {
        s.stats.answered++;  // the same page on a host the browser counts as secure
        send(c, http_redirect("http://" + to + req.target));
      } else if (path.rfind(kLivePath, 0) == 0 && req.method == "GET") {
        const std::span<const uint8_t> asked(reinterpret_cast<const uint8_t*>(c.in.data()),
                                             c.in.size());
        Answer no;
        if (carry_take(s.carry, p, c.stream, {req.target, asked, counted_sender(c, req)}, now_us,
                       no)) {
          c.stream.closed = true;  // the stream is the carry's now: this place is free
          s.stats.streams++;
          continue;
        }
        s.stats.errors++;
        send(c, http_response(no, false));
      } else if (Answer busy; busy_answer(path, shown_jobs(), busy)) {
        s.stats.answered++;
        send(c, http_response(busy, req.method == "HEAD"));
      } else if (Answer rs; results_answer(spec, s.results, req.target, s.unix_s, rs, s.stills)) {
        s.stats.answered++;
        if (s.games != nullptr) switch_on(rs, *s.games, p, spec, req.target, s.stills);
        dress_page(rs, p, spec, s.stills, req.target);
        show_busy(rs, shown_jobs());
        send(c, http_response(rs, req.method == "HEAD"));
      } else if (Answer st; stats_answer(spec, s.accounts, req.target, s.unix_s, st, s.archive)) {
        s.stats.answered++;
        dress_page(st, p, spec, s.stills, req.target);
        show_busy(st, shown_jobs());
        send(c, http_response(st, req.method == "HEAD"));
      } else if (Answer film;
                 movies_answer(spec, s.movies, req.target, {req.range, req.if_range, req.have},
                               site_of(s, req), film)) {
        // No look of a game's and no game switch: a film is of none.
        const bool head_only = req.method == "HEAD";
        if (s.lock != nullptr) give_ticket(s, req, film);
        show_busy(film, shown_jobs());
        if (!film.file.empty() && !head_only && open_films(s) >= kMaxFilms) {
          s.stats.refused++;
          send(c, http_error(503, "the hub is sending as many films as it can",
                             "try again in a moment"));
        } else if (film.file.empty()) {
          s.stats.answered++;
          send(c, http_response(film, head_only));
        } else if (send_file(c, film, head_only)) {
          s.stats.answered++;
        } else {
          s.stats.errors++;
          send(c, http_error(404, "the film's file cannot be read", "see GET /v1/movies"));
        }
      } else if (Answer own; s.own && s.own(req.target, now_us, own)) {
        s.stats.answered++;
        name_own_machine(own, req.host);
        dress_page(own, p, spec, s.stills, req.target);
        show_busy(own, shown_jobs());
        send(c, http_response(own, req.method == "HEAD"));
      } else if (Answer key;
                 s.lock != nullptr &&
                 s.lock->answer(path,
                                {req.visitor, req.same_origin, req.ticket, counted_sender(c, req)},
                                kept_in(s), s.unix_s, key)) {
        s.stats.answered++;
        send(c, http_response(key, req.method == "HEAD"));
      } else {
        Answer a = hub_answer(p, spec, req.target, now_us, site_of(s, req));
        if (s.lock != nullptr) {
          s.lock->lock(a);
          give_ticket(s, req, a);
        }
        name_own_machine(a, req.host);
        dress_page(a, p, spec, s.stills, req.target);
        show_busy(a, shown_jobs());
        if (a.events && a.code == 200 && open_streams(s) >= kMaxEventStreams) {
          s.stats.refused++;
          send(c, http_error(503, "the hub has too many event streams open",
                             "ask /v1/servers/{address} again every few seconds instead"));
        } else if (a.events && a.code == 200) {
          const HubNode* n = poller_find(p, a.node);
          c.answered = false;
          c.events = true;
          c.node = a.node;
          c.sent_changes = n ? n->changes : 0;
          c.sent_us = now_us;
          s.stats.streams++;
          send(c, sse_head());
          send(c, sse_event("status", a.body, ++c.event_id));
          s.stats.events++;
        } else {
          s.stats.answered++;
          send(c, http_response(a, req.method == "HEAD"));
        }
      }
      gn::tcp_pump(c.stream);
      continue;
    }
    if (c.events) {
      const HubNode* n = poller_find(p, c.node);
      if (!n) {
        send(c, sse_event("gone", "{}", ++c.event_id));
        c.events = false;
        c.answered = true;
      } else if (n->changes != c.sent_changes) {
        send(c, sse_event("status", node_json(spec, *n, now_us, s.relays), ++c.event_id));
        c.sent_changes = n->changes;
        c.sent_us = now_us;
        s.stats.events++;
      } else if (now_us - c.sent_us >= kEventPingUs) {
        send(c, ": ping\n\n");
        c.sent_us = now_us;
      }
      gn::tcp_pump(c.stream);
    }
  }

  carry_update(s.carry, now_us);
  for (HttpConn& c : s.conns) {  // an upload whose sender went away frees its place
    if (c.uploading && c.stream.closed && s.uploads != nullptr) {
      upload_release(*s.uploads, c.upload, c.from);
      c.uploading = false;
    }
  }
  // One that stopped reading does not keep its place, nor an event stream's backlog grow, for good.
  for (HttpConn& c : s.conns) {
    if (c.stream.sent != c.gone || drained(c)) {
      c.gone = c.stream.sent;
      c.gone_us = now_us;
    } else if (now_us - c.gone_us > kReadStallUs) {
      c.stream.closed = true;
    }
  }
  s.conns.erase(std::remove_if(s.conns.begin(), s.conns.end(),
                               [](HttpConn& c) {
                                 const bool done = c.stream.closed || (c.answered && drained(c));
                                 if (done) gn::tcp_close(c.stream);
                                 return done;
                               }),
                s.conns.end());
}

}  // namespace ge::hub
