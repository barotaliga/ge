// The demo master, defined: the operator's list read, the head and the body judged, the log.
//
// ge:summary The demo master defined: the allow list, the checks, the caps, the log, the answer
// ge:keywords demo-master upload allow-list quota strikes uploads-log whole-demo
// ge:skill net
// ge:test tests/hub_upload_test.cpp
#include "hub/upload.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>

#include "core/json_write.hpp"
#include "mod/sha256.hpp"
#include "replay/stream.hpp"

namespace ge::hub {

namespace gn = ge::net;
namespace gr = ge::replay;

namespace {

std::vector<std::string_view> words(std::string_view line) {
  std::vector<std::string_view> out;
  size_t at = 0;
  while (at < line.size()) {
    while (at < line.size() && (line[at] == ' ' || line[at] == '\t')) at++;
    const size_t end = std::min(line.find_first_of(" \t", at), line.size());
    if (end > at) out.push_back(line.substr(at, end - at));
    at = end;
  }
  return out;
}

bool read_number(std::string_view text, int64_t& out) {
  const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), out);
  return ec == std::errc() && end == text.data() + text.size() && out > 0;
}

void log_line(const Uploads& u, int64_t now_s, std::string_view name, std::string_view address,
              const UploadVerdict& v) {
  if (u.log_path.empty()) return;
  std::ofstream f(u.log_path, std::ios::app);
  f << now_s << '\t' << (name.empty() ? "-" : name) << '\t' << address << '\t'
    << (v.claim.sha.empty() ? "-" : v.claim.sha) << '\t' << v.claim.size << '\t' << v.code << '\t'
    << v.what << '\n';
}

UploadVerdict refuse(int code, std::string what, std::string next, int retry_s = 0) {
  UploadVerdict v;
  v.code = code;
  v.what = std::move(what);
  v.next = std::move(next);
  v.retry_s = retry_s;
  return v;
}

void strike(Uploads& u, std::string_view address, int64_t now_s) {
  u.strikes[std::string(address)].push_back(now_s);
}

const char* reason(int code) {
  switch (code) {
    case 200:
      return "OK";
    case 201:
      return "Created";
    case 400:
      return "Bad Request";
    case 403:
      return "Forbidden";
    case 413:
      return "Content Too Large";
    case 422:
      return "Unprocessable Content";
    case 429:
      return "Too Many Requests";
    default:
      return "Service Unavailable";
  }
}

}  // namespace

bool load_upload_servers(const std::string& path, Uploads& out, std::string& error) {
  std::ifstream f(path);
  if (!f) {
    error = "cannot read the demo servers' list " + path + "; make it, one server a line: " +
            "<its key, 64 hex digits> <name> [uploads an hour] [megabytes a day]";
    return false;
  }
  std::vector<UploadServer> servers;
  std::string line;
  for (int n = 1; std::getline(f, line); n++) {
    std::string_view l = line;
    l = l.substr(0, l.find('#'));
    const std::vector<std::string_view> w = words(l);
    if (w.empty()) continue;
    const std::string where = path + ":" + std::to_string(n) + ": ";
    UploadServer s;
    std::string why;
    if (w.size() < 2 || w.size() > 4) {
      error = where + "a line is '<key> <name> [uploads an hour] [megabytes a day]'";
      return false;
    }
    if (!gn::key_from_hex(w[0], s.key, why)) {
      error = where + why + "; copy the key the server printed at its start";
      return false;
    }
    s.name = std::string(w[1]);
    int64_t n_hour = s.per_hour;
    if (w.size() > 2 && (!read_number(w[2], n_hour) || n_hour > 100000)) {
      error = where + "uploads an hour is a whole number from 1 to 100000";
      return false;
    }
    s.per_hour = static_cast<int>(n_hour);
    if (w.size() > 3 && !read_number(w[3], s.mb_per_day)) {
      error = where + "megabytes a day is a whole number above 0";
      return false;
    }
    servers.push_back(std::move(s));
  }
  out.servers = std::move(servers);
  return true;
}

UploadVerdict upload_head(Uploads& u, const Archive* a, std::string_view server_hex,
                          std::string_view claim_text, std::string_view signature_hex,
                          std::string_view address, int64_t now_s) {
  UploadVerdict v;
  const auto done = [&](UploadVerdict r) {
    r.claim = v.claim;
    r.name = v.name;
    u.stats.refused++;
    log_line(u, now_s, r.name, address, r);
    return r;
  };
  if (a == nullptr || a->dir.empty() || u.servers.empty())
    return done(refuse(503, "this hub takes no demos",
                       "ask its operator for --archive and --demo-servers, or send elsewhere"));
  std::deque<int64_t>& marks = u.strikes[std::string(address)];
  while (!marks.empty() && now_s - marks.front() > u.config.strike_window_s) marks.pop_front();
  if (static_cast<int>(marks.size()) >= u.config.strikes) {
    const int wait = static_cast<int>(u.config.strike_window_s - (now_s - marks.front())) + 1;
    return done(refuse(429, "too many failed signatures from this address",
                       "check the server's key and the hub's list, then wait", wait));
  }
  gn::Signature sig{};
  std::string why;
  if (!gn::upload_read(server_hex, claim_text, signature_hex, v.claim, sig, why)) {
    strike(u, address, now_s);
    return done(refuse(400, why, "send the upload as the server's demo master sender writes it"));
  }
  const auto who = std::find_if(u.servers.begin(), u.servers.end(),
                                [&](const UploadServer& s) { return s.key == v.claim.server; });
  if (who == u.servers.end()) {
    strike(u, address, now_s);
    return done(refuse(403, "this server's key is not on the hub's list",
                       "send the hub's operator the key the server printed at its start"));
  }
  v.name = who->name;
  if (!gn::upload_signed(v.claim, sig)) {
    strike(u, address, now_s);
    return done(refuse(403, "the signature does not hold",
                       "sign with the key in the server's server.key; the hub keeps the old one"));
  }
  if (v.claim.unix_s < now_s - gn::kUploadSkewS || v.claim.unix_s > now_s + gn::kUploadSkewS)
    return done(refuse(400, "the claim's time is more than five minutes from the hub's clock",
                       "set the server's clock (NTP) and send again"));
  if (v.claim.size > u.config.max_bytes)
    return done(refuse(413,
                       "the file is " + std::to_string(v.claim.size) +
                           " bytes; this hub takes at " + "most " +
                           std::to_string(u.config.max_bytes),
                       "lower sv_demo_maxsize, or ask the operator for a larger --upload-max-mb"));
  if (archive_find(*a, v.claim.sha) != nullptr) {
    v.code = 200;
    v.what = "already kept";
    v.next = "nothing: the hub has this file";
    u.stats.duplicates++;
    log_line(u, now_s, v.name, address, v);
    return v;
  }
  UploadUse& use = u.use[gn::key_to_hex(v.claim.server)];
  while (!use.times.empty() && now_s - use.times.front() >= 3600) use.times.pop_front();
  if (static_cast<int>(use.times.size()) >= who->per_hour)
    return done(refuse(
        429, "this server sent its " + std::to_string(who->per_hour) + " uploads for the hour",
        "wait; the sender tries again by itself",
        static_cast<int>(3600 - (now_s - use.times.front()))));
  const int64_t day = now_s / 86400;
  if (use.day != day) {
    use.day = day;
    use.day_bytes = 0;
  }
  if (use.day_bytes + v.claim.size > who->mb_per_day * 1000000)
    return done(refuse(
        429, "this server sent its " + std::to_string(who->mb_per_day) + " megabytes for the day",
        "wait for the next day (UTC); the sender tries again by itself",
        static_cast<int>((day + 1) * 86400 - now_s)));
  int& from = u.open_by_address[std::string(address)];
  if (u.open >= u.config.max_open || from >= u.config.max_open_address)
    return done(refuse(503, "the hub is taking as many uploads as it takes at once",
                       "try again in a moment", 30));
  use.times.push_back(now_s);
  use.day_bytes += v.claim.size;
  u.open++;
  from++;
  v.counted = true;
  v.code = 0;
  return v;
}

void upload_release(Uploads& u, const UploadVerdict& head, std::string_view address) {
  if (!head.counted) return;
  u.open = std::max(0, u.open - 1);
  const auto it = u.open_by_address.find(std::string(address));
  if (it != u.open_by_address.end() && --it->second <= 0) u.open_by_address.erase(it);
}

bool upload_whole(std::span<const uint8_t> bytes, std::string& error) {
  gr::StreamReader r;
  if (!gr::read_stream_header(bytes, r, error)) return false;
  size_t at = r.at;
  int64_t blocks = 0;
  for (;;) {
    gr::BlockPeek p;
    const int got = gr::peek_block(bytes, at, p, error);
    if (got == 1) {
      at += p.size;
      blocks++;
      continue;
    }
    if (got == 0 && at == bytes.size()) {
      error = "no trailer: the recording was not finished";
      return false;
    }
    if (got == 0) {
      error = "block " + std::to_string(blocks) + " is cut short at byte " + std::to_string(at);
      return false;
    }
    if (!error.empty()) {
      error.insert(0, "block " + std::to_string(blocks) + ": ");
      return false;
    }
    break;
  }
  const std::optional<gr::Trailer> t = gr::read_trailer(bytes);
  if (!t) {
    error = "no trailer: the recording was not finished";
    return false;
  }
  if (static_cast<int64_t>(t->index.size()) != blocks) {
    error = "the trailer lists " + std::to_string(t->index.size()) + " blocks, the file holds " +
            std::to_string(blocks);
    return false;
  }
  return true;
}

UploadVerdict upload_body(Uploads& u, Archive& a, const UploadVerdict& head,
                          std::span<const uint8_t> body, std::string_view address, int64_t now_s) {
  upload_release(u, head, address);
  UploadVerdict v = head;
  v.counted = false;
  const auto finish = [&](int code, std::string what, std::string next) {
    v.code = code;
    v.what = std::move(what);
    v.next = std::move(next);
    if (code == 201) {
      u.stats.kept++;
    } else if (code == 200) {
      u.stats.duplicates++;
    } else {
      u.stats.refused++;
    }
    log_line(u, now_s, v.name, address, v);
    return v;
  };
  if (static_cast<int64_t>(body.size()) != head.claim.size)
    return finish(400, "the body is not the claimed size", "send the whole file");
  if (mod::sha256_hex(body.data(), body.size()) != head.claim.sha)
    return finish(400, "the body's SHA-256 is not the claim's", "send the file the claim names");
  std::string why;
  if (!upload_whole(body, why))
    return finish(422, "not a whole demo: " + why, "send only finished recordings (.ged)");
  const AddResult r = archive_add(a, body, now_s, {}, why);
  if (r == AddResult::refused) return finish(422, "not a demo: " + why, "send a .ged recording");
  if (r == AddResult::duplicate) return finish(200, "already kept", "nothing: the hub has it");
  return finish(201, "kept", "nothing: the hub has it");
}

std::string upload_response(const UploadVerdict& v) {
  const std::string body = ge::core::json_obj({{"result", ge::core::json_str(v.what)},
                                               {"next", ge::core::json_str(v.next)},
                                               {"sha256", ge::core::json_str(v.claim.sha)}});
  std::string r = "HTTP/1.1 " + std::to_string(v.code) + " " + reason(v.code) + "\r\n";
  r += "Content-Type: application/json; charset=utf-8\r\nContent-Length: " +
       std::to_string(body.size()) + "\r\nCache-Control: no-store\r\n";
  if (v.retry_s > 0) r += "Retry-After: " + std::to_string(v.retry_s) + "\r\n";
  r += "Connection: close\r\n\r\n" + body;
  return r;
}

}  // namespace ge::hub
