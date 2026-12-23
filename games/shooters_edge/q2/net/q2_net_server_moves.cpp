// Quake II's net server, what a client sends (q2_net_server.hpp): its round trips, its
// userinfo, the frames it acknowledged, its moves into the rules, and its messages read.
//
// ge:summary Quake II's net server: a client's moves, userinfo, acknowledged frames and messages
// ge:keywords q2-server move userinfo clc-move read-messages lag
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/q2/net/q2_net_server_internal.hpp"

namespace shooters_edge::net {

using namespace detail::q2_net_server;

namespace detail::q2_net_server {

void take_trip(Q2NetServer& s, int slot, double trip) {
  Q2NetClient& c = s.clients[slot];
  c.trips[c.trip_count++ % 16] = trip;
  const int n = c.trip_count < 16 ? c.trip_count : 16;
  double sum = 0, least = c.trips[0];
  for (int i = 0; i < n; i++) {
    sum += c.trips[i];
    least = c.trips[i] < least ? c.trips[i] : least;
  }
  const double shown = s.cfg.ping_method == 0 ? 0 : s.cfg.ping_method == 1 ? sum / n : least;
  c.ping_ms = static_cast<int>(ge::core::num::round(shown * 1000));
  (**s.rules).clients[slot].ping_ms = c.ping_ms;
}

// One packet's messages from client `slot`; its moves onto `packets`.
// A client's new user info (whole, or 36's change applied): the strict rule, the name, the bans,
// what the rules are told. False when the client was dropped.
bool take_userinfo(Q2NetServer& s, int slot, std::string info) {
  Q2NetClient& c = s.clients[slot];
  const auto dropped = [&](const char* why) {
    drop_told(s, slot, why, Told::dropped);
    return false;
  };
  const std::string was = info_get(c.userinfo, "rate");
  const std::string before = c.userinfo;
  c.userinfo = std::move(info);
  // The strict rule (shooters_edge/classic/protocol/info.hpp); a name with nothing to show keeps
  // the one the server has.
  if (c.userinfo.size() >= 512) return dropped("oversize userinfo");
  if (c.userinfo.empty()) return dropped("empty userinfo");
  if (!info_strict(c.userinfo)) return dropped("malformed userinfo");
  if (!shown_name(info_get(c.userinfo, "name"))) {
    if (c.name.empty()) return dropped("malformed name");
    if (!info_set(c.userinfo, "name", c.name) || c.userinfo.size() >= 512)
      return dropped("oversize userinfo");
    q2_net_print(s, slot, "You can't have an empty name.\n");
    stuff(c, "set name \"" + c.name + "\"\n");
  }
  if (judge_userinfo(s, slot)) return false;  // a user info ban that kicks (server/settingban.hpp)
  const bool rewound = sh::antilag_wanted(info_get(c.userinfo, "cl_antilag"));
  if (s.cfg.antilag > 0 && c.stage == Q2Slot::active &&
      rewound != sh::antilag_wanted(info_get(before, "cl_antilag")))
    q2_net_print(s, slot, sh::antilag_told(rewound));      // his own shots rewound or not
  if (c.stage == Q2Slot::active && s.native == nullptr) {  // what changed, to the rules
    std::vector<std::pair<std::string, std::string>> pairs;
    ge::classic::protocol::info_pairs(c.userinfo, pairs);
    for (const auto& [k, v] : pairs)
      if (k != "name" && k != "*ge_ext" && info_get(before, k) != v) s.rules->user_info(slot, k, v);
  }
  c.rate = rate_of(s, c.userinfo, c.address);
  if (c.stage == Q2Slot::active && info_get(c.userinfo, "rate") != was) rate_check(s, slot);
  std::string name = cut_name(info_get(c.userinfo, "name"));
  // A player in the game renamed past sv_namelimit keeps the old name (server/names.hpp).
  const bool renamed = !name.empty() && name != c.name && c.stage == Q2Slot::active;
  if (renamed && !ge::server::rename_allowed(c.renames, s.now, s.cfg.names)) {
    info_set(c.userinfo, "name", c.name);
    q2_net_print(s, slot, ge::server::kRenameRefusal);
    name = c.name;
  }
  if (!name.empty() && s.name_rule != nullptr)
    s.name_rule(s.hook_ctx, slot, name, c.stage != Q2Slot::active);
  if (!name.empty() && name != c.name) {
    const std::string old = c.name;
    c.name = name;
    if (c.stage == Q2Slot::active) {
      s.rules->user_info(slot, "name", name);
      std::string line = old;
      line += " [" + gn::to_string(c.address) + "] renamed ";
      note(s, line + name);
      if (ge::server::rename_told(s.cfg.names, !c.spectator))
        for (int k = 0; k < sh::kMaxClients; k++)
          if (q2_told(s, k)) q2_net_print(s, k, ge::server::rename_notice(old, name));
    }
  }
  return true;
}

// The frame a later protocol's move says the client read: the lag's numbers, the ping, a whole
// frame asked for too often (sv_nodelta 0). False when the client was dropped.
bool took_frame(Q2NetServer& s, int slot, int32_t frame) {
  Q2NetClient& c = s.clients[slot];
  const bool sent = frame > 0 && c.sent_frame[frame & 63] == frame;
  if (frame > c.acked && sent) c.frames_acked++;
  c.acked = frame;
  if (sent) {
    c.ping_s = s.now - c.sent_at[frame & 63];
    take_trip(s, slot, c.ping_s);
  }
  if (frame <= 0 && ++c.nodelta > kNoDeltaMost && !s.cfg.allow_nodelta) {
    drop(s, slot, "too many nodelta frames");
    return false;
  }
  c.moves++;
  return true;
}

// One command of a later protocol's client handed to the rules as a packet of its own (its own
// sequence), so a batch of any length runs whole and in order.
void run_command(Q2NetServer& s, int slot, const Q2Cmd& cmd, std::vector<sh::Packet>& packets) {
  Q2NetClient& c = s.clients[slot];
  sh::Packet p;
  p.client = slot;
  p.sequence = ++c.run_sequence;
  sh::MoveCmd m = move_cmd(cmd);
  if (s.move_hook != nullptr) s.move_hook(s.move_ctx, slot, m);
  for (sh::MoveCmd& k : p.cmds) k = m;
  packets.push_back(p);
  c.last_run = cmd;
  c.last_cmd = ge::classic::q2_command(m);
  c.last_cmd_at = s.now;
  c.cmds_run++;
  c.scale_ms += cmd.msec;
  const int msec[3] = {0, 0, cmd.msec};
  ge::server::skew_packet(c.skew, s.now, p.sequence, msec);
  ge::server::idle_move(c.idle, s.now, c.last_cmd.buttons, c.last_cmd.forward, c.last_cmd.side,
                        c.last_cmd.up);
}

// A move through the node (q2_native_ents.hpp), handed to the rules as protocol 34's packet with
// the two before it, under its classic packet's sequence.
void take_native_move(Q2NetServer& s, int slot, const Q2NativeMove& m,
                      std::vector<sh::Packet>& packets) {
  Q2NetClient& c = s.clients[slot];
  if (c.stage != Q2Slot::active) return;
  if (!c.native_moves) {
    c.native_moves = true;
    c.moved_before[0] = c.moved_before[1] = m.cmd;
  }
  const Q2Cmd cmds[3] = {c.moved_before[0], c.moved_before[1], m.cmd};
  c.moved_before[0] = c.moved_before[1];
  c.moved_before[1] = m.cmd;
  c.moved = m.sequence;
  if (!took_frame(s, slot, m.frame)) return;
  c.cmds_run++;
  c.scale_ms += m.cmd.msec;
  sh::Packet p;
  p.client = slot;
  p.sequence = m.sequence;
  for (int k = 0; k < 3; k++) {
    p.cmds[k] = move_cmd(cmds[k]);
    if (s.move_hook != nullptr) s.move_hook(s.move_ctx, slot, p.cmds[k]);
  }
  packets.push_back(p);
  c.last_cmd = ge::classic::q2_command(p.cmds[2]);
  c.last_cmd_at = s.now;
  const int msec[3] = {cmds[0].msec, cmds[1].msec, cmds[2].msec};
  ge::server::skew_packet(c.skew, s.now, m.sequence, msec);
  ge::server::idle_move(c.idle, s.now, c.last_cmd.buttons, c.last_cmd.forward, c.last_cmd.side,
                        c.last_cmd.up);
}

// 36's user info change (clc 12, its id read): a key and a value, again while the next byte is 12,
// each set (an empty value takes the key out), then the whole user info judged as a new one.
bool userinfo_delta(Q2NetServer& s, int slot, gn::Reader& r) {
  Q2NetClient& c = s.clients[slot];
  std::string info = c.userinfo;
  for (bool first = true; first || (gn::remaining(r) > 0 && r.data[r.at] == kClcUserInfoDelta);
       first = false) {
    if (!first) read_byte(r);
    const std::string key = read_string(r), value = read_string(r);
    if (r.bad) {
      drop_told(s, slot, "read past end of message", Told::dropped);
      return false;
    }
    const char* refused = key.size() >= 64     ? "oversize userinfo key"
                          : value.size() >= 64 ? "oversize userinfo value"
                                               : nullptr;
    if (refused == nullptr && value.empty()) {
      info_remove(info, key);
    } else if (refused == nullptr && !info_set(info, key, value)) {
      refused = "malformed userinfo";
    }
    if (refused != nullptr) {
      drop_told(s, slot, refused, Told::dropped);
      return false;
    }
  }
  return take_userinfo(s, slot, std::move(info));
}

void read_messages(Q2NetServer& s, int slot, const uint8_t* data, size_t size,
                   std::vector<sh::Packet>& packets) {
  Q2NetClient& c = s.clients[slot];
  gn::Reader r = gn::make_reader(data, size);
  int commands = 0;
  bool moved = false;
  while (gn::remaining(r) > 0 && q2_held(c)) {
    const int id = read_byte(r);
    if (id == kClcNop) continue;
    const bool later = c.protocol != kQ2NetProtocol;
    const int low = id & 0x1F;
    if (later && id == kClcSetting) {  // a client setting: kept as sent, an unknown index ignored
      const int index = read_short(r), value = read_short(r);
      if (index >= 0 && index < kQ2Settings) c.asked[index] = static_cast<int16_t>(value);
      continue;
    }
    if (c.protocol == kQ2Protocol36 && id == kClcUserInfoDelta) {
      if (!userinfo_delta(s, slot, r)) return;
      continue;
    }
    if (c.protocol == kQ2Protocol36 && (low == kClcMoveNoDelta || low == kClcMoveBatched)) {
      if (moved) return drop_told(s, slot, "multiple clc_move commands in packet", Told::dropped);
      moved = true;
      Q2Batch b;
      std::string reason;
      if (!read_q2_batch(r, static_cast<uint8_t>(id), b, reason))
        return drop_told(s, slot, reason, Told::dropped);
      if (c.stage != Q2Slot::active) {
        c.acked = -1;
        continue;
      }
      if (!took_frame(s, slot, b.frame)) return;
      // The frames a loss covers (all their commands, oldest first), the last command again for
      // each packet lost past them, then the newest frame.
      const int extra = static_cast<int>(b.frames.size()) - 1;
      const int lost = static_cast<int>(c.ch.last_drop);
      if (lost > extra) c.frame_flags |= 4;
      if (lost < 20) {
        for (int k = extra; k < lost; k++) run_command(s, slot, c.last_run, packets);
        for (int f = std::max(0, extra - lost); f < extra; f++)
          for (const Q2Cmd& cmd : b.frames[size_t(f)]) run_command(s, slot, cmd, packets);
      }
      for (const Q2Cmd& cmd : b.frames.back()) run_command(s, slot, cmd, packets);
      continue;
    }
    if (id == kClcMove) {
      if (moved) {
        if (later) return drop_told(s, slot, "multiple clc_move commands in packet", Told::dropped);
        return;  // one move a packet: the rest is ignored
      }
      moved = true;
      Q2Move m;
      const bool read = later ? read_q2_move_ext(r, c.protocol, c.minor, m)
                              : read_q2_move(r, c.ch.incoming_sequence, m);
      if (!read) return drop(s, slot, "a cut move");
      if (c.native_moves) continue;  // his moves come through the node: each is run once
      if (c.stage != Q2Slot::active) {
        c.acked = -1;
        continue;
      }
      if (later) {  // the commands one by one: the last again past two lost, then those held
        if (!took_frame(s, slot, m.frame)) return;
        const int lost = static_cast<int>(c.ch.last_drop);
        if (lost > 2) c.frame_flags |= 4;
        if (lost < 20) {
          for (int k = 2; k < lost; k++) run_command(s, slot, c.last_run, packets);
          for (int k = 2 - std::min(lost, 2); k < 2; k++) run_command(s, slot, m.cmds[k], packets);
        }
        run_command(s, slot, m.cmds[2], packets);
        continue;
      }
      if (m.frame > c.acked && m.frame > 0 && c.sent_frame[m.frame & 63] == m.frame)
        c.frames_acked++;  // the lag's loss toward the client
      c.acked = m.frame;
      if (m.frame > 0 && c.sent_frame[m.frame & 63] == m.frame) {
        c.ping_s = s.now - c.sent_at[m.frame & 63];
        take_trip(s, slot, c.ping_s);
      }
      if (m.frame <= 0 && ++c.nodelta > kNoDeltaMost && !s.cfg.allow_nodelta)
        return drop(s, slot, "too many nodelta frames");
      if (s.cfg.verify_checksum && !m.checksum_ok) {
        c.bad_checksums++;
        return;
      }
      c.moves++;
      // The moves run: the newest, and one a lost packet held for each lost (two at most).
      c.cmds_run += 1 + std::min<uint32_t>(c.ch.last_drop, 2);
      c.scale_ms += m.cmds[2].msec;
      sh::Packet p;
      p.client = slot;
      p.sequence = c.ch.incoming_sequence;
      for (int k = 0; k < 3; k++) {
        p.cmds[k] = move_cmd(m.cmds[k]);
        if (s.move_hook != nullptr) s.move_hook(s.move_ctx, slot, p.cmds[k]);
      }
      packets.push_back(p);
      c.last_cmd = ge::classic::q2_command(p.cmds[2]);  // as the rules run it
      c.last_cmd_at = s.now;
      const int msec[3] = {m.cmds[0].msec, m.cmds[1].msec, m.cmds[2].msec};
      ge::server::skew_packet(c.skew, s.now, c.ch.incoming_sequence, msec);
      ge::server::idle_move(c.idle, s.now, c.last_cmd.buttons, c.last_cmd.forward, c.last_cmd.side,
                            c.last_cmd.up);
    } else if (id == kClcUserInfo) {
      if (!take_userinfo(s, slot, read_string(r))) return;
    } else if (id == kClcStringCmd) {
      const std::string line = read_string(r);
      if (line.size() >= 1024) return drop_told(s, slot, "oversize stringcmd", Told::dropped);
      if (++commands <= kStringCmdsPerPacket) string_command(s, slot, line);
    } else if (id == kClcGeVoice) {
      int gen = 0, seq = 0;
      std::vector<uint8_t> frames;
      if (!read_voice_up(r, gen, seq, frames)) return drop(s, slot, "a voice message cut short");
      relay_voice(s, slot, gen, seq, frames);
    } else if (later) {
      return drop_told(s, slot, "unknown command byte", Told::dropped);
    } else {
      return drop(s, slot, "a message " + std::to_string(id) + " it does not know");
    }
    if (r.bad) {
      if (later) return drop_told(s, slot, "read past end of message", Told::dropped);
      return drop(s, slot, "a message cut short");
    }
  }
}

// THE LAG's numbers, once a host tick: the round trip sampled and the move rate made every 10 s,
// the time scale every 16 s.
void lag_tick(const Q2NetServer& s, Q2NetClient& c) {
  if (c.stage != Q2Slot::active) return;
  if (c.ping_ms > 0) {
    c.rtt_min = std::min(c.rtt_min, c.ping_ms);
    c.rtt_max = std::max(c.rtt_max, c.ping_ms);
  }
  if (c.rtt_next < 0) c.rtt_next = s.now + 10;
  if (s.now >= c.rtt_next) {
    c.rtt_sum += c.ping_ms;
    c.rtt_samples++;
    c.move_fps = static_cast<int>((c.cmds_run - c.cmds_counted) / 10);
    c.cmds_counted = c.cmds_run;
    c.rtt_next += 10;
  }
  if (c.scale_from < 0) {
    c.scale_from = s.now;
    c.scale_ms = 0;
  } else if (s.now - c.scale_from >= 16) {
    c.scale = static_cast<double>(c.scale_ms) / ((s.now - c.scale_from) * 1000.0);
    c.scale_from = s.now;
    c.scale_ms = 0;
  }
}

// The slot a packet is from: a held one first, then a zombie (whose packets are read for their
// acknowledgements alone), so a client that connects again from the same port is its new slot.
// Protocol 34's qport is a word after the header; 35's and 36's a byte, or none when it is 0 (the
// client then known by its port). The client at the packet's very address wins over one known by
// its qport alone, so two programs on one host that chose the same qport keep their own slots; a
// qport alone still finds a client whose router moved its port.
int find_client(const Q2NetServer& s, const gn::Address& from, const uint8_t* data, size_t size) {
  int zombie = -1, moved = -1, moved_zombie = -1;
  for (int i = 0; i < sh::kMaxClients; i++) {
    const Q2NetClient& c = s.clients[i];
    if (c.stage == Q2Slot::free || c.stage == Q2Slot::dummy || !gn::same_host(c.address, from))
      continue;
    const bool same_port = c.address.port == from.port;
    bool match = same_port;  // no qport: known by its port
    if (c.ch.carried) {      // through the node: its carried address alone, the header has no qport
      match = c.address == from;
    } else if (c.protocol == kQ2NetProtocol) {
      uint16_t qport = 0;
      match = peek_qport(data, size, qport) && qport == c.qport;
    } else if (c.ch.qport_bytes == 1) {
      match = size > 8 && data[8] == (c.qport & 0xFFu);
    }
    if (!match) continue;
    if (same_port) {
      if (q2_held(c)) return i;
      if (zombie < 0) zombie = i;
    } else if (q2_held(c)) {
      if (moved < 0) moved = i;
    } else if (moved_zombie < 0) {
      moved_zombie = i;
    }
  }
  if (moved >= 0) return moved;
  return zombie >= 0 ? zombie : moved_zombie;
}

int64_t frame_of(const Q2NetServer& s) {
  return s.native != nullptr ? s.native->frame_number : s.game->frame_number;
}

// Every item taken and coming back (the rules' world's `back_in`) onto `rel` for a client that
// agreed it: once when taken and again whenever its time moves (svc 119: entity, model, skin as
// shorts and a byte, the origin in eighths of a unit, the yaw as a short angle, the milliseconds
// until it shows as a long).
void write_items_back(const Q2NetServer& s, Q2NetClient& c, std::vector<uint8_t>& rel,
                      std::vector<size_t>& ends) {
  if (s.rules == nullptr) return;
  const sv::RulesCommon& g = **s.rules;
  const sv::RulesWorld& w = g.world;
  const int n = std::min(w.entity_count, static_cast<int>(w.entities.size()));
  if (c.back_told.size() < static_cast<size_t>(n)) c.back_told.resize(static_cast<size_t>(n), -1);
  const auto put16 = [&](int v) {
    rel.push_back(static_cast<uint8_t>(v & 255));
    rel.push_back(static_cast<uint8_t>((v >> 8) & 255));
  };
  const auto eighths = [](float v) {
    const double q = ge::core::num::round(static_cast<double>(v) * 8);
    return static_cast<int>(std::clamp(q, -32768.0, 32767.0));
  };
  for (int e = sh::kMaxClients + 1; e < n; e++) {
    const sv::WorldEntity& r = w.entities[static_cast<size_t>(e)];
    double& told = c.back_told[static_cast<size_t>(e)];
    if (!(r.back_in > 0) || r.back_model <= 0) {
      told = -1;
      continue;
    }
    const double due = w.time + static_cast<double>(r.back_in);
    if (told >= 0 && std::abs(told - due) < 0.05) continue;
    told = due;
    rel.push_back(kSvcGeBack);
    put16(e);
    put16(r.back_model);
    rel.push_back(static_cast<uint8_t>(r.skin & 255));
    put16(eighths(r.origin.x));
    put16(eighths(r.origin.y));
    put16(eighths(r.origin.z));
    put16(static_cast<int>(ge::core::num::round(static_cast<double>(r.angles.y) * 65536 / 360)));
    const double ms = std::min(static_cast<double>(r.back_in) * 1000 + 0.5, 2.0e9);
    const auto v = static_cast<uint32_t>(ms);
    for (int k = 0; k < 4; k++) rel.push_back(static_cast<uint8_t>((v >> (8 * k)) & 255));
    ends.push_back(rel.size());
  }
}

}  // namespace detail::q2_net_server

std::vector<uint8_t> q2_scores_message(const Q2NetServer& s) {
  std::vector<uint8_t> out(1, 0);
  if (s.game == nullptr) return out;
  for (int k = 0; k < sh::kMaxClients; k++) {
    const Q2NetClient& c = s.clients[k];
    if (c.stage != Q2Slot::active || c.spectator) continue;
    const auto frags = static_cast<int16_t>(s.game->players[size_t(k)].frags);
    out.push_back(static_cast<uint8_t>(k));
    out.push_back(static_cast<uint8_t>(static_cast<uint16_t>(frags) & 255));
    out.push_back(static_cast<uint8_t>(static_cast<uint16_t>(frags) >> 8));
    out[0]++;
  }
  return out;
}

std::vector<uint8_t> q2_arsenal_message(const sv::SqBody& body) {
  std::vector<uint8_t> out;
  out.reserve(5 + 2 * (sv::kSqAmmoKinds - 1));
  static_assert(sv::kSqWeaponCount <= 64, "the arsenal's mask holds 64 weapon rows");
  static_assert(sv::kSqAmmoKinds < kArsenalMoreRows, "the kinds' count leaves its top bit free");
  uint64_t held = 0;
  for (int w = 0; w < sv::kSqWeaponCount; w++)
    if (sv::sq_holds(body, w)) held |= uint64_t{1} << w;
  // The rows past 32 (another game's weapons worn) go after the ammunition, told by the top bit
  // of the kinds' count, so a body that holds none of them is written as it always was.
  const auto more = static_cast<uint32_t>(held >> 32);
  for (int k = 0; k < 4; k++) out.push_back(static_cast<uint8_t>(held >> (8 * k)));
  out.push_back(static_cast<uint8_t>(sv::kSqAmmoKinds | (more != 0 ? kArsenalMoreRows : 0)));
  for (int k = 1; k < sv::kSqAmmoKinds; k++) {
    const int n = std::clamp(body.ammo[k], 0, 32767);
    out.push_back(static_cast<uint8_t>(n & 255));
    out.push_back(static_cast<uint8_t>(n >> 8));
  }
  if (more != 0)
    for (int k = 0; k < 4; k++) out.push_back(static_cast<uint8_t>(more >> (8 * k)));
  return out;
}

}  // namespace shooters_edge::net
