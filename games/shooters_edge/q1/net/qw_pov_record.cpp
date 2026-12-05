// Every player's own client recording, written by the server (qw_pov_record.hpp).
//
// ge:summary Every player's own client recording, written live by the server from what it sent
// ge:keywords sv_demo_pov pov client-recording every-player per-player server-side
// ge:skill net shooter replay
// ge:test tests/shooters_edge_qw_pov_record_test.cpp
#include "shooters_edge/q1/net/qw_pov_record.hpp"

#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <utility>

#include "shooters_edge/q1/net/qw_server.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::net {

namespace {

// A player's name as a file takes it: letters and digits kept, one '_' for each run of others.
std::string file_letters(const std::string& name) {
  std::string out;
  for (const char ch : name) {
    const auto u = static_cast<unsigned char>(ch & 0x7f);  // the coloured half read as plain
    if ((u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '-') {
      out += static_cast<char>(u);
    } else if (!out.empty() && out.back() != '_') {
      out += '_';
    }
  }
  while (!out.empty() && out.back() == '_') out.pop_back();
  return out.empty() ? "player" : out;
}

// `<map>_<yyyymmdd-hhmmss>_<name>`, the date the server's clock's (left out without one).
std::string seat_name(const QwServer& s, const QwClient& c) {
  std::string out = s.game != nullptr && !s.game->map_name.empty() ? s.game->map_name : "map";
  if (const int64_t t = qw_unix_time(s); t > 0) {
    const std::time_t tt = static_cast<std::time_t>(t);
    std::tm tm{};
#if defined(_WIN32)
    gmtime_s(&tm, &tt);
#else
    gmtime_r(&tt, &tm);
#endif
    char when[32];
    std::strftime(when, sizeof when, "%Y%m%d-%H%M%S", &tm);
    out += '_';
    out += when;
  }
  return out + "_" + file_letters(c.name);
}

// The seat's file begun for the connection now on `slot` (a different one's file ended first).
PovSeat* seat_for(PovRecorder& r, const QwServer& s, int slot) {
  const QwClient& c = s.clients[slot];
  if (c.local || c.state == ConnState::free) return nullptr;
  PovSeat& seat = r.seats[slot];
  if (seat.on && seat.userid == c.userid) return &seat;
  if (seat.on) pov_end(r, slot);
  seat = PovSeat{};
  seat.on = true;
  seat.userid = c.userid;
  seat.name = seat_name(s, c);
  record_start(seat.rec, false, 0);
  return &seat;
}

// A record's time: the server's clock moved by `shift`, never before the seat's newest.
double record_time(PovSeat& seat, double now, double shift) {
  seat.last_time = std::max(seat.last_time, now + shift);
  return seat.last_time;
}

// The payload's messages as the client's reader walks them: false when one does not read (the
// rest is then one span, so nothing is lost).
bool split(const QwClient& c, std::span<const uint8_t> payload,
           std::vector<std::pair<size_t, size_t>>& out) {
  gn::Reader r = gn::make_reader(payload.data(), payload.size());
  WireCtx ctx;
  ctx.ext = c.ext;
  ctx.chunked = c.ext.has(ExtFamily::x, kXChunkedDl);
  std::vector<EntityState> scratch;
  const std::vector<EntityState> none;
  std::string error;
  while (gn::remaining(r) > 0) {
    const size_t from = r.at;
    const uint8_t id = r.data[r.at];
    bool ok = true;
    if (id == svc::packetentities || id == svc::deltapacketentities) {
      r.at++;
      if (id == svc::deltapacketentities) gn::read_u8(r);
      ok = read_packet_entities(r, nullptr, none, c.ext, scratch) && !r.bad;
    } else {
      SvcMsg m;
      ok = read_svc(r, m, ctx, error);
    }
    if (!ok) {
      out.emplace_back(from, payload.size());
      return false;
    }
    out.emplace_back(from, r.at);
  }
  return true;
}

}  // namespace

void qw_pov_open(QwServer& s, const std::string& folder, const std::string& demo_dir) {
  if (s.cfg.demo_pov == 0) return;
  s.pov_kept = std::make_shared<PovRecorder>();
  if (!folder.empty())
    s.pov_kept->dir = (std::filesystem::path(folder) / demo_dir / "pov").string();
  s.pov = s.pov_kept.get();
}

void pov_sent(PovRecorder& r, const QwServer& s, int slot, const uint8_t* packet, size_t n,
              std::span<const uint8_t> extra) {
  PovSeat* seat = seat_for(r, s, slot);
  if (seat == nullptr) return;
  const QwClient& c = s.clients[slot];
  // The header as an uncarried channel writes it: a carried link's compact one widened.
  uint8_t header[8];
  size_t at = kServerHeader;
  if (c.ch.carried) {
    at = 4;
    if (n < at) return;
    const bool reliable = (packet[1] & 0x80) != 0;
    const uint32_t seq = (c.ch.outgoing_sequence - 1) | (reliable ? 0x80000000u : 0u);
    const uint32_t ack =
        c.ch.incoming_sequence | (c.ch.incoming_reliable_sequence ? 0x80000000u : 0u);
    for (int i = 0; i < 4; i++) {
      header[i] = static_cast<uint8_t>(seq >> (8 * i));
      header[4 + i] = static_cast<uint8_t>(ack >> (8 * i));
    }
  } else {
    if (n < at) return;
    std::copy(packet, packet + at, header);
  }
  std::vector<uint8_t> payload(packet + at, packet + n);
  std::vector<std::pair<size_t, size_t>> messages;
  if (!split(c, payload, messages)) seat->unsplit++;
  if (!extra.empty()) {
    messages.emplace_back(payload.size(), payload.size() + extra.size());
    payload.insert(payload.end(), extra.begin(), extra.end());
  }
  record_packet(seat->rec, record_time(*seat, s.now, c.ping_s / 2), {header, 8}, payload, messages);
}

void pov_move(PovRecorder& r, const QwServer& s, int slot, const sh::MoveCmd (&cmds)[3],
              uint32_t sequence) {
  PovSeat* seat = seat_for(r, s, slot);
  if (seat == nullptr) return;
  const double t = record_time(*seat, s.now, -s.clients[slot].ping_s / 2);
  if (seat->last_move != 0 && sequence > seat->last_move + 1) {
    const uint32_t lost = sequence - seat->last_move - 1;
    // Beyond the two the packet repeats, the commands are not known: empty ones keep the count.
    for (uint32_t i = 2; i < lost; i++) {
      record_command(seat->rec, t, sh::MoveCmd{});
      seat->commands_unknown++;
    }
    for (uint32_t k = std::min<uint32_t>(lost, 2); k > 0; k--)
      record_command(seat->rec, t, cmds[2 - k]);
  }
  if (sequence <= seat->last_move) return;  // stale: its commands are in the file already
  record_command(seat->rec, t, cmds[2]);
  seat->last_move = sequence;
}

void pov_end(PovRecorder& r, int slot) {
  PovSeat& seat = r.seats[slot];
  if (!seat.on) return;
  record_stop(seat.rec);
  PovFile f;
  f.name = seat.name + ".qwd";
  f.slot = slot;
  f.packets = seat.rec.packets;
  f.commands = seat.rec.commands;
  f.commands_unknown = seat.commands_unknown;
  f.bytes = std::move(seat.rec.bytes);
  seat = PovSeat{};
  r.files++;
  r.bytes += static_cast<int64_t>(f.bytes.size());
  if (r.dir.empty()) {
    r.finished.push_back(std::move(f));
    return;
  }
  std::error_code ec;
  std::filesystem::create_directories(r.dir, ec);
  std::filesystem::path path = std::filesystem::path(r.dir) / f.name;
  for (int k = 2; std::filesystem::exists(path, ec); k++)  // a name taken: _2, _3, ...
    path = std::filesystem::path(r.dir) /
           (f.name.substr(0, f.name.size() - 4) + "_" + std::to_string(k) + ".qwd");
  std::ofstream out(path, std::ios::binary);
  out.write(reinterpret_cast<const char*>(f.bytes.data()),
            static_cast<std::streamsize>(f.bytes.size()));
  if (!out)
    r.errors.push_back(path.string() +
                       ": could not be written; check the folder's space and rights");
}

}  // namespace shooters_edge::net
