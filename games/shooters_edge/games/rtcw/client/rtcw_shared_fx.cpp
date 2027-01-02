// The scene's fights as shared effects (rtcw_shared_fx.hpp).
//
// ge:summary Hits, flights and shots of a scene put in DemoFx; muzzle fires and cases by weapon
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_shared_fx rtcw_scene_fx rtcw_hand_fires
// ge:keywords rtcw_flash_case rtcw_own_flights shared-effects client
// ge:skill render shooter
// ge:test tests/rtcw_shared_fx_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

#include "gen3/figure.hpp"
#include "shooters_edge/classic/enhance/weapons.hpp"
#include "shooters_edge/client/effects/hook_cable.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"

#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#endif

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
using ge::shooter::Vec3f;

// A gun by the shared effects: the fire at its muzzle and the cases it throws.
enum class Cases : uint8_t { kPistol, kBrass, kHeavy, kStand };
struct Gun {
  int32_t weapon = 0;
  std::string_view fire;
  Cases cases = Cases::kBrass;
};
constexpr std::string_view kHaze = "v_nail", kTube = "v_rocket";
constexpr std::string_view kRound = "round.bullet";
// A round's: a breath of smoke about the gun's own flash. The silenced ones leave none.
constexpr std::array kGuns = std::to_array<Gun>({
    {gc::kRtcwWeaponLuger, kHaze, Cases::kPistol},
    {gc::kRtcwWeaponSilencer, "", Cases::kPistol},
    {gc::kRtcwWeaponColt, kHaze, Cases::kPistol},
    {gc::kRtcwWeaponAkimbo, kHaze, Cases::kPistol},
    {gc::kRtcwWeaponMp40, kHaze},
    {gc::kRtcwWeaponThompson, kHaze},
    {gc::kRtcwWeaponSten, ""},
    {gc::kRtcwWeaponMauser, kHaze},
    {gc::kRtcwWeaponGarand, kHaze},
    {gc::kRtcwWeaponSniperrifle, kHaze},
    {gc::kRtcwWeaponSnooperscope, ""},
    {gc::kRtcwWeaponFg42, kHaze},
    {gc::kRtcwWeaponFg42scope, kHaze},
    {gc::kRtcwWeaponVenom, kHaze, Cases::kHeavy},
    {gc::kRtcwWeaponPanzerfaust, kTube},
});
constexpr size_t kWeapons = 64;

constexpr int32_t kOnAStand = 0x40;  // the flag of one at a mounted gun
constexpr int32_t kRing = 4;         // the events an entity keeps
constexpr int32_t kNoEntity = -1;    // the viewer's own gun among the shots taken

Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

const RtcwSceneFigure* figure_of(const RtcwScene& scene, int32_t entity) {
  const auto at = std::ranges::find(scene.figures, entity, &RtcwSceneFigure::entity);
  return at == scene.figures.end() ? nullptr : &*at;
}

// About where the gun of `who` ends, and the way it points.
struct Aim {
  Vec3f muzzle, ahead;
};

// Where a gun's end is held: over the holder's origin, then along his own axes.
struct Hold {
  float over;
  std::array<float, 3> along;  // ahead, left, up
};
constexpr Hold kAtShoulder{40, {14, 0, 0}};
constexpr Hold kOnStand{8, {14, 0, 0}};
constexpr Hold kInOwnView{40, {24, -10, -3}};  // to the right of the eye, under it, further out

Aim aim_of(const RtcwSceneFigure& who) {
  const Hold& hold = (who.flags & kOnAStand) != 0 ? kOnStand : who.own ? kInOwnView : kAtShoulder;
  const ge::gen3::FigureAxes axes = ge::gen3::figure_axes(who.angles);
  Aim aim{vec(who.origin), {axes[0][0], axes[0][1], axes[0][2]}};
  aim.muzzle.z += hold.over;
  for (size_t n = 0; n < hold.along.size(); ++n)
    aim.muzzle = aim.muzzle + Vec3f{axes[n][0], axes[n][1], axes[n][2]} * hold.along[n];
  return aim;
}

// What a hit is to the shared effects.
enum class Tells : uint8_t { kNothing, kBlast, kWall, kBody };
Tells tells(const RtcwSceneHit& hit) {
  constexpr int32_t kFireOrBlast = 1 | 2;
  if (hit.kind <= RtcwHitKind::kSmall) return Tells::kBlast;
  if (hit.kind == RtcwHitKind::kEffect)
    return (hit.shows & kFireOrBlast) != 0 ? Tells::kBlast : Tells::kNothing;
  if (hit.kind == RtcwHitKind::kRound) return Tells::kWall;
  const bool body = hit.kind == RtcwHitKind::kInBody || hit.kind == RtcwHitKind::kBlade;
  return body && hit.body >= 0 ? Tells::kBody : Tells::kNothing;
}

void tell_wall(const RtcwScene& scene, const RtcwSceneHit& hit, DemoFx& fx) {
  Effect round;
  round.kind = EffectKind::impact;
  round.round = kRound;
  round.at = vec(hit.at);
  round.way = vec(hit.way);
  const int32_t from = hit.off >= 0 ? hit.off : hit.shooter;
  if (const RtcwSceneFigure* who = figure_of(scene, from)) round.end = aim_of(*who).muzzle;
  fx.effects.push_back(round);
}

void tell_body(const RtcwScene& scene, const RtcwSceneHit& hit, DemoFx& fx) {
  const RtcwSceneFigure* struck = figure_of(scene, hit.body);
  if (struck == nullptr || struck->own ||
      struck->character == static_cast<int32_t>(gc::RtcwCastCharacter::kZombie))
    return;
  Effect blood;
  blood.kind = EffectKind::blood;
  blood.code = -1;  // its `way` is the blow's
  blood.at = vec(hit.at);
  if (const RtcwSceneFigure* who = figure_of(scene, hit.shooter); who != nullptr) {
    const Vec3f blow = blood.at - aim_of(*who).muzzle;
    const float far = std::sqrt(blow.x * blow.x + blow.y * blow.y + blow.z * blow.z);
    if (far > 1) blood.way = blow * (1 / far);
  }
  fx.effects.push_back(blood);
}

// A lightning gun's bolt and a railgun's streak strike no hole of a round's.
bool beamed(const RtcwScene& scene, const RtcwSceneHit& hit) {
  const RtcwWornLook* look = rtcw_struck_by(scene, hit);
  return look != nullptr && look->line != RtcwWornLine::kNone;
}

void tell_blast(const RtcwSceneHit& hit, int32_t code, DemoFx& fx) {
  fx.explosions.push_back(vec(hit.at));
  fx.explosion_codes.resize(fx.explosions.size());
  fx.explosion_codes.back() = static_cast<uint8_t>(code);
}

// What another game's weapon sent that is neither a round nor a rocket: a nail in a wall, the axe
// against one, the great ball of plasma.
void tell_sent(const RtcwScene& scene, const RtcwSceneHit& hit, DemoFx& fx) {
  if (hit.worn == 0 || hit.kind != RtcwHitKind::kBlade) return;
  const RtcwWornLook* look = rtcw_struck_by(scene, hit);
  const RtcwWornEnd* end = look == nullptr ? nullptr : rtcw_worn_end(scene.worn, *look);
  if (end == nullptr) return;
  if (end->wall == RtcwWornLeft::kGreatBlast2) tell_blast(hit, kRtcwGreatPlasma, fx);
  if (hit.body >= 0) return;
  if (end->wall == RtcwWornLeft::kPellet) tell_wall(scene, hit, fx);
  if (end->wall != RtcwWornLeft::kNail && end->wall != RtcwWornLeft::kGreatNail) return;
  tell_wall(scene, hit, fx);
  Effect& nail = fx.effects.back();
  nail.kind = EffectKind::spike;
  nail.round = {};
  nail.count = end->wall == RtcwWornLeft::kNail ? 1 : 2;
}

void tell_hits(const RtcwScene& scene, const RtcwFxFrom& from, DemoFx& fx) {
  std::unordered_map<int32_t, int32_t> heard;
  for (const RtcwSceneHit& hit : scene.hits) {
    const auto was = fx.game_flown.find(hit.entity);
    const bool told = was != fx.game_flown.end() && was->second == hit.turn;
    heard[hit.entity] = hit.turn;
    if (told) continue;
    rtcw_tell_worn_hit(scene, hit, from.on.blood, fx);
    tell_sent(scene, hit, fx);
    const Tells what = tells(hit);
    if (what == Tells::kWall && !beamed(scene, hit)) tell_wall(scene, hit, fx);
    if (what == Tells::kBody && from.on.blood) tell_body(scene, hit, fx);
    if (what == Tells::kBlast) tell_blast(hit, static_cast<int32_t>(hit.kind) + 1, fx);
  }
  fx.game_flown = std::move(heard);
}

const RtcwWornLook* sent_by(const gc::RtcwWorn* wears, const RtcwSceneFlight& f) {
  return f.worn == 0 ? nullptr : rtcw_worn_look(wears, f.worn);
}

// An older game's nail or ball of light, as its own game tells the shared effects of it.
void tell_ball(const RtcwSceneFlight& f, RtcwWornBall ball, DemoFx& fx) {
  Missile& m = fx.missiles.emplace_back();
  m.entity = f.entity;
  m.origin = vec(f.origin);
  m.plasma = ball == RtcwWornBall::kPlasma;
  m.bolt = m.plasma || ball == RtcwWornBall::kBolt;
  m.bfg = ball == RtcwWornBall::kCannon || ball == RtcwWornBall::kGreatPlasma;
  m.trail_only = m.plasma || ball == RtcwWornBall::kGreatPlasma;
}

void tell_flights(const RtcwScene& scene, DemoFx& fx) {
  for (const RtcwSceneFlight& f : scene.flights) {
    if (const RtcwWornLook* look = sent_by(scene.worn, f);
        look != nullptr && look->ball != RtcwWornBall::kNone) {
      tell_ball(f, look->ball, fx);
      continue;
    }
    if (f.trail != RtcwTrailKind::kSmoke && f.trail != RtcwTrailKind::kRibbon) continue;
    Missile& m = fx.missiles.emplace_back();
    m.entity = f.entity;
    m.origin = vec(f.origin);
    m.rocket = true;
    const RtcwWornLook* look = sent_by(scene.worn, f);
    m.grenade = look != nullptr ? !look->bounce.empty() : f.trail == RtcwTrailKind::kRibbon;
  }
}

// How many shots of its own `who` told since its count of events was `was`.
int32_t shots_since(const RtcwSceneFigure& who, int32_t was) {
  const int32_t since = std::min((who.events - was) & 0xff, kRing);
  int32_t shots = 0;
  for (int32_t n = 1; n <= since; ++n)
    shots += static_cast<int32_t>(who.shots) >> ((who.events - n) & (kRing - 1)) & 1;
  return shots;
}

void tell_shots(const RtcwScene& scene, const RtcwFxFrom& from, DemoFx& fx) {
  constexpr int32_t kJustNow = 200;
  std::unordered_map<int32_t, int32_t> counts;
  for (const RtcwSceneFigure& who : scene.figures) {
    // The viewer's own shots are the hand's: they are told a trip ahead of the rest.
    const int32_t key = who.own ? kNoEntity : who.entity;
    const int32_t count = who.own ? scene.hand.shot_at_ms : who.events;
    counts[key] = count;
    const auto was = fx.game_shots.find(key);
    if (was == fx.game_shots.end() || was->second == count || who.dead) continue;
    const int32_t since = scene.time_ms - count;
    const bool now = count > 0 && since >= 0 && since < kJustNow;
    const int32_t shots = who.own ? (now ? 1 : 0) : shots_since(who, was->second);
    if (shots > 0) rtcw_tell_worn_rail(scene, who, fx);
    const bool stand = (who.flags & kOnAStand) != 0;
    const auto weapon = static_cast<size_t>(who.weapon);
    const RtcwWornLook* worn = scene.worn == nullptr || who.character != 0
                                   ? nullptr
                                   : rtcw_worn_look(scene.worn, who.weapon);
    const bool throws = worn != nullptr ||  // which cases, and whether any, is its game's to say
                        (who.weapon > 0 && weapon < from.held.size() &&
                         from.held[weapon].spent == RtcwSpent::kCase);
    if ((!throws && !stand) || rtcw_case_ms(from.on, from.release) <= 0) continue;
    const int32_t campaigns = rtcw_play_weapon(from.release, who.weapon);
    const auto gun = std::ranges::find(kGuns, campaigns, &Gun::weapon);
    const Cases cases = stand ? Cases::kStand : gun != kGuns.end() ? gun->cases : Cases::kBrass;
    const Aim aim = aim_of(who);
    for (int32_t n = 0; n < shots; ++n) {
      Effect flash;
      flash.kind = EffectKind::named;
      flash.flash = worn != nullptr && !stand ? kRtcwWornCases + rtcw_worn_number(*worn)
                                              : static_cast<int>(cases);
      flash.at = aim.muzzle;
      flash.end = aim.muzzle + aim.ahead * 16;
      fx.effects.push_back(flash);
    }
  }
  constexpr int32_t kLines = 1 << 16;  // keys past every body's
  for (const RtcwGuestLine& line : scene.guest_lines) {
    if (line.strand != 0) continue;
    counts[kLines + line.entity] = 1;
    if (!fx.game_shots.contains(kLines + line.entity)) rtcw_tell_guest_rail(line, fx);
  }
  fx.game_shots = std::move(counts);
}

// Each hook's cable from its owner's hand, told anew each frame; none this near.
void tell_hooks(const RtcwScene& scene, DemoFx& fx) {
  fx.hooks.clear();
#if SE_BUILT_Q2
  for (const RtcwSceneHook& hook : scene.hooks) {
    fx.hooks.push_back({hook.owner + 1, {hook.at[0], hook.at[1], hook.at[2]}});
    const auto who = std::ranges::find(scene.figures, hook.owner, &RtcwSceneFigure::entity);
    if (who == scene.figures.end()) continue;
    const auto view = ge::shooter::angle_vectors({who->angles[0], who->angles[1], who->angles[2]});
    const ge::classic::ShotAxes<ge::shooter::Vec3f> axes{view.forward, view.right, view.up};
    Effect cable;
    cable.kind = EffectKind::named_trail;
    cable.name = kHookCable;
    cable.entity = hook.owner + 1;
    cable.at = ge::shooter::Vec3f{who->origin[0], who->origin[1], who->origin[2]} +
               gc::q2_hook_cable_from(axes, 1, gc::kRtcwViewStand);
    cable.end = {hook.at[0], hook.at[1], hook.at[2]};
    if (ge::shooter::length(cable.end - cable.at) >= gc::kQ2HookNear) fx.effects.push_back(cable);
  }
#else
  (void)scene, (void)fx;
#endif
}

// Everyone on their feet: what a blast near by bends round. The fallen lie too low to turn one.
void tell_bodies(const RtcwScene& scene, DemoFx& fx) {
  fx.game_figures_on = true;
  fx.game_figures.clear();
  for (const RtcwSceneFigure& who : scene.figures)
    if (!who.dead && !who.death.told())
      fx.game_figures.push_back({who.entity + 1, vec(who.origin), who.angles[1], true});
}

}  // namespace

void rtcw_scene_fx(const RtcwScene& scene, const RtcwFxFrom& from, DemoFx& fx) {
  // Gone back in time, and not just by a frame drawn between two: all of it comes anew.
  constexpr int32_t kSought = 1000;
  if (int64_t{fx.game_taken_ms} > int64_t{scene.time_ms} + kSought) {
    fx.game_flown.clear();
    fx.game_shots.clear();
  }
  rtcw_tell_worn_flights(scene, static_cast<int32_t>(fx.game_taken_ms), fx);
  fx.game_taken_ms = scene.time_ms;
  tell_bodies(scene, fx);
  tell_flights(scene, fx);
  tell_hits(scene, from, fx);
  rtcw_tell_worn_arcs(scene, fx);
  rtcw_tell_guest_arcs(scene, fx);
  tell_shots(scene, from, fx);
  tell_hooks(scene, fx);
}

void rtcw_effects_frame(const DemoState& s, DemoFx& fx) {
  const RtcwDemoView* view = rtcw_demo_view(s);
  if (view == nullptr) return;
  static const std::array kHeld{rtcw_scene_held(gc::RtcwRelease::kSingle),
                                rtcw_scene_held(gc::RtcwRelease::kMulti)};
  const bool single = view->release == gc::RtcwRelease::kSingle;
  rtcw_scene_fx(view->scene,
                {.release = view->release, .held = kHeld[single ? 0 : 1], .on = rtcw_effects()},
                fx);
  fx.game_own = s.player + 1;
}

void rtcw_missiles_at(const DemoState& drawn, std::span<Missile> missiles) {
  const RtcwDemoView* view = rtcw_demo_view(drawn);
  if (view == nullptr) return;
  for (Missile& m : missiles) {
    const auto f = std::ranges::find(view->scene.flights, m.entity, &RtcwSceneFlight::entity);
    if (f != view->scene.flights.end()) m.origin = vec(f->origin);
  }
}

bool rtcw_shared_ball(const RtcwWornLook& look, const RtcwShared& shared) {
  return shared.trails && (look.ball == RtcwWornBall::kBolt || look.ball == RtcwWornBall::kCannon);
}

void rtcw_own_flights(std::span<const RtcwSceneFlight> all, const gc::RtcwWorn* wears,
                      const RtcwShared& shared, std::vector<RtcwSceneFlight>* own) {
  own->assign(all.begin(), all.end());
  for (RtcwSceneFlight& f : *own)
    if (f.worn != 0) f.trail = RtcwTrailKind::kNone;
  if (!shared.trails) return;
  std::erase_if(*own, [&](const RtcwSceneFlight& f) {
    const RtcwWornLook* look = sent_by(wears, f);
    if (look != nullptr && rtcw_shared_ball(*look, shared)) return true;
    return f.trail == RtcwTrailKind::kSmoke || f.trail == RtcwTrailKind::kRibbon;
  });
}

int32_t rtcw_worn_number(const RtcwWornLook& look) {
  int32_t before = 0;
  for (const std::string_view id : rtcw_worn_games()) {
    const std::span<const RtcwWornLook> looks = rtcw_worn_looks(id);
    for (size_t n = 0; n < looks.size(); ++n)
      if (&looks[n] == &look) return before + static_cast<int32_t>(n);
    before += static_cast<int32_t>(looks.size());
  }
  return -1;
}

std::span<const std::string_view> rtcw_hand_fires() {
  static const std::vector<std::string_view> kFires = [] {
    std::vector<std::string_view> fires(kWeapons);
    for (const Gun& g : kGuns) fires[static_cast<size_t>(g.weapon)] = g.fire;
    for (const gc::ClassicFire& row : gc::classic_fires()) fires.push_back(row.weapon);
    return fires;
  }();
  return kFires;
}

int32_t rtcw_worn_fire(const RtcwWornLook& look, std::string_view lent) {
  const gc::ClassicFire* row = gc::classic_fire_of(look.view);
  if (const auto at = std::ranges::find(gc::classic_fires(), lent, &gc::ClassicFire::weapon);
      row == nullptr && at != gc::classic_fires().end())
    row = &*at;
  if (row == nullptr) return -1;
  return static_cast<int32_t>(kWeapons) + static_cast<int32_t>(row - gc::classic_fires().data());
}

bool rtcw_shared_muzzle(int32_t weapon) {
  return weapon > 0 && static_cast<size_t>(weapon) < kWeapons &&
         !rtcw_hand_fires()[static_cast<size_t>(weapon)].empty();
}

std::string_view rtcw_round_name(int32_t weapon) {
  return rtcw_hand_cases(weapon) != nullptr ? kRound : std::string_view{};
}

const Ejection* rtcw_flash_case(int flash, bool /*monster*/) {
  static constexpr std::array<const Ejection*, 4> kThrows{&kPistolBrass, &kBrass, &kMinigunBrass,
                                                          &kHeavy};
  return flash >= 0 && static_cast<size_t>(flash) < kThrows.size()
             ? kThrows[static_cast<size_t>(flash)]
             : nullptr;
}

const Ejection* rtcw_hand_cases(int32_t weapon) {
  const auto gun = std::ranges::find(kGuns, weapon, &Gun::weapon);
  if (gun == kGuns.end() || weapon == gc::kRtcwWeaponPanzerfaust) return nullptr;
  return rtcw_flash_case(static_cast<int>(gun->cases), false);
}

}  // namespace shooters_edge::client
