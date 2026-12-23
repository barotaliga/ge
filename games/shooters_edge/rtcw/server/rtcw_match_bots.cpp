// A multiplayer bot of Return to Castle Wolfenstein at each frame (rtcw_match_bots.hpp): whom it
// sees, where it goes, what it holds, and the command that comes of it.
//
// ge:summary Return to Castle Wolfenstein's bots each frame: seats, sight, aim, tools, the command
// ge:keywords rtcw match bots rtcw_match_bots_think bot-aim pliers dynamite held-up command
// ge:skill bots shooter
// ge:test tests/rtcw_match_bots_test.cpp
#include "shooters_edge/rtcw/server/rtcw_match_bots.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

#include "gen3/angles.hpp"
#include "gen3/bot_hands.hpp"
#include "gen3/bot_settings.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_hands.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

namespace shooters_edge::server {

namespace {

// What a bot's skill (0 to 4) gives it.
struct Skill {
  int32_t react_ms;
  float turn;  // degrees a second
  float off;   // degrees its aim errs by, at most
};
constexpr std::array<Skill, 5> kSkills{
    {{700, 160, 7}, {500, 220, 5}, {350, 300, 3.2f}, {220, 400, 1.8f}, {130, 540, 0.9f}}};

const Skill& skill_of(const RtcwBot& b) { return kSkills[size_t(std::clamp(b.skill, 0, 4))]; }

sh::Vec3f vec(const float (&v)[3]) { return {v[0], v[1], v[2]}; }

// One bot's frame.
struct Turn {
  RtcwGameRules& r;
  RtcwMatchBots& bots;
  int32_t slot;
  RtcwBot& bot = bots.all[size_t(slot)];
  const gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  int32_t now = r.game.level_time;
  int32_t team = r.seats[size_t(slot)].team;
  sh::Vec3f origin = vec(ps.origin);
  sh::Vec3f eye = origin + sh::Vec3f{0, 0, float(ps.view_height)};
  // What this frame is to do.
  int32_t weapon = 0;
  bool fires = false, uses = false, jumps = false, reloads = false;
  std::optional<sh::Vec3f> looks_at = std::nullopt;
  bool exactly = false;  // at a thing that does not dodge
};

bool carries(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return ((uint32_t(ps.weapons[weapon / 32]) >> (weapon % 32)) & 1U) != 0;
}

bool loaded(const gc::RtcwPlayerState& ps, int32_t weapon) {
  const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(weapon);
  return ps.ammo_clip[row.clip_of] > 0 || ps.ammo[row.ammo_of] > 0;
}

// The gun it fights with: the first it holds that has a round left, or the knife.
int32_t best_gun(const gc::RtcwPlayerState& ps) {
  static constexpr int32_t kBest[] = {gc::kRtcwMpWeaponVenom,    gc::kRtcwMpWeaponMp40,
                                      gc::kRtcwMpWeaponThompson, gc::kRtcwMpWeaponSten,
                                      gc::kRtcwMpWeaponMauser,   gc::kRtcwMpWeaponLuger,
                                      gc::kRtcwMpWeaponColt};
  for (const int32_t w : kBest)
    if (carries(ps, w) && loaded(ps, w)) return w;
  return gc::kRtcwMpWeaponKnife;
}

bool stands(const RtcwGameRules& r, int32_t slot) {
  return rtcw_is_body(r, slot) && r.game.clients[size_t(slot)].stats[gc::kRtcwStatHealth] > 0 &&
         !rtcw_match_in_limbo(r, slot);
}

// The nearest enemy it sees, and the one it already fights before any other.
void look_about(Turn& t) {
  constexpr float kFar = 2600, kClose = 220, kHalfView = 0.34f;  // the cosine of 70 degrees
  constexpr int32_t kRemembersMs = 1200;
  const sh::Vec3f ahead = sh::angle_vectors(t.bot.view).forward;
  int32_t best = -1;
  float nearest = kFar;
  for (int32_t n = 0; n < int32_t(t.r.seats.size()); ++n) {
    if (n == t.slot || t.r.seats[size_t(n)].team == t.team || !stands(t.r, n)) continue;
    sh::Vec3f way = t.r.game.ents[size_t(n)].r.origin - t.eye;
    float away = sh::normalize(way);
    if (away > kClose && n != t.bot.enemy && sh::dot(way, ahead) < kHalfView) continue;
    if (n == t.bot.enemy) away *= 0.5f;
    if (away >= nearest || !rtcw_open_between(t.r, t.eye, n)) continue;
    nearest = away;
    best = n;
  }
  if (best >= 0) {
    if (best != t.bot.enemy) t.bot.enemy_since = t.now;
    t.bot.enemy = best;
    t.bot.enemy_seen = t.now;
  } else if (t.bot.enemy >= 0 &&
             (t.now - t.bot.enemy_seen > kRemembersMs || !stands(t.r, t.bot.enemy))) {
    t.bot.enemy = -1;
  }
}

bool fight(Turn& t) {
  if (t.bot.enemy < 0) return false;
  constexpr float kChest = 12, kKnife = 56;
  constexpr int32_t kWandersMs = 350;
  const RtcwEnt& foe = t.r.game.ents[size_t(t.bot.enemy)];
  t.weapon = best_gun(t.ps);
  t.looks_at = foe.r.origin + sh::Vec3f{0, 0, kChest};
  if (t.now >= t.bot.errs_ms) {
    const float off = skill_of(t.bot).off;
    const auto some = [&] {
      return float(ge::core::range(t.bots.dice, double(-off), double(off)));
    };
    t.bot.error.x = some() * 0.5f;
    t.bot.error.y = some();
    t.bot.errs_ms = t.now + kWandersMs;
  }
  const float away = sh::length(*t.looks_at - t.eye);
  const bool in_sight = t.bot.enemy_seen == t.now;
  const bool in_reach = t.weapon != gc::kRtcwMpWeaponKnife || away < kKnife;
  t.fires = in_sight && in_reach && t.now - t.bot.enemy_since >= skill_of(t.bot).react_ms;
  return true;
}

// The dynamite of its side that lies unarmed near `at`.
const RtcwMissileInAir* unarmed_near(const Turn& t, sh::Vec3f at) {
  constexpr float kNear = 160;

  for (const RtcwMissileInAir& m : t.r.missiles) {
    if (!m.charge->laid || !m.unarmed || m.burst_at >= 0) continue;
    const RtcwEnt& e = t.r.game.ents[size_t(m.entity)];
    if (e.s.team - kRtcwUnarmedTeam == t.team && sh::length(e.r.origin - at) < kNear) return &m;
  }
  return nullptr;
}

bool charge_full(const Turn& t, int32_t takes_ms) {
  return t.now - t.ps.class_weapon_time >= takes_ms;
}

// A tool put to `at`, once near enough: true while it works there.
bool work_at(Turn& t, int32_t weapon, sh::Vec3f at, float reach) {
  if (sh::length(at - t.eye) > reach) return false;
  t.weapon = weapon;
  t.looks_at = at;
  t.exactly = true;
  t.fires = t.ps.weapon == weapon && t.ps.grenade_time_left == 0;  // one in the hand is let go
  return true;
}

// What its goal asks of its hands. True: it stands still for it.
bool use_tools(Turn& t) {
  constexpr float kPliersReach = 72, kSyringeReach = 64, kAtGround = 56;
  const RtcwBotGoal& g = t.bot.goal;
  if (g.deed == RtcwBotDeed::kDefuse) {
    const RtcwMissileInAir* m = rtcw_missile_at(t.r, g.entity);
    return m && work_at(t, gc::kRtcwMpWeaponPliers, t.r.game.ents[size_t(g.entity)].r.origin,
                        kPliersReach);
  }
  if (g.deed == RtcwBotDeed::kRevive)
    return work_at(t, gc::kRtcwMpWeaponMedicSyringe,
                   t.r.game.ents[size_t(g.entity)].r.origin - sh::Vec3f{0, 0, 16}, kSyringeReach);
  if (g.deed != RtcwBotDeed::kBlow) return false;
  if (const RtcwMissileInAir* m = unarmed_near(t, t.origin)) {
    const sh::Vec3f lies = t.r.game.ents[size_t(m->entity)].r.origin;
    if (work_at(t, gc::kRtcwMpWeaponPliers, lies, kPliersReach)) return true;
    t.bot.goal.at = lies;  // a step nearer
    return false;
  }
  sh::Vec3f off = g.at - t.origin;
  off.z = 0;
  if (sh::length(off) > kAtGround) return false;
  if (!charge_full(t, t.r.set.engineer_charge_ms)) return true;
  // At its own feet: what is laid must lie in the ground.
  return work_at(t, gc::kRtcwMpWeaponDynamite, t.origin + (g.middle - t.origin) * 0.2f, 96);
}

// A pack for a teammate at hand who needs it, when nothing else is on.
void hand_out(Turn& t) {
  constexpr float kNear = 160;
  constexpr int32_t kHurt = 60, kShort = 60;
  const int32_t play_as = t.r.match.players[size_t(t.slot)].play_as;
  const bool medic = play_as == gc::kRtcwMpMedic;
  if (!medic && play_as != gc::kRtcwMpLieutenant) return;
  if (!charge_full(t, medic ? t.r.set.medic_charge_ms : t.r.set.lieutenant_charge_ms)) return;
  for (int32_t n = 0; n < int32_t(t.r.seats.size()); ++n) {
    if (n == t.slot || t.r.seats[size_t(n)].team != t.team || !stands(t.r, n)) continue;
    const gc::RtcwPlayerState& mate = t.r.game.clients[size_t(n)];
    const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(best_gun(mate));
    const bool needs = medic ? mate.stats[gc::kRtcwStatHealth] < kHurt
                             : mate.ammo[row.ammo_of] + mate.ammo_clip[row.clip_of] < kShort;
    const sh::Vec3f at = t.r.game.ents[size_t(n)].r.origin;
    if (needs && work_at(t, medic ? gc::kRtcwMpWeaponMedkit : gc::kRtcwMpWeaponAmmo, at, kNear))
      return;
  }
}

void give_up(Turn& t) {
  constexpr int32_t kShutMs = 25000;
  RtcwBot& b = t.bot;
  b.shut[b.next_shut] = {b.goal.entity, t.now + kShutMs};
  b.next_shut = (b.next_shut + 1) % b.shut.size();
  ++b.gave_up;
  b.goal = {};
  b.weighs_ms = t.now;
  b.held_since = t.now;
}

// It wants to be elsewhere: is it getting there?
void mind_the_way(Turn& t) {
  constexpr float kFurther = 40;
  constexpr int32_t kUseMs = 400, kAsideMs = 1400, kAsideForMs = 500, kGiveUpMs = 6000;
  RtcwBot& b = t.bot;
  if (sh::length(t.origin - b.was_at) > kFurther) {
    b.was_at = t.origin;
    b.held_since = t.now;
    return;
  }
  const int32_t held = t.now - b.held_since;
  if (held >= kGiveUpMs) {
    give_up(t);
    return;
  }
  if (held >= kUseMs) t.uses = held / kUseMs % 2 == 1;
  if (held >= kAsideMs && t.now >= b.aside_until + kAsideForMs) {
    b.aside_until = t.now + kAsideForMs;
    b.aside = ge::core::next(t.bots.dice) < 0.5 ? -1.0f : 1.0f;
    t.jumps = true;
  }
}

// True once it is where its goal is.
bool there(const Turn& t) {
  constexpr float kNear = 28, kLevel = 60;
  const sh::Vec3f off = t.bot.goal.at - t.origin;
  return std::hypot(off.x, off.y) < kNear && std::abs(off.z) < kLevel;
}

void choose(Turn& t, ge::ai::Why* why) {
  constexpr int32_t kEachMs = 1000, kSpreadMs = 50;
  RtcwBot& b = t.bot;
  if (t.now < b.weighs_ms) return;
  b.weighs_ms = t.now + kEachMs + t.slot % 8 * kSpreadMs;
  const RtcwBotGoal was = b.goal;
  b.goal = rtcw_bot_wish(t.r, t.bots, t.slot, why);
  if (b.goal.deed != was.deed || b.goal.entity != was.entity) {
    b.held_since = t.now;
    b.was_at = t.origin;
    b.stays_ms = 0;
  }
}

RtcwMoveBody body_of(const Turn& t) {
  constexpr int32_t kCrouched = 30;
  RtcwMoveBody body;
  body.slot = t.slot;
  body.origin = t.origin;
  body.velocity = vec(t.ps.velocity);
  body.view = t.bot.view;
  body.view_height = float(t.ps.view_height);
  body.think_s = float(t.now - t.bots.last_ms) / 1000;
  body.running_speed = ge::gen3::kBotMostSpeed;
  body.on_ground = t.ps.ground_entity != gc::kRtcwEntityNone;
  body.ducked = t.ps.view_height < kCrouched;
  body.fired = t.looks_at.has_value();
  return body;
}

// Guarding, it stays a while where it came to; any other place is touched, and that is that.
bool arrived(Turn& t) {
  constexpr int32_t kLeastMs = 4000, kMostMs = 11000;
  RtcwBot& b = t.bot;
  b.held_since = t.now;
  b.was_at = t.origin;
  if (b.goal.deed != RtcwBotDeed::kGuard) return false;
  if (b.stays_ms == 0) {
    b.stays_ms = t.now + ge::core::int_in(t.bots.dice, kLeastMs, kMostMs);
    ++b.reached;
  } else if (t.now >= b.stays_ms) {
    b.stays_ms = 0;
    b.goal = {};
    b.weighs_ms = t.now;
  }
  return true;
}

gc::RtcwCommand command_of(Turn& t, sh::Vec3f ideal) {
  constexpr float kRad = 57.29578f;
  ge::gen3::BotHands& hands = t.bots.lib->hands[size_t(t.slot)];
  RtcwBot& b = t.bot;
  RtcwTurnOf turn{.yaw_speed = skill_of(b).turn, .combat = true};
  turn.think_s = float(t.now - t.bots.last_ms) / 1000;
  rtcw_cast_turn_view(b.view, ideal, turn);
  if (b.aside_until > t.now) {
    const float yaw = (b.view.y - b.aside * 90) / kRad;
    ge::gen3::bot_move(hands, {std::cos(yaw), std::sin(yaw), 0}, ge::gen3::kBotMostSpeed);
  }
  if (t.jumps) ge::gen3::bot_act(hands, ge::gen3::botact::kJump);
  if (t.fires) hands.actions |= ge::gen3::botact::kAttack;
  hands.view = b.view;
  hands.weapon = t.weapon != 0 ? t.weapon : best_gun(t.ps);
  RtcwHandsOf of;
  of.now = t.now;
  of.view = b.view;
  of.ideal = ideal;
  std::ranges::copy(t.ps.delta_angles, std::begin(of.delta_angles));
  of.state = gc::RtcwCastState::kCombat;
  of.can_crouch = true;
  of.on_ground = t.ps.ground_entity != gc::kRtcwEntityNone;
  of.has_enemy = t.looks_at.has_value();
  of.trigger_free_at = t.now - 1;
  of.reload = t.reloads;
  gc::RtcwCommand cmd = rtcw_cast_command(hands, of);
  if (t.uses) cmd.buttons |= gc::kRtcwButtonActivate;
  ge::gen3::bot_hands_reset(hands);
  return cmd;
}

// The fallen: up to wait for a wave once nobody has come to help.
gc::RtcwCommand lie(const Turn& t) {
  constexpr int32_t kHopesMs = 6000;
  gc::RtcwCommand cmd;
  cmd.server_time = t.now;
  const int32_t fell = t.r.match.players[size_t(t.slot)].fell_at;
  if (t.now - fell > kHopesMs) cmd.up_move = 127;
  return cmd;
}

gc::RtcwCommand think(Turn& t, ge::ai::Why* why) {
  constexpr int32_t kLowClip = 8;
  RtcwBot& b = t.bot;
  look_about(t);
  choose(t, why);
  const bool working = use_tools(t);
  if (!working && !fight(t)) {
    hand_out(t);
    const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(best_gun(t.ps));
    t.reloads =
        row.clip_most > 0 && t.ps.ammo_clip[row.clip_of] < kLowClip && t.ps.ammo[row.ammo_of] > 0;
  }
  sh::Vec3f ideal = b.view;
  const bool stays = working || b.goal.deed == RtcwBotDeed::kNone || (there(t) && arrived(t));
  if (working) b.held_since = t.now;
  if (!stays) {
    rtcw_cast_think_begins(b.think);
    const RtcwMoveOut out = rtcw_cast_move_to(*t.bots.lib, b.think, b.move, body_of(t),
                                              {.at = b.goal.at, .area = b.goal.area});
    if (out.view_set) ideal = out.ideal;
    mind_the_way(t);
  } else if (!working && b.goal.deed == RtcwBotDeed::kGuard) {
    // It looks about it, a new way each second and a half.
    constexpr int32_t kLooksMs = 1500;
    ideal = {0, float((t.now / kLooksMs * 137 + t.slot * 59) % 360), 0};
  }
  if (t.looks_at) {
    ideal = ge::gen3::to_angles(*t.looks_at - t.eye);
    if (!t.exactly) ideal = ideal + b.error;
  }
  return command_of(t, ideal);
}

}  // namespace

void rtcw_match_bots_level(RtcwMatchBots& bots, std::unique_ptr<ge::gen3::Aas> aas) {
  bots.lib.reset();
  bots.aas = std::move(aas);
  if (bots.aas) {
    ge::gen3::BotSettings settings = ge::gen3::bot_settings();
    settings.body = &kRtcwBotBody;
    bots.lib = std::make_unique<ge::gen3::BotLib>(ge::gen3::bot_lib(*bots.aas, settings));
  }
  rtcw_match_bots_again(bots);
}

void rtcw_match_bots_again(RtcwMatchBots& bots) {
  bots.known.clear();
  bots.last_ms = 0;
  for (RtcwBot& b : bots.all) {
    RtcwBot fresh;
    fresh.in = b.in;
    fresh.side = b.side;
    fresh.play_as = b.play_as;
    fresh.gun = b.gun;
    fresh.skill = b.skill;
    b = std::move(fresh);
  }
}

bool rtcw_match_bot_joins(RtcwGameRules& r, RtcwMatchBots& bots, int32_t slot,
                          const RtcwBotJoin& how) {
  if (slot < 0 || size_t(slot) >= r.seats.size() ||
      r.seats[size_t(slot)].state != RtcwSeatState::kEmpty)
    return false;
  if (!rtcw_rules_connect(r, slot, "\\name\\" + how.name + "\\cg_autoactivate\\1\\bot\\1", true)
           .empty())
    return false;
  RtcwBot& b = bots.all[size_t(slot)];
  b = {};
  b.in = true;
  b.side = how.side;
  b.play_as = how.play_as;
  b.gun = how.gun;
  b.skill = how.skill;
  r.match.players[size_t(slot)].at_home = true;
  rtcw_rules_begin(r, slot);
  const std::string play_as = std::to_string(b.play_as), gun = std::to_string(b.gun);
  rtcw_rules_typed(r, slot,
                   {"team", b.side.empty() ? "auto" : b.side, play_as, gun, "0", "0", "0"});
  return true;
}

void rtcw_match_bots_rejoin(RtcwGameRules& r, RtcwMatchBots& bots) {
  rtcw_match_bots_again(bots);
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot) {
    if (!bots.all[size_t(slot)].in) continue;
    bots.all[size_t(slot)].in =
        rtcw_rules_connect(r, slot, r.seats[size_t(slot)].info, false).empty();
    if (bots.all[size_t(slot)].in) rtcw_rules_begin(r, slot);
  }
}

void rtcw_match_bots_think(RtcwGameRules& r, RtcwMatchBots& bots, std::vector<RtcwBotCommand>& out,
                           ge::ai::Why* why) {
  const int32_t now = r.game.level_time;
  if (bots.lib) ge::gen3::bot_start_frame(*bots.lib, float(now) / 1000);
  for (int32_t slot = 0; slot < int32_t(r.seats.size()); ++slot) {
    if (!bots.all[size_t(slot)].in || r.seats[size_t(slot)].state != RtcwSeatState::kPlaying)
      continue;
    Turn t{r, bots, slot};
    gc::RtcwCommand cmd;
    if (t.ps.move_type == gc::kRtcwMoveDead) {
      cmd = lie(t);
      t.bot.enemy = -1;
      t.bot.goal = {};
      t.bot.weighs_ms = 0;
    } else if (!bots.lib || !stands(r, slot) || t.ps.move_type != gc::kRtcwMoveNormal) {
      cmd.server_time = now;
      t.bot.view = vec(t.ps.view_angles);
      t.bot.weighs_ms = 0;
    } else {
      cmd = think(t, why ? why->follow(slot, now / 50) : nullptr);
    }
    out.push_back({slot, cmd});
  }
  bots.last_ms = now;
}

}  // namespace shooters_edge::server
