// Quake II's protocol 34 server messages, the state written (q2_wire.hpp): flashes and temp
// entities, config strings, an entity's and a player's state from a runner's rows, and their
// deltas.
//
// ge:summary Quake II's wire, server side: temp entities, config strings, entity and player deltas
// ge:keywords q2 wire configstring baseline playerinfo packetentities delta remove old-origin solid
// ge:keywords stats
// ge:skill shooter replay
// ge:test tests/shooters_edge_q2_wire_test.cpp
#include "shooters_edge/games/q2/defs/q2_look.hpp"
#include "shooters_edge/games/q2/server/q2_wire_internal.hpp"

namespace shooters_edge::server {

using namespace detail::q2_wire;

std::string q2_temp_entity_name(int code) {
  if (code >= kQ2QuakeLookFirst) return {};  // our own, never a map's
  for (const TeName& t : kTeNames)
    if (t.kind == code) return std::string(t.name);
  return {};
}

namespace detail::q2_wire {

// A player's entry or exit flash for `e` ("sq_login", "sq_logout" on its entity) as the
// protocol's muzzle flash 9 or 10; false for any other effect.
// A gun's flash: a player's shot ("q2_flash", its value in values[0]) as message 1, a monster's
// ("te_monster_flash.*" with a value in values[3]) as message 2 (games/q2/server/q2_flash.hpp).
bool write_flash(Out& o, const NetEvent& e) {
  if (e.text == "q2_flash" && e.ent > 0 && e.ent <= sh::kMaxClients) {
    o.u8(kMuzzleFlash);
    o.i16(e.ent);
    o.u8(static_cast<uint32_t>(e.values[0]) & 255u);
    return true;
  }
  if (e.kind == EventKind::trail_effect && e.text.starts_with("te_monster_flash.")) {
    const int value = static_cast<int>(e.values[3]);
    if (value <= 0 || value > 255 || e.ent <= 0) return true;  // none the protocol has: dropped
    o.u8(kMuzzleFlash2);
    o.i16(e.ent);
    o.u8(static_cast<uint32_t>(value));
    return true;
  }
  const int flash = e.text == "sq_login" ? 9 : e.text == "sq_logout" ? 10 : 0;
  if (flash == 0 || e.ent <= 0 || e.ent > sh::kMaxClients) return false;
  o.u8(kMuzzleFlash);
  o.i16(e.ent);
  o.u8(static_cast<uint32_t>(flash));
  return true;
}

// A temporary entity for `e` onto `o`; false for a name the protocol has none for, and for
// Quake's looks to a viewer that does not read them (`quake_looks` false).
bool write_temp_entity(Out& o, const NetEvent& e, bool quake_looks) {
  // Another game's shot: Quake II's own effect for it, behind the word of whose it was for a viewer
  // that reads it.
  if (const auto told = ge::classic::told_shot(e.text); told.end != ge::classic::ShotEnd::none) {
    if (quake_looks) {
      o.u8(kTempEntity);
      o.u8(kQ2ToldShot);
      o.u8(static_cast<uint32_t>(told.end));
      o.u8(static_cast<uint32_t>(told.weapon));
    }
    NetEvent own = e;
    own.text = ge::classic::q2_told_te(told);
    return write_temp_entity(o, own, quake_looks);
  }
  const TeName* row = nullptr;
  for (const TeName& t : kTeNames)
    if (e.text == t.name) row = &t;
  if (row == nullptr || (row->kind >= kQ2QuakeLookFirst && !quake_looks)) return false;
  const auto point = [&o](sh::Vec3f p) {
    o.i16(coord(p.x));
    o.i16(coord(p.y));
    o.i16(coord(p.z));
  };
  const auto way = [&o, &e] {
    float d[3] = {e.values[0], e.values[1], e.values[2]};
    if (d[0] == 0 && d[1] == 0 && d[2] == 0) d[2] = 1;  // none given: up
    o.u8(static_cast<uint32_t>(ge::classic::protocol::direction_index(d)));
  };
  const sh::Vec3f end = {e.values[0], e.values[1], e.values[2]};
  o.u8(kTempEntity);
  o.u8(row->kind);
  switch (row->body) {
    case TeBody::point:
      point(e.origin);
      break;
    case TeBody::point_dir:
      point(e.origin);
      way();
      break;
    case TeBody::splash: {
      const float n = e.values[3];
      o.u8(n >= 1 ? static_cast<uint32_t>(std::min(n, 255.0f)) : 8u);
      point(e.origin);
      way();
      o.u8(row->kind == 15 || row->kind == 25 || row->kind == 29
               ? static_cast<uint32_t>(e.level & 0xff)
               : row->colour);  // its event's own
      break;
    }
    case TeBody::line:
      point(e.origin);
      point(end);
      break;
    case TeBody::count:
      o.i16(static_cast<int>(e.values[0]));
      break;
    case TeBody::count_point: {  // the times asked for, 1..255 (none: once), then the point
      const float n = e.values[3];
      o.u8(n >= 1 ? static_cast<uint32_t>(std::min(n, 255.0f)) : 1u);
      point(e.origin);
      break;
    }
    case TeBody::entity_line:
      o.i16(std::clamp(e.ent, 0, kQ2Entities - 1));
      point(e.origin);
      point(end);
      break;
    case TeBody::cable:  // its holder, his origin, the hook, then the cable's start off him
      o.i16(std::clamp(e.ent, 0, kQ2Entities - 1));
      point(e.origin);
      point(end);
      point(e.offset);
      break;
    case TeBody::id_point:  // an id (the event's `level`), then the point
      o.i16(e.level & 0x7fff);
      point(e.origin);
      break;
    case TeBody::lightning:  // the source (the tesla), the target, then from and to
      o.i16(std::clamp(e.level, 0, kQ2Entities - 1));
      o.i16(std::clamp(e.ent, 0, kQ2Entities - 1));
      point(e.origin);
      point(end);
      break;
    case TeBody::steam:  // speed in dir.x, the length (ms) in dir.y
      o.i16(e.ent);
      o.u8(static_cast<uint32_t>(std::clamp(e.values[3], 0.0f, 255.0f)));
      point(e.origin);
      way();
      o.u8(static_cast<uint32_t>(e.level & 0xff));
      o.i16(static_cast<int>(e.dir.x));
      if (e.ent != -1) o.i32(static_cast<int64_t>(e.dir.y));
      break;
  }
  return true;
}

// The wire's model number for the runner's: the map itself is 1, so every other is one up.
int wire_model(int ours) { return ours <= 0 ? 0 : ours + 1; }

// The status bar of rules that send none, in the layout language a client draws (y from the bottom,
// x from the centre, the big numbers of health, ammunition and armour by their stats 1, 3 and 5).
// A longer one (Quake II's own, q2_bar.hpp) runs on into the slots after 5, as a client
// reads it.
constexpr const char* kStatusBar = "yb -24 xv 16 hnum xv 116 anum xv 216 rnum";

// The configstrings the runner's state gives, as views into it: the few it has to spell are kept
// beside them. A frame holds them against what its viewer has, for every viewer, and nearly all
// are as they were: none is copied to find that out.
void ConfigViews::read(const RulesCommon& c, const Q2WireOptions& opt) {
  cs.fill({});
  size_t n = 0;
  const auto spelt = [&](std::string s) -> std::string_view { return own[n++] = std::move(s); };
  cs[kCsName] = c.world.map_title.empty() ? c.map_name : c.world.map_title;
  cs[1] = c.world.cd_track;  // the music's track
  cs[kCsMaxClients] = spelt(std::to_string(c.world.max_clients));
  cs[kCsChecksum] = spelt(std::to_string(opt.map_checksum));
  cs[kCsSky] = opt.sky;
  cs[kCsSkyAxis] = opt.sky_axis;
  cs[kCsSkyRotate] = opt.sky_rotate;
  cs[kCsStatusBar] = c.world.status_bar.empty() ? kStatusBar : std::string_view(c.world.status_bar);
  cs[kCsModels + 1] = spelt("maps/" + c.map_name + ".bsp");
  for (size_t i = 1; i < c.models.size(); i++) {
    const int at = wire_model(static_cast<int>(i));
    if (at < 256) cs[size_t(kCsModels) + size_t(at)] = c.models[i];
  }
  for (size_t i = 1; i < c.sounds.size() && i < 256; i++) cs[kCsSounds + i] = c.sounds[i];
  for (size_t i = 1; i < c.world.images.size() && i < 256; i++)
    cs[kCsImages + i] = c.world.images[i];
  for (size_t i = 1; i < c.world.item_names.size() && i < 256; i++)
    cs[kCsItems + i] = c.world.item_names[i];
  for (int i = 0; i < kLightStyles && i < kWorldLightStyles; i++)
    cs[size_t(kCsLights) + size_t(i)] = c.world.lightstyles[i];
  for (int s = 0; s < sh::kMaxClients; s++) {
    const WorldClient& wc = c.world.clients[s];
    if (!wc.active) continue;
    cs[size_t(kCsSkins) + size_t(s)] =
        spelt(wc.name + "\\" + ge::classic::q2_plain_look(info_value(wc.userinfo, "skin")));
    if (c.world.names_apart) cs[size_t(ge::classic::protocol::kQ2Cs.general) + size_t(s)] = wc.name;
  }
}

void config_strings(const RulesCommon& c, const Q2WireOptions& opt, std::vector<std::string>& cs) {
  ConfigViews v;
  v.read(c, opt);
  cs.assign(v.cs.begin(), v.cs.end());
}

// The solid's packed box (a brush model's 31; a box by its half width, its depth and height).
int packed_solid(const WorldEntity& e, bool brush) {
  if (brush) return 31;
  const int x = std::clamp(static_cast<int>(e.maxs.x / 8), 1, 31);
  const int down = std::clamp(static_cast<int>(-e.mins.z / 8), 1, 31);
  const int up = std::clamp(static_cast<int>((e.maxs.z + 32) / 8), 1, 63);
  return (up << 10) | (down << 5) | x;
}

// Whether the wire shows entity `n` at all.
bool entity_shown(const RulesCommon& c, int n) {
  const RulesWorld& w = c.world;
  if (n <= 0 || n >= w.entity_count || n >= kQ2Entities) return false;
  const WorldEntity& e = w.entities[size_t(n)];
  // Drawn, or heard: a speaker has no model but its loop (the sight's 400 units keep it near).
  // A beam has no model of its own (it is sent as the world's, which only has to be non-zero).
  if (e.free || (e.modelindex <= 0 && e.loop <= 0 && (e.render_fx & kBeam) == 0)) return false;
  return n > sh::kMaxClients || w.clients[n - 1].active;
}

// Entity `n` as the wire shows it, or not present.
Q2EntityState entity_state(const RulesCommon& c, int n) {
  Q2EntityState s;
  if (!entity_shown(c, n)) return s;
  const WorldEntity& e = c.world.entities[size_t(n)];
  const bool beam = (e.render_fx & kBeam) != 0;
  const bool player = n <= sh::kMaxClients;
  s.present = true;
  const float o[3] = {e.origin.x, e.origin.y, e.origin.z};
  const float a[3] = {e.angles.x, e.angles.y, e.angles.z};
  for (int k = 0; k < 3; k++) {
    s.origin[k] = coord(o[k]);
    s.angles[k] = angle8(a[k]);
  }
  std::memcpy(s.old_origin, s.origin, sizeof s.origin);
  s.model[0] = beam ? 1 : wire_model(e.modelindex);
  if (beam) {  // drawn to its far end: the old origin
    const float to[3] = {e.beam_end.x, e.beam_end.y, e.beam_end.z};
    for (int k = 0; k < 3; k++) s.old_origin[k] = coord(to[k]);
  }
  s.frame = e.frame;
  s.skin = static_cast<uint32_t>(e.skin);
  if (player) {
    // A player is drawn from his client info (model 255, the low byte of the skin his slot), his
    // carried weapon a second model (255 too), chosen by the skin's high byte: its place among
    // the model list's carried names ("#..."), from 1.
    s.model[0] = 255;
    s.skin = static_cast<uint32_t>(n - 1);
    if (e.carried_model > 0) {
      uint32_t place = 0;
      for (int i = 1; i <= e.carried_model && size_t(i) < c.models.size(); i++)
        if (!c.models[size_t(i)].empty() && c.models[size_t(i)][0] == '#') place++;
      s.model[1] = 255;
      s.skin |= place << 8;
    }
    s.model[2] = wire_model(e.worn_model);
  }
  s.effects = static_cast<uint32_t>(e.effects);
  s.renderfx = static_cast<uint32_t>(e.render_fx);
  s.event = e.event;
  s.sound = e.loop > 0 && e.loop < 256 ? e.loop : 0;  // the loop it carries
  const std::string& model =
      size_t(e.modelindex) < c.models.size() ? c.models[size_t(e.modelindex)] : std::string();
  const bool brush = !model.empty() && model[0] == '*';
  if (!beam && (player || brush || e.solid_box)) s.solid = packed_solid(e, brush);
  return s;
}

Q2PlayerState player_state(const RulesCommon& c, int slot, const ge::classic::Q2State* move) {
  Q2PlayerState p;
  const RulesWorld& w = c.world;
  const WorldClient& wc = w.clients[slot];
  const size_t n = size_t(slot) + 1;
  const WorldEntity e = n < w.entities.size() ? w.entities[n] : WorldEntity{};
  if (move) {
    p.type = static_cast<uint8_t>(move->type);
    for (int k = 0; k < 3; k++) {
      p.origin[k] = move->origin[k];
      p.velocity[k] = move->velocity[k];
      p.delta_angles[k] = move->delta_angles[k];
    }
    p.time = move->time;
    p.flags = move->flags;
    p.gravity = move->gravity;
  } else {
    const float o[3] = {e.origin.x, e.origin.y, e.origin.z};
    const float v[3] = {e.velocity.x, e.velocity.y, e.velocity.z};
    for (int k = 0; k < 3; k++) {
      p.origin[k] = coord(o[k]);
      p.velocity[k] = coord(v[k]);
    }
    p.gravity = 800;
  }
  p.view_offset[2] = quarter(wc.numbers.view_z);
  if (wc.numbers.view_set)  // the rules' own view: the bob, the tilts and the kicks
    for (int k = 0; k < 3; k++) {
      p.view_offset[k] = quarter(wc.numbers.view_offset[k]);
      p.kick[k] = quarter(wc.numbers.kick[k]);
      p.gun_offset[k] = quarter(wc.numbers.gun_offset[k]);
      p.gun_angles[k] = quarter(wc.numbers.gun_angles[k]);
    }
  const float va[3] = {e.view_angles.x, e.view_angles.y, e.view_angles.z};
  for (int k = 0; k < 3; k++) p.view_angles[k] = angle16(va[k]);
  p.gun_index = static_cast<uint8_t>(wire_model(wc.numbers.weapon_model));
  p.gun_frame = static_cast<uint8_t>(static_cast<int>(wc.numbers.weapon_frame));
  p.fov = 90;
  p.rdflags = static_cast<uint8_t>(wc.numbers.rdflags);
  for (int k = 0; k < 4; k++)  // each part as a byte, cut down
    p.blend[k] = static_cast<uint8_t>(std::clamp(wc.numbers.blend[k], 0.0f, 1.0f) * 255.0f);
  if (!c.world.status_bar.empty()) {  // the rules' own stats for their own bar
    for (int k = 0; k < 32; k++) p.stats[k] = wc.numbers.stats[k];
  } else {
    p.stats[1] = static_cast<int16_t>(static_cast<int>(wc.numbers.health));
    p.stats[3] = static_cast<int16_t>(static_cast<int>(wc.numbers.current_ammo));
    p.stats[5] = static_cast<int16_t>(static_cast<int>(wc.numbers.armour));
  }
  return p;
}

// A later protocol's viewer reads the solid as a long (36, and 35 from minor 1905).
bool long_solid(const Q2WireOptions& opt) {
  return opt.protocol == 36 || (opt.protocol == 35 && opt.minor >= 1905);
}

bool to_slot(const NetEvent& e, int slot) { return (e.to >> slot) & 1u; }

// The most bytes this frame's block may take: the block's own 1400, or less when the packet's
// room (the reliable data it carries, and `written` more when this frame's reliable data joins
// it, with 64 for the messages the caller adds after) leaves less; never under 64.
size_t frame_cap(const Q2Wire& w, size_t written) {
  if (w.room == 0) return size_t(kQ2MaxBlock);
  const size_t taken = w.room_grows ? written + 64 : 0;
  const size_t left = taken < w.room ? w.room - taken : 0;
  return std::clamp(left, size_t{64}, size_t(kQ2MaxBlock));
}

// The bytes the entities may fill of a frame of `cap` bytes: the list's end and the effects' and
// sounds' share (200 bytes, or a quarter of a short frame) kept.
size_t entity_room(size_t cap) { return cap - 2 - std::min(size_t{200}, cap / 4); }

// The viewer's eye for the cut (map units): the player state's origin and view offset.
void sight_eye(const Q2PlayerState& p, float eye[3]) {
  for (int k = 0; k < 3; k++)
    eye[k] = static_cast<float>(p.origin[k]) / 8.0f + static_cast<float>(p.view_offset[k]) / 4.0f;
}

}  // namespace detail::q2_wire

}  // namespace shooters_edge::server
