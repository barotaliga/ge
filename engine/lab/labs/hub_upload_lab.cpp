// LAB `hub-upload`: the demo master (docs/hub.md § The demo master) over a night of a community's
// servers. A hundred servers, each with its own key on the hub's list, send their finished
// recordings; a few send the same file twice; and an attacker tries every way in: a key not on the
// list, a listed server's claim signed by another key, a claim replayed an hour later, a file over
// the cap, a body that is not the claimed file, a recording cut short, one with a damaged block,
// text that is not a recording, a hash that is a path, a flood past a server's hourly cap, and a
// signature guesser struck out. It answers whether every honest recording is kept once, every
// attack refused (and before its body when the head tells), and what the hub's checks cost; one
// real upload goes over loopback through the server's sender and the hub's HTTP (measured).
//
// ge:summary Lab: a hundred servers' demos and every attack through the demo master; costs timed
// ge:keywords lab hub demo-master upload attack forged replay quota signature loopback
// ge:skill net labs
// ge:test tests/hub_upload_test.cpp tests/server_demo_master_test.cpp
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "hub/http.hpp"
#include "hub/upload.hpp"
#include "lab/lab.hpp"
#include "mod/sha256.hpp"
#include "replay/stream.hpp"
#include "server/demo_master.hpp"

namespace {

namespace gl = ge::lab;
namespace gh = ge::hub;
namespace gn = ge::net;
namespace gr = ge::replay;
namespace fs = std::filesystem;

constexpr int64_t kNow = 1796500000;

uint64_t mix(uint64_t x) {
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
  return x ^ (x >> 31);
}

gn::SignKeys keys_of(uint64_t n) {
  gn::Key seed{};
  for (size_t i = 0; i < seed.size(); i++) seed[i] = static_cast<uint8_t>(mix(n * 32 + i));
  return gn::sign_keys(seed);
}

// A finished recording of `seconds`, a block every 10 s (or cut short: no trailer).
std::vector<uint8_t> recording(uint64_t r, int seconds, bool finished = true) {
  gr::StreamHeader h;
  h.game = "shooters_edge";
  h.meta = {{"map", "tower"}, {"mode", "4on4"}, {"start", std::to_string(kNow - seconds)}};
  h.tracks = {{1, gr::TrackKind::messages, gr::TrackCodec::zstd, "messages"}};
  std::vector<uint8_t> out;
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  for (int s = 0; s < seconds; s += 10) {
    std::vector<uint8_t> chunk(256);
    for (size_t b = 0; b < chunk.size(); b++)
      chunk[b] = static_cast<uint8_t>(mix(r + static_cast<uint64_t>(s) * 256 + b));
    gr::stream_add(w, 1, int64_t{s} * 1000, chunk);
    gr::stream_end_block(w, s % 30 == 0);
  }
  if (finished) gr::stream_finish(w, {{"duration_ms", std::to_string(int64_t{seconds} * 1000)}});
  return out;
}

std::string value(const std::string& headers, const std::string& name) {
  const size_t at = headers.find(name + ": ");
  if (at == std::string::npos) return {};
  const size_t from = at + name.size() + 2;
  return headers.substr(from, headers.find("\r\n", from) - from);
}

struct Sent {
  gh::UploadVerdict head, done;
  bool body_read = false;
};

// One upload through the hub's two checks: the head, then (when it lets the body in) the body.
Sent send(gh::Uploads& u, gh::Archive& a, const gn::SignKeys& signer, const gn::Key& claimed,
          std::span<const uint8_t> body, int64_t claim_s, const std::string& claim_sha,
          int64_t claim_size, const std::string& from) {
  gn::UploadClaim c{claimed, claim_s, claim_size, claim_sha};
  const std::string h = gn::upload_headers(c, signer);
  Sent s;
  s.head = gh::upload_head(u, &a, value(h, "X-Ge-Server"), value(h, "X-Ge-Claim"),
                           value(h, "X-Ge-Signature"), from, kNow);
  s.done = s.head;
  if (s.head.code == 0) {
    s.body_read = true;
    s.done = gh::upload_body(u, a, s.head, body, from, kNow);
  }
  return s;
}

Sent send_file(gh::Uploads& u, gh::Archive& a, const gn::SignKeys& k,
               const std::vector<uint8_t>& bytes, const std::string& from, int64_t when = kNow) {
  return send(u, a, k, k.pub, bytes, when, ge::mod::sha256_hex(bytes.data(), bytes.size()),
              static_cast<int64_t>(bytes.size()), from);
}

void run(gl::Lab& lab) {
  const int servers = std::stoi(lab.arg("servers"));
  const int per_server = std::stoi(lab.arg("matches"));
  std::error_code ec;
  const fs::path dir = fs::temp_directory_path(ec) / "ge-hub-upload-lab";
  fs::remove_all(dir, ec);
  gh::Archive a;
  std::string error;
  if (!gh::archive_open(a, (dir / "archive").string(), error)) {
    lab.fail("the archive did not open: " + error, "next: check the temporary folder");
    return;
  }
  gh::Uploads u;
  std::vector<gn::SignKeys> keys;
  for (int i = 0; i < servers; i++) {
    keys.push_back(keys_of(static_cast<uint64_t>(i) + 1));
    u.servers.push_back({keys.back().pub, "server-" + std::to_string(i + 1), 60, 4096});
  }

  // The night: every server's matches, every tenth sent twice (a restart resends its outbox).
  int honest = 0, kept_first = 0, resent = 0, resent_answered_from_head = 0;
  double head_us = 0, body_us = 0;
  for (int s = 0; s < servers; s++) {
    for (int m = 0; m < per_server; m++) {
      const uint64_t r = mix(static_cast<uint64_t>(s) * 1000 + static_cast<uint64_t>(m));
      const std::vector<uint8_t> file = recording(r, 300 + static_cast<int>(r % 900));
      const std::string from = "198.51.100." + std::to_string(s % 250 + 1);
      const auto t0 = std::chrono::steady_clock::now();
      const Sent got = send_file(u, a, keys[static_cast<size_t>(s)], file, from);
      const auto t1 = std::chrono::steady_clock::now();
      honest++;
      if (got.done.code == 201) kept_first++;
      body_us += std::chrono::duration<double, std::micro>(t1 - t0).count();
      if (m % 10 == 0) {
        resent++;
        const auto t2 = std::chrono::steady_clock::now();
        const Sent again = send_file(u, a, keys[static_cast<size_t>(s)], file, from);
        head_us += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t2)
                       .count();
        if (again.done.code == 200 && !again.body_read) resent_answered_from_head++;
      }
    }
  }
  lab.metric("servers", servers, "servers");
  lab.metric("recordings_sent", honest, "files");
  lab.metric("recordings_kept", kept_first, "demos");
  lab.metric("resent_answered_from_head", resent_answered_from_head, "files");
  lab.metric("archive_demos", static_cast<double>(a.rows.size()), "demos");
  lab.metric("archive_size", static_cast<double>(a.bytes) / 1e6, "MB");
  if (kept_first != honest || static_cast<int>(a.rows.size()) != honest)
    lab.fail("the hub kept " + std::to_string(kept_first) + " of " + std::to_string(honest) +
                 " honest recordings",
             "next: read the refusals in uploads.log (engine/hub/upload.cpp)");
  if (resent_answered_from_head != resent)
    lab.fail("a recording sent again had its body read",
             "next: upload_head must answer a kept hash before the body");

  // Every way in an attacker tries, each with what the hub must answer and whether the body may
  // be read at all.
  const gn::SignKeys stranger = keys_of(999999);
  const gn::SignKeys& victim = keys[0];
  const std::vector<uint8_t> good = recording(77, 600);
  const std::string good_sha = ge::mod::sha256_hex(good.data(), good.size());
  struct Attack {
    std::string name;
    int want;
    bool body_allowed;
    Sent got;
  };
  std::vector<Attack> attacks;
  const auto add = [&](std::string name, int want, bool body_allowed, Sent got) {
    attacks.push_back({std::move(name), want, body_allowed, std::move(got)});
  };
  add("a key not on the list", 403, false, send_file(u, a, stranger, good, "192.0.2.10"));
  add("a listed server's claim, another key's signature", 403, false,
      send(u, a, stranger, victim.pub, good, kNow, good_sha, static_cast<int64_t>(good.size()),
           "192.0.2.11"));
  add("a claim replayed an hour later", 400, false,
      send_file(u, a, victim, good, "192.0.2.12", kNow - 3600));
  u.config.max_bytes = 1 << 20;
  add("a file over the hub's cap", 413, false,
      send(u, a, victim, victim.pub, good, kNow, good_sha, int64_t{1} << 24, "192.0.2.13"));
  u.config.max_bytes = int64_t{64} << 20;
  {
    std::vector<uint8_t> other = recording(78, 600);
    other.resize(good.size());
    add("a body that is not the claimed file", 400, true,
        send(u, a, victim, victim.pub, other, kNow, good_sha, static_cast<int64_t>(good.size()),
             "192.0.2.14"));
  }
  add("a recording cut short (no trailer)", 422, true,
      send_file(u, a, victim, recording(79, 600, false), "192.0.2.15"));
  {
    std::vector<uint8_t> damaged = recording(80, 600);
    damaged[damaged.size() / 2] ^= 0x40;
    add("a damaged block", 422, true, send_file(u, a, victim, damaged, "192.0.2.16"));
  }
  {
    const std::string text = "#!/bin/sh\nrm -rf /\n";
    const std::vector<uint8_t> script(text.begin(), text.end());
    add("text that is not a recording", 422, true, send_file(u, a, victim, script, "192.0.2.17"));
  }
  {
    gn::UploadClaim c{victim.pub, kNow, 10, "../../../../etc/passwd"};
    const std::string h = gn::upload_headers(c, victim);
    Sent s;
    s.head = gh::upload_head(u, &a, value(h, "X-Ge-Server"), value(h, "X-Ge-Claim"),
                             value(h, "X-Ge-Signature"), "192.0.2.18", kNow);
    s.done = s.head;
    add("a path where the hash goes", 400, false, s);
  }
  {
    gh::Uploads flood_u = u;  // its own hub, so the flood's first five stay out of the night's
    flood_u.servers[1].per_hour = 5;
    gh::Archive flood_a;
    gh::archive_open(flood_a, (dir / "flood").string(), error);
    Sent last;
    for (int i = 0; i < 6; i++)
      last = send_file(flood_u, flood_a, keys[1], recording(900 + static_cast<uint64_t>(i), 60),
                       "192.0.2.19");
    add("a flood past a server's hourly cap", 429, false, last);
  }
  {
    Sent last;
    for (int i = 0; i < 11; i++) last = send_file(u, a, keys_of(5000 + i), good, "192.0.2.20");
    add("a signature guesser, the 11th try", 429, false, last);
  }
  gl::LabTable t{"EVERY WAY IN", {"attempt", "answer", "wanted", "body read", "kept"}, {}};
  for (const Attack& at : attacks) {
    const int code = at.got.done.code;
    t.rows.push_back({at.name, std::to_string(code) + " " + at.got.done.what,
                      std::to_string(at.want), at.got.body_read ? "yes" : "no",
                      code == 201 ? "KEPT" : "no"});
    if (code != at.want)
      lab.fail(
          "'" + at.name + "' answered " + std::to_string(code) + ", not " + std::to_string(at.want),
          "next: read upload_head and upload_body's order of checks (engine/hub/upload.cpp)");
    if (at.got.body_read && !at.body_allowed)
      lab.fail("'" + at.name + "' had its body read",
               "next: refuse it from the head, before the body (upload_head)");
  }
  lab.table(t);
  lab.metric("attacks", static_cast<double>(attacks.size()), "attempts");
  lab.metric("archive_demos_after_attacks", static_cast<double>(a.rows.size()), "demos");
  if (static_cast<int>(a.rows.size()) != honest)
    lab.fail("an attack added a demo", "next: find the row that says KEPT");

  gl::LabTable costs{"WHAT THE CHECKS COST", {"check", "us"}, {}};
  costs.rows.push_back({"head + body + keep, per recording",
                        std::to_string(static_cast<int64_t>(body_us / honest))});
  costs.rows.push_back({"head alone (a file already kept)",
                        std::to_string(static_cast<int64_t>(head_us / std::max(resent, 1)))});
  lab.table(costs, gl::Det::measured);

  // One real upload over loopback: the server's sender to the hub's HTTP.
  gh::HttpServer http;
  if (!gh::http_open(http, gn::loopback_v4(0), error)) {
    lab.note("no loopback TCP socket here: the real upload is not made (" + error + ")");
    fs::remove_all(dir, ec);
    return;
  }
  gh::Archive live;
  gh::Uploads live_u;
  gh::archive_open(live, (dir / "live").string(), error);
  http.archive = &live;
  http.store = &live;
  http.uploads = &live_u;
  gh::HubSpec spec;
  spec.game = "Shooter's Edge";
  gh::Poller none;
  ge::server::DemoMaster m;
  std::vector<std::string> lines;
  ge::server::demo_master_set(m, gn::to_string(http.listener.local), dir / "server", lines);
  live_u.servers.push_back({m.keys.pub, "loopback", 60, 4096});
  const std::vector<uint8_t> big = recording(4242, 6 * 3600);  // a long night's recording
  {
    std::ofstream(dir / "match.ged", std::ios::binary)
        .write(reinterpret_cast<const char*>(big.data()), static_cast<std::streamsize>(big.size()));
  }
  ge::server::demo_master_add(m, dir / "match.ged", lines);
  const auto t0 = std::chrono::steady_clock::now();
  double now_s = 0;
  for (int i = 0; i < 2000000 && m.sent == 0; i++) {
    now_s += 0.0001;
    ge::server::demo_master_update(m, now_s, kNow, lines);
    http.unix_s = kNow;
    gh::http_update(http, none, spec, static_cast<int64_t>(now_s * 1e6));
    if (!m.sending && m.fetch.state != gn::HttpState::idle && m.sent == 0) break;  // refused
  }
  const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  lab.metric("loopback_upload_kept", m.sent == 1 && live.rows.size() == 1 ? 1 : 0, "bool");
  lab.metric("loopback_upload_size", static_cast<double>(big.size()) / 1e6, "MB");
  lab.metric("loopback_upload_seconds", s, "s", gl::Det::measured);
  if (m.sent != 1 || live.rows.size() != 1)
    lab.fail("the loopback upload was not kept (" + std::to_string(m.fetch.status) + " " +
                 m.fetch.error + ")",
             "next: run tests/server_demo_master_test.cpp");
  gh::http_close(http);
  fs::remove_all(dir, ec);
}

const gl::LabSpec kSpec{
    "hub-upload",
    gl::LabKind::sim,
    "engine",
    "engine/hub (the demo master)",
    "net",
    "Does the demo master keep every honest server's recordings once, refuse every attack (before "
    "its body when the head tells), and check a recording in a few milliseconds?",
    {
        {"servers", "100", "servers on the hub's list, each with its own key"},
        {"matches", "10", "recordings each server sends over the night"},
    },
    "--servers=20 --matches=3",
    run,
};
GE_LAB(kSpec);

}  // namespace
