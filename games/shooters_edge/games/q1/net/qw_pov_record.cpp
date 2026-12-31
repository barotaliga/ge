// Every player's own client recording, written by the server (qw_pov_record.hpp).
//
// ge:summary Every player's own client recording, written live by the server from what it sent
// ge:keywords sv_demo_pov pov client-recording every-player per-player server-side
// ge:skill net shooter replay
// ge:test tests/shooters_edge_qw_pov_record_test.cpp
#include "shooters_edge/games/q1/net/qw_pov_record.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <utility>

#include "replay/demo_name.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace shooters_edge::net {

namespace {

// A player's name as plain letters: the coloured half read as the plain one, the rest kept for the
// template's own cleaning (replay/demo_name.hpp).
std::string plain_letters(const std::string& name) {
  std::string out;
  for (const char ch : name) {
    const auto u = static_cast<unsigned char>(ch & 0x7f);
    if (u >= ' ' && u < 0x7f) out += static_cast<char>(u);
  }
  return out;
}

// The file's name from `demo_name_pov` (r.name_template): when the connection began, the map, the
// sides as they stand now (the teams with teamplay on, else each player) and whose view it is.
std::string pov_stem(PovRecorder& r, const QwServer& s, const PovSeat& seat, int slot) {
  ge::replay::DemoNameFacts f;
  f.unix_s = seat.started_unix;
  f.utc_offset_s = seat.started_unix > 0 ? ge::replay::local_utc_offset(seat.started_unix) : 0;
  f.map = seat.map;
  f.game = "qw";
  f.pov = seat.player;
  f.teams = std::atoi(cp::info_get(s.serverinfo, "teamplay").c_str()) != 0;
  const auto add = [&f](const std::string& name, const std::string& team) {
    const std::string side = f.teams && !team.empty() ? team : name;
    for (ge::replay::DemoSide& d : f.sides)
      if (d.name == side) {
        d.players.push_back(name);
        return;
      }
    f.sides.push_back({side, {name}});
  };
  add(seat.player, seat.team);  // the seat itself, as it joined
  for (int i = 0; i < sh::kMaxClients; i++) {
    const QwClient& c = s.clients[i];
    if (i == slot || c.state == ConnState::free || c.spectator || c.name.empty()) continue;
    add(plain_letters(c.name), plain_letters(cp::info_get(c.userinfo, "team")));
  }
  const int64_t now = qw_unix_time(s);
  client::pov_add_left(f, r.left, seat.started_unix, now);
  if (!s.clients[slot].spectator) client::pov_left(r.left, seat.player, seat.team, now);
  const std::string tmpl =
      r.name_template.empty() ? std::string(ge::replay::kDemoNamePov) : r.name_template;
  return ge::replay::fill_demo_name(tmpl, f);
}

// The seat's file begun for the connection now on `slot` (a different one's file ended first).
PovSeat* seat_for(PovRecorder& r, const QwServer& s, int slot) {
  const QwClient& c = s.clients[slot];
  if (c.local || c.state == ConnState::free) return nullptr;
  PovSeat& seat = r.seats[slot];
  if (seat.on && seat.userid == c.userid) return &seat;
  if (seat.on) pov_end(r, s, slot);
  seat = PovSeat{};
  seat.on = true;
  seat.userid = c.userid;
  seat.started_unix = qw_unix_time(s);
  seat.map = s.game != nullptr ? s.game->map_name : "";
  seat.player = plain_letters(c.name);
  seat.team = plain_letters(cp::info_get(c.userinfo, "team"));
  seat.clocked = c.ext.has(ExtFamily::ge, kGeClock);
  record_start(seat.rec, false, 0);
  if (seat.started_unix > 0)
    seat.rec.start_line = ge::classic::recorded_start_line(seat.started_unix);
  return &seat;
}

// The whole number nearest `ref` whose low bits (`mask`, all ones) are `low`.
uint32_t widen(uint32_t ref, uint32_t low, uint32_t mask) {
  uint32_t diff = (low - ref) & mask;
  if (diff > mask / 2) diff -= mask + 1;  // behind `ref`: wraps below it
  return ref + diff;
}

void write_held(PovSeat& seat, const PovHeld& h, double time) {
  seat.last_time = std::max(seat.last_time, time);
  record_packet(seat.rec, time, {h.header, 8}, h.payload, h.messages);
}

// No clock came while the held packets piled up: they go at the server's estimate, and the seat
// writes as for a classic client from here on.
void give_up_clock(PovSeat& seat) {
  for (const PovHeld& h : seat.held) {
    write_held(seat, h, std::max(seat.last_time, h.estimate));
    seat.late++;
  }
  seat.held.clear();
  seat.clocked = false;
}

constexpr size_t kHeldMax = 512;  // packets held for a clock before it is given up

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

bool qw_pov_set(QwServer& s, bool on, const std::string& dir, const std::string& name_template) {
  if (!on) {
    if (s.pov != nullptr)  // each open file ended, kept for the demo master
      for (int j = 0; j < sh::kMaxClients; j++) pov_end(*s.pov, s, j);
    pov_attach(s, nullptr);
    return true;
  }
  if (!s.pov_kept) s.pov_kept = std::make_shared<PovRecorder>();
  s.pov_kept->name_template = name_template;
  s.pov_kept->dir = dir;
  pov_attach(s, s.pov_kept.get());
  return true;
}

namespace {

PovRecorder* recorder(const QwServer& s) {
  return s.pov != nullptr ? s.pov : s.pov_kept.get();  // off: the files it finished are still due
}

}  // namespace

bool qw_pov_take(QwServer* s, std::string& path) {
  PovRecorder* r = s != nullptr ? recorder(*s) : nullptr;
  return r != nullptr && client::demo_done_take(r->done, path);
}

void qw_pov_lines(QwServer& s, std::vector<std::string>& out) {
  PovRecorder* r = recorder(s);
  if (r == nullptr) return;
  for (std::string& line : r->errors) out.push_back(std::move(line));
  r->errors.clear();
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
  if (seat->clocked) {  // held until the client names it
    PovHeld h;
    h.seq =
        (header[0] | header[1] << 8 | header[2] << 16 | static_cast<uint32_t>(header[3]) << 24) &
        0x7fffffffu;
    std::copy(header, header + 8, h.header);
    h.payload = std::move(payload);
    h.messages = std::move(messages);
    h.estimate = s.now + c.ping_s / 2;
    seat->held.push_back(std::move(h));
    if (!seat->clock_seen && seat->held.size() > kHeldMax) give_up_clock(*seat);
    return;
  }
  record_packet(seat->rec, record_time(*seat, s.now, c.ping_s / 2), {header, 8}, payload, messages);
}

void pov_move(PovRecorder& r, const QwServer& s, int slot, const sh::MoveCmd (&cmds)[3],
              uint32_t sequence) {
  PovSeat* seat = seat_for(r, s, slot);
  if (seat == nullptr) return;
  if (seat->clocked) {  // kept by sequence until the client's clock names each command
    for (uint32_t k = 0; k < 3; k++) {
      const uint32_t q = sequence - 2 + k;
      if (sequence < 2 - k) continue;
      seat->cmd_of[q & 63] = cmds[k];
      seat->cmd_seq[q & 63] = q;
    }
    seat->newest_move = std::max(seat->newest_move, sequence);
    return;
  }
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

void pov_clock(PovRecorder& r, const QwServer& s, int slot, uint16_t first,
               std::span<const ClockNote> notes) {
  PovSeat* seat = seat_for(r, s, slot);
  if (seat == nullptr || !seat->clocked) return;
  seat->clock_seen = true;
  const uint32_t from = widen(seat->clock_next, first, 0xffff);
  for (size_t i = 0; i < notes.size(); i++) {
    const uint32_t number = from + static_cast<uint32_t>(i);
    if (static_cast<int32_t>(number - seat->clock_next) < 0) continue;  // had already
    seat->clock_next = number + 1;
    const ClockNote& n = notes[i];
    const double time = n.time;
    if (n.packet) {
      const uint32_t ref =
          seat->held.empty() ? s.clients[slot].ch.outgoing_sequence : seat->held.front().seq;
      const uint32_t seq = widen(ref, n.seq, 0x3fff);
      while (!seat->held.empty() && seat->held.front().seq < seq) {  // never came
        seat->held.pop_front();
        seat->lost++;
      }
      if (!seat->held.empty() && seat->held.front().seq == seq) {
        write_held(*seat, seat->held.front(), time);
        seat->held.pop_front();
      }
    } else {
      const uint32_t ref =
          seat->newest_move != 0 ? seat->newest_move : s.clients[slot].ch.incoming_sequence;
      const uint32_t seq = widen(ref, n.seq, 0x3fff);
      seat->last_time = std::max(seat->last_time, time);
      if (n.has_cmd) {  // its packets may all have been lost: the client sent its bytes again
        record_command(seat->rec, time, n.cmd);
      } else if (seat->cmd_seq[seq & 63] == seq) {
        record_command(seat->rec, time, seat->cmd_of[seq & 63]);
      } else {  // every packet that carried it was lost
        record_command(seat->rec, time, sh::MoveCmd{});
        seat->commands_unknown++;
      }
    }
  }
}

void pov_attach(QwServer& s, PovRecorder* r) {
  s.pov = r;
  if (s.cfg.offered[ExtFamily::ge] != 0)
    info_set(s.serverinfo, "*ge_ext",
             std::to_string(s.cfg.offered[ExtFamily::ge] | (r != nullptr ? kGeClock : 0u)),
             kServerInfoBytes);
}

void pov_end(PovRecorder& r, const QwServer& s, int slot) {
  PovSeat& seat = r.seats[slot];
  if (!seat.on) return;
  if (seat.clocked && !seat.clock_seen) give_up_clock(seat);
  seat.held.clear();  // never named: sent after the client's last word, never kept by it
  record_stop(seat.rec);
  PovFile f;
  f.name = pov_stem(r, s, seat, slot) + ".qwd";
  f.slot = slot;
  f.packets = seat.rec.packets;
  f.commands = seat.rec.commands;
  f.commands_unknown = seat.commands_unknown;
  f.lost = seat.lost;
  f.late = seat.late;
  f.clocked = seat.clock_seen;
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
  out.close();
  if (!out) {
    r.errors.push_back(path.string() +
                       ": could not be written; check the folder's space and rights");
    return;
  }
  if (std::string line; !client::demo_done_close(r.done, path.string(), line))
    r.errors.push_back(line);
}

}  // namespace shooters_edge::net
