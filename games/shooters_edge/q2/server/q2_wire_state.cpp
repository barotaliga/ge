// Quake II's protocol 34 server messages, the state written (q2_wire.hpp): flashes and temp
// entities, config strings, an entity's and a player's state from a runner's rows, and their
// deltas.
//
// ge:summary Quake II's wire, server side: temp entities, config strings, entity and player deltas
// ge:keywords q2 wire configstring baseline playerinfo packetentities delta remove old-origin solid
// ge:keywords stats
// ge:skill shooter replay
// ge:test tests/shooters_edge_q2_wire_test.cpp
#include "shooters_edge/q2/server/q2_wire_internal.hpp"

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
// ("te_monster_flash.*" with a value in values[3]) as message 2 (q2/server/q2_flash.hpp).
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

// The configstrings the runner's state gives.
void config_strings(const RulesCommon& c, const Q2WireOptions& opt, std::vector<std::string>& cs) {
  cs.assign(kQ2ConfigStrings, std::string());
  cs[kCsName] = c.world.map_title.empty() ? c.map_name : c.world.map_title;
  cs[1] = c.world.cd_track;  // the music's track
  cs[kCsMaxClients] = std::to_string(c.world.max_clients);
  cs[kCsChecksum] = std::to_string(opt.map_checksum);
  cs[kCsSky] = opt.sky;
  cs[kCsSkyAxis] = opt.sky_axis;
  cs[kCsSkyRotate] = opt.sky_rotate;
  cs[kCsStatusBar] = c.world.status_bar.empty() ? std::string(kStatusBar) : c.world.status_bar;
  cs[kCsModels + 1] = "maps/" + c.map_name + ".bsp";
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
  for (int s = 0; s < sh::kMaxClients; s++)
    if (c.world.clients[s].active)
      cs[size_t(kCsSkins) + size_t(s)] = c.world.clients[s].name + "\\male/grunt";
}

// The solid's packed box (a brush model's 31; a box by its half width, its depth and height).
int packed_solid(const WorldEntity& e, bool brush) {
  if (brush) return 31;
  const int x = std::clamp(static_cast<int>(e.maxs.x / 8), 1, 31);
  const int down = std::clamp(static_cast<int>(-e.mins.z / 8), 1, 31);
  const int up = std::clamp(static_cast<int>((e.maxs.z + 32) / 8), 1, 63);
  return (up << 10) | (down << 5) | x;
}

// Entity `n` as the wire shows it, or not present.
Q2EntityState entity_state(const RulesCommon& c, int n) {
  Q2EntityState s;
  const RulesWorld& w = c.world;
  if (n <= 0 || n >= w.entity_count || n >= kQ2Entities) return s;
  const WorldEntity& e = w.entities[size_t(n)];
  // Drawn, or heard: a speaker has no model but its loop (the sight's 400 units keep it near).
  // A beam has no model of its own (it is sent as the world's, which only has to be non-zero).
  const bool beam = (e.render_fx & kBeam) != 0;
  if (e.free || (e.modelindex <= 0 && e.loop <= 0 && !beam)) return s;
  const bool player = n <= sh::kMaxClients;
  if (player && !w.clients[n - 1].active) return s;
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

// The bits of the fields an entity has three or four of, by index.
constexpr uint32_t kOriginBits[3] = {kOriginX, kOriginY, kOriginZ};
constexpr uint32_t kAngleBits[3] = {kAnglePitch, kAngleYaw, kAngleRoll};
constexpr uint32_t kModelBits[4] = {kModel, kModel2, kModel3, kModel4};

// The bits of the entries that differ between two arrays.
template <class T, size_t N>
uint32_t differing(const T (&was)[N], const T (&now)[N], const uint32_t (&bits)[N]) {
  uint32_t out = 0;
  for (size_t k = 0; k < N; k++)
    if (now[k] != was[k]) out |= bits[k];
  return out;
}

// The flags for a value's width: a byte (`lo`), a word below `long_from` (`hi`), else a long
// (both).
template <class T>
uint32_t width_bits(T v, uint32_t lo, uint32_t hi, T long_from) {
  if (v < 256) return lo;
  return v < long_from ? hi : (lo | hi);
}

// The flags a delta from `from` to `to` sets (`old` forces the old origin).
uint32_t delta_flags(const Q2EntityState& from, const Q2EntityState& to, int number, bool old) {
  uint32_t f = differing(from.origin, to.origin, kOriginBits) |
               differing(from.angles, to.angles, kAngleBits) |
               differing(from.model, to.model, kModelBits);
  if (to.frame != from.frame) f |= to.frame < 256 ? kFrameByte : kFrameShort;
  if (to.skin != from.skin) f |= width_bits<decltype(to.skin)>(to.skin, kSkinLo, kSkinHi, 65536);
  if (to.effects != from.effects)
    f |= width_bits<decltype(to.effects)>(to.effects, kEffectsLo, kEffectsHi, 32768);
  if (to.renderfx != from.renderfx)
    f |= width_bits<decltype(to.renderfx)>(to.renderfx, kRenderLo, kRenderHi, 32768);
  if (to.sound != from.sound) f |= kSoundBit;
  if (to.event) f |= kEvent;
  if (to.solid != from.solid) f |= kSolid;
  if (old || (to.renderfx & kBeam)) f |= kOldOrigin;
  if (number >= 256) f |= kNumberShort;
  return f;
}

void sized(Out& o, uint32_t v, bool lo, bool hi) {
  if (lo && hi)
    o.i32(static_cast<int32_t>(v));
  else if (hi)
    o.i16(static_cast<int32_t>(v));
  else
    o.u8(v);
}

// One entity entry: the header bytes, the number, the fields in the wire's order.
void write_entity(Out& o, uint32_t f, int number, const Q2EntityState& to, bool long_solid) {
  // The header: each byte above the first travels when it holds a bit, and the byte below it
  // says so.
  constexpr uint32_t kMore[3] = {kMore1, kMore2, kMore3};
  for (int byte = 3; byte >= 1; byte--)
    if (((f >> (8 * byte)) & 0xFFu) != 0) f |= kMore[byte - 1];
  o.u8(f & 0xFFu);
  for (int byte = 1; byte <= 3; byte++)
    if (f & kMore[byte - 1]) o.u8((f >> (8 * byte)) & 0xFFu);
  if (f & kNumberShort)
    o.i16(number);
  else
    o.u8(static_cast<uint32_t>(number));
  if (f & kRemove) return;
  for (int k = 0; k < 4; k++)
    if (f & kModelBits[k]) o.u8(static_cast<uint32_t>(to.model[k]));
  if (f & kFrameByte) o.u8(static_cast<uint32_t>(to.frame));
  if (f & kFrameShort) o.i16(to.frame);
  const struct {
    uint32_t value, lo, hi;
  } wide[] = {{to.skin, kSkinLo, kSkinHi},
              {to.effects, kEffectsLo, kEffectsHi},
              {to.renderfx, kRenderLo, kRenderHi}};
  for (const auto& w : wide)
    if (f & (w.lo | w.hi)) sized(o, w.value, (f & w.lo) != 0, (f & w.hi) != 0);
  for (int k = 0; k < 3; k++)
    if (f & kOriginBits[k]) o.i16(to.origin[k]);
  for (int k = 0; k < 3; k++)
    if (f & kAngleBits[k]) o.u8(to.angles[k]);
  if (f & kOldOrigin)
    for (const int32_t v : to.old_origin) o.i16(v);
  if (f & kSoundBit) o.u8(static_cast<uint32_t>(to.sound));
  if (f & kEvent) o.u8(static_cast<uint32_t>(to.event));
  if (f & kSolid) {
    if (long_solid)
      o.i32(q2_long_solid(to.solid));
    else
      o.i16(to.solid);
  }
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

void write_player(Out& o, const Q2PlayerState& a, const Q2PlayerState& b) {
  const auto same3 = [](const auto& x, const auto& y) {
    return x[0] == y[0] && x[1] == y[1] && x[2] == y[2];
  };
  uint16_t f = kGunIndex;  // always, as the game's own server sends it
  if (b.type != a.type) f |= kPmType;
  if (!same3(b.origin, a.origin)) f |= kPmOrigin;
  if (!same3(b.velocity, a.velocity)) f |= kPmVelocity;
  if (b.time != a.time) f |= kPmTime;
  if (b.flags != a.flags) f |= kPmFlags;
  if (b.gravity != a.gravity) f |= kPmGravity;
  if (!same3(b.delta_angles, a.delta_angles)) f |= kPmDelta;
  if (!same3(b.view_offset, a.view_offset)) f |= kViewOffset;
  if (!same3(b.view_angles, a.view_angles)) f |= kViewAngles;
  if (!same3(b.kick, a.kick)) f |= kKick;
  if (b.gun_frame != a.gun_frame) f |= kGunFrame;
  if (std::memcmp(b.blend, a.blend, sizeof b.blend) != 0) f |= kBlend;
  if (b.fov != a.fov) f |= kFov;
  if (b.rdflags != a.rdflags) f |= kRdFlags;
  o.u8(kPlayerInfo);
  o.i16(f);
  if (f & kPmType) o.u8(b.type);
  if (f & kPmOrigin)
    for (const int32_t v : b.origin) o.i16(v);
  if (f & kPmVelocity)
    for (const int32_t v : b.velocity) o.i16(v);
  if (f & kPmTime) o.u8(b.time);
  if (f & kPmFlags) o.u8(b.flags);
  if (f & kPmGravity) o.i16(b.gravity);
  if (f & kPmDelta)
    for (const int16_t v : b.delta_angles) o.i16(v);
  if (f & kViewOffset)
    for (const int8_t v : b.view_offset) o.u8(static_cast<uint8_t>(v));
  if (f & kViewAngles)
    for (const int16_t v : b.view_angles) o.i16(v);
  if (f & kKick)
    for (const int8_t v : b.kick) o.u8(static_cast<uint8_t>(v));
  if (f & kGunIndex) o.u8(b.gun_index);
  if (f & kGunFrame) {
    o.u8(b.gun_frame);
    for (const int8_t v : b.gun_offset) o.u8(static_cast<uint8_t>(v));
    for (const int8_t v : b.gun_angles) o.u8(static_cast<uint8_t>(v));
  }
  if (f & kBlend)
    for (const uint8_t v : b.blend) o.u8(v);
  if (f & kFov) o.u8(b.fov);
  if (f & kRdFlags) o.u8(b.rdflags);
  uint32_t mask = 0;
  for (int i = 0; i < 32; i++)
    if (b.stats[i] != a.stats[i]) mask |= 1u << i;
  o.i32(static_cast<int32_t>(mask));
  for (int i = 0; i < 32; i++)
    if (mask & (1u << i)) o.i16(b.stats[i]);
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
