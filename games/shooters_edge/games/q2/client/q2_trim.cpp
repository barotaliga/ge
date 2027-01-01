// A QUAKE II CLIENT'S RECORDING (`.dm2`) CUT TO A STRETCH OF ITS TIME (client/demos/demo_trim.hpp).
//
// A frame is told as what changed since a frame the client had, up to 16 back: the player's own
// state and every thing in sight. So each frame's whole values are kept as the recording goes by,
// and a frame after the start that changes one from before it is written whole: the player's
// values that are not 0, and of every thing what differs from its baseline, as a server tells them
// to a client that has just come in. Every later frame is the recording's own bytes. The extended
// recordings (3434 to 3436, q2_demo_dm2_internal.hpp) go the same way in their wider fields.
//
// THE OPENING is the connection's: the server data, the settings strings as they last stood, the
// baselines, the lines typed to the client before its first frame, then the inventory, the screen
// the server had up and what our own servers say in lines a recording hides.
//
// ge:summary A Quake II client recording cut to a stretch: opening blocks, first frames told whole
// ge:keywords trim cut dm2 q2_trim opening configstring baseline delta-frame full-frame
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_trim_test.cpp
#include <algorithm>
#include <array>
#include <map>
#include <string>

#include "shooters_edge/client/demos/demo_trim.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2_internal.hpp"
#include "shooters_edge/games/q2/client/q2_demo_hidden.hpp"

namespace shooters_edge::client {

using namespace detail::q2_demo_dm2;

namespace {

using Bytes = std::vector<uint8_t>;
using View = std::span<const uint8_t>;

// A THING'S VALUES as the wire has them. `alpha`, `scale` and the loop's two are -1 until told.
struct Thing {
  std::array<int32_t, 4> models{};
  int32_t frame = 0, skin = 0, effects = 0, render = 0, more_effects = 0;
  std::array<int32_t, 3> origin{}, angles{}, old_origin{};
  int32_t loop = 0, loop_volume = -1, loop_attenuation = -1;
  int32_t solid = 0, alpha = -1, scale = -1;
  int32_t event = 0;  // this frame's alone
  bool operator==(const Thing&) const = default;
};
using Things = std::map<int, Thing>;

// THE PLAYER'S OWN, the same way.
struct Own {
  int32_t type = 0, time = 0, flags = 0, gravity = 0;
  std::array<int32_t, 3> origin{}, velocity{}, delta{};
  std::array<int32_t, 3> offset{}, angles{}, kick{};
  int32_t gun = 0, gun_frame = 0, fov = 0, render = 0;
  std::array<int32_t, 6> gun_place{};  // its offset and its angles
  std::array<int32_t, 8> blend{};      // the screen's, then the damage's
  std::array<Bytes, 8> fog;            // each part's bytes as last told
  std::array<int32_t, 64> stats{};
};

struct Whole {
  int32_t number = -1;
  Own own;
  Things things;
};

int32_t point(DemoMsg& m, int32_t base) { return m.int23 ? int23(m, base) : m.i16(); }

template <size_t N>
bool any(const std::array<int32_t, N>& v) {
  return std::ranges::any_of(v, [](int32_t x) { return x != 0; });
}

void read_thing(DemoMsg& m, uint64_t bits, Thing& e, int ext) {
  const bool wide = ext > 0 && (bits & kModel16) != 0;
  constexpr std::array<uint64_t, 4> kModels{kModel, kModel2, kModel3, kModel4};
  for (size_t k = 0; k < 4; k++)
    if ((bits & kModels[k]) != 0) e.models[k] = wide ? m.u16() : m.u8();
  if ((bits & kFrame8) != 0) e.frame = m.u8();
  if ((bits & kFrame16) != 0) e.frame = m.i16();
  const auto sized = [&](uint64_t low, uint64_t high, int32_t& v) {
    if ((bits & (low | high)) != 0) v = sized64(m, bits, low, high);
  };
  sized(kSkinLow, kSkinHigh, e.skin);
  sized(kEffectsLow, kEffectsHigh, e.effects);
  sized(kRenderFxLow, kRenderFxHigh, e.render);
  constexpr std::array<uint64_t, 3> kOrigins{kOriginX, kOriginY, kOriginZ};
  constexpr std::array<uint64_t, 3> kAngles{kAngle1, kAngle2, kAngle3};
  for (size_t k = 0; k < 3; k++)
    if ((bits & kOrigins[k]) != 0) e.origin[k] = point(m, e.origin[k]);
  for (size_t k = 0; k < 3; k++)
    if ((bits & kAngles[k]) != 0) e.angles[k] = m.i8();
  if ((bits & kOldOrigin) != 0)
    for (int32_t& v : e.old_origin) v = point(m, 0);
  if ((bits & kSoundBit) != 0) {
    const int32_t w = ext > 0 ? m.u16() : m.u8();
    e.loop = ext > 0 ? w & 0x3fff : w;
    e.loop_volume = ext > 0 && (w & 0x4000) != 0 ? m.u8() : -1;
    e.loop_attenuation = ext > 0 && (w & 0x8000) != 0 ? m.u8() : -1;
  }
  if ((bits & kEvent) != 0) e.event = m.u8();
  if ((bits & kSolid) != 0) e.solid = ext > 0 ? m.i32() : m.i16();
  if (ext == 0) return;
  sized(kMoreFxLow, kMoreFxHigh, e.more_effects);
  if ((bits & kAlpha) != 0) e.alpha = m.u8();
  if ((bits & kScale) != 0) e.scale = m.u8();
}

void read_own(DemoMsg& m, Own& v, int ext) {
  int bits = m.u16();
  if (ext >= 3 && (bits & 0x8000) != 0) bits |= m.u8() << 16;
  const auto told = [bits](int bit) { return (bits & bit) != 0; };
  if (told(kPmType)) v.type = m.u8();
  if (told(kPmOrigin))
    for (int32_t& c : v.origin) c = point(m, c);
  if (told(kPmVelocity))
    for (int32_t& c : v.velocity) c = point(m, c);
  if (told(kPmTime)) v.time = ext >= 2 ? m.u16() : m.u8();
  if (told(kPmFlags)) v.flags = ext >= 2 ? m.u16() : m.u8();
  if (told(kPmGravity)) v.gravity = m.i16();
  if (told(kPmDelta))
    for (int32_t& c : v.delta) c = m.i16();
  if (told(kViewOffset))
    for (int32_t& c : v.offset) c = m.i8();
  if (told(kViewAngles))
    for (int32_t& c : v.angles) c = m.i16();
  if (told(kKick))
    for (int32_t& c : v.kick) c = m.i8();
  if (told(kGunModel)) v.gun = ext >= 1 ? m.u16() : m.u8();
  if (told(kGunFrame)) {
    v.gun_frame = m.u8();
    for (int32_t& c : v.gun_place) c = m.i8();
  }
  if (told(kBlend)) {
    const int which = ext >= 2 ? m.u8() : 15;
    for (size_t k = 0; k < 8; k++)
      if ((which >> k & 1) != 0) v.blend[k] = m.u8();
  }
  if (told(1 << 16)) {
    const int parts = m.u8();
    constexpr std::array<size_t, 6> kLong{3, 4, 2, 2, 3, 3};
    for (size_t k = 0; k < 8; k++) {
      if ((parts >> k & 1) == 0) continue;
      const size_t at = m.at;
      if (k < kLong.size())
        m.skip(kLong[k]);
      else
        int23(m, 0);
      const View part = m.b.subspan(at, m.at - at);
      v.fog[k].assign(part.begin(), part.end());
    }
  }
  if (told(kFov)) v.fov = m.u8();
  if (told(kRdFlags)) v.render = m.u8();
  const uint64_t mask = ext >= 2 ? varint(m) : static_cast<uint32_t>(m.i32());
  for (size_t k = 0; k < (ext >= 2 ? 64U : 32U); k++)
    if ((mask >> k & 1U) != 0) v.stats[k] = m.i16();
}

// WRITING.
struct Out {
  Bytes& to;
  int ext = 0;
  void num(int64_t v, int n) {
    for (int k = 0; k < n; k++) to.push_back(static_cast<uint8_t>(v >> (8 * k)));
  }
  void point(int32_t v) {
    if (ext >= 2)
      num(int64_t{v} * 2 + 1, 3);  // the value itself (int23's bit 0)
    else
      num(v, 2);
  }
  template <class V>
  void each(const V& v, int n) {
    for (const int32_t c : v) num(c, n);
  }
};

// The flags a value takes by its size (`sized64`), and its bytes.
uint64_t size_bits(int32_t v, uint64_t low, uint64_t high) {
  if (v >= 0 && v < 256) return low;
  return v >= -32768 && v < 32768 ? high : low | high;
}
void put_sized(Out& o, uint64_t bits, uint64_t low, uint64_t high, int32_t v) {
  const int n = ((bits & low) != 0 ? 1 : 0) + ((bits & high) != 0 ? 2 : 0);
  if (n > 0) o.num(v, n == 3 ? 4 : n);
}

void write_thing(Out& o, int number, const Thing& e, const Thing& base) {
  uint64_t bits = 0;
  constexpr std::array<uint64_t, 4> kModels{kModel, kModel2, kModel3, kModel4};
  bool wide = false;
  for (size_t k = 0; k < 4; k++) {
    if (e.models[k] == base.models[k]) continue;
    bits |= kModels[k];
    wide = wide || e.models[k] > 255;
  }
  if (wide) bits |= kModel16;
  if (e.frame != base.frame) bits |= e.frame >= 0 && e.frame < 256 ? kFrame8 : kFrame16;
  if (e.skin != base.skin) bits |= size_bits(e.skin, kSkinLow, kSkinHigh);
  if (e.effects != base.effects) bits |= size_bits(e.effects, kEffectsLow, kEffectsHigh);
  if (e.render != base.render) bits |= size_bits(e.render, kRenderFxLow, kRenderFxHigh);
  constexpr std::array<uint64_t, 3> kOrigins{kOriginX, kOriginY, kOriginZ};
  constexpr std::array<uint64_t, 3> kAngles{kAngle1, kAngle2, kAngle3};
  for (size_t k = 0; k < 3; k++) {
    if (e.origin[k] != base.origin[k]) bits |= kOrigins[k];
    if (e.angles[k] != base.angles[k]) bits |= kAngles[k];
  }
  if (e.old_origin != base.old_origin) bits |= kOldOrigin;
  if (e.loop != base.loop || e.loop_volume != base.loop_volume ||
      e.loop_attenuation != base.loop_attenuation)
    bits |= kSoundBit;
  if (e.event != 0) bits |= kEvent;
  if (e.solid != base.solid) bits |= kSolid;
  if (e.more_effects != base.more_effects)
    bits |= size_bits(e.more_effects, kMoreFxLow, kMoreFxHigh);
  if (e.alpha != base.alpha) bits |= kAlpha;
  if (e.scale != base.scale) bits |= kScale;
  if (number > 255) bits |= kNumber16;
  if (bits >> 32 != 0) bits |= kMore4;
  if (bits >> 24 != 0) bits |= kMore3;
  if (bits >> 16 != 0) bits |= kMore2;
  if (bits >> 8 != 0) bits |= kMore1;
  o.num(static_cast<int64_t>(bits), 1);
  if ((bits & kMore1) != 0) o.num(static_cast<int64_t>(bits >> 8), 1);
  if ((bits & kMore2) != 0) o.num(static_cast<int64_t>(bits >> 16), 1);
  if ((bits & kMore3) != 0) o.num(static_cast<int64_t>(bits >> 24), 1);
  if (o.ext > 0 && (bits & kMore4) != 0) o.num(static_cast<int64_t>(bits >> 32), 1);
  o.num(number, number > 255 ? 2 : 1);
  for (size_t k = 0; k < 4; k++)
    if ((bits & kModels[k]) != 0) o.num(e.models[k], wide ? 2 : 1);
  if ((bits & kFrame8) != 0) o.num(e.frame, 1);
  if ((bits & kFrame16) != 0) o.num(e.frame, 2);
  put_sized(o, bits, kSkinLow, kSkinHigh, e.skin);
  put_sized(o, bits, kEffectsLow, kEffectsHigh, e.effects);
  put_sized(o, bits, kRenderFxLow, kRenderFxHigh, e.render);
  for (size_t k = 0; k < 3; k++)
    if ((bits & kOrigins[k]) != 0) o.point(e.origin[k]);
  for (size_t k = 0; k < 3; k++)
    if ((bits & kAngles[k]) != 0) o.num(e.angles[k], 1);
  if ((bits & kOldOrigin) != 0)
    for (const int32_t c : e.old_origin) o.point(c);
  if ((bits & kSoundBit) != 0) {
    const int32_t flags =
        (e.loop_volume >= 0 ? 0x4000 : 0) | (e.loop_attenuation >= 0 ? 0x8000 : 0);
    o.num(e.loop | flags, o.ext > 0 ? 2 : 1);
    if (e.loop_volume >= 0) o.num(e.loop_volume, 1);
    if (e.loop_attenuation >= 0) o.num(e.loop_attenuation, 1);
  }
  if ((bits & kEvent) != 0) o.num(e.event, 1);
  if ((bits & kSolid) != 0) o.num(e.solid, o.ext > 0 ? 4 : 2);
  put_sized(o, bits, kMoreFxLow, kMoreFxHigh, e.more_effects);
  if ((bits & kAlpha) != 0) o.num(e.alpha, 1);
  if ((bits & kScale) != 0) o.num(e.scale, 1);
}

void write_own(Out& o, const Own& v) {
  int bits = 0;
  const auto tell = [&bits](bool told, int bit) {
    if (told) bits |= bit;
  };
  int fog = 0, blend = 0;
  for (size_t k = 0; k < 8; k++) {
    if (!v.fog[k].empty()) fog |= 1 << k;
    if (v.blend[k] != 0) blend |= 1 << k;
  }
  tell(v.type != 0, kPmType);
  tell(any(v.origin), kPmOrigin);
  tell(any(v.velocity), kPmVelocity);
  tell(v.time != 0, kPmTime);
  tell(v.flags != 0, kPmFlags);
  tell(v.gravity != 0, kPmGravity);
  tell(any(v.delta), kPmDelta);
  tell(any(v.offset), kViewOffset);
  tell(any(v.angles), kViewAngles);
  tell(any(v.kick), kKick);
  tell(v.gun != 0, kGunModel);
  tell(v.gun_frame != 0 || any(v.gun_place), kGunFrame);
  tell(blend != 0, kBlend);
  tell(v.fov != 0, kFov);
  tell(v.render != 0, kRdFlags);
  if (fog != 0) bits |= 0x8000 | 1 << 16;
  o.num(bits, 2);
  if (fog != 0) o.num(bits >> 16, 1);
  const auto told = [bits](int bit) { return (bits & bit) != 0; };
  const int wide = o.ext >= 2 ? 2 : 1;
  if (told(kPmType)) o.num(v.type, 1);
  if (told(kPmOrigin))
    for (const int32_t c : v.origin) o.point(c);
  if (told(kPmVelocity))
    for (const int32_t c : v.velocity) o.point(c);
  if (told(kPmTime)) o.num(v.time, wide);
  if (told(kPmFlags)) o.num(v.flags, wide);
  if (told(kPmGravity)) o.num(v.gravity, 2);
  if (told(kPmDelta)) o.each(v.delta, 2);
  if (told(kViewOffset)) o.each(v.offset, 1);
  if (told(kViewAngles)) o.each(v.angles, 2);
  if (told(kKick)) o.each(v.kick, 1);
  if (told(kGunModel)) o.num(v.gun, o.ext >= 1 ? 2 : 1);
  if (told(kGunFrame)) {
    o.num(v.gun_frame, 1);
    o.each(v.gun_place, 1);
  }
  if (told(kBlend)) {
    if (o.ext >= 2) o.num(blend, 1);
    for (size_t k = 0; k < (o.ext >= 2 ? 8U : 4U); k++)
      if (o.ext < 2 || v.blend[k] != 0) o.num(v.blend[k], 1);
  }
  if (fog != 0) {
    o.num(fog, 1);
    for (const Bytes& part : v.fog) o.to.insert(o.to.end(), part.begin(), part.end());
  }
  if (told(kFov)) o.num(v.fov, 1);
  if (told(kRdFlags)) o.num(v.render, 1);
  uint64_t mask = 0;
  for (size_t k = 0; k < 64; k++)
    if (v.stats[k] != 0) mask |= uint64_t{1} << k;
  if (o.ext >= 2) {
    for (uint64_t left = mask;; left >>= 7) {
      o.num(static_cast<int64_t>((left & 127) | (left > 127 ? 128 : 0)), 1);
      if (left <= 127) break;
    }
  } else {
    o.num(static_cast<int64_t>(mask), 4);
  }
  for (size_t k = 0; k < 64; k++)
    if (v.stats[k] != 0) o.num(v.stats[k], 2);
}

// A FRAME: read over the ones before it, and written as one that changes none.
struct Frames {
  std::array<Whole, 16> kept;
  Things baselines;
  int protocol = 34;

  void baseline(View m) {
    DemoMsg in{m};
    const int ext = ext_of(protocol);
    in.int23 = ext >= 2;
    in.u8();
    int n = 0;
    const uint64_t bits = entity_bits(in, n, ext);
    Thing e;
    read_thing(in, bits, e, ext);
    e.event = 0;
    baselines[n] = e;
  }

  static size_t place(int32_t number) { return static_cast<size_t>(number) & 15; }

  // `m` is the message, its id first. The frame it changes in `from` (-1: none that is kept).
  const Whole& read(View m, int32_t& from) {
    DemoMsg in{m};
    const int ext = ext_of(protocol);
    in.int23 = ext >= 2;
    in.u8();
    const int32_t number = in.i32(), delta = in.i32();
    if (protocol != 26) in.u8();
    in.skip(static_cast<size_t>(in.u8()));
    from = delta > 0 && kept[place(delta)].number == delta ? delta : -1;
    Whole w = from >= 0 ? kept[place(from)] : Whole{};
    w.number = number;
    for (auto& [n, e] : w.things) e.event = 0;
    in.u8();  // the player's own
    read_own(in, w.own, ext);
    in.u8();  // the things
    while (!in.bad) {
      int n = 0;
      const uint64_t bits = entity_bits(in, n, ext);
      if (n == 0) break;
      if ((bits & kRemove) != 0) {
        w.things.erase(n);
        continue;
      }
      const auto [at, fresh] = w.things.try_emplace(n);
      if (fresh) at->second = baselines[n];
      read_thing(in, bits, at->second, ext);
    }
    Whole& slot = kept[place(number)];
    slot = std::move(w);
    return slot;
  }

  void write(Bytes& out, View m, const Whole& w) {
    Out o{out, ext_of(protocol)};
    o.to.insert(o.to.end(), m.begin(), m.begin() + 5);  // the id and the number
    o.num(-1, 4);
    size_t at = 9;
    if (protocol != 26) o.num(m[at++], 1);
    const size_t areas = size_t{1} + m[at];
    const View told = m.subspan(at, areas);
    o.to.insert(o.to.end(), told.begin(), told.end());
    o.num(kPlayerInfo, 1);
    write_own(o, w.own);
    o.num(kPacketEntities, 1);
    for (const auto& [n, e] : w.things) write_thing(o, n, e, baselines[n]);
    o.num(0, 2);
  }
};

// WHAT WAS SAID before the stretch.
void hear(LastWords& words, View m, bool framed) {
  const uint8_t id = m[0];
  const std::string about = std::to_string(id);
  switch (id) {
    case kServerData:
      words.clear();
      words.say("", m);
      break;
    case kConfigString:
      words.say(about + ' ' + std::to_string(m[1] | m[2] << 8), m);
      break;
    case kSpawnBaseline:
      words.say("", m);
      break;
    case kLayout:
    case kInventory:
      words.say(about, m);
      break;
    case kStuffText: {
      const std::string text(m.begin() + 1, m.end() - 1);
      std::vector<uint8_t> own;
      if (q2_hidden_bytes(text, own)) {
        // The last of each kind of ours, but a voice and what an instant holds.
        if (!own.empty() && own[0] != kGeVoice && own[0] != kGeMoves && own[0] != kGeMoved &&
            own[0] != kGeWatched)
          words.say(
              "own " + std::to_string(own[0]) +
                  (own[0] == kGeBack && own.size() > 2 ? ' ' + std::to_string(own[1] | own[2] << 8)
                                                       : std::string()),
              m);
      } else if (!framed || text.starts_with(server::kStuffedInfo)) {
        words.say("", m);
      }
      break;
    }
    default:
      break;  // of its moment alone, or in every frame
  }
}

void put_block(Bytes& out, const Bytes& body) {
  if (body.empty()) return;
  Out{out}.num(static_cast<int64_t>(body.size()), 4);
  out.insert(out.end(), body.begin(), body.end());
}

}  // namespace

bool q2_trim(const std::vector<uint8_t>& recording, const TrimRange& range,
             std::vector<uint8_t>& out, std::string& error) {
  Demo d;
  if (!open_demo(recording, d, error)) return false;
  const View bytes(d.bytes);
  std::vector<DemoSpan> spans;
  d.spans = &spans;
  LastWords words;
  Frames frames;
  int32_t kept_from = -1;  // the first frame kept
  int64_t frame = 0;
  out.clear();
  while (frame <= range.last) {
    const size_t block = d.pos;
    if (block + 4 > bytes.size()) break;
    const auto n = static_cast<size_t>(DemoMsg{bytes.subspan(block, 4)}.i32());
    if (block + 4 + n > bytes.size()) break;
    d.pos = block + 4 + n;
    const View body = bytes.subspan(block + 4, n);
    DemoMsg m{body};
    bool framed = false;
    q2_scratch_clear(d);
    if (!read_block(d, m, framed, error)) return false;
    frames.protocol = d.state.protocol;
    const bool kept = frame >= range.first && (framed || kept_from >= 0 || range.first == 0);
    if (kept && kept_from < 0) {
      const size_t most = ext_of(frames.protocol) > 0 ? kMostBlockExt : kMostBlock;
      for (const Bytes& b : words.blocks(most)) put_block(out, b);
    }
    Bytes before, whole;  // the messages up to a frame told whole, and the frame
    for (const DemoSpan& s : spans) {
      const View said = body.subspan(s.at, s.end - s.at);
      if (s.id == kServerData) {
        frames = {};
        frames.protocol = d.state.protocol;
      }
      if (s.id == kSpawnBaseline) frames.baseline(said);
      if (!kept) hear(words, said, frame > 0);
      if (s.id == kFrame) {
        int32_t from = -1;
        const Whole& w = frames.read(said, from);
        if (kept && kept_from < 0) kept_from = w.number;
        if (kept && range.first > 0 && from >= 0 && from < kept_from) {
          frames.write(whole, said, w);
          continue;
        }
      }
      if (kept) before.insert(before.end(), said.begin(), said.end());
    }
    if (whole.size() > size_t{kMostBlock} && ext_of(frames.protocol) == 0) {
      error = "too much was in sight then for a frame told whole";
      return false;
    }
    if (kept && whole.empty()) {
      put_block(out, Bytes(body.begin(), body.end()));
    } else if (kept) {
      put_block(out, before);
      put_block(out, whole);
    }
    if (framed) frame++;
  }
  Out{out}.num(-1, 4);  // the end
  return true;
}

}  // namespace shooters_edge::client
