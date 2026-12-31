// Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. (GPL-3.0-or-later)
// (each stroke's moment, reach and harm: numbers the game fixes)
//
// Heinrich (rtcw_campaign_heinrich.hpp).
//
// ge:summary Return to Castle Wolfenstein's Heinrich: sword, stomp, the dead raised, his end
// ge:keywords rtcw cast boss heinrich sword stomp raise-dead spirits own-move burst
// ge:skill shooter
// ge:test tests/rtcw_campaign_heinrich_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_heinrich.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <string_view>

#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_script.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_blows.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"

namespace shooters_edge::server {

namespace {

namespace act = ge::gen3::botact;
using Move = gc::RtcwCastAttack;
using Who = gc::RtcwCastCharacter;

// One stroke of the sword.
struct Stroke {
  std::string_view clip;
  std::string_view voice, blade;  // the sounds it begins with
  int32_t lands_ms = 0;
  int32_t least = 0, most = 0;  // its harm
  float reach = 0;
  float aside = 0;  // the way it throws its enemy: 1 his right, -1 his left, 0 not at all
  bool follows = false;
};
constexpr std::array<Stroke, 4> kStrokes{{
    {"attack9", "heinrichSwordLungeStart", "", 750, 50, 69, 170, 0, true},
    {"attack8", "heinrichSwordSideSlashStart", "heinrichSwordSideSlashWeapon", 680, 30, 44, 140, -1,
     true},
    {"attack2", "heinrichSwordKnockbackStart", "heinrichSwordKnockbackWeapon", 1300, 60, 79, 150, 1,
     false},
    {"attack3", "heinrichSwordKnockbackStart", "heinrichSwordKnockbackWeapon", 1300, 60, 79, 150,
     -1, false},
}};
constexpr int32_t kSwing = 2;                                   // the first of the two swings
constexpr int32_t kStomps = 4, kRaises = 5;                     // what he does past the strokes
constexpr int32_t kRecoversMs = 500;                            // a clip's last part, cut short
constexpr float kCloseBy = 60, kSwordsReach = 140, kNear = 30;  // to his enemy

RtcwOwnMove& own(const RtcwThinker& t) { return t.c.own_moves[t.at()]; }
const RtcwWatchBody& enemy_of(const RtcwThinker& t) {
  return t.ear.bodies[static_cast<size_t>(t.mood().enemy)];
}
int32_t under_way(const RtcwThinker& t) { return t.now() - t.think().changed_at; }

void says(const RtcwThinker& t, std::string_view sound) {
  if (!sound.empty()) t.game.anims.sounds.push_back({t.slot, std::string(sound)});
}

void begins(const RtcwThinker& t, int32_t act, std::string_view clip) {
  int32_t ms = 0;
  rtcw_anims_clip(t.game.anims, t.ps(), clip, gc::kRtcwPartBoth, ms);
  own(t).act = act;
  own(t).struck = 0;
  rtcw_campaign_turn_to(t, RtcwCastFunc::kOwnMove);
}

float health_left(const RtcwCampaignCast& cast, const gc::RtcwPlayerState& ps) {
  return static_cast<float>(ps.stats[gc::kRtcwStatHealth]) /
         cast.setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kStartingHealth)];
}
constexpr float kLittleHealth = 0.25F;

// He mocks his enemy, less often as he weakens.
void taunts(const RtcwThinker& t) {
  constexpr int32_t kEveryMs = 20000, kWeakMs = 40000;
  const bool weak = health_left(t.cast, t.ps()) <= kLittleHealth;
  int32_t& last = t.c.heinrich.taunted_at;
  if (last >= t.now() - (weak ? kWeakMs : kEveryMs)) return;
  last = t.now();
  says(t, weak ? "heinrichTauntLowHealth" : "heinrichTauntGoodHealth");
}

// Out of the clip, free to move, with a word for his enemy.
void lets_go(const RtcwThinker& t) {
  t.ps().legs_timer = t.ps().torso_timer = 0;
  t.c.holds[t.at()].still_until = 0;
  taunts(t);
}

// The gap on the ground between his box and his enemy's, were the enemy to go on for `ms`.
float gap_in(const RtcwThinker& t, int32_t ms) {
  constexpr int32_t kLooks = 2;
  sh::Vec3f to =
      rtcw_campaign_carry_on(t.game, t.c, t.mood().enemy, ms / kLooks, -1, kLooks).end - t.origin();
  to.z = 0;
  return sh::length(to) - enemy_of(t).body.maxs.x - t.ps().maxs[0];
}

void goes_forward(const RtcwThinker& t) {
  if (t.bots().lib != nullptr) ge::gen3::bot_act(t.bots().lib->hands[t.at()], act::kForward);
}

// THE SWORD

void draws(const RtcwThinker& t) {
  constexpr int32_t kKinds = 3;
  int32_t n = ge::core::int_in(t.c.rng, 0, kKinds - 1);
  if (n == kSwing) n += ge::core::int_in(t.c.rng, 0, 1);
  const Stroke& s = kStrokes[static_cast<size_t>(n)];
  says(t, s.voice);
  says(t, s.blade);
  rtcw_campaign_aim(t);
  begins(t, n, s.clip);
}

void lands(const RtcwThinker& t, const Stroke& stroke) {
  constexpr float kThrown = 400, kLift = 0.5F;
  own(t).struck = 1;
  RtcwStrike s;
  if (!rtcw_campaign_blow_meets(t, stroke.reach, s)) return;
  s.damage = ge::core::int_in(t.c.rng, stroke.least, stroke.most);
  if (stroke.aside != 0) {
    const sh::Vec3f right = sh::angle_vectors(t.drive().view).right;
    s.way = right * -1.0F;  // whichever way it throws, the blow itself comes from his right
    s.thrown = sh::Vec3f{right.x * stroke.aside, right.y * stroke.aside, kLift} * kThrown;
  }
  t.c.strikes.push_back(s);
  says(t, "heinrichSwordImpact");
}

void follows(const RtcwThinker& t) {
  constexpr int32_t kAheadMs = 600, kSettlesMs = 100;
  if (gap_in(t, kAheadMs) <= kNear) return;
  int32_t& still = t.c.holds[t.at()].still_until;
  if (t.ps().legs_timer != 0) {
    t.ps().legs_timer = 0;
    still = t.now() + kSettlesMs;
  }
  if (still < t.now()) goes_forward(t);
}

void strikes(const RtcwThinker& t, const Stroke& stroke) {
  if (t.ps().torso_timer < kRecoversMs) {
    if (t.ps().legs_timer == 0) goes_forward(t);
    lets_go(t);
    return rtcw_campaign_go_after(t);
  }
  if (own(t).struck == 0) {
    rtcw_campaign_aim(t);
    if (under_way(t) > stroke.lands_ms) lands(t, stroke);
  }
  if (stroke.follows) follows(t);
}

// THE STOMP

bool lifts_foot(const RtcwThinker& t) {
  constexpr int32_t kApartMs = 12000;
  int32_t& last = t.c.heinrich.stomped_at;
  if (last > t.now() - kApartMs) return false;
  last = t.now();
  says(t, "heinrichSwordEarthquakeStart");
  begins(t, kStomps, "attack7");
  return true;
}

void foot_lands(const RtcwThinker& t) {
  constexpr float kUnderFoot = 70;
  constexpr int32_t kHarm = 35;
  own(t).struck = 1;
  says(t, gc::rtcw_cast_row(t.cast.setup.character)
              .sounds[static_cast<size_t>(gc::RtcwCastSound::kOrdersDeny)]);
  RtcwStrike s;
  if (rtcw_campaign_blow_meets(t, kUnderFoot, s)) {
    s.damage = kHarm;
    t.c.strikes.push_back(s);
  }
  t.ear.event(t.ear.ctx, t.slot, RtcwCastEvent::kTrigger, "quake");
}

// The ground throws his enemy up and towards him, less with distance and as the quake dies down.
void ground_shakes(const RtcwThinker& t) {
  constexpr float kFelt = 1024, kUp = 420, kSecond = 1000;
  gc::RtcwPlayerState& e = t.game.clients[static_cast<size_t>(t.mood().enemy)];
  if (e.ground_entity == gc::kRtcwEntityNone) return;
  const sh::Vec3f in = t.origin() - sh::Vec3f{e.origin[0], e.origin[1], e.origin[2]};
  const float near = 1 - sh::length(in) / kFelt;
  if (near <= 0) return;
  const float force =
      std::min(1.0F, 0.5F + 0.5F * static_cast<float>(t.ps().torso_timer) / kSecond);
  const auto drawn = static_cast<float>(ge::core::next(t.c.rng));
  const float pull = force * (1.2F + drawn) * 0.6F * (1 + near);
  e.velocity[0] += in.x * pull;
  e.velocity[1] += in.y * pull;
  e.velocity[2] += force * kUp * 0.5F * (1 + near);
}

void stomps(const RtcwThinker& t) {
  constexpr int32_t kFootDownMs = 900, kAheadMs = 1000;
  if (t.ps().torso_timer < kRecoversMs) {
    if (gap_in(t, kAheadMs) < kSwordsReach) return draws(t);
    lets_go(t);
    return rtcw_campaign_fight_or_idle(t);
  }
  const bool down = under_way(t) > kFootDownMs;
  if (own(t).struck == 0) {
    rtcw_campaign_aim(t);
    if (down) foot_lands(t);
  }
  if (down) ground_shakes(t);
}

// THE DEAD AND THE SPIRITS

// Each warrior zombie of the level in a slot.
template <class Fn>
void each_warrior(const RtcwCampaign& c, const Fn& fn) {
  for (const RtcwCampaignCast& cast : c.casts)
    if (cast.slot >= 0 && cast.setup.character == Who::kWarriorZombie) fn(cast);
}
bool stands(const RtcwGame& game, const RtcwCampaignCast& cast) {
  return !cast.setup.inactive &&
         game.clients[static_cast<size_t>(cast.slot)].stats[gc::kRtcwStatHealth] > 0;
}

void gestures(const RtcwThinker& t, int32_t to_raise) {
  t.c.heinrich.to_raise = to_raise;
  says(t, "heinrichRaiseWarriorStart");
  begins(t, kRaises, "attack4");
}

bool raises(const RtcwThinker& t) {
  constexpr int32_t kAbout = 3;
  int32_t up = 0, asleep = 0;
  each_warrior(t.c, [&](const RtcwCampaignCast& w) {
    asleep += w.setup.inactive;
    up += stands(t.game, w);
  });
  if (up >= kAbout || asleep == 0) return false;
  t.c.heinrich.raised_at = t.now();
  gestures(t, kAbout - up);
  return true;
}

// The spawners let loose; he only shows it to a player outside the circle they fly in.
bool looses_spirits(const RtcwThinker& t) {
  constexpr int32_t kSpirits = 4;
  constexpr float kLeastCircle = 32;
  const auto& things = t.game.sp;
  const auto spawner = std::find_if(things.begin(), things.end(), [](const RtcwSpEntity& e) {
    return e.class_name == "func_bats" && (e.spawnflags & kSpirits) != 0;
  });
  if (spawner == things.end()) return false;
  t.c.heinrich.spirits_loose = true;
  const auto middle = std::find_if(things.begin(), things.end(), [&](const RtcwSpEntity& e) {
    return !e.target_name.empty() && ge::gen3::same_text(e.target_name, spawner->target);
  });
  if (middle == things.end()) return false;
  const gc::RtcwPlayerState& player = t.game.clients[0];
  const sh::Vec3f away{player.origin[0] - middle->origin[0], player.origin[1] - middle->origin[1],
                       player.origin[2] - middle->origin[2]};
  const float circle = spawner->radius != 0 ? static_cast<float>(spawner->radius) : kLeastCircle;
  if (sh::length(away) <= circle) return false;
  gestures(t, 0);
  return true;
}

void raising(const RtcwThinker& t) {
  constexpr int32_t kApartMs = 1200;
  t.arms().fired_at[static_cast<size_t>(t.arms().weapon)] = t.now();
  RtcwHeinrich& h = t.c.heinrich;
  if (t.ps().torso_timer == 0) return rtcw_campaign_fight_or_idle(t);
  if (h.to_raise == 0 || h.raised_at >= t.now() - kApartMs) return;
  h.raised_at = t.now();
  const sh::Vec3f enemy = enemy_of(t).body.origin;
  int32_t nearest = -1;
  float least = 0;
  each_warrior(t.c, [&](const RtcwCampaignCast& w) {
    if (!w.setup.inactive) return;
    const float away = sh::length(t.game.ents[static_cast<size_t>(w.slot)].r.origin - enemy);
    if (nearest >= 0 && away >= least) return;
    nearest = w.slot;
    least = away;
  });
  if (nearest < 0) return;
  --h.to_raise;
  t.ear.wake(t.ear.ctx, nearest);
  t.ear.sees(t.ear.ctx, nearest, t.mood().enemy);
}

}  // namespace

bool rtcw_campaign_is_heinrichs(Move move) {
  return move == Move::kHeinrichMelee || move == Move::kHeinrichRaiseDead ||
         move == Move::kHeinrichSpirits;
}

bool rtcw_campaign_heinrich_start(const RtcwThinker& t, Move move) {
  if (t.mood().enemy < 0) return false;
  bool begun = true;
  if (move == Move::kHeinrichMelee) {
    t.arms().fired_at[static_cast<size_t>(t.arms().weapon)] = t.now();
    rtcw_campaign_aim(t);
    const float away = sh::length(enemy_of(t).body.origin - t.origin());
    const bool sword =
        away < kCloseBy || (away < kSwordsReach && ge::core::int_in(t.c.rng, 0, 1) == 0);
    if (sword)
      draws(t);
    else
      begun = lifts_foot(t);
  } else {
    begun = (move == Move::kHeinrichRaiseDead && raises(t)) || looses_spirits(t);
  }
  if (begun) own(t).move = move;
  return begun;
}

void rtcw_campaign_heinrich(const RtcwThinker& t) {
  if (t.mood().enemy < 0) {
    if (t.ps().torso_timer == 0) rtcw_campaign_fight_or_idle(t);
    return;
  }
  const int32_t act = own(t).act;
  if (act == kStomps) return stomps(t);
  if (act == kRaises) return raising(t);
  strikes(t, kStrokes[static_cast<size_t>(act)]);
}

bool rtcw_campaign_heinrich_walks(const RtcwGame& game, const RtcwCampaign& c, int32_t slot) {
  constexpr int32_t kAfterBlowMs = 6000, kTurnMs = 8000, kWalksMs = 3000;
  const auto at = static_cast<size_t>(slot);
  const RtcwCampaignCast& cast = c.casts[static_cast<size_t>(c.cast_in[at])];
  const gc::RtcwPlayerState& ps = game.clients[at];
  if (cast.setup.character != Who::kHeinrich || (ps.torso_timer != 0 && ps.legs_timer == 0))
    return false;
  const int32_t struck = c.arms[at].fired_at[gc::kRtcwWeaponMonsterAttack1];
  return health_left(cast, ps) <= kLittleHealth || struck > game.level_time - kAfterBlowMs ||
         struck % kTurnMs < kWalksMs;
}

void rtcw_campaign_boss_lies(RtcwGame& game, RtcwCampaign& c, int32_t slot) {
  constexpr int32_t kDeadly = 99999, kTheirsMs = 4000, kAgainMs = 200, kAgainSpreadMs = 1500;
  const auto at = static_cast<size_t>(slot);
  const Who who = c.casts[static_cast<size_t>(c.cast_in[at])].setup.character;
  RtcwLife& life = c.lives[at];
  if ((who != Who::kHeinrich && who != Who::kHelga) || life.over) return;
  gc::RtcwPlayerState& ps = game.clients[at];
  if (ps.torso_timer < kRecoversMs) {
    life.over = true;
    ps.stats[gc::kRtcwStatHealth] = kRtcwBurstHealth - 1;
    c.bursts.push_back(slot);
  }
  int32_t& next = c.heinrich.kills_at;
  if (who != Who::kHeinrich ||
      (!life.over && (next >= game.level_time || ps.torso_timer >= kTheirsMs)))
    return;
  next = game.level_time + ge::core::int_in(c.rng, kAgainMs, kAgainMs + kAgainSpreadMs - 1);
  each_warrior(c, [&](const RtcwCampaignCast& w) {
    if (!stands(game, w)) return;
    RtcwStrike s;
    s.slot = slot;
    s.target = w.slot;
    s.damage = kDeadly;
    s.cause = gc::kRtcwDeathCrush;
    s.at = game.ents[static_cast<size_t>(w.slot)].r.origin;
    c.strikes.push_back(s);
  });
}

}  // namespace shooters_edge::server
