// A QUAKE II RECORDING (`.dm2`) CONVERTED TO QUAKE II'S MULTIVIEW RECORDING (`.mvd2`)
// (demo_convert.hpp), block by block as it arrives, so a recording of one player's view plays in
// a multiview player and goes out through the relay as a channel. The source is made protocol 34
// first (q2_demo_convert.cpp: any protocol the reader takes), then each block is walked by
// Quake II reader (q2_demo_dm2.cpp, its message spans) and its messages read into whole states: the
// player's own and every entity in view, each frame a delta from the frame it names (or from
// the baselines), as a client keeps them. The writer is games/q2/server/q2_mvd2.hpp; the facts of
// the target are in porting/shooters-edge/demo-formats-q2.md § 5.
//
// THE TARGET: a level's game state (the server data's count and game folder, every settings
// string set, the first frame whole), then a block a frame: the recorder is the one player in the
// game (his client number), the entities as they were in his view. What a client of the time
// was told goes as the stream holds it: the prints as prints to everyone, the sounds on an entity
// as the stream's sounds (an entity, a channel, no point), the effects (temporary entities and
// muzzle flashes) and a sound at a point as messages to everyone, the status bar's layout, the
// inventory, centre prints and stuffed commands as messages to the recorder alone.
//
// WHAT IS DROPPED: the download pieces and the game's own messages (the other players' moves,
// every player's state) that only our client reads.
//
// ge:summary A Quake II recording of one view converted to a multiview recording (.mvd2)
// ge:keywords demo-convert q2 dm2 mvd2 multiview protocol-34 entity-delta playerinfo
// ge:keywords packet-entities frame-ring gamestate dm2-to-mvd2
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_mvd2_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q2/client/q2_demo_convert.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2.hpp"
#include "shooters_edge/games/q2/server/q2_mvd2.hpp"

namespace shooters_edge::client {

namespace {

namespace sv = shooters_edge::server;

enum : uint8_t {
  kMuzzle = 1,
  kMuzzle2 = 2,
  kTemp = 3,
  kLayout = 4,
  kInventory = 5,
  kNop = 6,
  kDisconnect = 7,
  kReconnect = 8,
  kSound = 9,
  kPrint = 10,
  kStuffText = 11,
  kServerData = 12,
  kConfig = 13,
  kBaseline = 14,
  kCenterPrint = 15,
  kDownload = 16,
  kPlayer = 17,
  kEntities = 18,
  kFrame = 20,
};

// The entity header's bits (q2_demo_dm2.cpp names them all).
enum : uint32_t {
  kOx = 1u << 0,
  kOy = 1u << 1,
  kA2 = 1u << 2,
  kA3 = 1u << 3,
  kF8 = 1u << 4,
  kEvent = 1u << 5,
  kRemove = 1u << 6,
  kMore1 = 1u << 7,
  kNum16 = 1u << 8,
  kOz = 1u << 9,
  kA1 = 1u << 10,
  kModel = 1u << 11,
  kFxLo = 1u << 12,
  kEffLo = 1u << 14,
  kMore2 = 1u << 15,
  kSkinLo = 1u << 16,
  kF16 = 1u << 17,
  kFxHi = 1u << 18,
  kEffHi = 1u << 19,
  kModel2 = 1u << 20,
  kModel3 = 1u << 21,
  kModel4 = 1u << 22,
  kMore3 = 1u << 23,
  kOldOrigin = 1u << 24,
  kSkinHi = 1u << 25,
  kSoundBit = 1u << 26,
  kSolid = 1u << 27,
};

constexpr int kCsMaxClients = 30;  // the settings string that holds the most clients

// The little-endian reader over one message's bytes.
struct In {
  std::span<const uint8_t> b;
  size_t at = 0;
  bool bad = false;
  int u8() {
    if (at >= b.size()) {
      bad = true;
      return 0;
    }
    return b[at++];
  }
  int i8() { return static_cast<int8_t>(u8()); }
  int u16() {
    const int lo = u8();
    return lo | u8() << 8;
  }
  int i16() { return static_cast<int16_t>(u16()); }
  int32_t i32() {
    const uint32_t lo = static_cast<uint32_t>(u16());
    return static_cast<int32_t>(lo | static_cast<uint32_t>(u16()) << 16);
  }
  std::string str() {
    std::string s;
    for (int c = u8(); c != 0 && !bad; c = u8()) s.push_back(static_cast<char>(c));
    return s;
  }
};

int32_t sized(In& m, uint32_t bits, uint32_t low, uint32_t high) {
  if ((bits & low) != 0 && (bits & high) != 0) return m.i32();
  if ((bits & low) != 0) return m.u8();
  if ((bits & high) != 0) return m.i16();
  return 0;
}

uint32_t entity_bits(In& m, int& number) {
  uint32_t bits = static_cast<uint32_t>(m.u8());
  if ((bits & kMore1) != 0) bits |= static_cast<uint32_t>(m.u8()) << 8;
  if ((bits & kMore2) != 0) bits |= static_cast<uint32_t>(m.u8()) << 16;
  if ((bits & kMore3) != 0) bits |= static_cast<uint32_t>(m.u8()) << 24;
  number = (bits & kNum16) != 0 ? m.u16() : m.u8();
  return bits;
}

// One entity's update over `e`, protocol 34's layout. The old origin not sent is where the entity
// was; an event lasts its frame.
void entity_delta(In& m, uint32_t bits, sv::Q2EntityState& e) {
  std::memcpy(e.old_origin, e.origin, sizeof e.origin);
  e.event = 0;
  if ((bits & kModel) != 0) e.model[0] = m.u8();
  if ((bits & kModel2) != 0) e.model[1] = m.u8();
  if ((bits & kModel3) != 0) e.model[2] = m.u8();
  if ((bits & kModel4) != 0) e.model[3] = m.u8();
  if ((bits & kF8) != 0) e.frame = m.u8();
  if ((bits & kF16) != 0) e.frame = m.i16();
  if ((bits & (kSkinLo | kSkinHi)) != 0)
    e.skin = static_cast<uint32_t>(sized(m, bits, kSkinLo, kSkinHi));
  if ((bits & (kEffLo | kEffHi)) != 0)
    e.effects = static_cast<uint32_t>(sized(m, bits, kEffLo, kEffHi));
  if ((bits & (kFxLo | kFxHi)) != 0)
    e.renderfx = static_cast<uint32_t>(sized(m, bits, kFxLo, kFxHi));
  if ((bits & kOx) != 0) e.origin[0] = m.i16();
  if ((bits & kOy) != 0) e.origin[1] = m.i16();
  if ((bits & kOz) != 0) e.origin[2] = m.i16();
  if ((bits & kA1) != 0) e.angles[0] = static_cast<uint8_t>(m.u8());
  if ((bits & kA2) != 0) e.angles[1] = static_cast<uint8_t>(m.u8());
  if ((bits & kA3) != 0) e.angles[2] = static_cast<uint8_t>(m.u8());
  if ((bits & kOldOrigin) != 0)
    for (int32_t& c : e.old_origin) c = m.i16();
  if ((bits & kSoundBit) != 0) e.sound = m.u8();
  if ((bits & kEvent) != 0) e.event = m.u8();
  if ((bits & kSolid) != 0) e.solid = m.u16();
  e.present = true;
}

// The player's state over `p`, protocol 34's layout.
void player_delta(In& m, sv::Q2PlayerState& p) {
  const int bits = m.u16();
  if ((bits & (1 << 0)) != 0) p.type = static_cast<uint8_t>(m.u8());
  if ((bits & (1 << 1)) != 0)
    for (int32_t& c : p.origin) c = m.i16();
  if ((bits & (1 << 2)) != 0)
    for (int32_t& c : p.velocity) c = m.i16();
  if ((bits & (1 << 3)) != 0) p.time = static_cast<uint16_t>(m.u8());
  if ((bits & (1 << 4)) != 0) p.flags = static_cast<uint16_t>(m.u8());
  if ((bits & (1 << 5)) != 0) p.gravity = static_cast<int16_t>(m.i16());
  if ((bits & (1 << 6)) != 0)
    for (int16_t& c : p.delta_angles) c = static_cast<int16_t>(m.i16());
  if ((bits & (1 << 7)) != 0)
    for (int8_t& c : p.view_offset) c = static_cast<int8_t>(m.i8());
  if ((bits & (1 << 8)) != 0)
    for (int16_t& c : p.view_angles) c = static_cast<int16_t>(m.i16());
  if ((bits & (1 << 9)) != 0)
    for (int8_t& c : p.kick) c = static_cast<int8_t>(m.i8());
  if ((bits & (1 << 12)) != 0) p.gun_index = static_cast<uint16_t>(m.u8());
  if ((bits & (1 << 13)) != 0) {
    p.gun_frame = static_cast<uint8_t>(m.u8());
    for (int8_t& c : p.gun_offset) c = static_cast<int8_t>(m.i8());
    for (int8_t& c : p.gun_angles) c = static_cast<int8_t>(m.i8());
  }
  if ((bits & (1 << 10)) != 0)
    for (uint8_t& c : p.blend) c = static_cast<uint8_t>(m.u8());
  if ((bits & (1 << 11)) != 0) p.fov = static_cast<uint8_t>(m.u8());
  if ((bits & (1 << 14)) != 0) p.rdflags = static_cast<uint8_t>(m.u8());
  const auto mask = static_cast<uint32_t>(m.i32());
  for (int i = 0; i < 32; i++)
    if ((mask >> i & 1u) != 0) p.stats[i] = static_cast<int16_t>(m.i16());
}

// One frame the recording keeps, for the frames after it to delta from.
struct Kept {
  int32_t number = -1;
  sv::Q2PlayerState player;
  std::map<int, sv::Q2EntityState> entities;
};

struct Q2ToMvd2 final : ConvertStream {
  DemoConvert first;  // the source made protocol 34
  Demo d;             // the reader, for the spans
  std::vector<DemoSpan> spans;
  std::vector<uint8_t> between;
  bool begun = false, magic = false, stopped = false;

  sv::Mvd2Level level;
  bool level_open = false;  // its game state written
  int pov = 0;              // the recorder's client number
  std::vector<sv::Q2EntityState> baselines = std::vector<sv::Q2EntityState>(sv::kQ2Entities);
  std::array<Kept, 16> ring;
  sv::Mvd2Frame pending, last;  // this frame's messages so far; the frame written before

  void drop(DemoConvert& c, const char* what) { c.notes.dropped[what]++; }

  int max_clients() const {
    if (level.config_strings.size() <= kCsMaxClients) return pov + 1;
    const std::string& v = level.config_strings[kCsMaxClients];
    int n = 0;
    for (const char ch : v)
      if (ch >= '0' && ch <= '9') n = n * 10 + (ch - '0');
    return std::max({n, pov + 1, 1});
  }

  void server_data(In& m) {
    m.i32();  // protocol: 34 after the first stage
    level = sv::Mvd2Level{};
    level.server_count = m.i32();
    m.u8();  // a recording, not a live game
    level.game = m.str();
    pov = std::max(m.i16(), 0);
    level.config_strings.assign(sv::kQ2ConfigStrings, std::string{});
    level_open = false;
    baselines.assign(sv::kQ2Entities, sv::Q2EntityState{});
    ring = {};
    pending = sv::Mvd2Frame{};
  }

  bool frame(In& m, DemoConvert& c, std::vector<uint8_t>& out, std::string& error) {
    const int32_t number = m.i32();
    const int32_t delta = m.i32();
    m.u8();  // the packets held back
    const int areas = m.u8();
    for (int i = 0; i < areas; i++) m.u8();  // the areas: the writer sends the frame's own
    const Kept* from = nullptr;
    if (delta > 0 && ring[static_cast<size_t>(delta) & 15].number == delta)
      from = &ring[static_cast<size_t>(delta) & 15];
    Kept now;
    now.number = number;
    if (from != nullptr) now.player = from->player;
    if (m.u8() != kPlayer) {
      error = "a frame is not followed by the player's state";
      return false;
    }
    player_delta(m, now.player);
    if (m.u8() != kEntities) {
      error = "a frame is not followed by its entity list";
      return false;
    }
    auto old = from != nullptr ? from->entities.begin() : now.entities.end();
    const auto old_end = from != nullptr ? from->entities.end() : now.entities.end();
    for (;;) {
      int n = 0;
      const uint32_t bits = entity_bits(m, n);
      if (m.bad || n < 0 || n >= sv::kQ2Entities) {
        error = "the entity list names entity " + std::to_string(n) + " or runs past its block";
        return false;
      }
      for (; old != old_end && (n == 0 || old->first < n); ++old) {
        sv::Q2EntityState e = old->second;
        std::memcpy(e.old_origin, e.origin, sizeof e.origin);
        e.event = 0;
        now.entities[old->first] = e;
      }
      if (n == 0) break;
      sv::Q2EntityState e = baselines[static_cast<size_t>(n)];
      if (old != old_end && old->first == n) e = (old++)->second;
      if ((bits & kRemove) != 0) continue;
      entity_delta(m, bits, e);
      now.entities[n] = e;
    }
    ring[static_cast<size_t>(number) & 15] = now;
    // The frame whole, in the writer's form.
    sv::Mvd2Frame f = std::move(pending);
    pending = sv::Mvd2Frame{};
    f.players.assign(static_cast<size_t>(max_clients()), sv::Mvd2Player{});
    f.players[static_cast<size_t>(pov)].in = true;
    f.players[static_cast<size_t>(pov)].s = now.player;
    f.entities.assign(sv::kQ2Entities, sv::Q2EntityState{});
    for (const auto& [k, e] : now.entities) f.entities[static_cast<size_t>(k)] = e;
    if (!level_open) {
      if (!magic) {
        sv::mvd2_write_magic(out);
        magic = true;
      }
      for (const auto& [k, v] : f.config_strings) level.config_strings[static_cast<size_t>(k)] = v;
      f.config_strings.clear();
      level.observer = -1;
      level.base = f;
      sv::mvd2_write_level(out, level);
      // The level's own messages before its first frame ride its first frame after.
      sv::Mvd2Frame rest;
      rest.prints = std::move(level.base.prints);
      rest.unicasts = std::move(level.base.unicasts);
      rest.multicasts = std::move(level.base.multicasts);
      rest.sounds = std::move(level.base.sounds);
      level.base.prints.clear();
      level.base.unicasts.clear();
      level.base.multicasts.clear();
      level.base.sounds.clear();
      last = level.base;
      pending = std::move(rest);
      level_open = true;
      c.notes.levels++;
    } else {
      sv::mvd2_write_frame(out, last, f);
      last = std::move(f);
    }
    c.notes.frames++;
    return true;
  }

  // One message of a protocol 34 block, its bytes `msg` (its id first).
  bool message(std::span<const uint8_t> msg, DemoConvert& c, std::vector<uint8_t>& out,
               std::string& error) {
    In m{msg.subspan(1)};
    const int id = msg[0];
    switch (id) {
      case kServerData:
        server_data(m);
        return true;
      case kConfig: {
        const int k = m.i16();
        std::string text = m.str();
        if (k < 0 || k >= sv::kQ2ConfigStrings) {
          drop(c, "a settings string past the game's lists");
          return true;
        }
        if (!level_open)
          level.config_strings[static_cast<size_t>(k)] = text;
        else
          pending.config_strings.emplace_back(k, std::move(text));
        return true;
      }
      case kBaseline: {
        int n = 0;
        const uint32_t bits = entity_bits(m, n);
        if (n < 0 || n >= sv::kQ2Entities) {
          error = "a baseline names entity " + std::to_string(n);
          return false;
        }
        sv::Q2EntityState e;
        entity_delta(m, bits, e);
        e.present = false;
        baselines[static_cast<size_t>(n)] = e;
        return true;
      }
      case kFrame:
        return frame(m, c, out, error);
      case kPrint: {
        const int lvl = m.u8();
        pending.prints.emplace_back(lvl, m.str());
        return true;
      }
      case kSound: {
        const int flags = m.u8();
        sv::Mvd2Sound s;
        s.index = m.u8();
        if ((flags & 1) != 0) s.volume = m.u8();
        if ((flags & 2) != 0) s.attenuation = m.u8();
        if ((flags & 16) != 0) s.offset = m.u8();
        if ((flags & 8) == 0) {  // a sound at a point alone: the message itself to everyone
          pending.multicasts.emplace_back(msg.begin(), msg.end());
          return true;
        }
        const int ec = m.u16();
        s.entity = ec >> 3;
        s.channel = ec & 7;
        pending.sounds.push_back(s);
        return true;
      }
      case kTemp:
      case kMuzzle:
      case kMuzzle2:
        pending.multicasts.emplace_back(msg.begin(), msg.end());
        return true;
      case kLayout:
      case kInventory:
      case kCenterPrint:
      case kStuffText:
        // The order to load the level is the start of a view, which whoever writes one out of
        // the multiview recording gives it anew: carried too, a player would load twice.
        if (id == kStuffText && msg.size() > 9 &&
            std::string_view(reinterpret_cast<const char*>(msg.data()) + 1, 8) == "precache")
          return true;
        pending.unicasts.emplace_back(pov, std::vector<uint8_t>(msg.begin(), msg.end()));
        return true;
      case kPlayer:  // inside a frame, read with it
      case kEntities:
      case kNop:
      case kDisconnect:
      case kReconnect:
        return true;
      case kDownload:
        drop(c, "a download's piece");
        return true;
      default:
        drop(c, "a message only our client reads");
        return true;
    }
  }

  bool second(DemoConvert& c, std::vector<uint8_t>& out, std::string& error) {
    const std::span<const uint8_t> b(between);
    size_t pos = 0;
    while (pos + 4 <= b.size()) {
      int32_t len = 0;
      std::memcpy(&len, b.data() + pos, 4);
      if (len == -1) {
        stopped = true;
        pos = b.size();
        break;
      }
      if (len <= 0 || pos + 4 + static_cast<size_t>(len) > b.size()) break;
      const std::span<const uint8_t> block = b.subspan(pos, 4 + static_cast<size_t>(len));
      d.bytes.assign(block.begin(), block.end());
      d.pos = 0;
      if (next_q2(d, error) == DemoRead::error) {
        error += " (in a block of the recording)";
        return false;
      }
      const std::span<const uint8_t> body = block.subspan(4);
      for (const DemoSpan& sp : spans) {
        if (sp.at >= body.size() || sp.end > body.size() || sp.end <= sp.at) continue;
        if (!message(body.subspan(sp.at, sp.end - sp.at), c, out, error)) {
          error += " (in a block of the recording)";
          return false;
        }
      }
      pos += block.size();
    }
    between.erase(between.begin(), between.begin() + static_cast<std::ptrdiff_t>(pos));
    return true;
  }

  bool step(DemoConvert& c, std::vector<uint8_t>& out, std::string& error) override {
    if (!begun) {
      first.from = first.to = DemoFormat::q2;
      first.options = c.options;
      first.options.no_end = false;
      first.stream = q2_to_34_stream();
      q2_stream_begin(d);
      d.spans = &spans;
      begun = true;
    }
    first.in.insert(first.in.end(), c.in.begin(), c.in.end());
    c.in.clear();
    first.ended = c.ended;
    if (!first.stream->step(first, between, error)) return false;
    for (const auto& [k, n] : first.notes.dropped) c.notes.dropped[k] = n;
    for (const auto& [k, n] : first.notes.rewritten) c.notes.rewritten[k] = n;
    if (!stopped && !second(c, out, error)) return false;
    if ((c.ended || stopped) && !end_written) {
      if (!c.options.no_end && magic) sv::mvd2_write_end(out);
      end_written = true;
    }
    return true;
  }
  bool end_written = false;
};

}  // namespace

std::unique_ptr<ConvertStream> q2_to_mvd2_stream() { return std::make_unique<Q2ToMvd2>(); }

}  // namespace shooters_edge::client
