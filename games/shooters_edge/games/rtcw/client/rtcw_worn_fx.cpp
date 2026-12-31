// Quake's and Quake II's own effects for their weapons in this game (rtcw_worn_fx.hpp).
//
// ge:summary Worn weapons' ends by name, told as named effects for the shared list
// ge:keywords rtcw classic-remix worn-fx worn-hits rail trail
// ge:skill render classic
// ge:test tests/rtcw_worn_fx_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_worn_fx.hpp"

#include <algorithm>
#include <string>

#include "gen3/figure.hpp"
#include "gen3/path.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_lines.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
using Left = RtcwWornLeft;

struct Row {
  std::string_view arm;
  RtcwWornEnd end;
};

constexpr RtcwWornEnd kNails{Left::kNail, Left::kBlood, Left::kNone, false};
constexpr Row kQuake[] = {
    {"nailgun", kNails},
    {"super nailgun", {Left::kGreatNail, Left::kBlood, Left::kNone, false}},
    {"grenade launcher", {Left::kBlast, Left::kBlood, Left::kSmokeTrail, true}},
    {"rocket launcher", {Left::kBlast, Left::kBlood, Left::kFireTrail, true}},
    {"lightning gun", {Left::kNone, Left::kBlood, Left::kNone, false}},
};
constexpr RtcwWornEnd kQuakeRound{Left::kPellet, Left::kBlood, Left::kNone, false};

constexpr RtcwWornEnd kBolts{Left::kBolt2, Left::kBlood2, Left::kBoltTrail2, false};
constexpr RtcwWornEnd kPellets{Left::kPellet2, Left::kBlood2, Left::kNone, false};
constexpr Row kQuake2[] = {
    {"blaster", kBolts},
    {"hyperblaster", kBolts},
    {"shotgun", kPellets},
    {"super shotgun", kPellets},
    {"grenade launcher", {Left::kGrenadeBlast2, Left::kBlood2, Left::kGrenadeTrail2, true}},
    {"rocket launcher", {Left::kRocketBlast2, Left::kBlood2, Left::kRocketTrail2, true}},
    {"railgun", {Left::kNone, Left::kBlood2, Left::kNone, false}},
    {"bfg10k", {Left::kGreatBlast2, Left::kBlood2, Left::kNone, true}},
};
constexpr RtcwWornEnd kQuake2Round{Left::kBullet2, Left::kBlood2, Left::kNone, false};

template <size_t N>
const RtcwWornEnd* row_of(const Row (&rows)[N], const RtcwWornEnd& other, std::string_view arm) {
  const Row* at = std::ranges::find(rows, arm, &Row::arm);
  return at == std::end(rows) ? &other : &at->end;
}

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

Effect& left(Left what, const sh::Vec3f& at, DemoFx& out) {
  Effect& e = out.effects.emplace_back();
  e.kind = EffectKind::named;
  e.name = kRtcwWornFx;
  e.code = static_cast<int>(what);
  e.at = at;
  return e;
}

constexpr float kEyeOver = 40;
constexpr int32_t kAtAStand = 0x40;

// The weapon of theirs `who` draws a line of that kind with; null: none.
const RtcwWornLook* lines_of(const RtcwScene& scene, const RtcwSceneFigure& who,
                             RtcwWornLine line) {
  if (scene.worn == nullptr || who.character != 0 || (who.flags & kAtAStand) != 0) return nullptr;
  const RtcwWornLook* look = rtcw_worn_look(scene.worn, who.weapon);
  return look == nullptr || look->line != line ? nullptr : look;
}

// Such a line from the end of the gun of `who`, as he is seen to hold it.
Effect& line_of(Left what, const RtcwSceneFigure& who, DemoFx& fx) {
  constexpr float kAhead = 24, kAside = 10, kUnder = 3;
  const ge::gen3::FigureAxes axes = ge::gen3::figure_axes(who.angles);
  const auto axis = [&axes](size_t n) { return sh::Vec3f{axes[n][0], axes[n][1], axes[n][2]}; };
  const sh::Vec3f eye = vec(who.origin) + sh::Vec3f{0, 0, kEyeOver};
  Effect& e = left(what, eye + axis(0) * kAhead - axis(1) * kAside - axis(2) * kUnder, fx);
  e.end = eye;
  e.way = axis(0);
  e.entity = who.entity;
  e.count = who.own ? 0 : 1;  // the viewer's own is aimed from the eye itself
  return e;
}

Effect& guests_line(Left what, const RtcwGuestLine& line, DemoFx& fx) {
  const sh::Vec3f from{line.from[0], line.from[1], line.from[2]};
  Effect& e = left(what, from, fx);
  e.end = from;
  e.way = sh::Vec3f{line.to[0], line.to[1], line.to[2]} - from;
  if (what == Left::kRail2) sh::normalize(e.way);
  e.entity = line.owner;
  e.count = 1;
  return e;
}

}  // namespace

const RtcwWornEnd* rtcw_worn_end(const gc::RtcwWorn* worn, const RtcwWornLook& look) {
  if (worn == nullptr) return nullptr;
  const std::string_view id = gc::rtcw_worn_id(*worn);
  if (id == "q1") return row_of(kQuake, kQuakeRound, look.arm);
  if (id == "q2") return row_of(kQuake2, kQuake2Round, look.arm);
  return nullptr;
}

bool rtcw_left_by_guest(const RtcwScene& scene, const RtcwSceneHit& hit) {
  const RtcwWornLook* look = rtcw_struck_by(scene, hit);
  return look != nullptr && rtcw_worn_end(scene.worn, *look) != nullptr;
}

void rtcw_tell_worn_hit(const RtcwScene& scene, const RtcwSceneHit& hit, bool bleeds, DemoFx& fx) {
  const RtcwWornLook* look = rtcw_struck_by(scene, hit);
  const RtcwWornEnd* end = look == nullptr ? nullptr : rtcw_worn_end(scene.worn, *look);
  if (end == nullptr) return;
  const bool body = hit.body >= 0;
  if (body && bleeds) left(end->body, vec(hit.at), fx).way = vec(hit.way);
  if ((!body || end->bursts) && end->wall != Left::kNone)
    left(end->wall, vec(hit.at), fx).way = vec(hit.way);
}

void rtcw_tell_worn_flights(const RtcwScene& scene, int32_t since_ms, DemoFx& fx) {
  // Quake II's trails thin out by the way flown: this many of 1024 a unit, down to a tenth.
  constexpr float kThins = 10, kFloor = 100, kFull = 1024;
  if (scene.worn == nullptr || since_ms >= scene.time_ms) return;
  for (const RtcwSceneFlight& f : scene.flights) {
    if (f.worn == 0) continue;
    const RtcwWornLook* look = rtcw_worn_look(scene.worn, f.worn);
    const RtcwWornEnd* end = look == nullptr ? nullptr : rtcw_worn_end(scene.worn, *look);
    if (end == nullptr || end->trail == Left::kNone) continue;
    const int32_t from = std::max(since_ms, f.path.time);
    if (from >= scene.time_ms) continue;
    Effect& e = left(end->trail, vec(f.origin), fx);
    e.end = ge::gen3::path_at(f.path, from);
    e.entity = f.entity;
    const sh::Vec3f flown = e.end - f.path.base;
    e.count = static_cast<int>(std::max(kFloor, kFull - kThins * sh::length(flown)));
  }
}

void rtcw_tell_worn_rail(const RtcwScene& scene, const RtcwSceneFigure& who, DemoFx& fx) {
  if (const RtcwWornLook* look = lines_of(scene, who, RtcwWornLine::kRail); look != nullptr)
    line_of(rtcw_worn_end(scene.worn, *look) != nullptr ? Left::kRail2 : Left::kRail3, who, fx);
}

void rtcw_tell_worn_arcs(const RtcwScene& scene, DemoFx& fx) {
  constexpr int32_t kFiring = 0x100;
  for (const RtcwSceneFigure& who : scene.figures) {
    const bool fires = who.own ? scene.hand.firing : (who.flags & kFiring) != 0;
    if (!fires || who.dead) continue;
    const RtcwWornLook* look = lines_of(scene, who, RtcwWornLine::kBeam);
    if (look == nullptr) continue;
    const bool pronged = rtcw_worn_end(scene.worn, *look) != nullptr;
    Effect& arc = line_of(pronged ? Left::kArc : Left::kArc3, who, fx);
    RtcwWornLineAsk ask{.look = look, .reach = gc::rtcw_worn_arm(scene.worn, who.weapon)->reach};
    ask.eye = {arc.end.x, arc.end.y, arc.end.z};
    std::ranges::copy(who.angles, std::begin(ask.angles));
    // The walls are the effects' to find: they hold the map.
    const auto met =
        rtcw_worn_line_end(ask, scene.bodies, [](const auto&, const auto&) { return 1.0f; });
    arc.way = sh::Vec3f{met[0], met[1], met[2]} - arc.end;
  }
}

void rtcw_tell_guest_rail(const RtcwGuestLine& line, DemoFx& fx) {
  guests_line(Left::kRail2, line, fx);
}

void rtcw_tell_guest_arcs(const RtcwScene& scene, DemoFx& fx) {
  for (const RtcwGuestLine& line : scene.guest_lines)
    if (line.strand != 0 && gc::rtcw_guest(line.strand).game == "q1")
      guests_line(Left::kArc, line, fx);
}

}  // namespace shooters_edge::client
