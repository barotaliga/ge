// Return to Castle Wolfenstein's harm in single player (rtcw_game_harm.hpp).
//
// ge:summary Return to Castle Wolfenstein's blows: shove, armour, head, health, death
// ge:keywords rtcw armour-plates protosoldier supersoldier
// ge:keywords harm damage knockback armor headshot death gib obituary
// ge:skill shooter
// ge:test tests/rtcw_game_harm_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_opening.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <vector>

#include "gen3/angles.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_anims.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_movers.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;
using C = gc::RtcwCastCharacter;

namespace {

constexpr float kLyingTop = -8;

gc::RtcwPlayerState& state_of(RtcwGameRules& r, int32_t slot) {
  return r.game.clients[size_t(slot)];
}

bool is_cast(const RtcwGameRules& r, int32_t entity) {
  return rtcw_is_body(r, entity) && (r.game.ents[size_t(entity)].r.sv_flags & kRtcwSvCast) != 0;
}

const RtcwCampaignCast* cast_at(const RtcwGameRules& r, int32_t slot) {
  if (slot < 0 || slot >= kRtcwWatchSlots) return nullptr;
  const int32_t n = r.campaign.cast_in[size_t(slot)];
  return n < 0 || size_t(n) >= r.campaign.casts.size() ? nullptr : &r.campaign.casts[size_t(n)];
}

C character_of(const RtcwGameRules& r, int32_t slot) {
  const RtcwCampaignCast* cast = cast_at(r, slot);
  return cast ? cast->setup.character : C::kNone;
}

int32_t way_byte(sh::Vec3f way) {
  const float d[3] = {way.x, way.y, way.z};
  return gc::protocol::direction_index(d);
}

// The body driven along `way`, and kept from steering against it for a moment.
void shove(gc::RtcwPlayerState& ps, sh::Vec3f way, int32_t damage) {
  constexpr int32_t kMost = 60, kShortestMs = 50, kLongestMs = 200;
  constexpr float kPerPoint = 1000.0f / 200.0f;  // units a second, over the body's weight
  const int32_t push = std::min(damage, kMost);
  const sh::Vec3f by = way * (kPerPoint * float(push));
  for (int i = 0; i < 3; ++i) ps.velocity[i] += by[i];
  if (ps.move_time != 0) return;
  ps.move_time = std::clamp(2 * push, kShortestMs, kLongestMs);
  ps.move_flags |= gc::kRtcwFlagTimeKnockback;
}

// Whether the round that met the body at `blow.at` goes on into its head, nothing else first.
bool finds_head(const RtcwGameRules& r, const RtcwBlow& blow) {
  if (blow.headless) return false;
  const RtcwEnt& body = r.game.ents[size_t(blow.target)];
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(blow.target)];
  const sh::Vec3f far = body.r.origin - r.game.ents[size_t(blow.attacker)].r.origin;
  if (sh::length(far) > gc::kRtcwHeadRange) return false;
  constexpr float kCrouchedLift = 8, kUpFromNeck = 6;
  const bool down = (ps.move_flags & gc::kRtcwFlagDucked) != 0;
  const float up = down ? ps.crouch_view_height + kCrouchedLift : float(ps.view_height);
  const gc::RtcwJointAt* neck = rtcw_joint(r.game, blow.target, RtcwJoint::kHead);
  const sh::Vec3f head =
      neck != nullptr ? rtcw_joint_up(*neck, kUpFromNeck) : body.r.origin + sh::Vec3f{0, 0, up};
  const sh::Vec3f end = blow.at + blow.way * gc::kRtcwHeadReach;
  constexpr float kH = gc::kRtcwHeadHalf;
  const RtcwTrace in = g3::sweep_box<RtcwSpaceGame>(nullptr, blow.at, end, {}, {}, {-kH, -kH, -kH},
                                                    {kH, kH, kH}, head, gc::kRtcwBody);
  if (in.fraction >= 1 && !in.start_solid) return false;
  const RtcwTrace first = g3::space_trace(r.space, r.game.ents.data(), blow.at, {}, {}, end,
                                          blow.target, gc::rtcw_mask_shot(true));
  return in.start_solid || in.fraction <= first.fraction;
}

void blow_apart(RtcwGameRules& r, const RtcwBlow& blow) {
  RtcwEnt& e = r.game.ents[size_t(blow.target)];
  gc::rtcw_add_event(state_of(r, blow.target), kRtcwSpEventGib, way_byte(blow.way));
  e.r.contents = 0;
}

// What the player's death says to everyone: the music of a lost mission, and the words.
void mission_lost(RtcwGameRules& r) {
  r.out.push_back({-1, "mu_play sound/music/l_failed_1.wav 0\n"});
  r.out.push_back({-1, "cp missionfail0"});
  rtcw_set_text(r, kRtcwSpTextNextTrack, "");
}

void die(RtcwGameRules& r, const RtcwBlow& blow) {
  RtcwEnt& e = r.game.ents[size_t(blow.target)];
  gc::RtcwPlayerState& ps = state_of(r, blow.target);
  const bool cast = is_cast(r, blow.target);
  const bool by_body = rtcw_is_body(r, blow.attacker);
  const int32_t killer = by_body ? blow.attacker : gc::kRtcwEntityWorld;
  ps.move_type = gc::kRtcwMoveDead;
  ++ps.persistant[kRtcwKeptDeaths];
  std::fill(std::begin(ps.powerups), std::end(ps.powerups), 0);
  ps.weapon = gc::kRtcwWeaponNone;
  const sh::BodyBoxes* body = cast ? nullptr : sh::body_boxes(r.set.body);
  ps.maxs[2] = e.r.maxs.z = body != nullptr ? body->dead_top : kLyingTop;
  e.r.contents = gc::kRtcwCorpse;
  e.s.loop_sound = 0;
  // It lies level, facing as it did.
  ps.view_angles[0] = ps.view_angles[2] = 0;
  if (!cast) rtcw_furniture_let_go(r);
  if (cast) {
    ps.entity_flags |= gc::kRtcwFlagDead;
    // Every client keeps it, or one that looked away would see it fall again.
    e.r.sv_flags |= kRtcwSvBroadcast;
    return;
  }
  const sh::Vec3f to = r.game.ents[size_t(killer)].r.origin - e.r.origin;
  ps.stats[gc::kRtcwStatDeadYaw] =
      int32_t(by_body && killer != blow.target ? g3::yaw_of(to) : ps.view_angles[1]);
  gc::rtcw_add_event(ps, kRtcwSpEventDeath, killer);
  RtcwHurt own;
  own.slot = blow.target;
  own.attacker = killer;
  own.inflictor = blow.inflictor;
  rtcw_campaign_shows_death(r.game, own);
  RtcwEnt& told = rtcw_tell(r, e.r.origin, kRtcwSpEventObituary);
  told.s.event_parm = blow.cause;
  told.s.other_entity = blow.target;
  told.s.other_entity2 = killer;
  told.r.sv_flags = kRtcwSvBroadcast;
  mission_lost(r);
}

// The health the body is left with: only the venom gun takes one past the line where it comes
// apart, and the giants never do.
int32_t left_with(int32_t health, C who, const RtcwBlow& blow, bool guest) {
  if (guest && who != C::kZombie) return std::max(health, -999);  // any blow, by its own rule
  const bool giant = who == C::kHeinrich || who == C::kHelga || gc::rtcw_sp_blade_proof(who);
  if (health > gc::kRtcwGibLine) return health;
  if (blow.cause != gc::kRtcwDeathVenom && !blow.blast && who != C::kZombie)
    return gc::kRtcwGibLine + 1;
  return giant ? -1 : std::max(health, -999);
}

RtcwHurt told_of(const RtcwGameRules& r, const RtcwBlow& blow, int32_t take) {
  const bool struck = sh::length(blow.way) > 0;
  const int32_t part = struck ? rtcw_joint_struck(r.game, blow.target, blow.at) : 0;
  return {.slot = blow.target,
          .attacker = blow.attacker,
          .take = take,
          .at = blow.at,
          .blast = blow.blast,
          .inflictor = blow.inflictor,
          .part = part,
          .cause = blow.cause};
}

// The body has no health left: the campaign says what becomes of a character, and what that one
// names is used. True when the body comes apart.
bool falls(RtcwGameRules& r, const RtcwBlow& blow, int32_t take) {
  RtcwCampaign& c = r.campaign;
  const size_t before = c.uses.size();
  const RtcwFall fall = rtcw_campaign_died(r.game, c, told_of(r, blow, take));
  // Taken out first: using one can end another character here.
  const std::vector<RtcwUse> uses(c.uses.begin() + ptrdiff_t(before), c.uses.end());
  c.uses.resize(before);
  for (const RtcwUse& u : uses) rtcw_use_entity(r, u.entity, u.user);
  if (cast_at(r, blow.target)) return fall == RtcwFall::kBursts;
  return state_of(r, blow.target).stats[gc::kRtcwStatHealth] <= gc::kRtcwGibLine;
}

}  // namespace

bool rtcw_is_body(const RtcwGameRules& r, int32_t entity) {
  if (entity < 0 || entity >= kRtcwGameClients) return false;
  const RtcwEnt& e = r.game.ents[size_t(entity)];
  return e.r.linked && e.s.type == gc::kRtcwTypePlayer;
}

namespace {

// The pieces of armour a body of `who` wears, each with a bit of its own.
int32_t plates_of(C who) {
  if (who == C::kProtosoldier) return 9;
  if (who == C::kSuperSoldier) return 14;
  return who == C::kHeinrich ? 16 : 0;
}

// An armoured giant sheds its plates as its health goes, whichever they are, and with nearly all of
// them gone a flame takes on it. A plate shed leaves one of two looks: the bits above say which.
void shed_plates(RtcwGameRules& r, int32_t slot) {
  if (rtcw_campaign_guest(r.campaign, slot) != nullptr) return;
  const int32_t plates = plates_of(character_of(r, slot));
  if (plates == 0) return;
  const gc::RtcwPlayerState& ps = state_of(r, slot);
  const float left =
      float(ps.stats[gc::kRtcwStatHealth]) / float(std::max(ps.stats[gc::kRtcwStatMaxHealth], 1));
  const int32_t shed = std::clamp(int32_t((1 - left) * float(plates)), 0, plates);
  if (shed * 6 >= plates * 5)
    r.campaign.casts[size_t(r.campaign.cast_in[size_t(slot)])].setup.flags &=
        ~gc::kRtcwCastFlameProof;
  auto bits = uint32_t(r.game.ents[size_t(slot)].s.damage_flags);
  std::vector<int32_t> on;
  for (int32_t p = 0; p < plates; ++p)
    if ((bits >> p & 1) == 0) on.push_back(p);
  while (plates - int32_t(on.size()) < shed) {
    const auto at = on.begin() + ge::core::int_in(r.dice, 0, int32_t(on.size()) - 1);
    bits |= 1U << *at;
    if (ge::core::int_in(r.dice, 0, 1) != 0) bits |= 1U << (plates + *at);
    on.erase(at);
  }
  r.game.ents[size_t(slot)].s.damage_flags = int32_t(bits);
}

}  // namespace

int32_t rtcw_harm(RtcwGameRules& r, const RtcwBlow& blow) {
  if (!r.game.single()) return rtcw_match_harm(r, blow);
  if (!rtcw_is_body(r, blow.target) || rtcw_out_of_play(r)) return 0;
  if (!rtcw_campaign_may_harm(r.campaign, blow.target, blow.attacker)) return 0;
  const RtcwEnt& e = r.game.ents[size_t(blow.target)];
  gc::RtcwPlayerState& ps = state_of(r, blow.target);
  const bool cast = is_cast(r, blow.target), by_cast = is_cast(r, blow.attacker);
  // A player who watches a scene of the story cannot be hurt; on a character the same flag only
  // picks how it stands.
  if (!cast && (ps.entity_flags & gc::kRtcwFlagViewingCamera) != 0) return 0;
  const C who = character_of(r, blow.target);
  const bool guest = rtcw_campaign_guest(r.campaign, blow.target) != nullptr;

  int32_t damage = rtcw_campaign_guest_deals(r.campaign, blow.attacker, blow.damage);
  if (damage <= 0 && blow.damage > 0) return 0;  // short of a whole point yet
  if (!cast) damage = gc::rtcw_sp_eased(damage, blow.cause, r.game.skill);
  if (cast && by_cast) damage = (damage + 1) / 2;
  const bool driven = sh::length(blow.way) > 0;
  const bool dead = ps.move_type == gc::kRtcwMoveDead;
  // What the level's script says of the body: nothing drives it, nothing takes from it.
  const RtcwMarks marks =
      blow.target < kRtcwWatchSlots ? r.campaign.marks[size_t(blow.target)] : RtcwMarks{};
  if (driven && !dead && damage > 0 && !marks.steady) {
    // Lightning throws a body now and then, each at its own moments.
    constexpr int32_t kThrowsMs = 400, kApartMs = 50, kThrow = 60;
    constexpr float kUp = 0.3f;
    const bool thrown = blow.cause == gc::kRtcwDeathLightning &&
                        (r.game.level_time + blow.target * kApartMs) % kThrowsMs == 0;
    if (thrown)
      shove(ps, {blow.way.x, blow.way.y, kUp}, kThrow);
    else
      shove(ps, blow.way, damage);
    // One's own grenade or rocket throws one up a quarter as far: no leaping on it.
    if (blow.target == blow.attacker && gc::rtcw_sp_leaps(blow.cause)) ps.velocity[2] *= 0.25f;
  }
  if (marks.unharmed || ps.move_type == gc::kRtcwMoveNoclip) return 0;
  // Behind its shield nothing hurts it, though a blast still shoves it.
  if (size_t(blow.target) < r.campaign.guards.size() &&
      r.campaign.guards[size_t(blow.target)] == RtcwGuard::kWhole)
    return 0;
  const bool dynamite =
      blow.cause == gc::kRtcwDeathDynamite || blow.cause == gc::kRtcwDeathDynamiteSplash;
  if ((blow.target == blow.attacker && !dynamite) || (dynamite && who == C::kHelga)) damage /= 2;
  damage = std::max(damage, 1);

  int32_t& armour = ps.stats[gc::kRtcwStatArmor];
  const gc::RtcwWorn* worn = cast ? nullptr : gc::rtcw_worn(r.set.wear, r.set.release);
  const int32_t kept = blow.cause == gc::kRtcwDeathWater ? 0
                       : worn != nullptr ? gc::rtcw_worn_armour_keeps(*worn, ps, damage)
                                         : gc::rtcw_armour_keeps(damage, armour);
  armour -= kept;
  gc::RtcwHit hit{.target = who,
                  .by_cast = by_cast,
                  .cause = blow.cause,
                  .skill = r.game.skill,
                  .through = blow.through};
  if (const RtcwCampaignCast* c = cast_at(r, blow.target))
    hit.head_guarded = (c->setup.flags & gc::kRtcwCastHeadshotProof) != 0;
  hit.bare_head = (ps.entity_flags & kRtcwFlagHatOff) != 0;
  int32_t take = damage - kept;
  if (guest) {
    // it has no head to find and no weak spot: a hit takes what it takes
  } else if (!dead && driven && gc::rtcw_sp_head_counts(hit) && finds_head(r, blow)) {
    take = gc::rtcw_sp_head_take(hit, take);
    if (!by_cast && !hit.bare_head) gc::rtcw_add_event(ps, kRtcwSpEventHatOff, way_byte(blow.way));
    ps.entity_flags |= kRtcwFlagHatOff;
  } else {
    take = gc::rtcw_sp_body_take(hit, take);
  }

  RtcwWounds& w = r.wounds[size_t(blow.target)];
  w.taken += take + kept;
  w.way = driven ? blow.way : e.r.origin;
  w.all_round = !driven;
  ps.persistant[kRtcwKeptAttacker] = blow.attacker;
  // What his blows cost the living, kept as a match keeps it: his hit marker goes by it.
  if (cast && !dead && rtcw_is_body(r, blow.attacker) && !by_cast)
    state_of(r, blow.attacker).persistant[kRtcwKeptHits] += std::max(take, 0) + kept;
  if (take <= 0) return 0;

  int32_t& health = ps.stats[gc::kRtcwStatHealth];
  const bool was_up = health > 0;
  health = left_with(health - take, who, blow, guest);
  if (health > 0) {
    rtcw_campaign_hurt(r.game, r.campaign, told_of(r, blow, take));
    shed_plates(r, blow.target);
    return take;
  }
  if (was_up) die(r, blow);
  shed_plates(r, blow.target);
  if (falls(r, blow, take)) blow_apart(r, blow);
  return take;
}

void rtcw_kill(RtcwGameRules& r, int32_t slot, int32_t cause) {
  gc::RtcwPlayerState& ps = state_of(r, slot);
  if (ps.move_type == gc::kRtcwMoveDead) return;
  ps.stats[gc::kRtcwStatHealth] = 0;
  const RtcwBlow own{.target = slot, .attacker = slot, .cause = cause};
  die(r, own);
  falls(r, own, 0);
}

void rtcw_burst(RtcwGameRules& r, int32_t slot) {
  if (rtcw_is_body(r, slot)) blow_apart(r, {.target = slot, .way = {0, 0, 1}});
}

void rtcw_show_wounds(RtcwGameRules& r, int32_t slot) {
  constexpr int32_t kCryEveryMs = 700, kMostShown = 127, kAllRound = 255;
  RtcwWounds& w = r.wounds[size_t(slot)];
  gc::RtcwPlayerState& ps = state_of(r, slot);
  if (w.taken == 0 || ps.move_type == gc::kRtcwMoveDead) return;
  const sh::Vec3f from = g3::to_angles(w.way);
  const auto turn_byte = [&](float degrees) { return int32_t(degrees / 360.0f * 256.0f); };
  ps.damage_pitch = w.all_round ? kAllRound : turn_byte(from.x);
  ps.damage_yaw = w.all_round ? kAllRound : turn_byte(from.y);
  if (r.game.level_time > w.quiet_until) {
    w.quiet_until = r.game.level_time + kCryEveryMs;
    gc::rtcw_add_event(ps, kRtcwSpEventPain, ps.stats[gc::kRtcwStatHealth]);
  }
  ++ps.damage_event;
  ps.damage_count = std::min(w.taken, kMostShown);
  w.taken = 0;
  w.all_round = false;
}

}  // namespace shooters_edge::server
