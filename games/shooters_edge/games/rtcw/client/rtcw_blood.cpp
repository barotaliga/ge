// Blood and bodies blown apart (rtcw_hits.hpp; the shared half is rtcw_hit_scene.hpp).
//
// - A body that is struck spurts: drops leave the line from its waist to its head, towards where
//   it was struck. The viewer's own does not, and the walking dead give off dust.
// - A round stains what is close behind the body, twice a second at most; when nothing is and it
//   has been a second, the floor.
// - Blown apart, each of the figure's pieces leaves its own joint with a cloud of blood between
//   joints that were joined, and stains land about. The dead and the two last bosses are bone:
//   they throw more pieces, lighter ones, that break as they land and trail no blood.
// - What comes off a body on fire burns on, its flames behind it as it flies, and burns down.
// - The hat of a body blown apart is not thrown, and pieces go out at once rather than fade.
//
// ge:summary Blood spurts and stains, bodies blown apart, and their pieces' flight
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_blood blood gib gibs stain spurt pieces client
// ge:skill render
// ge:test tests/rtcw_blood_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "core/libm/libm.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_guest_gibs.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hit_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hung.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"

namespace shooters_edge::client::hit_scene {

namespace {

namespace gc = ge::classic;
namespace g3 = ge::gen3;
using Piece = RtcwHits::Piece;

// Which joints were joined: the first of each pair bleeds towards the second.
constexpr std::array<std::array<uint8_t, 2>, 8> kJoined = {
    {{0, 2}, {1, 3}, {2, 4}, {3, 4}, {6, 5}, {7, 5}, {4, 5}, {5, 4}}};

enum class Make : uint8_t { kFlesh, kUndead, kBoss };
Make make_of(int32_t character) {
  if (character == static_cast<int32_t>(gc::RtcwCastCharacter::kZombie)) return Make::kUndead;
  const bool boss = character == static_cast<int32_t>(gc::RtcwCastCharacter::kHelga) ||
                    character == static_cast<int32_t>(gc::RtcwCastCharacter::kHeinrich);
  return boss ? Make::kBoss : Make::kFlesh;
}

V3 less(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }

void stain(Scene& s, const V3& at, const V3& way, float half) {
  const auto first = static_cast<int32_t>(RtcwMarkKind::kBlood);
  s.mark(static_cast<RtcwMarkKind>(first + s.whole(static_cast<int32_t>(kRtcwStains) - 1)), at, way,
         half);
}

// On the line from the waist to the head, level with `at`.
V3 wound(const RtcwHitBody& body, const V3& at) {
  const V3 waist = of(body.torso);
  V3 up = less(of(body.head), waist);
  const float tall = unit(up);
  return along(waist, up, std::clamp(dot(less(at, waist), up), 0.0f, tall));
}

void spurt(Scene& s, const RtcwHitBody& body, const V3& at) {
  constexpr int32_t kBunches = 4;
  constexpr float kSpeed = 100, kSkin = 8;
  const bool single = s.hits.release == gc::RtcwRelease::kSingle;
  V3 from = wound(body, at);
  V3 out = less(at, from);
  unit(out);
  if (V3 below = less(from, of(body.head)); unit(below) > kSkin) from = along(from, out, kSkin);
  for (int32_t bunch = 0; bunch < kBunches; ++bunch) {
    V3 way = s.strayed(out, 0.3f);
    unit(way);
    const float lasts = (single ? 250.0f : 450.0f) + s.aside(50);
    for (int32_t drops = (single ? 3 : 2) + s.whole(1); drops > 0; --drops) {
      const V3 rate = along({}, s.strayed(way, 0.1f), kSpeed);
      const auto for_ms = static_cast<int32_t>(lasts * (1 - s.up_to(0.5f)));
      throw_one(s, along(from, way, 2 + s.up_to(4)), rate, for_ms).look = RtcwRibbonLook::kBlood;
    }
  }
}

RtcwPuff& dust(Scene& s, const V3& at, int32_t for_ms) {
  RtcwPuff& p = s.puff(RtcwPuffKind::kGrave, at, {s.aside(6), s.aside(6), s.up_to(6)}, for_ms);
  constexpr uint8_t kDust[4] = {102, 71, 59, 51};
  std::copy_n(kDust, 4, p.colour);
  p.turn = s.up_to(178);
  return p;
}

// Blood in the air from `at`, thicker the longer `way` is.
void cloud(Scene& s, const RtcwHitBody& body, Make make, const V3& at, const V3& way) {
  const float far = std::sqrt(dot(way, way)), full = body.large ? 32.0f : 16.0f;
  const float apart = make != Make::kUndead ? full : body.large ? full / 3 : full / 4;
  const bool single = s.hits.release == gc::RtcwRelease::kSingle;
  for (auto n = static_cast<int32_t>(std::max(1.0f, std::ceil(far / apart))); n > 0; --n) {
    if (make == Make::kUndead) {
      RtcwPuff& p = dust(s, at, 3500 + static_cast<int32_t>(s.aside(2000)));
      p.size = full, p.grown = full * (body.large ? 3.0f : 4.0f);
      continue;
    }
    const int32_t longer = make == Make::kBoss ? 3000 : 0;
    RtcwPuff& p = s.puff(RtcwPuffKind::kGore, at, {0, 0, -1},
                         (single ? 450 : 350) + static_cast<int32_t>(s.aside(100)) + longer);
    constexpr uint8_t kBlood[4] = {56, 0, 0, 191};
    std::copy_n(kBlood, 4, p.colour);
    p.size = p.grown = full;
    p.turn = s.up_to(178);
  }
}

Piece& launch(Scene& s, const RtcwHitBody& body, Make make, const V3& at, const V3& rate) {
  if (s.hits.pieces.size() >= RtcwHits::kMostPieces) s.hits.pieces.erase(s.hits.pieces.begin());
  Piece& p = s.hits.pieces.emplace_back();
  p.look = body.look;
  p.number = ++s.hits.numbered;
  put(at, p.at);
  p.path = {.kind = make == Make::kUndead ? g3::PathKind::low_gravity : g3::PathKind::gravity,
            .time = s.now,
            .base = {at[0], at[1], at[2]},
            .delta = {rate[0], rate[1], rate[2]}};
  p.from_ms = p.laid_ms = s.now;
  p.until_ms = s.now + (make == Make::kBoss ? 999000 : 20000 + static_cast<int32_t>(s.aside(5000)));
  if (body.alight) p.fire_from_ms = body.fire_from_ms, p.fire_until_ms = p.until_ms + 1000;
  p.wet = make != Make::kUndead;
  p.lands = p.wet ? RtcwLanding::kFlesh : RtcwLanding::kBone;
  if (make == Make::kUndead) {
    p.keeps = 0.5f;
    for (float& rate_of_turn : p.turning) rate_of_turn = s.aside(400);
    return p;
  }
  p.keeps = make == Make::kBoss ? 0.4f : 0.3f;
  p.turning[0] = s.aside(26) + 5, p.turning[1] = s.aside(250) + 50, p.turning[2] = s.aside(26) + 5;
  return p;
}

// The speed a piece leaves with, off the body's middle and on with the blow.
V3 flung(Scene& s, const V3& off, const V3& blow) {
  constexpr float kFlung = 75, kUp = 250;
  const auto much = [&s] { return kFlung * (0.5f + s.up_to(1)); };
  return {off[0] * much() * 0.3f + blow[0] * kFlung, off[1] * much() * 0.3f + blow[1] * kFlung,
          kUp + off[2] * much() * 0.5f + blow[2] * kFlung};
}
V3 scattered(Scene& s) { return {s.aside(75), s.aside(75), 250 + s.aside(75)}; }

// Bone comes off smaller than it was, and breaks as it lands.
void bony(Scene& s, Make make, Piece& p) {
  p.size = 0.6f + s.up_to(0.4f);
  p.breaks = make == Make::kBoss ? 1 : 1 + static_cast<int32_t>(2 * (p.size - 0.4f));
}

void part_company(Scene& s, const RtcwHitBody& body, Make make, const V3& blow) {
  for (size_t n = 0; n < body.parts.size() && !body.torn; ++n) {
    const V3 at = of(body.parts[n].at);
    V3 off = less(at, of(body.origin));
    unit(off);
    for (int32_t same = make == Make::kBoss ? 3 : 1; same > 0; --same) {
      Piece& p =
          launch(s, body, make, at, make == Make::kBoss ? scattered(s) : flung(s, off, blow));
      p.piece = static_cast<int32_t>(n);
      rtcw_turn_of(body.parts[n].axes, p.turned);
      if (make != Make::kFlesh) bony(s, make, p);
    }
  }
  const bool single = s.hits.release == gc::RtcwRelease::kSingle;
  for (const auto& [one, other] : kJoined) {
    if (std::max(one, other) >= body.parts.size()) continue;
    const V3 at = of(body.parts[one].at), way = less(at, of(body.parts[other].at));
    cloud(s, body, make, at, way);
    if (single) cloud(s, body, make, along(at, way, 2), way);
    if (make == Make::kFlesh || body.torn) continue;
    V3 rate = make == Make::kBoss ? V3{s.aside(150), s.aside(150), 250 + s.up_to(75)}
                                  : flung(s, way, blow);
    for (float& c : rate) c *= 3;
    Piece& p = launch(s, body, make, at, rate);
    p.piece = s.whole(3);
    bony(s, make, p);
  }
}

// One of the older games' monsters: into its own game's pieces, by that game's rule. They bounce,
// lie and are gone; they make no sound.
void guest_apart(Scene& s, const RtcwHitBody& body, int32_t hard) {
  const auto vec = [](const float(&v)[3]) { return ge::shooter::Vec3f{v[0], v[1], v[2]}; };
  for (const RtcwGuestGib& g : rtcw_guest_gibs(body.guest, vec(body.origin), hard, s.dice)) {
    Piece& p = launch(s, body, Make::kFlesh, {g.at.x, g.at.y, g.at.z}, {g.way.x, g.way.y, g.way.z});
    p.guest = body.guest, p.piece = g.piece;
    p.until_ms = s.now + static_cast<int32_t>(g.lasts_s * 1000);
    p.turning[0] = g.spin.x, p.turning[1] = g.spin.y, p.turning[2] = g.spin.z;
    p.keeps = 0.5f;
    p.lands = RtcwLanding::kSilent;
  }
}

// The hat off a head, on with the blow, turning over once before it lands.
void throw_hat(Scene& s, const RtcwHitBody& body, const V3& blow) {
  constexpr float kAlong = 75, kUp = 200;
  const V3 rate{blow[0] * (0.75f + s.up_to(1)) * kAlong, blow[1] * (0.75f + s.up_to(1)) * kAlong,
                kUp + blow[2] * (0.5f + s.up_to(1)) * kAlong};
  Piece& p = launch(s, body, Make::kFlesh, of(body.mouth), rate);
  p.piece = kRtcwHatPiece;
  // It goes out a while after the head it was on.
  constexpr int32_t kLonger = 4000;
  p.fire_until_ms = body.alight && !body.for_good ? body.fire_until_ms + kLonger : 0;
  p.wet = false;
  p.lands = RtcwLanding::kSilent;
  p.keeps = 0.2f;
  p.turning[0] = 0, p.turning[1] = s.up_to(500) - 200, p.turning[2] = 400;
}

// The way a stain is pressed: against the way it came, but never too slantwise to the face.
V3 pressed(const V3& came, const V3& face) {
  V3 way = along({}, came, -1);
  unit(way);
  const float least = face[2] > 0.8f ? 0.7f : 0.3f;
  while (dot(way, face) < least) {
    way = along(way, face, 0.5f);
    unit(way);
  }
  return way;
}

// Stains about a body blown apart: under it, then to each side, high and low.
void stains_about(Scene& s, const V3& middle) {
  constexpr float kStain = 30;
  const int32_t half = s.hits.release == gc::RtcwRelease::kSingle ? 4 : 3;
  const auto far = [&s](bool on) { return (on ? 1.0f : -1.0f) * (40 + s.up_to(40)); };
  int32_t left = half + 2;
  for (int32_t n = 0; n < half * 2 && left > 0; ++n) {
    const V3 came = n == 0 ? V3{0, 0, -64}
                           : V3{far(n % 2 != 0), far(n / 2 % 2 != 0), n < half ? 40.0f : -40.0f};
    const RtcwHitTrace met = s.trace(middle, along(middle, came, 1));
    if (met.fraction >= 1 || met.inside) continue;
    stain(s, of(met.end), pressed(came, of(met.normal)), kStain);
    --left;
  }
}

// `p` broken where it struck, into pieces a little smaller that go on.
void shatter(Scene& s, const Piece& p) {
  constexpr float kSmaller = 0.8f, kSmallest = 0.7f;
  V3 way{p.path.delta.x, p.path.delta.y, p.path.delta.z};
  const V3 rate = way;
  const float speed = unit(way);
  for (int32_t n = 0; n <= p.breaks; ++n) {
    Piece bit = p;
    bit.ribbon = -1;
    bit.number = ++s.hits.numbered;
    bit.piece = s.whole(p.breaks < 2 ? 1 : 3);
    --bit.breaks;
    bit.until_ms += s.now - p.from_ms;
    bit.thins.over_s = 5;
    bit.size = std::max(kSmallest, bit.size * kSmaller);
    V3 turned = s.strayed({}, 1);
    unit(turned);
    const V3 at = along(of(p.at), way, 4 * p.size * static_cast<float>(n));
    const V3 on = along(rate, turned, speed * 0.3f);
    bit.path.base = {at[0], at[1], at[2]};
    bit.path.delta = {on[0], on[1], on[2]};
    s.hits.pieces.push_back(bit);
  }
}

void trail(Scene& s, Piece& p) {
  const auto& d = p.path.delta;
  const float speed = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
  constexpr float kApart = 3;  // units
  const int32_t step = std::max(1, static_cast<int32_t>(1000 * kApart / std::max(speed, 1.0f)));
  RtcwRibbon::Joint joint;
  joint.for_ms = 180;
  joint.wide = joint.widened = 12;
  joint.strength = 1;
  for (int32_t at_ms = step * (p.laid_ms / step + 1); at_ms <= s.now; at_ms += step) {
    const ge::shooter::Vec3f to = g3::path_at(p.path, at_ms);
    const float at[3] = {to.x, to.y, to.z};
    add_rtcw_joint(s.trails, &p.ribbon, at, joint, RtcwRibbonLook::kBlood);
  }
}

// Half of what lands is heard, and only the first time: bone always.
void land(Scene& s, Piece& p) {
  const RtcwLanding lands = std::exchange(p.lands, RtcwLanding::kSilent);
  p.wet = false;
  if (lands == RtcwLanding::kSilent) return;
  const char* name = "sound/world/boardbreak.wav";
  if (lands != RtcwLanding::kBone) {
    if (s.whole(1) == 0) return;
    // The first of the three is heard twice as often as either other.
    constexpr const char* kFlesh[] = {"sound/player/gibimp1.wav", "sound/player/gibimp2.wav",
                                      "sound/player/gibimp3.wav"};
    constexpr const char* kRock[] = {"sound/world/block.wav", "sound/world/brick.wav",
                                     "sound/world/brick2.wav"};
    const auto which = static_cast<size_t>(std::max(0, s.whole(3) - 1));
    const bool flesh = lands == RtcwLanding::kFlesh;
    // A match has only the second of flesh's.
    if (flesh && s.hits.release == gc::RtcwRelease::kMulti && which != 1) return;
    name = flesh ? kFlesh[which] : kRock[which];
  }
  s.hits.sounds.push_back({.name = name, .at = {p.at[0], p.at[1], p.at[2]}});
}

// A stone on its way down from `from` to `to` strikes the head it passes through.
void strike(Scene& s, Piece& p, const V3& from, const V3& to) {
  const RtcwHead& head = s.world.head;
  if (!p.hurts || head.entity < 0 || to[2] >= from[2]) return;
  constexpr float kHalf = 12;
  for (size_t i = 0; i < 3; ++i) {
    const float top = i == 2 ? from[2] : to[i];
    if (top + kHalf < head.least[i] || to[i] - kHalf > head.most[i]) return;
  }
  p.hurts = false;
  ++s.hits.struck;
}

// False: it broke. New pieces are only added after the last one of `most`.
bool fly(Scene& s, Piece& p) {
  const int32_t before = std::exchange(p.laid_ms, s.now);
  p.rise = {0, 0, 1};
  if (p.path.kind == g3::PathKind::still) {
    constexpr float kNearFloor = 5;
    const V3 at = of(p.at);
    if (s.trace(at, along(at, {0, 0, -1}, kNearFloor)).fraction < 1) return true;
    p.path.kind = g3::PathKind::gravity;  // what it lay on is gone
    p.path.time = s.now;
    return true;
  }
  const ge::shooter::Vec3f to = g3::path_at(p.path, s.now);
  strike(s, p, of(p.at), {to.x, to.y, to.z});
  if (V3 behind = less(of(p.at), {to.x, to.y, to.z}); unit(behind) > 0) p.rise = behind;
  const RtcwHitTrace met = s.trace(of(p.at), {to.x, to.y, to.z});
  std::copy_n(met.end, 3, p.at);
  if (met.fraction >= 1) {
    const float seconds = static_cast<float>(s.now - before) * 0.001f;
    for (size_t i = 0; i < 3; ++i) p.turned[i] += p.turning[i] * seconds;
    p.laid_ms = before;
    if (p.wet) trail(s, p);
    p.laid_ms = s.now;
    return true;
  }
  land(s, p);
  const auto when =
      before + static_cast<int32_t>(static_cast<float>(s.now - before) * met.fraction);
  const ge::shooter::Vec3f rate = g3::path_rate_at(p.path, when);
  const V3 was{rate.x, rate.y, rate.z}, face = of(met.normal);
  const V3 back = along({}, along(was, face, -2 * dot(was, face)), p.keeps);
  p.path.base = {met.end[0], met.end[1], met.end[2]};
  p.path.time = s.now;
  p.path.delta = {back[0], back[1], back[2]};
  constexpr float kSettles = 40;
  if (met.inside || (face[2] > 0 && back[2] < kSettles)) {
    p.path.kind = g3::PathKind::still;
    p.path.delta = {};
    std::fill_n(p.turning, 3, 0.0f);
  }
  return p.breaks == 0;
}

}  // namespace

void bleed(Scene& s, const RtcwSceneHit& hit) {
  if (!s.hits.effects.blood) return;
  RtcwHitBody body;
  const V3 at = of(hit.at);
  if (s.world.body && s.world.body(hit.body, &body)) {
    if (make_of(body.character) == Make::kUndead) {
      RtcwPuff& p = dust(s, at, 750 + static_cast<int32_t>(s.aside(500)));
      p.size = body.large ? 6.4f : 3.2f, p.grown = 16;
    } else if (!body.own && !s.hits.effects.shared.blood) {
      spurt(s, body, at);
    }
  }
  if (s.hits.effects.shared.blood) return;
  constexpr int32_t kOften = 500, kSeldom = 1000;
  constexpr float kBehind = 128, kUnder = 64;
  const int32_t since = s.now - s.hits.stained_ms;
  float barrel[3];
  if (hit.kind != RtcwHitKind::kInBody || since <= kOften || !s.world.muzzle(hit.shooter, &barrel))
    return;
  V3 way = less(at, of(barrel));
  unit(way);
  RtcwHitTrace met = s.trace(at, along(at, way, kBehind));
  float half = 15 + s.up_to(20);
  if (met.fraction >= 1) {
    if (since <= kSeldom) return;
    met = s.trace(at, along(at, {0, 0, -1}, kUnder));
    half = 15 + s.up_to(10);
  }
  if (met.fraction >= 1 || met.inside) return;
  stain(s, of(met.end), of(met.normal), half);
  s.hits.stained_ms = s.now;
}

void blow_apart(Scene& s, const RtcwSceneHit& hit) {
  if (!s.hits.effects.blood) return;
  RtcwHitBody body;
  if (!s.world.body || !s.world.body(hit.body, &body)) return;
  if (body.guest != 0) return guest_apart(s, body, hit.hard);
  part_company(s, body, make_of(body.character), of(hit.way));
  if (body.hat && !body.bare && !body.torn) throw_hat(s, body, {0, 0, 1});
  stains_about(s, of(hit.at));
}

void lose_hat(Scene& s, const RtcwSceneHit& hit) {
  RtcwHitBody body;
  if (s.world.body && s.world.body(hit.body, &body) && body.hat) throw_hat(s, body, of(hit.way));
}

void step_pieces(Scene& s) {
  std::vector<Piece>& all = s.hits.pieces;
  std::erase_if(all, [&s](const Piece& p) { return s.now > p.until_ms; });
  for (size_t n = 0, most = all.size(); n < most; ++n) {
    if (fly(s, all[n])) continue;
    const Piece broken = all[n];
    all[n].until_ms = s.now - 1;
    shatter(s, broken);
  }
  std::erase_if(all, [&s](const Piece& p) { return s.now > p.until_ms; });
  if (all.size() > RtcwHits::kMostPieces)
    all.erase(all.begin(), all.end() - static_cast<std::ptrdiff_t>(RtcwHits::kMostPieces));
}

}  // namespace shooters_edge::client::hit_scene
