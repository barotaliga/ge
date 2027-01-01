// The multiplayer protocol's messages (version 28) as a client recording's packets and a
// multiview recording's records carry them (demo.hpp): every message read to its end so the next
// one is found, and the few that matter kept: the server data (the protocol's extensions, the
// recording player's slot), the model list's first entry (the map), the players' origins, the
// entity lists against their baselines and earlier frames, the stats, the intermission.
// `docs/shooters-edge.md` § Demos lists what is read; the protocol's own tables are the protocol
// note's (M18g).
//
// EXTENSIONS: the server data may open with extension families (a 4-byte tag and a bit set
// each) before the version. The ones that change how a message reads are honoured: wider
// coordinates (every coordinate a float and every angle 16 bits; or only origins as floats),
// the teleport kind byte on a view set, the entity number's two high bits, the 16-bit model
// index, an entity's transparency and colour bytes, the extended sound, the entity-delta forms
// of statics and baselines. A message id outside the table is refused with its number.
//
// ge:summary The multiplayer protocol's messages read off a client recording's packets
// ge:keywords multiplayer protocol-28 serverdata modellist playerinfo packet-entities delta
// ge:keywords extensions float-coords baseline updatestat intermission read_client_messages
// ge:skill shooter
// ge:test tests/shooters_edge_demo_test.cpp
#include <algorithm>
#include <cstdlib>
#include <string>
#include <utility>

#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/client/q1_demo.hpp"

namespace shooters_edge::client {

namespace {

// A `\key\value\key\value` info string's value for `key` ("" when absent).
std::string info_field(const std::string& info, const std::string& key) {
  size_t at = 0;
  while (at < info.size() && info[at] == '\\') {
    const size_t k_end = info.find('\\', at + 1);
    if (k_end == std::string::npos) return "";
    const size_t v_end = std::min(info.find('\\', k_end + 1), info.size());
    if (info.compare(at + 1, k_end - at - 1, key) == 0)
      return info.substr(k_end + 1, v_end - k_end - 1);
    at = v_end;
  }
  return "";
}

// `key` set to `value` in an ordered key list (added at its end when new).
void set_key(std::vector<std::pair<std::string, std::string>>& keys, const std::string& key,
             const std::string& value) {
  for (auto& [k, v] : keys)
    if (k == key) {
      v = value;
      return;
    }
  keys.emplace_back(key, value);
}

// Every key of a `\\key\\value...` info string set in `keys`.
void set_info(std::vector<std::pair<std::string, std::string>>& keys, const std::string& info) {
  size_t at = 0;
  while (at < info.size() && info[at] == '\\') {
    const size_t k_end = info.find('\\', at + 1);
    if (k_end == std::string::npos) return;
    const size_t v_end = std::min(info.find('\\', k_end + 1), info.size());
    set_key(keys, info.substr(at + 1, k_end - at - 1), info.substr(k_end + 1, v_end - k_end - 1));
    at = v_end;
  }
}

// A user info key that is on: anything but nothing and 0.
bool says_yes(const std::string& v) { return !v.empty() && v != "0"; }

// A colour key's value (`topcolor`, `bottomcolor`) as the palette's colour row, 0..13: its
// leading digits, held to the rows a player can wear; 0 when it has none.
int colour_of(const std::string& v) {
  int n = 0;
  for (char ch : v) {
    if (ch < '0' || ch > '9' || n > 99) break;
    n = n * 10 + (ch - '0');
  }
  return std::clamp(n, 0, 13);
}

// Extension families' tags, the four letters read little-endian.
constexpr uint32_t kFamilyFte = 0x58455446, kFamilyFte2 = 0x32455446, kFamilyMvd = 0x3144564D;
// Their bits that change how a message reads.
constexpr uint32_t kFteScale = 0x2, kFteTrans = 0x8, kFteModelDbl = 0x1000,
                   kFteFloatCoords = 0x8000, kFteChunkedDownloads = 0x20000000;
constexpr size_t kChunkBytes = 1024;  // a chunked download's chunk
constexpr uint32_t kMvdFloatCoords = 0x1, kMvdHighLagTeleport = 0x2, kMvdWeaponPred = 0x80;

constexpr int kMostEntities = 2048;

// An entity delta's flag word: the number in bits 0..8, these above it; the more-bits byte's
// flags land in bits 0..7 once the number is masked off, the even-more byte's in 16..23.
enum : int {
  kOrigin1 = 1 << 9,
  kOrigin2 = 1 << 10,
  kOrigin3 = 1 << 11,
  kAngle2 = 1 << 12,
  kFrame = 1 << 13,
  kRemove = 1 << 14,
  kMoreBits = 1 << 15,
  kAngle1 = 1 << 0,
  kAngle3 = 1 << 1,
  kModel = 1 << 2,
  kColormap = 1 << 3,
  kSkin = 1 << 4,
  kEffects = 1 << 5,
  kEvenMore = 1 << 7,
  kScale = 1 << 16,
  kTrans = 1 << 17,
  kModelDbl = 1 << 19,
  kEntityPlus512 = 1 << 21,
  kEntityPlus1024 = 1 << 22,
  kYetMore = 1 << 23,
  kColourMod = 1 << 26,
};

struct Wire {
  bool float_coords = false;   // every coordinate a float, every angle 16 bits
  bool float_origins = false;  // origins alone as floats
  bool fte = false;            // the even-more byte may follow
};

Wire wire_of(const Demo& d) {
  return {(d.ext_fte & kFteFloatCoords) != 0, (d.ext_mvd & kMvdFloatCoords) != 0, d.ext_fte != 0};
}

float coord(DemoMsg& m, const Wire& w) {
  return w.float_coords ? m.f32() : static_cast<float>(m.i16()) * 0.125f;
}
float origin(DemoMsg& m, const Wire& w) { return w.float_origins ? m.f32() : coord(m, w); }
float angle(DemoMsg& m, const Wire& w) {
  return w.float_coords ? static_cast<float>(m.i16()) * (360.0f / 65536.0f)
                        : static_cast<float>(m.i8()) * (360.0f / 256.0f);
}
float angle16(DemoMsg& m) { return static_cast<float>(m.i16()) * (360.0f / 65536.0f); }

using Frame = std::vector<std::pair<int, DemoEntity>>;

// The flags of an entity delta after its word (the more, even-more and yet-more bytes), and its
// number with the high bits.
int delta_flags(DemoMsg& m, int word, const Wire& w, int& number) {
  number = word & 511;
  int bits = word & ~511;
  if ((bits & kMoreBits) != 0) bits |= m.u8();
  if (w.fte && (bits & kEvenMore) != 0) bits |= m.u8() << 16;
  if (w.fte && (bits & kYetMore) != 0) bits |= m.u8() << 24;
  if ((bits & kEntityPlus512) != 0) number += 512;
  if ((bits & kEntityPlus1024) != 0) number += 1024;
  return bits;
}

// An entity delta's fields onto `e`.
void delta_fields(DemoMsg& m, int bits, const Wire& w, DemoEntity& e) {
  // The model: a byte, 256 on under the wide bit beside it; the wide bit alone is a whole short.
  if ((bits & kModel) != 0)
    e.model = m.u8() + ((bits & kModelDbl) != 0 ? 256 : 0);
  else if ((bits & kModelDbl) != 0)
    e.model = m.u16();
  if ((bits & kFrame) != 0) e.frame = m.u8();
  if ((bits & kColormap) != 0) m.u8();
  if ((bits & kSkin) != 0) e.skin = m.u8();
  if ((bits & kEffects) != 0) e.effects = m.u8();
  if ((bits & kOrigin1) != 0) e.origin.x = origin(m, w);
  if ((bits & kAngle1) != 0) e.angles.x = angle(m, w);
  if ((bits & kOrigin2) != 0) e.origin.y = origin(m, w);
  if ((bits & kAngle2) != 0) e.angles.y = angle(m, w);
  if ((bits & kOrigin3) != 0) e.origin.z = origin(m, w);
  if ((bits & kAngle3) != 0) e.angles.z = angle(m, w);
  if ((bits & kScale) != 0) e.scale = byte_scale(m.u8());
  if ((bits & kTrans) != 0) e.alpha = byte_alpha(m.u8());
  if ((bits & kColourMod) != 0)
    for (float& c : e.colormod) c = byte_colormod(m.u8());
}

// A player's model just read whose bit 256 is on his skin's high bit (under model-double).
void wide_player_model(const Demo& d, DemoEntity& p) {
  if ((d.ext_fte & kFteModelDbl) == 0 || (p.skin & 128) == 0) return;
  p.model += 256;
  p.skin &= 127;
}

DemoEntity read_spawn(DemoMsg& m, const Wire& w) {
  DemoEntity e;
  e.model = m.u8();
  e.frame = m.u8();
  m.u8();  // colormap
  e.skin = m.u8();
  float o[3], a[3];
  for (int i = 0; i < 3; i++) {
    o[i] = origin(m, w);
    a[i] = angle(m, w);
  }
  e.origin = {o[0], o[1], o[2]};
  e.angles = {a[0], a[1], a[2]};
  return e;
}

const DemoEntity& baseline(const Demo& d, int n) {
  static const DemoEntity kNone;
  return static_cast<size_t>(n) < d.baselines.size() ? d.baselines[static_cast<size_t>(n)] : kNone;
}

// A full list (47: each entity from its baseline) or a delta list (48: from the frame named by
// its sequence byte, an entity not named kept as it was), into the ring's slot for this packet
// and the state's entities.
bool packet_entities(Demo& d, DemoMsg& m, bool delta, std::string& error) {
  const Wire w = wire_of(d);
  // A multiview recording deltas each list against the one written before it, whatever its
  // sequence byte says, so it keeps one slot.
  const bool one = d.state.format == DemoFormat::multiview;
  Frame from;
  if (delta) {
    const int seq = m.u8();
    from = d.ring[one ? 0 : static_cast<size_t>(seq & 63)];
  }
  Frame to;
  size_t old = 0;
  for (;;) {
    const int word = m.u16();
    if (m.bad) break;
    int n = 0;
    const int bits = word == 0 ? 0 : delta_flags(m, word, w, n);
    if (word != 0 && n >= kMostEntities) {
      error = "an entity list names entity " + std::to_string(n);
      return false;
    }
    // A delta list keeps every older entity it does not name, in number order.
    for (; delta && old < from.size() && (word == 0 || from[old].first < n); old++)
      to.push_back(from[old]);
    if (word == 0) break;
    DemoEntity e = baseline(d, n);
    if (delta && old < from.size() && from[old].first == n) e = from[old++].second;
    if ((bits & kRemove) != 0) continue;
    delta_fields(m, bits, w, e);
    to.emplace_back(n, e);
  }
  std::vector<DemoEntity>& ents = d.state.entities;
  for (DemoEntity& e : ents) e.present = false;
  for (auto& [n, e] : to) {
    e.present = true;
    if (static_cast<size_t>(n) >= ents.size()) ents.resize(static_cast<size_t>(n) + 1);
    ents[static_cast<size_t>(n)] = e;
  }
  d.ring[one ? 0 : d.incoming & 63] = std::move(to);
  return true;
}

// Whether the server offers the visible weapons (its `*z_ext` has their bit).
bool offers_vweps(const DemoState& s) {
  for (const auto& [key, value] : s.serverinfo)
    if (key == "*z_ext")
      return (static_cast<uint32_t>(std::atoi(value.c_str())) & ge::classic::kVwepExtBit) != 0;
  return false;
}

// When a player's machine was last heard from, by the age his moves are sent with. The byte stops
// at 255 ms: from there his silence is counted from the first frame that said so, and one who was
// out of sight comes back as silent as the byte says, no more.
constexpr int kAgeFull = 255;
constexpr double kSentGap = 0.25;  // s without his state: he was out of sight

void note_heard(DemoState& s, size_t slot, int age_ms) {
  const double by_byte = s.time - age_ms / 1000.0;
  const bool in_sight = s.time - s.state_sent_s[slot] < kSentGap && s.heard_s[slot] <= s.time;
  s.heard_s[slot] = age_ms >= kAgeFull && in_sight ? std::min(s.heard_s[slot], by_byte) : by_byte;
  s.state_sent_s[slot] = s.time;
}

void player_info(Demo& d, DemoMsg& m) {
  const Wire w = wire_of(d);
  const int slot = m.u8();
  int flags = m.u16();
  // The extra flags byte follows under scale or transparency.
  if ((d.ext_fte & (kFteScale | kFteTrans)) != 0 && (flags & 0x8000) != 0) flags |= m.u8() << 16;
  DemoEntity p;
  const float x = origin(m, w), y = origin(m, w), z = origin(m, w);
  p.origin = {x, y, z};
  p.frame = m.u8();
  const int age_ms = (flags & 0x1) != 0 ? m.u8() : 0;  // since his last move (255: that or more)
  int impulse = 0;           // the visible weapon, when the server offers them
  if ((flags & 0x2) != 0) {  // a delta usercmd from the null command
    const int bits = m.u8();
    // Protocol 26 and older: the yaw always there, the moves a byte each (times 8), the msec only
    // under bit 0x80; 27 and 28: the yaw under 0x80, the moves shorts, the msec always.
    const bool old = d.state.protocol <= 26;
    float a[3] = {0, 0, 0};
    if ((bits & 0x01) != 0) a[0] = angle16(m);
    if (old || (bits & 0x80) != 0) a[1] = angle16(m);
    if ((bits & 0x02) != 0) a[2] = angle16(m);
    p.angles = {a[0], a[1], a[2]};
    for (int k : {0x04, 0x08, 0x10}) {
      if ((bits & k) == 0) continue;
      if (old)
        m.u8();
      else
        m.i16();
    }
    if ((bits & 0x20) != 0) m.u8();
    if ((bits & 0x40) != 0) impulse = m.u8();
    if (!old || (bits & 0x80) != 0) m.u8();  // msec
  }
  float vel[3] = {0, 0, 0};  // a part left out is 0
  for (int i = 0; i < 3; i++)
    if ((flags & (0x4 << i)) != 0) vel[i] = static_cast<float>(m.i16());
  // A model left out is the server's player model (`progs/player.mdl`), not none.
  p.model = (flags & 0x20) != 0 ? m.u8() : d.player_model;
  if ((flags & 0x40) != 0) p.skin = m.u8();
  if ((flags & 0x20) != 0) wide_player_model(d, p);
  if ((flags & 0x80) != 0) p.effects = m.u8();
  ge::classic::WeaponState weapon;
  if ((flags & 0x100) != 0) {
    p.weapon_frame = m.u8();
    // Weapon prediction's byte, and the weapon's state when it is nonzero.
    if ((d.ext_mvd & kMvdWeaponPred) != 0 && m.u8() != 0) {
      weapon.known = true;
      weapon.impulse = m.u8();
      weapon.weapon = ge::classic::weapon_off_wire(m.i16());
      weapon.clock = m.f32();
      weapon.attack_finished = m.f32();
      weapon.next_think = m.f32();
      weapon.step = m.u8();
      weapon.ping_ms = m.u8();
      weapon.flags = m.u8();
      for (int& a : weapon.ammo) a = m.u8();
    }
    weapon.frame = p.weapon_frame;
  }
  // The extra byte's look: scale (bit 16), transparency (17), fatness (18, not drawn), the tint
  // (19; no server sends it for a player, but it is read).
  p.scale = (flags & (1 << 16)) != 0 ? player_byte_scale(m.u8()) : 1.0f;
  p.alpha = (flags & (1 << 17)) != 0 ? player_byte_alpha(m.u8()) : 1.0f;
  if ((flags & (1 << 18)) != 0) m.u8();
  if ((flags & (1 << 19)) != 0)
    for (float& c : p.colormod) c = byte_colormod(m.u8());
  p.dead = (flags & 0x200) != 0;
  p.gib = (flags & 0x400) != 0;
  // The impulse is the player's visible weapon while the server offers them (it never sends a
  // real impulse here); a gibbed player carries none.
  if (!p.gib && offers_vweps(d.state)) p.vwep = impulse;
  p.present = true;
  if (slot >= 0 && slot < 32) {
    note_heard(d.state, static_cast<size_t>(slot), age_ms);
    d.state.players[static_cast<size_t>(slot)] = p;
    d.state.player_velocity[static_cast<size_t>(slot)] = {vel[0], vel[1], vel[2]};
    d.state.player_velocity_read |= 1u << slot;
  }
  if (slot == d.state.player) {
    d.state.velocity = {vel[0], vel[1], vel[2]};
    d.state.velocity_read = true;
    d.state.own_weapon = weapon;
  }
}

// A multiview recording's `playerinfo`: the slot, the field bits, the frame, then the fields the
// bits name in the order origin, angles (16 bits each, the pitch the view's own), model, skin,
// effects, weapon frame. A field left out keeps the player's last value; the dead and gib bits
// are the player's state this frame.
void multiview_player(Demo& d, DemoMsg& m) {
  constexpr int kMvAngles = 8;  // 8, 16, 32: the three angles; 1, 2, 4: the three origins
  constexpr int kMvEffects = 64, kMvSkin = 128, kMvDead = 256, kMvGib = 512;
  constexpr int kMvWeaponFrame = 1024, kMvModel = 2048;
  const Wire w = wire_of(d);
  const int slot = m.u8();
  const int bits = m.u16();
  DemoEntity scratch;
  DemoEntity& p = slot >= 0 && slot < 32 ? d.state.players[static_cast<size_t>(slot)] : scratch;
  p.frame = m.u8();
  float* o[3] = {&p.origin.x, &p.origin.y, &p.origin.z};
  float* a[3] = {&p.angles.x, &p.angles.y, &p.angles.z};
  for (int i = 0; i < 3; i++)
    if ((bits & (1 << i)) != 0) *o[i] = origin(m, w);
  for (int i = 0; i < 3; i++)
    if ((bits & (kMvAngles << i)) != 0) *a[i] = angle16(m);
  if ((bits & kMvModel) != 0) p.model = m.u8();
  if ((bits & kMvSkin) != 0) p.skin = m.u8();
  if ((bits & kMvModel) != 0) wide_player_model(d, p);
  if ((bits & kMvEffects) != 0) p.effects = m.u8();
  if ((bits & kMvWeaponFrame) != 0) p.weapon_frame = m.u8();
  p.dead = (bits & kMvDead) != 0;
  p.gib = (bits & kMvGib) != 0;
  p.present = true;
}

bool server_data(Demo& d, DemoMsg& m, std::string& error) {
  DemoState& s = d.state;
  d.ext_fte = d.ext_mvd = 0;
  s.vweps.clear();  // a level's list comes in its own signon
  s.team.clear();   // and its team lines after it
  int32_t v = m.i32();
  for (int i = 0; i < 8 && !m.bad; i++, v = m.i32()) {
    const uint32_t tag = static_cast<uint32_t>(v);
    // Some 2007 recorders wrote the extensions' tag with its first byte lost; the other three
    // bytes and the flags after it are the tag's own.
    if (tag == kFamilyFte || (tag & 0xFFFFFF00u) == (kFamilyFte & 0xFFFFFF00u))
      d.ext_fte = static_cast<uint32_t>(m.i32());
    else if (tag == kFamilyMvd)
      d.ext_mvd = static_cast<uint32_t>(m.i32());
    else if (tag == kFamilyFte2)
      m.i32();  // voice among them: its message is read whether or not the bit is set
    else
      break;
  }
  s.protocol = v;
  // 26 differs from 28 only in the command inside a player's info, 25 also in the sound and model
  // lists (no start before the names, no next chunk after), 24 also has no movement settings in
  // its server data; 27 is read as 28.
  if (v < 24 || v > 28) {
    error = "the server data names protocol " + std::to_string(v) +
            ", and only protocol 24 to 28 recordings can be played";
    return false;
  }
  m.i32();  // the spawn count
  s.game = m.str();
  if (s.format == DemoFormat::multiview) {
    m.f32();  // the server's time where a client's recording has its slot
  } else {
    const int slot = m.u8();
    s.player = slot & 127;  // bit 7: the recorder was a spectator
    d.recorder = s.player;
    d.recorder_watches = (slot & 128) != 0;
    d.unmatched_since = -1;
  }
  s.title = m.str();                    // the level's title
  if (v >= 25) m.skip(size_t{10} * 4);  // the movement settings
  s.levels++;
  s.light_styles = {};
  s.places = {};
  s.map.clear();
  s.models.assign(1, "");
  s.sounds.assign(1, "");
  s.intermission = false;
  s.eye_unset = true;  // until the player's first state or the intermission
  s.ended_at = s.finale_at = -1;
  s.paused = false;
  s.finale.clear();
  s.entities.clear();
  s.statics.clear();
  s.static_sounds.clear();
  s.items_back.clear();
  d.baselines.clear();
  for (Frame& f : d.ring) f.clear();
  for (DemoEntity& p : s.players) p = DemoEntity{};
  s.player_velocity_read = 0;
  for (auto& st : d.player_stats) st.fill(0);
  s.frags.fill(0);
  for (std::string& n : s.names) n.clear();
  return true;
}

// A precache list's chunk: where it starts, the names, where the next chunk starts (0: the last).
// Before protocol 26 (`whole`) the list came in one piece: the names alone, from 1.
void name_list(DemoMsg& m, std::vector<std::string>& list, bool wide_start, bool whole) {
  size_t at = whole ? 1 : static_cast<size_t>(wide_start ? m.u16() : m.u8()) + 1;
  for (std::string name = m.str(); !name.empty() && !m.bad; name = m.str(), at++) {
    if (list.size() <= at) list.resize(at + 1);
    list[at] = name;
  }
  if (!whole) m.u8();
}

bool temp_entity(DemoMsg& m, const Wire& w, DemoState& s, std::string& error) {
  DemoEffect e;
  e.code = m.u8();
  const auto point = [&] {
    const float x = coord(m, w), y = coord(m, w);
    return sh::Vec3f{x, y, coord(m, w)};
  };
  switch (e.code) {
    case 2:  // gunshot, blood: a count and a point
    case 12:
      e.kind = e.code == 2 ? DemoEffectKind::gunshot : DemoEffectKind::blood;
      e.count = m.u8();
      break;
    case 0:  // the spikes
    case 1:
    case 7:
    case 8:
      e.kind = DemoEffectKind::spike;
      e.count = e.code == 1 ? 2 : 1;
      break;
    case 3:  // the explosions
    case 4:
      e.kind = DemoEffectKind::explosion;
      break;
    case 10:
      e.kind = DemoEffectKind::lava;
      break;
    case 11:
      e.kind = DemoEffectKind::teleport;
      break;
    case 13:  // the beam's blood
      e.kind = DemoEffectKind::blood;
      break;
    case 5:  // the beams: an entity and two points
    case 6:
    case 9:
      e.kind = DemoEffectKind::beam;
      e.entity = m.i16();
      break;
    default:
      error =
          "a temporary entity of kind " + std::to_string(e.code) + " is not one the protocol has";
      return false;
  }
  e.at = point();
  e.end = e.kind == DemoEffectKind::beam ? point() : e.at;
  if (!m.bad) s.effects.push_back(e);
  return true;
}

sh::Vec3f point(DemoMsg& m, const Wire& w) {
  const float x = coord(m, w), y = coord(m, w), z = coord(m, w);
  return {x, y, z};
}

// The sound message: the entity (bits 3..12) and channel (0..2) in a short whose top bits say a
// volume byte and an attenuation byte follow, the sound's index, the point.
void sound(DemoState& s, DemoMsg& m, const Wire& w) {
  DemoSound e;
  const int packed = m.u16();
  e.volume = byte_volume((packed & 0x8000) != 0 ? m.u8() : 255);
  e.attenuation = byte_attenuation((packed & 0x4000) != 0 ? m.u8() : 64);
  e.entity = (packed >> 3) & 1023;
  e.channel = packed & 7;
  e.sound = m.u8();
  e.origin = point(m, w);
  if (!m.bad) s.started.push_back(e);
}

// The sound-double form: a flags byte, the volume and attenuation it names, the entity and
// channel (a short and a byte when wide), the sound's index (a short when wide), the point.
void sound_extended(DemoState& s, DemoMsg& m, const Wire& w) {
  DemoSound e;
  const int flags = m.u8();
  e.volume = byte_volume((flags & 1) != 0 ? m.u8() : 255);
  e.attenuation = byte_attenuation((flags & 2) != 0 ? m.u8() : 64);
  if ((flags & 8) != 0) {
    e.entity = m.u16();
    e.channel = m.u8();
  } else {
    const int packed = m.u16();
    e.entity = packed >> 3;
    e.channel = packed & 7;
  }
  e.sound = (flags & 0x10) != 0 ? m.u16() : m.u8();
  e.origin = point(m, w);
  if (!m.bad) s.started.push_back(e);
}

}  // namespace

bool read_client_messages(Demo& d, DemoMsg& m, std::string& error) {
  DemoState& s = d.state;
  while (!m.done() && !m.bad) {
    const size_t at = m.at;
    const int id = m.u8();
    const Wire w = wire_of(d);
    bool ok = true;
    switch (id) {
      case 1:
        break;  // nop
      case 2:
        d.ended = true;
        return true;  // disconnect
      case 3: {       // updatestat
        const int k = m.u8(), v = m.u8();
        if (k < kStatCount) s.stats[k] = v;
        break;
      }
      case 6:
        sound(s, m, w);
        break;
      case 8: {  // print: a level, the text
        const int level = m.u8();
        s.prints.push_back({level, m.str()});
        break;
      }
      case 9: {  // stufftext: the signon's `fullserverinfo "\\key\\value..."`, `//loc` and the
                 // match's start read, the rest skipped
        const std::string text = m.str();
        const std::string word = "fullserverinfo \"";
        s.bonuses += bonus_lines(text);
        if (s.format == DemoFormat::multiview && text.rfind("//ktx matchstart", 0) == 0)
          s.match_starts++;  // the match began (the f_demomatchstart hook)
        if (ge::classic::read_recorded_start(text, s.recorded_start)) break;
        if (ge::classic::read_recorded_loc(text, s.places))
          break;                                                // a place name the recording kept
        if (ge::classic::read_vwep_line(text, s.vweps)) break;  // the visible weapons' list
        if (const auto mate = ge::shooter::parse_team_info(text)) {  // a teammate's figures
          s.team.take(*mate, s.time);
          break;
        }
        if (text.rfind(word, 0) == 0) {
          const size_t end = text.find('"', word.size());
          set_info(s.serverinfo,
                   text.substr(word.size(),
                               end == std::string::npos ? std::string::npos : end - word.size()));
        }
        break;
      }
      case 26:
      case 31:  // centerprint, finale
        s.centre = m.str();
        if (id == 31) {  // the finale's text, typed over the level's end (scores.hpp)
          s.finale = s.centre;
          s.finale_at = s.time;
        }
        break;
      case 10: {  // setangle; a multiview recording's names the player it turns first
        const int slot = s.format == DemoFormat::multiview ? m.u8() : s.player;
        if ((d.ext_mvd & kMvdHighLagTeleport) != 0) m.u8();
        const float a = angle(m, w), b = angle(m, w), c = angle(m, w);
        s.angles = {a, b, c};
        if (slot >= 0 && slot < 32) s.set_angles |= 1u << slot;
        break;
      }
      case 11:
        ok = server_data(d, m, error);
        break;
      case 12: {  // lightstyle: the style, its pattern
        const size_t style = m.u8();
        std::string pattern = m.str();
        if (style < kDemoLightStyles) s.light_styles[style] = std::move(pattern);
        break;
      }
      case 14: {  // updatefrags
        const int slot = m.u8();
        const int frags = m.i16();
        if (slot < 32) s.frags[static_cast<size_t>(slot)] = frags;
        break;
      }
      case 16: {  // stopsound
        const int packed = m.u16();
        s.stopped.emplace_back((packed >> 3) & 1023, packed & 7);
        break;
      }
      case 19: {  // damage: the armour, the blood, where it came from
        DemoBlow b;
        b.armor = m.u8();
        b.blood = m.u8();
        b.from = point(m, w);
        take_blow(s, b);
        break;
      }
      case 20:
        s.statics.push_back(read_spawn(m, w));
        break;  // spawnstatic
      case 21:
      case 66: {  // spawnstatic2, spawnbaseline2: an entity delta from the null state
        int n = 0;
        const int bits = delta_flags(m, m.u16(), w, n);
        DemoEntity e;
        delta_fields(m, bits, w, e);
        if (id == 21) s.statics.push_back(e);
        if (id == 66 && n < kMostEntities) {
          if (static_cast<size_t>(n) >= d.baselines.size())
            d.baselines.resize(static_cast<size_t>(n) + 1);
          d.baselines[static_cast<size_t>(n)] = e;
        }
        break;
      }
      case 22: {  // spawnbaseline
        const int n = m.i16();
        const DemoEntity e = read_spawn(m, w);
        if (n >= 0 && n < kMostEntities) {
          if (static_cast<size_t>(n) >= d.baselines.size())
            d.baselines.resize(static_cast<size_t>(n) + 1);
          d.baselines[static_cast<size_t>(n)] = e;
        }
        break;
      }
      case 23:
        ok = temp_entity(m, w, s, error);
        break;
      case 24:  // setpause
        s.paused = m.u8() != 0;
        break;
      case 32:
      case 44:
        m.u8();
        break;  // cdtrack, chokecount
      case 27:
      case 28:
      case 33:
        break;
      case 34:  // smallkick
      case 35:  // bigkick
        s.last_kick = id == 34 ? 2 : 4;
        s.kicks_taken++;
        break;
      case 29: {  // spawnstaticsound
        DemoStaticSound e;
        e.origin = point(m, w);
        e.sound = m.u8();
        e.volume = byte_volume(m.u8());
        e.attenuation = byte_attenuation(m.u8());
        s.static_sounds.push_back(e);
        break;
      }
      case 30: {  // intermission: the eye and the look
        const float x = coord(m, w), y = coord(m, w), z = coord(m, w);
        const float a = angle(m, w), b = angle(m, w), c = angle(m, w);
        s.eye = {x, y, z};
        s.eye_unset = false;
        s.angles = {a, b, c};
        s.intermission = true;
        if (s.ended_at < 0) s.ended_at = s.time;
        break;
      }
      case 36: {  // updateping: a slot's ping, ms
        const int slot = m.u8(), ms = m.i16();
        if (slot < 32) s.ping[size_t(slot)] = ms;
        break;
      }
      case 37: {  // updateentertime: how long ago a slot entered the game, s
        const int slot = m.u8();
        const float ago = m.f32();
        if (slot < 32) s.entered[size_t(slot)] = s.time - static_cast<double>(ago);
        break;
      }
      case 38: {  // updatestatlong
        const int k = m.u8();
        const int32_t v = m.i32();
        if (k < kStatCount) s.stats[k] = v;
        break;
      }
      case 39: {  // muzzleflash: the entity whose gun fired (a player's: its slot + 1)
        const int e = m.i16();
        if (e >= 1 && e <= 32) s.flashed[size_t(e - 1)] = s.time;
        break;
      }
      case 40: {  // updateuserinfo: the slot, the user id, the info string (\\key\\value...)
        const int slot = m.u8();
        const int32_t user = m.i32();
        const std::string info = m.str();
        if (slot < 32) {
          const size_t k = static_cast<size_t>(slot);
          s.user[k] = user;
          s.names[k] = info_field(info, "name");
          s.teams[k] = info_field(info, "team");
          s.spectator[k] =
              !info_field(info, "*spectator").empty() && info_field(info, "*spectator") != "0";
          s.top[k] = colour_of(info_field(info, "topcolor"));
          s.bottom[k] = colour_of(info_field(info, "bottomcolor"));
          s.skins[k] = info_field(info, "skin");
          s.figures[k] = info_field(info, "model");
          s.typing[k] = says_yes(info_field(info, "chat"));
        }
        break;
      }
      case 41: {  // download: under chunked downloads a chunk number first (-1: a transfer's start)
        if ((d.ext_fte & kFteChunkedDownloads) != 0) {
          const int32_t chunk = m.i32();
          if (chunk < 0) {
            m.i32();  // the size (or why there is none)
            m.str();  // the file
          } else {
            m.skip(kChunkBytes);
          }
          break;
        }
        const int size = m.i16();
        m.u8();
        if (size > 0) m.skip(static_cast<size_t>(size));
        break;
      }
      case 42:
        if (s.format == DemoFormat::multiview)
          multiview_player(d, m);
        else
          player_info(d, m);
        break;
      case 43:
        m.skip(static_cast<size_t>(m.u8()) * 6);
        break;  // nails
      case 54:
        m.skip(static_cast<size_t>(m.u8()) * 7);
        break;  // nails with their numbers
      case 45:
      case 60:  // modellist (60: a 16-bit start)
        name_list(m, s.models, id == 60, s.protocol < 26);
        if (s.models.size() > 1 && s.map.empty()) s.map = map_of_model(s.models[1]);
        {
          const auto pm = std::find(s.models.begin(), s.models.end(), "progs/player.mdl");
          d.player_model = pm == s.models.end() ? 0 : static_cast<int>(pm - s.models.begin());
        }
        break;
      case 46:
      case 56:
        name_list(m, s.sounds, id == 56, s.protocol < 26);
        break;
      case 47:
      case 48:
        ok = packet_entities(d, m, id == 48, error);
        break;
      case 49:
      case 50:
        m.f32();
        break;    // maxspeed, entgravity
      case 51: {  // setinfo: one key of a slot's info changed
        const int slot = m.u8();
        const std::string key = m.str(), value = m.str();
        if (slot < 32) {
          const size_t k = static_cast<size_t>(slot);
          if (key == "name") s.names[k] = value;
          if (key == "team") s.teams[k] = value;
          if (key == "*spectator") s.spectator[k] = !value.empty() && value != "0";
          if (key == "topcolor") s.top[k] = colour_of(value);
          if (key == "bottomcolor") s.bottom[k] = colour_of(value);
          if (key == "skin") s.skins[k] = value;
          if (key == "model") s.figures[k] = value;
          if (key == "chat") s.typing[k] = says_yes(value);
        }
        break;
      }
      case 52: {  // serverinfo: one key of the server's info changed
        const std::string key = m.str(), value = m.str();
        set_key(s.serverinfo, key, value);
        break;
      }
      case 53: {  // updatepl: a slot's packet loss, percent
        const int slot = m.u8(), pl = m.u8();
        if (slot < 32) s.loss[size_t(slot)] = pl;
        break;
      }
      case 55:
        sound_extended(s, m, w);
        break;
      case 84: {  // voice (the x2 family's voice bit)
        DemoVoice v;
        if (read_voice(m, v)) s.voice.push_back(std::move(v));
        break;
      }
      case 83:       // a proxy's voice frame (recordings made through one, about 2001): a sequence
        m.skip(34);  // byte and 33 bytes of compressed speech, not played
        break;
      case 78:
        m.u8();
        m.str();
        break;  // updatestatstring
      case 79:
        m.u8();
        m.f32();
        break;   // updatestatfloat
      case 120:  // the game's own named effects, on a live stream that agreed them
      case 121: {
        if (!d.named_effects) {
          error = "message id " + std::to_string(id) + " is not one this reader knows";
          ok = false;
          break;
        }
        DemoEffect e;
        e.code = -1;
        e.kind = id == 120 ? DemoEffectKind::named : DemoEffectKind::named_trail;
        e.name = m.str();
        e.at = point(m, w);
        if (id == 120) {
          const float x = static_cast<float>(m.i8()) / 127, y = static_cast<float>(m.i8()) / 127;
          e.way = {x, y, static_cast<float>(m.i8()) / 127};
          e.count = m.u8();
          e.end = e.at;
          e.told = ge::classic::told_shot(e.name);  // another game's shot: Quake's own of it
          switch (e.told.end) {
            case ge::classic::ShotEnd::wall:
              e.kind = DemoEffectKind::gunshot, e.code = 2;
              break;
            case ge::classic::ShotEnd::flesh:
              e.kind = DemoEffectKind::blood, e.code = 12;
              break;
            case ge::classic::ShotEnd::spark:
              e.kind = DemoEffectKind::spike, e.code = 0;
              break;
            case ge::classic::ShotEnd::burst:
              e.kind = DemoEffectKind::explosion, e.code = 3;
              break;
            case ge::classic::ShotEnd::none:
              break;
          }
        } else {
          e.end = point(m, w);
        }
        s.effects.push_back(std::move(e));
        break;
      }
      case 119: {  // the game's own: an item taken and when it comes back
        if (!d.named_effects) {
          error = "message id 119 is not one this reader knows";
          ok = false;
          break;
        }
        DemoItemBack b;
        b.entity = m.i16();
        b.model = m.i16();
        b.skin = m.u8();
        b.origin = point(m, w);
        b.yaw = angle(m, w);
        b.at = s.time + static_cast<double>(m.i32()) * 0.001;
        if (!m.bad) take_item_back(s, b);
        break;
      }
      case 118:  // the game's own: what the player's blows took this frame
        if (!d.named_effects) {
          error = "message id 118 is not one this reader knows";
          ok = false;
          break;
        }
        if (m.i16() > 0 && !m.bad) s.hits++;
        break;
      case 122:  // the game's own: the aim help bent this player's shot onto an entity
        if (!d.named_effects) {
          error = "message id 122 is not one this reader knows";
          ok = false;
          break;
        }
        s.aim_bend = m.i16();
        break;
      case 112: {  // the game's own: the commands of the player followed (net/ge_ext.hpp)
        if (!d.named_effects) {
          error = "message id 112 is not one this reader knows";
          ok = false;
          break;
        }
        const auto n = static_cast<size_t>(m.i16() & 0xffff);
        std::vector<uint8_t> packet;
        packet.reserve(n);
        for (size_t k = 0; k < n && !m.bad; k++) packet.push_back(static_cast<uint8_t>(m.u8()));
        if (!m.bad) s.watched.take(std::move(packet));
        break;
      }
      default:
        error = "message id " + std::to_string(id) + " is not one this reader knows";
        ok = false;
    }
    if (!ok || m.bad) {
      if (ok) error = "message id " + std::to_string(id) + " runs past the packet's end";
      error += " (message at offset " + std::to_string(at) +
               "): the recording is damaged or uses an extension the game cannot play yet";
      return false;
    }
    if (d.spans != nullptr)
      d.spans->push_back(
          {static_cast<uint8_t>(id), static_cast<uint32_t>(at), static_cast<uint32_t>(m.at)});
  }
  return true;
}

}  // namespace shooters_edge::client
