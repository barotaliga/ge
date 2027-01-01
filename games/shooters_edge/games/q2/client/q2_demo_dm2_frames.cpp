// Quake II's client recording read frame by frame (demo.hpp § QUAKE II): the settings strings, the
// server data, the player's info, the packet entities, arrivals, flashes and event sounds, a frame,
// and the sounds started.
//
// ge:summary Quake II's .dm2 reader: configstrings, serverdata, playerinfo, packetentities, frames
// ge:keywords q2 dm2 frame playerinfo packetentities configstring baseline sound varint
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_q2_test.cpp
#include <cmath>

#include "shooters_edge/client/view/head_knocks.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2_internal.hpp"
#include "shooters_edge/games/q2/client/q2_own_kick.hpp"

namespace shooters_edge::client {

using namespace detail::q2_demo_dm2;

namespace detail::q2_demo_dm2 {

void set_string(Demo& d, int index, std::string text) {
  DemoState& s = d.state;
  const CsLayout& cs = layout_of(s.protocol);
  const auto put = [](std::vector<std::string>& list, int i, std::string v) {
    if (static_cast<size_t>(i) >= list.size()) list.resize(static_cast<size_t>(i) + 1);
    list[static_cast<size_t>(i)] = std::move(v);
  };
  if (index == 1) {
    s.cdtrack = q2_music_track(text, s.cdtrack);
    // A name rather than a number: `music/<name>` (q2_music_track keeps the last number for it).
    const bool number = !text.empty() && text.find_first_not_of("0123456789") == std::string::npos;
    s.cdname = text.empty() || number ? std::string{} : text;
    if (!s.cdname.empty()) s.cdtrack = -1;
  } else if (index == 2) {
    s.sky = std::move(text);
  } else if (index == cs.max_clients) {
    // Entities 1 to this are the players: kept by slot, so the rest number past `players`.
    d.max_clients = std::clamp(std::atoi(text.c_str()), 1, 32);
    s.players.assign(static_cast<size_t>(d.max_clients), DemoEntity{});
  } else if (index == cs.max_clients + 1) {  // the map's checksum, just after the slots
    s.map_checksum = std::move(text);
  } else if (index >= cs.models && index < cs.sounds) {
    // The world is model 1; a recording that puts it elsewhere is read by the first map named.
    const std::string map = map_of_model(text);
    if (!map.empty() && (index == cs.models + 1 || s.map.empty())) s.map = map;
    put(s.models, index - cs.models, std::move(text));
  } else if (index >= cs.sounds && index < cs.images) {
    put(s.sounds, index - cs.sounds, std::move(text));
  } else if (index >= cs.skins - 512 && index < cs.skins - 512 + int(kDemoLightStyles)) {
    s.light_styles[static_cast<size_t>(index - (cs.skins - 512))] =
        std::move(text);  // the first 64 of 256
  } else if (index >= cs.images && index < cs.skins - 512) {
    put(s.images, index - cs.images, std::move(text));
  } else if (index == cs.max_clients - 1) {  // the air acceleration, just before the slots
    s.air_accelerate = static_cast<float>(std::atof(text.c_str()));
  } else if (index >= kCsStatusBar && index < cs.max_clients - 1) {
    // The bar's program is one text over the slots up to the air acceleration's, 64 bytes
    // each: a long one at the first slot runs on into the next, and a server may write a later
    // slot alone to change the text from there on (a menu drawn in the bar, line by line).
    const size_t at = static_cast<size_t>(index - kCsStatusBar) * 64;
    const size_t room = static_cast<size_t>(cs.max_clients - 1 - kCsStatusBar) * 64;
    std::string& raw = s.status_bar_slots;
    const size_t n = std::min(text.size(), room - at - 1);
    if (raw.size() < at + n + 1) raw.resize(at + n + 1, '\0');
    raw.replace(at, n, text, 0, n);
    raw[at + n] = '\0';
    s.status_bar = raw.substr(0, raw.find('\0'));
  } else if (index >= cs.skins - 256 && index < cs.skins) {
    put(s.item_names, index - (cs.skins - 256), std::move(text));
  } else if (index >= cs.skins && index < cs.skins + 32) {
    // "<name>\<model>/<skin>": the name, then the look.
    const size_t cut = text.find('\\');
    const size_t slot = static_cast<size_t>(index - cs.skins);
    s.names[slot] = text.substr(0, cut);
    s.looks[slot] = cut == std::string::npos ? "" : text.substr(cut + 1);
  } else if (index >= cs.general && index < cs.max) {
    put(s.bar_texts, index - cs.general, std::move(text));
  }
}

void server_data(Demo& d, DemoMsg& m) {
  DemoState& s = d.state;
  s.protocol = m.i32();
  d.server_count = m.i32();
  m.u8();  // the recording's kind
  s.game = m.str();
  s.player = std::max(0, m.i16());
  s.title = m.str();  // the level's full name
  s.levels++;
  s.light_styles = {};
  s.places = {};
  s.map.clear();
  s.models.assign(1, "");
  s.sounds.assign(1, "");
  s.images.assign(1, "");
  s.sky.clear();
  s.item_names.assign(1, "");
  s.bar_texts.clear();
  s.status_bar.clear();
  s.status_bar_slots.clear();
  s.air_accelerate = 0;
  s.layout.clear();
  s.inventory.clear();
  s.intermission = false;
  s.eye_unset = true;  // until the first frame's player state
  s.entities.clear();
  s.statics.clear();
  s.static_sounds.clear();
  s.items_back.clear();
  d.baselines.assign(static_cast<size_t>(most_entities(s.protocol)), DemoEntity{});
  for (Frame& f : d.ring) f.clear();
  d.views.fill(Q2View{});
  d.framed = false;
  d.last_frame = -1;
  // Until the server says how many it takes: the recording's own player alone, as a game for one
  // player says nothing.
  s.players.assign(static_cast<size_t>(std::min(s.player + 1, 32)), DemoEntity{});
  d.max_clients = 0;
  s.frags.fill(0);
  for (std::string& n : s.names) n.clear();
  for (std::string& n : s.looks) n.clear();
}

// A base-128 varint, least significant group first (3435's stats mask).
uint64_t varint(DemoMsg& m) {
  uint64_t v = 0;
  for (int shift = 0; shift < 64 && !m.bad; shift += 7) {
    const int b = m.u8();
    v |= static_cast<uint64_t>(b & 127) << shift;
    if ((b & 128) == 0) break;
  }
  return v;
}

// The player's state. `ext` as `ext_of`: the gun model a short (3434 on); int23 origin and
// velocity, words of movement time and flags, a blend by channel and 64 stats under a varint mask
// (3435 on); fog under a third flags byte (3436).
void player_info(DemoMsg& m, Q2View& v, int ext) {
  int bits = m.u16();
  if (ext >= 3 && (bits & 0x8000) != 0) bits |= m.u8() << 16;
  const auto point = [&](int32_t& c) { c = ext >= 2 ? int23(m, c) : m.i16(); };
  if ((bits & kPmType) != 0) v.pm_type = m.u8();
  if ((bits & kPmOrigin) != 0)
    for (int32_t& c : v.origin) point(c);
  if ((bits & kPmVelocity) != 0)
    for (int32_t& c : v.velocity) point(c);
  if ((bits & kPmTime) != 0) v.pm_time = ext >= 2 ? m.u16() : m.u8();
  if ((bits & kPmFlags) != 0) v.pm_flags = ext >= 2 ? m.u16() : m.u8();
  if ((bits & kPmGravity) != 0) v.gravity = m.i16();
  if ((bits & kPmDelta) != 0)
    for (int16_t& c : v.delta) c = static_cast<int16_t>(m.i16());
  if ((bits & kViewOffset) != 0)
    for (int8_t& c : v.offset) c = static_cast<int8_t>(m.i8());
  if ((bits & kViewAngles) != 0)
    for (int16_t& c : v.angles) c = static_cast<int16_t>(m.i16());
  if ((bits & kKick) != 0)
    for (int8_t& c : v.kick) c = static_cast<int8_t>(m.i8());
  if ((bits & kGunModel) != 0) v.gun_model = ext >= 1 ? m.u16() : m.u8();
  if ((bits & kGunFrame) != 0) {
    v.gun_frame = m.u8();
    for (int8_t& c : v.gun_offset) c = static_cast<int8_t>(m.i8());
    for (int8_t& c : v.gun_angles) c = static_cast<int8_t>(m.i8());
  }
  if ((bits & kBlend) != 0) {
    if (ext >= 2) {  // a flag byte: bits 0 to 3 the blend's channels, 4 to 7 the damage blend's
      const int which = m.u8();
      for (int i = 0; i < 4; i++)
        if ((which >> i & 1) != 0) v.blend[i] = static_cast<uint8_t>(m.u8());
      for (int i = 4; i < 8; i++)
        if ((which >> i & 1) != 0) v.damage_blend[i - 4] = static_cast<uint8_t>(m.u8());
    } else {
      for (uint8_t& c : v.blend) c = static_cast<uint8_t>(m.u8());
    }
  }
  if ((bits & (1 << 16)) != 0) {  // fog: a flag byte, then the parts it names
    const int f = m.u8();
    if ((f & 1) != 0) m.skip(3);      // colour
    if ((f & 2) != 0) m.skip(4);      // density, sky factor
    if ((f & 4) != 0) m.skip(2);      // height density
    if ((f & 8) != 0) m.skip(2);      // height falloff
    if ((f & 16) != 0) m.skip(3);     // height start colour
    if ((f & 32) != 0) m.skip(3);     // height end colour
    if ((f & 64) != 0) int23(m, 0);   // height start distance
    if ((f & 128) != 0) int23(m, 0);  // height end distance
  }
  if ((bits & kFov) != 0) v.fov = m.u8();
  if ((bits & kRdFlags) != 0) v.rdflags = m.u8();
  const uint64_t mask = ext >= 2 ? varint(m) : static_cast<uint32_t>(m.i32());
  for (int i = 0; i < (ext >= 2 ? 64 : 32); i++)
    if ((mask >> i & 1u) != 0) v.stats[i] = static_cast<int16_t>(m.i16());
}

// The entity list, merged with `from` (the delta frame's, or none) into `to`.
// The entity list over the base frame `from`; each entity's event this frame (an event is never
// carried from one frame to the next) in `events`, by entity.
bool packet_entities(Demo& d, DemoMsg& m, const Frame* from, Frame& to,
                     std::vector<std::pair<int, int>>& events, std::string& error) {
  to.clear();
  events.clear();
  size_t old = 0;
  const int ext = ext_of(d.state.protocol);
  for (;;) {
    int n = 0;
    const uint64_t bits = entity_bits(m, n, ext);
    if (m.bad) {
      error = "the entity list runs past its block's end" + at_byte(m) +
              ": the recording is cut or damaged";
      return false;
    }
    if (bad_number(n, most_entities(d.state.protocol), m, "entity list", error)) return false;
    for (; from != nullptr && old < from->size() && (n == 0 || (*from)[old].first < n); old++)
      to.push_back((*from)[old]);
    if (n == 0) break;
    DemoEntity e = d.baselines[static_cast<size_t>(n)];
    if (from != nullptr && old < from->size() && (*from)[old].first == n) e = (*from)[old++].second;
    if ((bits & kRemove) != 0) continue;
    int event = 0;
    entity_delta(m, bits, e, ext, &event);
    if (event != 0) events.emplace_back(n, event);
    to.emplace_back(n, e);
  }
  return true;
}

// Where entity `n` is: the player's own place for him, else the entity's, else the eye.
sh::Vec3f entity_at(const DemoState& s, int n) {
  if (n - 1 == s.player && static_cast<size_t>(s.player) < s.players.size())
    return s.players[static_cast<size_t>(s.player)].origin;
  if (n >= 0 && static_cast<size_t>(n) < s.entities.size())
    return s.entities[static_cast<size_t>(n)].origin;
  return s.eye;
}

constexpr int kPlaceAtFrame = -1;  // an arrival's code: placed by the next frame (not yet seen)

bool seen(const DemoState& s, int n) {
  return (n - 1 == s.player && static_cast<size_t>(s.player) < s.players.size()) ||
         (n >= 0 && static_cast<size_t>(n) < s.entities.size() &&
          s.entities[static_cast<size_t>(n)].present);
}

// Quake II's own arrival effect `name` at entity `n` (effects.hpp's q2_teleport_burst and
// kin, drawn by world_fx.cpp); one not yet seen (a player entering) is placed by the next frame,
// unless `last_place` (a player leaving, already gone from the frame: where he was last).
void arrival(DemoState& s, int n, const char* name, bool last_place) {
  DemoEffect e;
  e.kind = DemoEffectKind::named;
  e.name = name;
  e.entity = n;
  e.at = e.end = entity_at(s, n);
  if (!seen(s, n) && !last_place) e.code = kPlaceAtFrame;
  s.effects.push_back(e);
}

// A player's entry, exit or respawn flash heard at `at`: the same sound for all three, at full
// volume (Quake II's own client plays it with the flash).
void flash_sound(DemoState& s, int n, const sh::Vec3f& at) {
  DemoSound o;
  o.entity = n;
  o.channel = kChanWeapon;
  o.name = "weapons/grenlf1a.wav";
  o.origin = at;
  s.started.push_back(o);
}

// Entity `n`'s gun flash `value` (the protocol's message 1, or 2 for a monster's): its sounds and
// the flash at its gun; the own player's plays its sounds alone (the hand draws his flash).
void gun_flash(DemoState& s, int n, int value, bool monster) {
  const bool own = n - 1 == s.player;
  const sh::Vec3f angles = own ? s.angles
                           : n >= 0 && static_cast<size_t>(n) < s.entities.size()
                               ? s.entities[static_cast<size_t>(n)].angles
                               : sh::Vec3f{};
  const auto pick = static_cast<uint32_t>(n * 7919 + static_cast<int>(s.time * 10) * 31 + value);
  q2_flash_fx(value, monster, n, entity_at(s, n), angles, own, pick, s.started, s.effects);
}

bool is_flash(const std::string& name) {
  return name == "sq_login" || name == "sq_logout" || name == "sq_respawn";
}

// The sound the client plays itself for entity `n`'s event `event` in frame `number`: an item's
// respawn, a footstep (one of four, picked by the frame and the entity), a landing short, hard or
// far, a player's teleport. None for the other teleport (a thing moved at once) or an unknown one.
void event_sound(DemoState& s, int n, int event, int32_t number) {
  static constexpr const char* kSteps[4] = {"player/step1.wav", "player/step2.wav",
                                            "player/step3.wav", "player/step4.wav"};
  DemoSound o;
  o.entity = n;
  o.channel = kChanAuto;
  switch (event) {
    case kEvItemRespawn:
      arrival(s, n, "sq_item_back");
      o.name = "items/respawn1.wav";
      o.channel = kChanWeapon;
      o.attenuation = 2;
      break;
    case kEvFootstep:
      // A hash of the frame and the entity: steps come once a stride, so a plain sum repeats.
      o.name = kSteps[((static_cast<uint32_t>(number) * 2654435761u) ^
                       (static_cast<uint32_t>(n) * 40503u)) >>
                      30];
      o.channel = kChanBody;
      o.step = true;
      break;
    case kEvFallShort:
      o.name = "player/land1.wav";
      break;
    case kEvFall:
      o.name = "*fall2.wav";
      break;
    case kEvFallFar:
      o.name = "*fall1.wav";
      break;
    case kEvPlayerTeleport:
      arrival(s, n, "sq_teleport");
      o.name = "misc/tele1.wav";
      o.channel = kChanWeapon;
      o.attenuation = 2;
      break;
    default:
      return;
  }
  const size_t at = static_cast<size_t>(n);
  if (n - 1 == s.player && static_cast<size_t>(s.player) < s.players.size())
    o.origin = s.players[static_cast<size_t>(s.player)].origin;
  else if (at < s.entities.size())
    o.origin = s.entities[at].origin;
  else
    o.origin = s.eye;
  s.started.push_back(o);
}

// The frame: its header, the player's state and the entity list.
bool frame(Demo& d, DemoMsg& m, std::string& error) {
  DemoState& s = d.state;
  const int32_t number = m.i32();
  const int32_t delta = m.i32();
  const int held_back = s.protocol != 26 ? m.u8() : 0;  // the packets held back for the rate
  {  // the areas the eye's room joins (one bit an area); drawn only these
    const size_t n = m.u8();
    if (n > 32) {
      error = "the frame" + at_byte(m) + " names " + std::to_string(n) +
              " bytes of areas, past the 32 the game allows: the recording is damaged";
      return false;
    }
    s.areas.resize(n);
    for (uint8_t& b : s.areas) b = static_cast<uint8_t>(m.u8());
  }
  if (m.u8() != kPlayerInfo) {
    error = "the frame" + at_byte(m) +
            " is not followed by the player's state: the recording is damaged";
    return false;
  }
  d.q2_read[kPlayerInfo]++;
  const size_t slot = static_cast<size_t>(number) & 15;
  const size_t base_slot = static_cast<size_t>(delta) & 15;
  const bool have_base = delta > 0 && d.views[base_slot].frame == delta;
  s.q2_trouble = static_cast<uint8_t>(
      (delta <= 0 ? kQ2FrameNoDelta : 0) |
      (delta > 0 && !have_base ? (number - delta >= 16 ? kQ2FrameOld : kQ2FrameBad) : 0) |
      (held_back > 0 ? kQ2FrameSuppressed : 0));
  s.q2_held_back = static_cast<uint8_t>(held_back);
  Q2View v = have_base ? d.views[base_slot] : Q2View{};
  player_info(m, v, ext_of(s.protocol));
  v.frame = number;
  if (m.u8() != kPacketEntities) {
    error =
        "the frame" + at_byte(m) + " is not followed by its entity list: the recording is damaged";
    return false;
  }
  d.q2_read[kPacketEntities]++;
  Frame to;
  std::vector<std::pair<int, int>> events;
  if (!packet_entities(d, m, have_base ? &d.ring[base_slot] : nullptr, to, events, error))
    return false;
  d.views[slot] = v;
  d.ring[slot] = to;
  d.framed = true;
  d.last_frame = have_base || delta <= 0 ? number : -1;

  // Into the state the window reads.
  std::vector<DemoEntity>& ents = s.entities;
  for (DemoEntity& e : ents) e.present = false;
  for (auto& [n, e] : to) {
    e.present = true;
    if (static_cast<size_t>(n) >= ents.size()) ents.resize(static_cast<size_t>(n) + 1);
    ents[static_cast<size_t>(n)] = e;
  }
  for (size_t k = 0; k < s.players.size(); k++) {
    DemoEntity& p = s.players[k];
    const size_t n = k + 1;
    p = n < ents.size() ? ents[n] : DemoEntity{};
  }
  s.time = static_cast<double>(number) * 0.1;
  s.view_height = static_cast<float>(v.offset[2]) * 0.25f;
  s.angles = {angle16(v.angles[0]), angle16(v.angles[1]), angle16(v.angles[2])};
  s.kick = {static_cast<float>(v.kick[0]) * 0.25f, static_cast<float>(v.kick[1]) * 0.25f,
            static_cast<float>(v.kick[2]) * 0.25f};
  // Its own hit kick and landing dip, which v_jolt takes the place of (q2_own_kick.hpp).
  const Q2OwnShare own =
      step_q2_own_kick(q2_own_kick_in(d.q2_own_kick),
                       {.time = s.time,
                        .kick = s.kick,
                        .view_angles = s.angles,
                        .velocity = {static_cast<float>(v.velocity[0]) * 0.125f,
                                     static_cast<float>(v.velocity[1]) * 0.125f,
                                     static_cast<float>(v.velocity[2]) * 0.125f},
                        .on_ground = (v.pm_flags & ge::classic::kSqOnGround) != 0,
                        .hurt = (v.stats[kSeqFlashes] & 3) != 0,
                        .alive = v.stats[kSeqHealth] > 0 && v.pm_type == 0,
                        .stock = v.stats[kSeqHealth] + v.stats[kSeqArmour]},
                       s.knocks);
  if (view_jolt_strength() > 0) {
    s.kick = s.kick - own.kick;
    s.view_height -= own.eye;
  }
  s.gun_angles = {static_cast<float>(v.gun_angles[0]) * 0.25f,
                  static_cast<float>(v.gun_angles[1]) * 0.25f,
                  static_cast<float>(v.gun_angles[2]) * 0.25f};
  s.gun_offset = {static_cast<float>(v.gun_offset[0]) * 0.25f,
                  static_cast<float>(v.gun_offset[1]) * 0.25f,
                  static_cast<float>(v.gun_offset[2]) * 0.25f};
  s.fov = static_cast<float>(v.fov);
  s.rdflags = v.rdflags;
  s.q2_velocity = {static_cast<float>(v.velocity[0]) * 0.125f,
                   static_cast<float>(v.velocity[1]) * 0.125f,
                   static_cast<float>(v.velocity[2]) * 0.125f};
  s.q2_move_flags = v.pm_flags;
  std::copy(std::begin(v.blend), std::end(v.blend), std::begin(s.q2_blend));
  std::copy(std::begin(v.damage_blend), std::end(v.damage_blend), std::begin(s.q2_damage));
  s.teleport_bit = ext_of(s.protocol) > 0 ? (v.rdflags & 16) != 0 : (v.pm_flags & 128) != 0;
  if (static_cast<size_t>(s.player) < s.players.size()) {
    DemoEntity& me = s.players[static_cast<size_t>(s.player)];
    me.origin = {static_cast<float>(v.origin[0]) * 0.125f, static_cast<float>(v.origin[1]) * 0.125f,
                 static_cast<float>(v.origin[2]) * 0.125f};
    // His body's own turn as sent; with none sent, the lean the game gives one who looks so.
    if (!me.present) me.angles = {std::remainder(s.angles.x, 360.0f) / 3, s.angles.y, 0};
    me.present = true;
    me.weapon_frame = v.gun_frame;
    s.eye = me.origin;
    s.eye.x += static_cast<float>(v.offset[0]) * 0.25f;
    s.eye.y += static_cast<float>(v.offset[1]) * 0.25f;
    s.eye.z += s.view_height;
    s.eye_unset = false;
  }
  std::fill(std::begin(s.stats), std::end(s.stats), 0);
  std::copy(v.stats, v.stats + s.q2_stats.size(), s.q2_stats.begin());  // the bar reads 32
  // A watcher's bar names the player he rides by the place of the name in the server's texts.
  const int named = v.stats[kSeqChase] - layout_of(s.protocol).skins;
  s.chased = named >= 0 && named < 32 ? named : -1;
  if ((v.stats[kSeqFlashes] & 1) != 0) s.hurts++;
  s.stats[kStatHealth] = v.stats[kSeqHealth];
  s.stats[kStatAmmo] = v.stats[kSeqAmmo];
  s.stats[kStatArmour] = v.stats[kSeqArmour];
  s.stats[kStatWeapon] = v.gun_model;
  for (DemoEffect& e : s.effects)  // the arrivals of players not seen until this frame
    if (e.code == kPlaceAtFrame && e.kind == DemoEffectKind::named) {
      e.at = e.end = entity_at(s, e.entity);
      e.code = 0;
      if (is_flash(e.name)) flash_sound(s, e.entity, e.at);  // heard where he is, now known
    }
  for (const auto& [n, event] : events) event_sound(s, n, event, number);
  // A teleporter pad's fountain, a burst each frame (its effect bit).
  for (size_t n = 1; n < ents.size(); n++)
    if (ents[n].present && (ents[n].effects & kSqTeleporterBit) != 0)
      arrival(s, static_cast<int>(n), "sq_fountain");
  return true;
}

void sound(DemoState& s, DemoMsg& m) {
  const int flags = m.u8();
  DemoSound o;
  // An extended recording's index is a word under flag 32.
  o.sound = ext_of(s.protocol) > 0 && (flags & 32) != 0 ? m.u16() : m.u8();
  if ((flags & 1) != 0) o.volume = byte_volume(m.u8());
  if ((flags & 2) != 0) o.attenuation = byte_attenuation(m.u8());
  if ((flags & 16) != 0) m.u8();  // the offset in the frame, ms
  if ((flags & 8) != 0) {
    const int v = m.u16();
    o.entity = v >> 3;
    o.channel = v & 7;
  }
  if ((flags & 4) != 0) {
    o.origin = pos(m);
  } else if (o.entity > 0 && static_cast<size_t>(o.entity) < s.entities.size()) {
    o.origin = s.entities[static_cast<size_t>(o.entity)].origin;
  } else {
    o.origin = s.eye;  // the listener's own
  }
  // A server that sends a hit's or a blast's sound beside its temporary entity (ours does) is
  // heard once: the client already plays that sound for the entity (q2_temp_fx.hpp).
  std::string_view name;
  if (o.sound > 0 && static_cast<size_t>(o.sound) < s.sounds.size())
    name = s.sounds[size_t(o.sound)];
  for (const DemoSound& t : s.started)
    if (t.entity == -1 && t.name != nullptr && !name.empty() && name == t.name) return;
  s.started.push_back(o);
}

// A direction by its index into the protocol's table, into `way` (left alone when null).

}  // namespace detail::q2_demo_dm2

}  // namespace shooters_edge::client
