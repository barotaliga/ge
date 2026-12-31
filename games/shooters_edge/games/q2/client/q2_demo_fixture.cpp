// Quake II's client recordings, the fixture (q2_demo.hpp): small .dm2 recordings written
// for the tests, the classic one and the extended one.
//
// ge:summary Quake II's .dm2 fixture: recordings written for the tests, classic and extended
// ge:keywords q2 dm2 fixture dm2-writer
// ge:skill replay shooter
// ge:test tests/shooters_edge_q2_demo_test.cpp
#include "shooters_edge/games/q2/client/q2_demo_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q2_demo;

// ---- The fixture ----

namespace {

struct Writer {
  std::vector<uint8_t> b;
  void u8(int v) { b.push_back(static_cast<uint8_t>(v)); }
  void s16(int v) {
    u8(v & 0xFF);
    u8((v >> 8) & 0xFF);
  }
  void s32(int32_t v) {
    s16(v & 0xFFFF);
    s16((v >> 16) & 0xFFFF);
  }
  void text(const std::string& s) {
    b.insert(b.end(), s.begin(), s.end());
    u8(0);
  }
};

void put_block(std::vector<uint8_t>& file, const std::vector<uint8_t>& block) {
  const auto n = static_cast<uint32_t>(block.size());
  for (int k = 0; k < 4; k++) file.push_back(static_cast<uint8_t>(n >> (8 * k)));
  file.insert(file.end(), block.begin(), block.end());
}

struct Thing {
  int number = 0;
  int x = 0, y = 0, z = 0, vx = 0, vy = 0;
  int frame = 0, yaw = 0, model = 1;
  int event = 0;  // this frame's (written under kEvent)
};

void entity_out(Writer& w, int number, uint32_t flags, const Thing& t) {
  if (number > 255) flags |= kNum16;
  if ((flags & 0xFF000000u) != 0) flags |= kMore3;
  if ((flags & 0xFFFF0000u) != 0) flags |= kMore2;
  if ((flags & 0xFFFFFF00u) != 0) flags |= kMore1;
  w.u8(static_cast<int>(flags & 0xFF));
  if ((flags & kMore1) != 0) w.u8(static_cast<int>((flags >> 8) & 0xFF));
  if ((flags & kMore2) != 0) w.u8(static_cast<int>((flags >> 16) & 0xFF));
  if ((flags & kMore3) != 0) w.u8(static_cast<int>((flags >> 24) & 0xFF));
  if ((flags & kNum16) != 0)
    w.s16(number);
  else
    w.u8(number);
  if ((flags & kRemove) != 0) return;
  if ((flags & kModel) != 0) w.u8(t.model);
  if ((flags & kFrame8) != 0) w.u8(t.frame);
  if ((flags & kOx) != 0) w.s16(t.x);
  if ((flags & kOy) != 0) w.s16(t.y);
  if ((flags & kOz) != 0) w.s16(t.z);
  if ((flags & kA2) != 0) w.u8(t.yaw);
  if ((flags & kOld) != 0) {
    w.s16(t.x);
    w.s16(t.y);
    w.s16(t.z);
  }
  if ((flags & kEvent) != 0) w.u8(t.event);
}

}  // namespace

std::vector<uint8_t> q2_fixture(int seconds, uint32_t seed, int players, int things, bool events,
                                bool seats) {
  ge::core::Rng rng = ge::core::make_rng(seed);
  auto pick = [&](int lo, int hi) { return ge::core::int_in(rng, lo, hi); };
  std::vector<uint8_t> file;
  std::vector<Thing> all;
  for (int i = 0; i < players + things; i++) {
    Thing t;
    t.number = i < players ? i + 1 : 40 + i * 7;
    t.x = pick(-8000, 8000);
    t.y = pick(-8000, 8000);
    t.z = pick(-800, 800);
    t.vx = i < players ? pick(-40, 40) : (i % 3 == 0 ? pick(-6, 6) : 0);
    t.vy = i < players ? pick(-40, 40) : 0;
    t.model = i < players ? 255 : pick(2, 60);
    t.yaw = pick(0, 255);
    all.push_back(t);
  }
  // The signon: the server data and the settings strings, then the baselines.
  Writer w;
  w.u8(kServerData);
  w.s32(34);
  w.s32(0x10000 + static_cast<int32_t>(seed & 0xFFFF));
  w.u8(1);
  w.text("");
  w.s16(0);
  w.text("The Test Yard");
  for (int i = 0; i < 40; i++) {
    w.u8(kConfig);
    w.s16(32 + i);
    w.text(i == 0 ? "maps/yard.bsp" : "models/things/thing" + std::to_string(i) + "/tris.md2");
  }
  if (seats) {  // in a block of their own
    put_block(file, w.b);
    w = {};
    const auto config = [&w](int at, const std::string& text) {
      w.u8(kConfig);
      w.s16(at);
      w.text(text);
    };
    config(30, "8");  // the most players
    for (int i = 0; i < players; i++)
      config(1312 + i, "Player" + std::to_string(i + 1) + "\\male/grunt");
  }
  put_block(file, w.b);
  w = {};
  for (const Thing& t : all) {
    w.u8(kBaseline);
    entity_out(w, t.number, kModel | kOx | kOy | kOz | kA2 | kOld, t);
  }
  w.u8(kStuff);
  w.text("precache\n");
  put_block(file, w.b);
  // The frames: ten a second, each a delta from the one before.
  Thing me = all[0];
  int stat_health = 100, ammo = 50;
  for (int f = 0; f < seconds * 10; f++) {
    w = {};
    w.u8(kFrame);
    w.s32(100 + f);
    w.s32(f == 0 ? -1 : 99 + f);
    w.u8(0);
    w.u8(1);
    w.u8(0xFF);
    w.u8(kPlayer);
    me.x += me.vx;
    me.y += me.vy;
    if (pick(0, 20) == 0) me.vx = pick(-40, 40);
    if (pick(0, 20) == 0) me.vy = pick(-40, 40);
    w.s16(static_cast<int>(kPOrigin | kPVel | kVAng | kGun | (f % 3 == 0 ? kGunFrame : 0)));
    w.s16(me.x);
    w.s16(me.y);
    w.s16(me.z);
    w.s16(me.vx * 10);
    w.s16(me.vy * 10);
    w.s16(0);
    w.s16(me.yaw * 256);
    w.s16((me.yaw + f) * 64);
    w.s16(0);
    w.u8(7);
    if (f % 3 == 0) {
      w.u8(f % 12);
      for (int k = 0; k < 6; k++) w.u8(0);
    }
    const bool hurt = pick(0, 15) == 0, shot = pick(0, 4) == 0;
    if (hurt) stat_health = std::max(1, stat_health - pick(1, 30));
    if (shot) ammo = std::max(0, ammo - 1);
    w.s32((hurt ? 1 << 1 : 0) | (shot ? 1 << 3 : 0));
    if (hurt) w.s16(stat_health);
    if (shot) w.s16(ammo);
    w.u8(kEntitiesMsg);
    for (Thing& t : all) {
      if (t.number == 1 && !seats) continue;
      uint32_t flags = 0;
      if (t.number == 1) {  // as a server tells a player of himself, where his own state has him
        t.x = me.x;
        t.y = me.y;
        flags |= kOx | kOy;
      } else if (t.vx != 0 || t.vy != 0) {
        t.x += t.vx;
        t.y += t.vy;
        flags |= kOx | kOy;
        if (pick(0, 25) == 0) t.vx = pick(-40, 40);
      }
      if (t.number <= players) {
        flags |= kOld | kFrame8;
        t.frame = (t.frame + 1) % 40;
        t.event = !events || t.number != 2 ? 0
                  : f == 30                ? 4
                  : f == 20                ? 6  // a teleport
                  : f == 40                ? 1  // as an item's return would
                  : f % 10 == 5            ? 2
                                           : 0;
        if (t.event != 0) flags |= kEvent;
        if (pick(0, 3) == 0) {
          t.yaw = (t.yaw + pick(-12, 12)) & 255;
          flags |= kA2;
        }
      }
      if (flags != 0) entity_out(w, t.number, flags, t);
    }
    w.u8(0);
    w.u8(0);
    if (events && f == 10) {  // the third player enters (the login flash)
      w.u8(kMuzzle);
      w.s16(3);
      w.u8(9);
    }
    if (shot) {
      w.u8(kMuzzle);
      w.s16(1);
      w.u8(2);
      w.u8(kSound);
      w.u8(8);
      w.u8(pick(1, 40));
      w.s16(1 * 8 + 1);
      w.u8(kTemp);
      w.u8(0);
      w.s16(me.x + pick(-400, 400));
      w.s16(me.y + pick(-400, 400));
      w.s16(me.z);
      w.u8(pick(0, 161));
    }
    if (f % 97 == 50) {
      w.u8(kPrint);
      w.u8(1);
      w.text("Player" + std::to_string(pick(2, players)) + " died.\n");
    }
    put_block(file, w.b);
  }
  for (int k = 0; k < 4; k++) file.push_back(0xFF);
  return file;
}

namespace {

// A hand-written protocol 3436 recording: a signon, then two frames that move entities 500 and
// 2000 and the player, with a sound by a word's index and an explosion that gives no light.
struct Bytes {  // the writer, with int23 points
  std::vector<uint8_t> b;
  void u8(int v) { b.push_back(static_cast<uint8_t>(v)); }
  void u16(int v) {
    u8(v & 0xFF);
    u8((v >> 8) & 0xFF);
  }
  void i32(int32_t v) {
    u16(v & 0xFFFF);
    u16((v >> 16) & 0xFFFF);
  }
  void text(const std::string& s) {
    b.insert(b.end(), s.begin(), s.end());
    u8(0);
  }
  // An int23 point in 1/8 unit: the value itself (bit 0 set, three bytes)...
  void whole23(int32_t eighths) {
    const uint32_t w = (static_cast<uint32_t>(eighths) << 1 | 1u) & 0xFFFFFFu;
    u16(static_cast<int>(w & 0xFFFF));
    u8(static_cast<int>(w >> 16));
  }
  // ...or a delta from the last (bit 0 clear, a word).
  void delta23(int32_t eighths) {
    u16(static_cast<int>((static_cast<uint32_t>(eighths) << 1) & 0xFFFF));
  }
};

void ext_block(std::vector<uint8_t>& file, const Bytes& w) {
  const auto n = static_cast<uint32_t>(w.b.size());
  for (int k = 0; k < 4; k++) file.push_back(static_cast<uint8_t>(n >> (8 * k)));
  file.insert(file.end(), w.b.begin(), w.b.end());
}

}  // namespace

std::vector<uint8_t> q2_extended_fixture() {
  std::vector<uint8_t> file;
  Bytes w;
  w.u8(12);  // the server data
  w.i32(3436);
  w.i32(0x10001);
  w.u8(0);
  w.text("");
  w.u16(0);
  w.text("The Big Yard");
  const auto config = [&](int index, const std::string& text) {
    w.u8(13);
    w.u16(index);
    w.text(text);
  };
  config(60, "2");                          // the players, past protocol 34's slot for them
  config(63, "maps/big.bsp");               // model 1, the world
  config(62 + 300, "models/big/tris.md2");  // model 300, past a byte
  config(8254 + 1000, "big/hum.wav");       // sound 1000, past a byte
  config(12862, "watcher\\male/grunt");     // the recorder's own seat
  config(12863, "Ranger\\male/grunt");      // the player he rides
  ext_block(file, w);
  // The baseline of entity 2000: a model by a short, a whole int23 origin, alpha and scale (the
  // fifth header byte).
  w = {};
  w.u8(14);
  const uint64_t bits = (1ull << 0) | (1ull << 1) | (1ull << 7) | (1ull << 8) | (1ull << 9) |
                        (1ull << 11) | (1ull << 15) | (1ull << 23) | (1ull << 28) | (1ull << 30) |
                        (1ull << 31) | (1ull << 32);
  for (int k = 0; k < 5; k++) w.u8(static_cast<int>(bits >> (8 * k) & 0xFF));
  w.u16(2000);
  w.u16(300);            // the model
  w.whole23(40000 * 8);  // x 40000, past a short's reach
  w.whole23(-100 * 8);   // y
  w.whole23(16 * 8);     // z
  w.u8(128);             // alpha
  w.u8(32);              // scale: twice
  // Entity 500's: a model by a byte, a whole int23 origin.
  w.u8(14);
  w.u8((1 << 0) | (1 << 1) | (1 << 7));
  w.u8((1 << 0) | (1 << 1) | (1 << 3));  // bits 8, 9 and 11: a short number, z, the model
  w.u16(500);
  w.u8(40);
  w.whole23(1000 * 8);
  w.whole23(8 * 8);
  w.whole23(0);
  ext_block(file, w);
  for (int f = 1; f <= 2; f++) {
    w = {};
    w.u8(20);  // the frame
    w.i32(f);
    w.i32(f == 1 ? -1 : f - 1);
    w.u8(0);
    w.u8(1);
    w.u8(0xFF);
    w.u8(17);  // the player: origin, view angles, gun model, and the third byte for fog
    w.u16((1 << 1) | (1 << 8) | (1 << 12) | (1 << 15));
    w.u8(1);  // flag 16: fog
    if (f == 1) {
      w.whole23(30000 * 8);
      w.whole23(0);
      w.whole23(64 * 8);
    } else {
      w.delta23(80);  // ten units on in x
      w.delta23(0);
      w.delta23(0);
    }
    w.u16(0);
    w.u16(16384);  // yaw 90
    w.u16(0);
    w.u16(300);  // the gun model, a short
    w.u8(1);     // fog: its colour alone
    w.u8(10);
    w.u8(20);
    w.u8(30);
    // The stats: health (1), the player ridden (16) and stat 40, under a varint mask.
    uint64_t mask = (1ull << 1) | (1ull << 16) | (1ull << 40);
    while (mask >= 128) {
      w.u8(static_cast<int>(mask & 127) | 128);
      mask >>= 7;
    }
    w.u8(static_cast<int>(mask));
    w.u16(100 - f);
    w.u16(12863);
    w.u16(7);
    w.u8(18);  // the entities: 500 moves 2 units in x and 2000 4 by int23 deltas
    w.u8((1 << 0) | (1 << 7));
    w.u8(1);
    w.u16(500);
    w.delta23(16);
    w.u8((1 << 0) | (1 << 7));
    w.u8(1);  // bit 8: a short number
    w.u16(2000);
    w.delta23(32);
    w.u8(0);
    w.u8(0);
    w.u8(9);  // a sound by a word's index, at a point
    w.u8(32 | 4);
    w.u16(1000);
    w.whole23(30000 * 8);
    w.whole23(0);
    w.whole23(0);
    w.u8(3);  // an explosion without light, at an int23 point
    w.u8(62);
    w.whole23(-50000 * 8);
    w.whole23(8);
    w.whole23(0);
    ext_block(file, w);
  }
  for (int k = 0; k < 4; k++) file.push_back(0xFF);
  return file;
}

std::vector<uint8_t> q2_as_protocol_26(const std::vector<uint8_t>& dm2) {
  Demo d;
  q2_stream_begin(d);
  std::vector<DemoSpan> spans;
  d.spans = &spans;
  std::vector<uint8_t> out;
  size_t pos = 0;
  std::string error;
  while (pos + 4 <= dm2.size()) {
    int32_t len = 0;
    std::memcpy(&len, &dm2[pos], 4);
    if (len == -1) {
      out.insert(out.end(), dm2.begin() + static_cast<std::ptrdiff_t>(pos), dm2.end());
      break;
    }
    d.bytes.assign(dm2.begin() + static_cast<std::ptrdiff_t>(pos),
                   dm2.begin() + static_cast<std::ptrdiff_t>(pos + 4 + static_cast<size_t>(len)));
    d.pos = 0;
    if (next_q2(d, error) == DemoRead::error) return {};
    std::vector<uint8_t> body(d.bytes.begin() + 4, d.bytes.end());
    for (auto sp = spans.rbegin(); sp != spans.rend(); ++sp) {
      if (sp->id == 12) body[sp->at + 1] = 26;
      if (sp->id == 20) body.erase(body.begin() + static_cast<std::ptrdiff_t>(sp->at) + 9);
    }
    const auto n = static_cast<int32_t>(body.size());
    const auto* p = reinterpret_cast<const uint8_t*>(&n);
    out.insert(out.end(), p, p + 4);
    out.insert(out.end(), body.begin(), body.end());
    pos += 4 + static_cast<size_t>(len);
  }
  return out;
}

std::vector<uint8_t> q2_sample_recording() { return q2_fixture(2, 7, 3, 4, false, true); }

}  // namespace shooters_edge::client
