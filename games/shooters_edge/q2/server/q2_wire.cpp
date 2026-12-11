// Quake II's protocol 34 server messages from a runner's rows (q2_wire.hpp): the sky, the
// map's checksum, the signon, the frame, the raw forms and the recorder. The state written is
// in q2_wire_state.cpp, a client's sight in q2_wire_sight.cpp.
//
// ge:summary Quake II's wire, server side: the signon, frames and the recorder
// ge:keywords q2 wire signon frame sound print recorder dm2
// ge:skill shooter replay
// ge:test tests/shooters_edge_q2_wire_test.cpp
#include "shooters_edge/q2/server/q2_wire_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_wire;

void q2_sky(const ge::brush::Map& map, Q2WireOptions& opt) {
  // A world that names none gets the sky, axis and turn an unmodified Quake II server sends for it
  // (measured on the full game's q2dm1): an empty sky has a client ask for "env/rt.tga" and stall.
  opt.sky = "unit1_";
  opt.sky_axis = "0.000000 0.000000 0.000000";
  opt.sky_rotate = "0.000000";
  if (map.entities.empty()) return;
  const ge::brush::Entity& world = map.entities[0];
  if (!world.get_any_case("sky").empty()) opt.sky = world.get_any_case("sky");
  if (!world.get_any_case("skyaxis").empty()) opt.sky_axis = world.get_any_case("skyaxis");
  if (!world.get_any_case("skyrotate").empty()) opt.sky_rotate = world.get_any_case("skyrotate");
}

int32_t q2_map_checksum(std::span<const uint8_t> bsp) {
  return static_cast<int32_t>(md4_word(bsp));
}

void q2_signon_parts(Q2Wire& w, const RulesCommon& c, int slot, const Q2WireOptions& opt,
                     Q2Signon& out) {
  w = Q2Wire{};
  w.opt = opt;
  w.slot = slot;
  w.baselines.assign(kQ2Entities, Q2EntityState{});
  w.last.assign(kQ2Entities, Q2EntityState{});
  w.events_done = c.out.events_total;
  config_strings(c, opt, w.sent);
  out = Q2Signon{};
  {
    Out o{out.server_data};
    o.u8(kServerData);
    o.i32(opt.protocol);  // the viewer's: 34, or a later one with its tail below
    o.i32(0x10000 + opt.server_count);
    o.u8(opt.attract_loop);
    o.str("");
    o.i16(opt.show.empty() ? slot : -1);
    o.str(opt.show.empty() ? w.sent[kCsName] : opt.show);
  }
  q2_server_data_tail(out.server_data, opt);
  if (!opt.show.empty()) return;                   // a cinematic or a picture: nothing more
  for (const auto& [key, value] : c.serverinfo) {  // the server info its protocol lacks
    std::vector<uint8_t> one;
    Out o{one};
    o.u8(kStuffText);
    std::string line(kStuffedInfo);
    line += key;
    line += ' ';
    line += value;
    line += '\n';
    o.str(line);
    out.info.push_back(std::move(one));
  }
  for (int i = 0; i < out.config_end; i++) {
    const std::string& s = w.sent[size_t(i)];
    if (s.empty()) continue;
    std::vector<uint8_t> one;
    Out o{one};
    o.u8(kConfigString);
    o.i16(i);
    o.str(s);
    out.config_strings.emplace_back(i, std::move(one));
  }
  const Q2EntityState zero;
  for (int n = 1; n < kQ2Entities; n++) {
    const Q2EntityState s = entity_state(c, n);
    if (!s.present) continue;
    w.baselines[size_t(n)] = s;
    std::vector<uint8_t> one;
    Out e{one};
    e.u8(kBaseline);
    write_entity(e, delta_flags(zero, s, n, true), n, s, long_solid(opt));
    out.baselines.emplace_back(n, std::move(one));
  }
}

void q2_signon(Q2Wire& w, const RulesCommon& c, int slot, const Q2WireOptions& opt,
               std::vector<std::vector<uint8_t>>& blocks) {
  Q2Signon parts;
  q2_signon_parts(w, c, slot, opt, parts);
  blocks.assign(1, parts.server_data);
  for (const auto& [i, one] : parts.config_strings) {
    // The message less its id, index and zero: the string's length.
    if (blocks.back().size() + (one.size() - 4) + 32 > size_t(kQ2MaxBlock)) blocks.emplace_back();
    blocks.back().insert(blocks.back().end(), one.begin(), one.end());
  }
  for (const auto& [n, one] : parts.baselines) {
    if (blocks.back().size() + one.size() + 64 > size_t(kQ2MaxBlock)) blocks.emplace_back();
    blocks.back().insert(blocks.back().end(), one.begin(), one.end());
  }
  for (const std::vector<uint8_t>& one : parts.info) {
    if (blocks.back().size() + one.size() + 16 > size_t(kQ2MaxBlock)) blocks.emplace_back();
    blocks.back().insert(blocks.back().end(), one.begin(), one.end());
  }
  for (const std::string& line : opt.stuffed) {
    if (blocks.back().size() + line.size() + 16 > size_t(kQ2MaxBlock)) blocks.emplace_back();
    Out l{blocks.back()};
    l.u8(kStuffText);
    l.str(line);
  }
  if (blocks.back().size() + 16 > size_t(kQ2MaxBlock)) blocks.emplace_back();
  Out o{blocks.back()};
  o.u8(kStuffText);
  o.str("precache\n");
}

void q2_resync(Q2Wire& w) {
  w.last_frame = -1;
  w.last.assign(kQ2Entities, Q2EntityState{});
}

void q2_frame(Q2Wire& w, const RulesCommon& c, int32_t frame_number,
              const ge::classic::Q2State* move, std::vector<uint8_t>& block,
              std::vector<uint8_t>* reliable) {
  block.clear();
  Out r{reliable != nullptr ? *reliable : block};
  // The reliable part: what changed among the configstrings, then the prints and the lines.
  std::vector<std::string> now;
  config_strings(c, w.opt, now);
  for (int i = 0; i < kQ2ConfigStrings; i++)
    if (now[size_t(i)] != w.sent[size_t(i)]) {
      r.u8(kConfigString);
      r.i16(i);
      r.str(now[size_t(i)]);
      w.sent[size_t(i)] = now[size_t(i)];
    }
  // The viewer's layout program (a scoreboard, the help computer) when it changed: his client
  // keeps the last one.
  if (w.slot >= 0 && w.slot < sh::kMaxClients && c.world.clients[w.slot].layout != w.layout) {
    w.layout = c.world.clients[w.slot].layout;
    r.u8(kLayout);
    r.str(w.layout.substr(0, kLayoutMost));
  }
  // His inventory's counts when he opened it anew.
  if (w.slot >= 0 && w.slot < sh::kMaxClients && c.world.clients[w.slot].inventory != w.inventory) {
    w.inventory = c.world.clients[w.slot].inventory;
    r.u8(kInventory);
    for (int n = 0; n < kSqInventorySlots; n++)
      r.i16(size_t(n) < w.inventory.size() ? w.inventory[size_t(n)] : 0);
  }
  const std::vector<NetEvent>& events = c.out.events;
  // The viewer's message level: prints below it are not sent (the recorder, no slot, takes all).
  int msg = 0;
  if (w.slot >= 0 && w.slot < sh::kMaxClients)
    for (const auto& [k, v] : c.world.clients[w.slot].userinfo)
      if (k == "msg") msg = ge::classic::protocol::msg_level_of(v);
  const int64_t first = c.out.events_total - static_cast<int64_t>(events.size());
  const size_t from = static_cast<size_t>(std::max<int64_t>(0, w.events_done - first));
  for (size_t i = from; i < events.size(); i++) {
    const NetEvent& e = events[i];
    if (!to_slot(e, w.slot)) continue;
    if (e.kind == EventKind::print) {
      if (!ge::classic::protocol::print_reaches(std::clamp(e.level, 0, 3), msg, false)) continue;
      r.u8(kPrint);
      r.u8(static_cast<uint32_t>(std::clamp(e.level, 0, 3)));
      r.str(e.text);
    } else if (e.kind == EventKind::centerprint) {
      r.u8(kCenterPrint);
      r.str(e.text);
    } else if (e.kind == EventKind::stuffcmd) {
      r.u8(kStuffText);
      r.str(e.text);
    }
  }
  Out o{block};
  // The frame, numbered from 1: a stock client draws nothing from a frame numbered 0 (measured: it
  // stops on a field of view of 0 before the first frame it keeps).
  const int32_t number = frame_number + 1;
  const Q2PlayerState p = player_state(c, w.slot, move);
  float eye[3];
  sight_eye(p, eye);
  const bool cut = q2_sight_view(w, eye);
  const bool ext = w.opt.protocol != kQ2Protocol;
  if (ext) {
    q2_write_frame_top_ext(block, w, number, p);
  } else {
    o.u8(kFrame);
    o.i32(number);
    o.i32(w.last_frame);
    o.u8(w.suppress);
    w.suppress = 0;
    q2_write_area_bits(block, w);
    write_player(o, w.last_frame < 0 ? Q2PlayerState{} : w.last_player, p);
    w.last_player = p;
  }
  const std::vector<uint8_t> over =
      w.opt.max_entities > 0 ? over_cap(w, c, eye, cut) : std::vector<uint8_t>{};
  if (!ext) o.u8(kPacketEntities);
  const Q2EntityState zero;
  // An entry is at most 44 bytes; past the room left (the list's end and the sounds' share kept)
  // an entity waits for the next frame, as the one it holds is what the viewer holds.
  const size_t cap = frame_cap(w, reliable != nullptr ? reliable->size() : 0);
  const size_t room = entity_room(cap);
  w.elsewhere.clear();
  for (int n = 1; n < kQ2Entities; n++) {
    Q2EntityState s = entity_state(c, n);
    const Q2EntityState& was = w.last[size_t(n)];
    if (block.size() + 44 > room) break;
    if (cut && s.present && !q2_sight_keeps(w, n, s, eye)) {
      s.present = false;
      w.cut++;
    }
    if (!over.empty() && over[size_t(n)] != 0 && s.present) {
      s.present = false;
      w.capped++;
    }
    if (!s.present) {
      if (was.present && !w.entities_elsewhere)
        write_entity(o, kRemove | (n >= 256 ? kNumberShort : 0u), n, s);
      w.last[size_t(n)] = Q2EntityState{};
      continue;
    }
    const bool fresh = !was.present || w.last_frame < 0;
    const Q2EntityState& base =
        fresh ? (w.baselines[size_t(n)].present ? w.baselines[size_t(n)] : zero) : was;
    std::memcpy(s.old_origin, base.origin, sizeof s.old_origin);
    if (ext) {
      q2_entity_for_ext(w, n, base, s);
      if (!s.present) {
        if (was.present && !w.entities_elsewhere)
          write_entity(o, kRemove | (n >= 256 ? kNumberShort : 0u), n, s);
        w.last[size_t(n)] = Q2EntityState{};
        continue;
      }
    }
    const bool player = n <= sh::kMaxClients;
    const uint32_t f = delta_flags(base, s, n, fresh || player);
    if ((f & ~kNumberShort) != 0 && !w.entities_elsewhere)
      write_entity(o, f, n, s, long_solid(w.opt));
    if (w.entities_elsewhere) w.elsewhere.push_back(n);
    w.last[size_t(n)] = s;
  }
  o.u8(0);
  o.u8(0);
  w.last_frame = number;
  // The unreliable part: the frame's temporary entities (the rules' named effects the protocol
  // has: blasts, sparks, blood, the rail's line, splashes, cables, teleports), then its sounds,
  // each to a viewer in its point's hearing set with the areas joined when the frame is cut.
  const float ear[3] = {static_cast<float>(p.origin[0]) / 8.0f,
                        static_cast<float>(p.origin[1]) / 8.0f,
                        static_cast<float>(p.origin[2]) / 8.0f};
  for (size_t i = from; i < events.size(); i++) {
    const NetEvent& e = events[i];
    if ((e.kind != EventKind::point_effect && e.kind != EventKind::trail_effect) ||
        !to_slot(e, w.slot))
      continue;
    if (cut && !q2_sight_hears(w, ear, e.origin)) continue;
    if (block.size() + 18 + 13 > cap) break;                          // a sound's room kept too
    if (e.text == "te_damage_dealt" && !w.opt.hit_reports) continue;  // a stock client has none
    if (!write_flash(o, e)) write_temp_entity(o, e, w.opt.quake_looks);
  }
  for (size_t i = from; i < events.size(); i++) {
    const NetEvent& e = events[i];
    if (e.kind != EventKind::sound || !to_slot(e, w.slot)) continue;
    if (block.size() + 13 > cap) break;  // a sound is at most 13 bytes
    const auto at = std::find(c.sounds.begin(), c.sounds.end(), e.text);
    if (at == c.sounds.end() || at == c.sounds.begin() || at - c.sounds.begin() > 255) continue;
    const float volume = e.values[0] > 0 ? e.values[0] / 255.0f : 1.0f;  // sent as 0..255
    const float att = e.values[1];
    if (cut && att != 0 && !q2_sight_hears(w, ear, e.origin)) continue;  // 0: heard everywhere
    uint32_t flags = 8;                                                  // the entity and channel
    if (!follows(w, c, e)) flags |= 4;  // the position, unless it is the entity's own
    if (volume != 1.0f) flags |= 1;
    if (att != 1.0f) flags |= 2;
    o.u8(kSound);
    o.u8(flags);
    o.u8(static_cast<uint32_t>(at - c.sounds.begin()));
    if (flags & 1) o.u8(static_cast<uint32_t>(std::clamp(volume * 255.0f, 0.0f, 255.0f)));
    if (flags & 2) o.u8(static_cast<uint32_t>(std::clamp(att * 64.0f, 0.0f, 255.0f)));
    o.i16(std::clamp(e.ent, 0, kQ2Entities - 1) * 8 + (e.level & 7));
    if ((flags & 4) == 0) continue;
    o.i16(coord(e.origin.x));
    o.i16(coord(e.origin.y));
    o.i16(coord(e.origin.z));
  }
  w.events_done = c.out.events_total;
}

void q2_signon_raw(Q2Wire& w, const Q2Raw& raw, int slot, const Q2WireOptions& opt, Q2Signon& out) {
  w = Q2Wire{};
  w.opt = opt;
  w.slot = slot;
  // An extended game's lists are the longer ones (q2_limits.hpp); the ordinary sizes at least.
  const size_t entities = std::max(size_t(kQ2Entities), raw.entities.size());
  w.baselines.assign(entities, Q2EntityState{});
  w.last.assign(entities, Q2EntityState{});
  w.sent = raw.config;
  w.sent.resize(std::max(size_t(kQ2ConfigStrings), raw.config.size()));
  out = Q2Signon{};
  out.config_end = static_cast<int>(w.sent.size());
  {
    Out o{out.server_data};
    o.u8(kServerData);
    // The viewer's: 34, or a later one with its tail below; a recording of an extended game
    // is 3434 or 3435 by its level (34's form, the wider fields).
    o.i32(opt.protocol == kQ2Protocol && opt.ext > 0 ? 3433 + opt.ext : opt.protocol);
    o.i32(0x10000 + opt.server_count);
    o.u8(opt.attract_loop);
    o.str("");
    o.i16(opt.show.empty() ? slot : -1);
    o.str(opt.show.empty() ? w.sent[kCsName] : opt.show);
  }
  q2_server_data_tail(out.server_data, opt);
  if (!opt.show.empty()) return;  // a cinematic or a picture: nothing more
  for (int i = 0; i < kQ2ConfigStrings; i++) {
    const std::string& s = w.sent[size_t(i)];
    if (s.empty()) continue;
    std::vector<uint8_t> one;
    Out o{one};
    o.u8(kConfigString);
    o.i16(i);
    o.str(s);
    out.config_strings.emplace_back(i, std::move(one));
  }
  const Q2EntityState zero;
  for (size_t n = 1; n < entities && n < raw.baselines.size(); n++) {
    const Q2EntityState& s = raw.baselines[n];
    if (!s.present) continue;
    w.baselines[n] = s;
    std::vector<uint8_t> one;
    Out e{one};
    e.u8(kBaseline);
    if (opt.ext > 0)
      q2_write_entity_ext(one, q2_entity_flags_ext(zero, s, int(n), true, opt.ext), int(n), zero, s,
                          opt.ext);
    else
      write_entity(e, delta_flags(zero, s, int(n), true), int(n), s, long_solid(opt));
    out.baselines.emplace_back(int(n), std::move(one));
  }
}

void q2_frame_raw(Q2Wire& w, Q2Raw& raw, int32_t frame_number, std::vector<uint8_t>& block,
                  std::vector<uint8_t>& reliable) {
  block.clear();
  Out r{reliable};
  for (size_t i = 0; i < raw.config.size() && i < w.sent.size(); i++)
    if (raw.config[i] != w.sent[i]) {
      r.u8(kConfigString);
      r.i16(int32_t(i));
      r.str(raw.config[i]);
      w.sent[i] = raw.config[i];
    }
  const int slot = std::clamp(w.slot, 0, sh::kMaxClients - 1);
  reliable.insert(reliable.end(), raw.reliable[slot].begin(), raw.reliable[slot].end());
  raw.reliable[slot].clear();
  Out o{block};
  const int32_t number = frame_number + 1;  // as q2_frame numbers them
  const Q2PlayerState& p = raw.players[slot];
  float eye[3];
  sight_eye(p, eye);
  const bool cut = q2_sight_view(w, eye);
  const bool ext = w.opt.protocol != kQ2Protocol;
  if (ext) {
    q2_write_frame_top_ext(block, w, number, p);
  } else {
    o.u8(kFrame);
    o.i32(number);
    o.i32(w.last_frame);
    o.u8(w.suppress);
    w.suppress = 0;
    q2_write_area_bits(block, w);
    q2_write_player_ext(block, w.last_frame < 0 ? Q2PlayerState{} : w.last_player, p, w.opt.ext);
    w.last_player = p;
  }
  if (!ext) o.u8(kPacketEntities);
  const Q2EntityState zero;
  const size_t cap = frame_cap(w, reliable.size());
  const size_t room = entity_room(cap);
  const size_t most = w.opt.ext > 0 ? 64 : 44;  // an entry's most bytes
  const int count = static_cast<int>(std::min(w.last.size(), raw.entities.size()));
  for (int n = 1; n < count; n++) {
    Q2EntityState s = raw.entities[size_t(n)];
    const Q2EntityState& was = w.last[size_t(n)];
    if (block.size() + most > room) break;
    if (cut && s.present && !q2_sight_keeps(w, n, s, eye)) {
      s.present = false;
      w.cut++;
    }
    if (s.present && raw.touch != nullptr && !raw.touch(raw.touch_ctx, slot, n, s))
      s.present = false;
    if (!s.present) {
      if (was.present) write_entity(o, kRemove | (n >= 256 ? kNumberShort : 0u), n, s);
      w.last[size_t(n)] = Q2EntityState{};
      continue;
    }
    // A player's own shots are not solid to him, so his client does not predict against them.
    if (size_t(n) < raw.owners.size() && raw.owners[size_t(n)] == slot + 1) s.solid = 0;
    const bool fresh = !was.present || w.last_frame < 0;
    const Q2EntityState& base =
        fresh ? (w.baselines[size_t(n)].present ? w.baselines[size_t(n)] : zero) : was;
    if (ext) {
      q2_entity_for_ext(w, n, base, s);
      if (!s.present) {
        if (was.present) write_entity(o, kRemove | (n >= 256 ? kNumberShort : 0u), n, s);
        w.last[size_t(n)] = Q2EntityState{};
        continue;
      }
    }
    if (w.opt.ext > 0) {
      const uint64_t f = q2_entity_flags_ext(base, s, n, fresh || n <= sh::kMaxClients, w.opt.ext);
      if ((f & ~uint64_t(kNumberShort)) != 0) q2_write_entity_ext(block, f, n, base, s, w.opt.ext);
    } else {
      const uint32_t f = delta_flags(base, s, n, fresh || n <= sh::kMaxClients);
      if ((f & ~kNumberShort) != 0) write_entity(o, f, n, s, long_solid(w.opt));
    }
    w.last[size_t(n)] = s;
  }
  o.u8(0);
  o.u8(0);
  w.last_frame = number;
  std::vector<uint8_t>& d = raw.datagram[slot];
  if (block.size() + d.size() <= cap) block.insert(block.end(), d.begin(), d.end());
  d.clear();
}

void q2_record_start(Q2Recorder& r, const RulesCommon& c, int slot, const Q2WireOptions& opt) {
  r = Q2Recorder{};
  std::vector<std::vector<uint8_t>> blocks;
  q2_signon(r.wire, c, slot, opt, blocks);
  for (const std::vector<uint8_t>& b : blocks) {
    Out o{r.bytes};
    o.i32(static_cast<int64_t>(b.size()));
    r.bytes.insert(r.bytes.end(), b.begin(), b.end());
  }
  r.on = true;
}

void q2_record_frame(Q2Recorder& r, const RulesCommon& c, int32_t frame_number,
                     const ge::classic::Q2State* move) {
  if (!r.on || frame_number == r.at) return;
  std::vector<uint8_t> block;
  q2_frame(r.wire, c, frame_number, move, block);
  Out o{r.bytes};
  o.i32(static_cast<int64_t>(block.size()));
  r.bytes.insert(r.bytes.end(), block.begin(), block.end());
  r.at = frame_number;
  r.frames++;
}

void q2_record_stop(Q2Recorder& r) {
  if (!r.on) return;
  Out o{r.bytes};
  o.i32(-1);
  r.on = false;
}

void q2_config_strings(const RulesCommon& c, const Q2WireOptions& opt,
                       std::vector<std::string>& out) {
  config_strings(c, opt, out);
}

Q2EntityState q2_entity_state(const RulesCommon& c, int number) { return entity_state(c, number); }

Q2PlayerState q2_player_state(const RulesCommon& c, int slot, const ge::classic::Q2State* move) {
  return player_state(c, slot, move);
}

uint32_t q2_entity_flags(const Q2EntityState& from, const Q2EntityState& to, int number, bool old) {
  return delta_flags(from, to, number, old);
}

void q2_write_entity(std::vector<uint8_t>& out, uint32_t flags, int number,
                     const Q2EntityState& to) {
  Out o{out};
  write_entity(o, flags, number, to);
}

void q2_write_player(std::vector<uint8_t>& out, const Q2PlayerState& from,
                     const Q2PlayerState& to) {
  Out o{out};
  write_player(o, from, to);
}

bool q2_write_effect(std::vector<uint8_t>& out, const NetEvent& e, bool quake_looks) {
  if (e.kind != EventKind::point_effect && e.kind != EventKind::trail_effect) return false;
  Out o{out};
  const size_t before = out.size();
  if (!write_flash(o, e)) write_temp_entity(o, e, quake_looks);
  return out.size() > before;
}

}  // namespace shooters_edge::server
