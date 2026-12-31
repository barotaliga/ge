// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A QUAKE III ARENA PLAYER'S TURN AND HIS FRAME'S END. A player's turn is one move command run:
// it comes when the command arrives, not with the frame (a bot's, and everyone's when the server
// sets clients to think with the frame, comes once a frame at the frame's time); every player's
// frame then ends with the frame.
//
// - **A turn** (`Turn`) is held to between a second behind and 200 ms ahead of the level's
//   clock, covers at most 200 ms, and is rounded up to the fixed step when one is set. It
//   settles how the player moves (dead, noclip or normal), his gravity and speed (haste a third
//   faster), runs the move, shows the player to the others, shares an event the move raised as
//   an entity of its own, acts on the move's events (a fall's damage, a shot, a held item used),
//   links the player, touches the triggers his box is in and what stopped him, and then counts
//   his seconds (health and armour over the most run down, regeneration).
// - **Dead**, attack or use raises him once his body has lain long enough, and the server's
//   setting forces it.
// - **A spectator** flies (through bodies), touches only teleporters and doors, and attack
//   steps to the next player to watch. A follower's state is the watched player's, copied at the
//   frame's end.
// - **A frame's end** ends powers that ran out, drowns and burns (`kHazards`: two more damage
//   each second out of air, to 15; lava 30 and slime 10 a level of immersion), turns the frame's
//   hits into one kick (`damage_yaw`, `damage_pitch`, `damage_count`) and one pain event at most
//   every 700 ms, marks a silent connection, and shows the player again.
//
// ge:summary Quake III Arena's rules: a player's turn (one command run), his frame's end, triggers
// ge:keywords q3 q3-turn client-think command-time pmove-fixed spectator follow turn
// ge:keywords inactivity idle seconds client-events fall-damage touch-triggers
// ge:keywords hazards drowning lava slime damage-feedback pain end-frame predictable-event
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <span>
#include <utility>

#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/server/q3_flag_things.hpp"
#include "shooters_edge/games/q3/server/q3_lent_wear.hpp"
#include "shooters_edge/games/q3/server/q3_mod_host.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::server {

namespace {

// What a move met, a console line each, numbered by the moves the map has run: for a server
// looking at how its players' bodies meet the map.
void tell_met(Q3Game& g, uint8_t met) {
  static constexpr struct {
    uint8_t bit;
    const char* word;
  } kWords[] = {
      {gc::kQ3MetStuck, "allsolid"}, {gc::kQ3MetLeft, "lift"},   {gc::kQ3MetThrown, "kickoff"},
      {gc::kQ3MetSteep, "steep"},    {gc::kQ3MetLanded, "Land"}, {gc::kQ3MetClimbed, "stepped"},
  };
  for (const auto& w : kWords)
    if (met & w.bit) q3_print(g, std::to_string(g.level.moves) + ":" + w.word + "\n");
}

// How far a command's time may run ahead of and behind the level's clock, and the most one
// covers.
constexpr int32_t kAheadMs = 200, kBehindMs = 1000, kLongestMs = 200;
constexpr int32_t kStepLeastMs = 8, kStepMostMs = 33;  // the fixed step's range
constexpr int32_t kIdleUnwatchedMs = 60 * 1000, kIdleWarningMs = 10 * 1000;
constexpr int32_t kLungsMs = 12000, kSuitLungsMs = 10000, kChokeEveryMs = 1000;
constexpr int32_t kChokeStep = 2, kChokeMost = 15;
constexpr int32_t kQuietPainMs = 200, kPainEveryMs = 700, kSilentMs = 1000;
constexpr int32_t kSpectatorSpeed = 400;
constexpr int32_t kNoDirection = 255;  // a kick with no direction: straight back

constexpr int32_t kRiseButtons = gc::kQ3ButtonAttack | gc::kQ3ButtonUseHoldable;
constexpr int32_t kVoteFlags = gc::kQ3EfVoted | gc::kQ3EfTeamVoted;
constexpr int32_t kGoo = gc::kQ3Lava | gc::kQ3Slime;
constexpr int32_t kUseTeleporter = static_cast<int32_t>(gc::kQ3EvUseItem0) + gc::kQ3HoldTeleporter;
constexpr int32_t kUseMedkit = static_cast<int32_t>(gc::kQ3EvUseItem0) + gc::kQ3HoldMedkit;

// What standing in a liquid costs a level of immersion, each time the pain may be felt.
struct Hazard {
  int32_t contents;
  int32_t per_level;
  int32_t means;
};
constexpr Hazard kHazards[] = {{gc::kQ3Lava, 30, gc::kQ3MeansLava},
                               {gc::kQ3Slime, 10, gc::kQ3MeansSlime}};

gc::Q3World world_of(Q3Game& g) {
  gc::Q3World w;
  w.ctx = &g;
  w.trace = [](void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f end,
               int32_t pass, int32_t mask) {
    Q3Game& game = *static_cast<Q3Game*>(ctx);
    return q3_trace(game.space, game.ents, start, mins, maxs, end, pass, mask);
  };
  w.contents = [](void* ctx, sh::Vec3f point, int32_t pass) {
    Q3Game& game = *static_cast<Q3Game*>(ctx);
    return q3_point_contents(game.space, game.ents, point, pass);
  };
  w.ladder = g.space.map.ladder;
  return w;
}

// The player as the others see him: where his last command left him, run on to its time when
// the server smooths.
void show(Q3Game& g, Q3Ent& e, Q3Client& c) {
  if (g.set.smooth_clients)
    gc::q3_player_to_entity_ahead(c.ps, e.s, c.ps.command_time, true);
  else
    gc::q3_player_to_entity(c.ps, e.s, true);
}

// An event the move raised that the player's own client predicted: everyone else is sent it as
// an entity of its own, so it is not lost when another event takes the player's slot.
void share_predicted_event(Q3Game& g, gc::Q3PlayerState& ps) {
  const int32_t sequence = ps.entity_event_sequence;
  if (sequence >= ps.event_sequence) return;
  const int32_t event = ps.events[sequence % gc::kQ3MaxPlayerEvents] | (sequence % 4) << 8;
  // The player's whole state goes into the event's entity, but for an event from outside, and
  // under the entity's own number; everyone but the player himself is sent it.
  const int32_t outside = std::exchange(ps.external_event, 0);
  Q3Ent& t = q3_temp_entity(g, gc::q3_vec(ps.origin), event);
  gc::q3_player_to_entity(ps, t.s, true);
  ps.external_event = outside;
  q3_not_for(t, ps.client);
  t.s.flags |= gc::kQ3EfPlayerEvent;
  t.s.number = q3_num(g, t);
  t.s.other_entity = ps.client;
  t.s.type = gc::kQ3KindEvents + event;
}

// A new command's buttons taken in: the ones newly pressed.
int32_t take_buttons(Q3Client& c, int32_t held) {
  c.old_buttons = std::exchange(c.buttons, held);
  return c.buttons & ~c.old_buttons;
}

// One command being run.
struct Turn {
  Q3Game& g;
  Q3Ent& e;
  Q3Client& c;
  gc::Q3Command& cmd;
  int32_t covers = 0;  // ms of the player's time it runs
  int32_t step = 0;    // the fixed step it runs in, 0 for none
};

// Holds the command to the clock's window: false when it covers no time (a follower's is run
// anyway, to change whom he watches).
bool admit(Turn& t) {
  const int32_t now = t.g.level.time;
  t.cmd.server_time = std::clamp(t.cmd.server_time, now - kBehindMs, now + kAheadMs);
  t.covers = std::min(t.cmd.server_time - t.c.ps.command_time, kLongestMs);
  if (t.covers < 1 && t.c.sess.spectator != Q3Spectator::follow) return false;
  // A fixed move is rounded to the setting as it stood; the setting is held to its range for
  // the commands after this one.
  int32_t& setting = t.g.set.pmove_msec;
  const int32_t step = std::exchange(setting, std::clamp(setting, kStepLeastMs, kStepMostMs));
  if (t.g.set.pmove_fixed || t.c.pers.pmove_fixed) {
    t.step = step;
    t.cmd.server_time = (t.cmd.server_time + step - 1) / step * step;
  }
  return true;
}

// Whether the player may stay: one who neither moves nor fires for the server's limit is warned
// ten seconds before it runs out and then dropped (never the server's own player).
bool may_stay(Q3Game& g, int32_t n) {
  Q3Client& c = g.clients[n];
  const gc::Q3Command& in = c.pers.cmd;
  const int32_t limit = g.set.inactivity;
  const bool acting =
      in.forward_move || in.right_move || in.up_move || (in.buttons & gc::kQ3ButtonAttack);
  if (!limit || acting) {
    c.inactivity_time = g.level.time + (limit ? limit * 1000 : kIdleUnwatchedMs);
    c.inactivity_warning = false;
    return true;
  }
  if (c.pers.local_client) return true;
  const int32_t left = c.inactivity_time - g.level.time;
  if (left < 0) {
    q3_drop_client(g, n, "Dropped due to inactivity");
    return false;
  }
  if (left < kIdleWarningMs && !std::exchange(c.inactivity_warning, true))
    q3_send(g, n, "cp \"Ten seconds until inactivity drop!\n\"");
  return true;
}

// The scores are up: attack or use says the player has seen them.
void watch_the_scores(Q3Client& c) {
  c.ps.entity_flags &= ~(gc::kQ3EfTalk | gc::kQ3EfFiring);
  if (take_buttons(c, c.pers.cmd.buttons) & kRiseButtons) c.ready_to_exit = true;
}

void spectate(Turn& t) {
  if (t.c.sess.spectator != Q3Spectator::follow) {
    gc::Q3PlayerState& ps = t.c.ps;
    ps.speed = kSpectatorSpeed;
    ps.move_type = gc::kQ3MoveSpectator;
    gc::Q3Move flight;
    flight.trace_mask = gc::kQ3MaskPlayerSolid & ~gc::kQ3Body;
    flight.cmd = t.cmd;
    gc::q3_move(ps, flight, world_of(t.g));
    std::ranges::copy(ps.origin, t.e.s.origin);
    q3_touch_triggers(t.g, t.e);
    q3_unlink(t.g.space, t.e);
  }
  if (take_buttons(t.c, t.cmd.buttons) & gc::kQ3ButtonAttack) q3_follow_cycle(t.g, t.e, 1);
}

// How the player moves this turn, by what he is.
void settle(Turn& t) {
  gc::Q3PlayerState& ps = t.c.ps;
  if (t.g.level.time > t.c.reward_time) ps.entity_flags &= ~kQ3EfAwards;
  ps.move_type = t.c.noclip                         ? gc::kQ3MoveNoclip
                 : ps.stats[gc::kQ3StatHealth] <= 0 ? gc::kQ3MoveDead
                                                    : gc::kQ3MoveNormal;
  ps.gravity = static_cast<int32_t>(t.g.set.gravity);
  ps.speed = static_cast<int32_t>(t.g.set.worn_speed > 0 ? t.g.set.worn_speed : t.g.set.speed);
  const float faster = gc::q3_persistent_of(ps.stats[gc::kQ3StatPersistent]) == gc::kQ3PowerScout
                           ? gc::kQ3ScoutRefire
                       : ps.powerups[gc::kQ3PowerHaste] ? gc::kQ3HasteRefire
                                                        : 1;
  if (faster != 1) ps.speed = static_cast<int32_t>(static_cast<float>(ps.speed) * faster);
}

void fall(Turn& t, int32_t damage) {
  if (t.e.s.type != gc::kQ3KindPlayer || (t.g.set.dm_flags & kQ3DfNoFalling)) return;
  if (q3_hook_softens(t.g, t.e)) return;
  t.e.pain_debounce_time = t.g.level.time + kQuietPainMs;  // the fall's own sound, not a pain's
  q3_damage(t.g, t.e, {.damage = damage, .means = gc::kQ3MeansFalling});
}

// The personal teleporter: a flag carried stays behind, with the seconds it had left.
void teleport_away(Turn& t) {
  gc::Q3PlayerState& ps = t.c.ps;
  const int32_t flag = q3_carried_flag(ps);
  if (const int32_t item = flag ? gc::q3_find_item(gc::kQ3ItemTeam, flag, true) : 0) {
    q3_throw_power(t.g, t.e, item, flag, 0);
    ps.powerups[flag] = 0;
  }
  if (t.g.set.game_type == gc::kQ3GameHarvester) q3_drop_cubes(t.g, t.e);
  sh::Vec3f origin, angles;
  q3_select_spawn_point(t.g, gc::q3_vec(ps.origin), origin, angles);
  q3_teleport_player(t.g, t.e, origin, angles);
}

// The move's events from `first` on that the rules act on (the rest only clients show). Only
// the newest are still held.
void act_on_events(Turn& t, int32_t first) {
  const gc::Q3PlayerState& ps = t.c.ps;
  first = std::max(first, ps.event_sequence - gc::kQ3MaxPlayerEvents);
  for (int32_t i = first; i < ps.event_sequence; ++i)
    switch (ps.events[i & (gc::kQ3MaxPlayerEvents - 1)]) {
      case gc::kQ3EvFallMedium:
        fall(t, gc::kQ3FallMedium);
        break;
      case gc::kQ3EvFallFar:
        fall(t, gc::kQ3FallFar);
        break;
      case gc::kQ3EvFireWeapon:
        q3_fire_weapon(t.g, t.e);
        break;
      case kUseTeleporter:
        teleport_away(t);
        break;
      case kUseMedkit:
        t.e.health = ps.stats[gc::kQ3StatMaxHealth] + gc::kQ3SpawnOver;
        break;
      default:
        q3_use_team_arena_item(t.g, t.e, ps.events[i & (gc::kQ3MaxPlayerEvents - 1)]);
        break;
    }
}

// What stopped the move is touched, each entity once.
void touch_what_stopped_him(Q3Game& g, Q3Ent& e, const gc::Q3Move& m) {
  const std::span<const int32_t> stopped(m.touch, static_cast<size_t>(m.touch_count));
  for (auto at = stopped.begin(); at != stopped.end(); ++at) {
    if (std::find(stopped.begin(), at, *at) != at) continue;
    Q3Ent& other = g.ents[*at];
    if (q3_is_bot(e)) q3_touched(g, e, other);
    q3_touched(g, other, e);
  }
}

// The move itself, and everything it sets off.
void run(Turn& t) {
  Q3Game& g = t.g;
  Q3Ent& e = t.e;
  Q3Client& c = t.c;
  gc::Q3PlayerState& ps = c.ps;
  const int32_t held = t.cmd.buttons;
  // Letting go of attack lets the grapple go.
  if (ps.weapon == gc::kQ3GrapplingHook && c.hook >= 0 && !g.ents[c.hook].lent_hook &&
      !(held & gc::kQ3ButtonAttack))
    q3_weapon_hook_free(g, g.ents[c.hook]);

  const int32_t events_before = ps.event_sequence;
  const auto note_events = [&] {
    if (ps.event_sequence != events_before) e.event_time = g.level.time;
  };
  gc::Q3Move m;
  // The gauntlet only fires when it touches someone, which the rules find before the move.
  const bool punching = ps.weapon == gc::kQ3Gauntlet && ps.weapon_time <= 0 &&
                        (held & (gc::kQ3ButtonAttack | gc::kQ3ButtonTalk)) == gc::kQ3ButtonAttack;
  const Q3Wear* wear = g.set.wear;
  const bool swings = wear != nullptr && wear->arm[gc::kQ3Gauntlet] != nullptr;
  m.gauntlet_hit = punching && !swings && q3_check_gauntlet_attack(g, e);
  if (wear != nullptr) m.worn = &wear->clock;
  const int32_t held_weapon = ps.weapon;
  const bool counted = held_weapon >= 0 && held_weapon < gc::kQ3MaxWeapons;
  const int32_t rounds = counted ? ps.ammo[held_weapon] : 0;
  if (e.flags & kQ3FlForceGesture) {
    e.flags ^= kQ3FlForceGesture;
    t.cmd.buttons |= gc::kQ3ButtonGesture;
  }
  q3_sphere_widen(g, e);
  m.cmd = t.cmd;
  m.feel = g.set.feel;
  m.collision = g.set.collision;
  m.body = g.set.body;
  m.fixed_msec = t.step;
  m.no_footsteps = (g.set.dm_flags & kQ3DfNoFootsteps) != 0;
  m.trace_mask = ps.move_type == gc::kQ3MoveDead ? gc::kQ3MaskPlayerSolid & ~gc::kQ3Body
                 : q3_is_bot(e)                  ? gc::kQ3MaskPlayerSolid | gc::kQ3BotClip
                                                 : gc::kQ3MaskPlayerSolid;
  c.old_origin = gc::q3_vec(ps.origin);
  gc::q3_move(ps, m, world_of(g));
  ++g.level.moves;
  if (g.set.debug_move) tell_met(g, m.met);
  c.worn_spent = counted && ps.weapon == held_weapon ? rounds - ps.ammo[held_weapon] : 0;
  note_events();
  show(g, e, c);
  share_predicted_event(g, ps);
  if (!(ps.entity_flags & gc::kQ3EfFiring)) c.fire_held = false;

  // The events and the triggers are worked out at the place the others are shown (whole units),
  // what stopped him at the true one.
  e.water_type = m.water_type;
  e.water_level = m.water_level;
  e.r.maxs = m.maxs;
  e.r.mins = m.mins;
  e.r.origin = gc::q3_vec(e.s.pos.base);
  act_on_events(t, events_before);
  q3_fire_charged(g, e);
  q3_lent_turn(g, e);
  q3_tech_turn(g, e);
  q3_link(g.space, e);
  if (!c.noclip) q3_touch_triggers(g, e);
  e.r.origin = gc::q3_vec(ps.origin);
  touch_what_stopped_him(g, e, m);
  note_events();
  c.latched_buttons |= take_buttons(c, t.cmd.buttons);
}

// What happens once for each second of a living player's time.
void count_seconds(Q3Game& g, Q3Ent& e, int32_t msec) {
  Q3Client& c = g.client_of(e);
  for (c.time_residual += msec; c.time_residual >= 1000; c.time_residual -= 1000)
    if (gc::q3_second(c.ps, e.health)) q3_add_event(g, e, gc::kQ3EvPowerupRegeneration, 0);
  q3_regrow_ammo(c, msec);
}

void take_turn(Q3Game& g, Q3Ent& e) {
  const int32_t n = q3_num(g, e);
  Q3Client& c = g.clients[n];
  if (c.pers.connected != Q3Connected::yes) return;
  Turn t{g, e, c, c.pers.cmd};
  if (!admit(t)) return;
  if (g.level.intermission_time) return watch_the_scores(c);
  if (c.sess.team == gc::kQ3TeamSpectator) {
    if (c.sess.spectator != Q3Spectator::scoreboard) spectate(t);
    return;
  }
  if (!may_stay(g, n)) return;
  settle(t);
  run(t);
  if (c.ps.stats[gc::kQ3StatHealth] > 0) return count_seconds(g, e, t.covers);
  // Dead: attack or use raises him once his body has lain its time, and the server's setting
  // raises him whether he asks or not.
  const int32_t lain = g.level.time - c.respawn_time;
  const int32_t forced = g.set.force_respawn;
  const bool asks = (t.cmd.buttons & kRiseButtons) != 0;
  if (lain > 0 && (asks || (forced > 0 && lain > forced * 1000))) q3_respawn(g, e);
}

// Out of air: each second hurts two more than the last, to 15, with a gulp for a voice.
void choke(Q3Game& g, Q3Ent& e) {
  e.damage = std::min(e.damage + kChokeStep, kChokeMost);
  const char* const voice = e.health <= e.damage  ? "*drown.wav"
                            : (g.rand.next() & 1) ? "sound/player/gurp1.wav"
                                                  : "sound/player/gurp2.wav";
  q3_sound(g, e, q3_sound_index(g, voice));
  e.pain_debounce_time = g.level.time + kQuietPainMs;
  q3_damage(g, e, {.damage = e.damage, .means = gc::kQ3MeansWater, .flags = kQ3DamageNoArmor});
}

// Drowning, lava and slime.
void suffer_the_place(Q3Game& g, Q3Ent& e, Q3Client& c) {
  const int32_t now = g.level.time;
  const bool under = e.water_level == 3 && !c.noclip;
  if (!under) c.air_out_time = now + kLungsMs;
  if (c.noclip) return;
  const bool suit = c.ps.powerups[gc::kQ3PowerBattleSuit] > now;
  if (!under) {
    e.damage = kChokeStep;
  } else {
    if (suit) c.air_out_time = now + kSuitLungsMs;
    if (c.air_out_time < now) {
      c.air_out_time += kChokeEveryMs;
      if (e.health > 0) choke(g, e);
    }
  }
  if (!e.water_level || !(e.water_type & kGoo)) return;
  if (e.health <= 0 || e.pain_debounce_time > now) return;
  if (suit) return q3_add_event(g, e, gc::kQ3EvPowerupBattleSuit, 0);
  for (const Hazard& h : kHazards)
    if (e.water_type & h.contents)
      q3_damage(g, e, {.damage = h.per_level * e.water_level, .means = h.means});
}

// The frame's hits as one kick for the player's own view and one pain event for everyone.
void feel_the_hits(Q3Game& g, Q3Ent& e, Q3Client& c) {
  gc::Q3PlayerState& ps = c.ps;
  const int32_t taken = c.damage_blood + c.damage_armor;
  if (ps.move_type == gc::kQ3MoveDead || taken == 0) return;
  // Where from, as two bytes of a circle.
  if (std::exchange(c.damage_from_world, false)) {
    ps.damage_pitch = ps.damage_yaw = kNoDirection;
  } else {
    const auto byte_of = [](float degrees) {
      return static_cast<int32_t>(degrees / 360.0f * 256.0f);
    };
    const sh::Vec3f toward = gc::q3_to_angles(c.damage_from);
    ps.damage_yaw = byte_of(toward.y);
    ps.damage_pitch = byte_of(toward.x);
  }
  ps.damage_count = std::min(taken, 255);
  c.damage_blood = c.damage_armor = c.damage_knockback = 0;
  if (g.level.time > e.pain_debounce_time && !(e.flags & kQ3FlGodMode)) {
    e.pain_debounce_time = g.level.time + kPainEveryMs;
    q3_add_event(g, e, gc::kQ3EvPain, e.health);
    ++ps.damage_event;
  }
}

// Whom a follower watches: a slot, or below 0 while the one he waits for is not there.
int32_t watched(const Q3Game& g, const Q3Session& s) {
  switch (s.spectator_client) {
    case -1:
      return g.level.follow1;
    case -2:
      return g.level.follow2;
    default:
      return s.spectator_client;
  }
}

void end_spectator_frame(Q3Game& g, Q3Ent& e, Q3Client& c) {
  const int32_t star = c.sess.spectator == Q3Spectator::follow ? watched(g, c.sess) : -1;
  if (star >= 0) {
    const Q3Client& him = g.clients[star];
    if (him.pers.connected == Q3Connected::yes && him.sess.team != gc::kQ3TeamSpectator) {
      // His whole state, but the watcher's own votes.
      const int32_t mine = c.ps.entity_flags & kVoteFlags;
      c.ps = him.ps;
      c.ps.entity_flags = (c.ps.entity_flags & ~kVoteFlags) | mine;
      c.ps.move_flags |= gc::kQ3MfFollow;
      return;
    }
    // He left or stopped playing: back to flying free (one waiting for the first or the second
    // player keeps waiting).
    if (c.sess.spectator_client >= 0) {
      c.sess.spectator = Q3Spectator::free;
      q3_client_begin(g, q3_num(g, e));
    }
  }
  int32_t& flags = c.ps.move_flags;
  flags = c.sess.spectator == Q3Spectator::scoreboard ? flags | gc::kQ3MfScoreboard
                                                      : flags & ~gc::kQ3MfScoreboard;
}

}  // namespace

void q3_drop_client(Q3Game& g, int32_t n, std::string reason) {
  g.drops.push_back({n, std::move(reason)});
  q3_client_disconnect(g, n);
}

void q3_touch_triggers(Q3Game& g, Q3Ent& e) {
  if (!e.is_client) return;
  Q3Client& c = g.client_of(e);
  gc::Q3PlayerState& ps = c.ps;
  if (ps.stats[gc::kQ3StatHealth] <= 0) return;
  // A wide box gathers; the player's own decides (an item by a box of its own that ducking does
  // not shrink).
  constexpr sh::Vec3f kGather{40, 40, 52};
  const sh::Vec3f at = gc::q3_vec(ps.origin);
  const bool watching = c.sess.team == gc::kQ3TeamSpectator;
  const auto reached = [&](const Q3Ent& hit) {
    if (!(hit.r.contents & gc::kQ3Trigger)) return false;
    if (hit.touch == Q3Touch::none && e.touch == Q3Touch::none) return false;
    if (watching && hit.touch != Q3Touch::door_trigger && hit.s.type != gc::kQ3KindTeleportTrigger)
      return false;
    return hit.s.type == gc::kQ3KindItem
               ? gc::q3_touches_item(ps, gc::q3_at(hit.s.pos, g.level.time))
               : q3_contact(g.space, at + e.r.mins, at + e.r.maxs, hit);
  };
  int32_t near[gc::kQ3MaxEntities];
  const int count =
      q3_entities_in_box(g.space, g.ents, at - kGather, at + kGather, near, gc::kQ3MaxEntities);
  for (const int32_t slot : std::span(near, static_cast<size_t>(count))) {
    Q3Ent& hit = g.ents[slot];
    if (!reached(hit)) continue;
    q3_touched(g, hit, e);
    if (q3_is_bot(e)) q3_touched(g, e, hit);
  }
  // A jump pad not touched this command is forgotten, so the next touch is a new launch.
  if (ps.jumppad_frame != ps.move_frame_count) ps.jumppad_entity = ps.jumppad_frame = 0;
}

void q3_client_think(Q3Game& g, int32_t n) {
  Q3Client& c = g.clients[n];
  c.last_cmd_time = g.level.time;
  c.pers.cmd = g.last_cmd[n];
  if (!g.set.synchronous_clients && !q3_is_bot(g.ents[n])) take_turn(g, g.ents[n]);
}

void q3_client_command_arrived(Q3Game& g, int32_t n, const gc::Q3Command& cmd) {
  if (g.module) return q3_mod_think(g, n, cmd);
  g.last_cmd[n] = cmd;
  q3_client_think(g, n);
}

void q3_run_client(Q3Game& g, Q3Ent& e) {
  if (!g.set.synchronous_clients && !q3_is_bot(e)) return;
  g.client_of(e).pers.cmd.server_time = g.level.time;
  take_turn(g, e);
}

void q3_client_end_frame(Q3Game& g, Q3Ent& e) {
  Q3Client& c = g.client_of(e);
  if (c.sess.team == gc::kQ3TeamSpectator) return end_spectator_frame(g, e, c);
  const int32_t now = g.level.time;
  std::ranges::replace_if(c.ps.powerups, [now](int32_t until) { return until < now; }, 0);
  // A persistent power shows as on (the figure's look).
  if (const int32_t held = gc::q3_persistent_of(c.ps.stats[gc::kQ3StatPersistent]))
    c.ps.powerups[held] = now;
  if (c.invulnerable_until > now) c.ps.powerups[gc::kQ3PowerInvulnerability] = now;
  if (g.level.intermission_time) return;

  suffer_the_place(g, e, c);
  feel_the_hits(g, e, c);
  // No command for a second: the connection mark.
  const bool silent = now - c.last_cmd_time > kSilentMs;
  e.s.flags = silent ? e.s.flags | gc::kQ3EfConnection : e.s.flags & ~gc::kQ3EfConnection;
  c.ps.stats[gc::kQ3StatHealth] = e.health;
  const bool alight = now < c.alight_until && e.health > 0;
  c.ps.entity_flags =
      alight ? c.ps.entity_flags | gc::kQ3EfAlight : c.ps.entity_flags & ~gc::kQ3EfAlight;
  const bool frying = e.water_level && (e.water_type & kGoo);
  c.ps.loop_sound = frying ? g.level.sound_fry : 0;
  if (c.ps.entity_flags & gc::kQ3EfTicking)  // a mine stuck on him
    c.ps.loop_sound = q3_sound_index(g, "sound/weapons/proxmine/wstbtick.wav");
  show(g, e, c);
  share_predicted_event(g, c.ps);
}

}  // namespace shooters_edge::server
