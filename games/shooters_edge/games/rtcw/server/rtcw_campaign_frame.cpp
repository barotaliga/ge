// Return to Castle Wolfenstein's campaign step over the game (rtcw_campaign_frame.hpp).
//
// ge:summary Return to Castle Wolfenstein's campaign step: the scripts' host over the game state
// ge:keywords rtcw campaign-frame script-host gotomarker trigger mission
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_frame.hpp"

#include <algorithm>
#include <utility>

#include "gen3/angles.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_anims.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_blows.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_company.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_danger.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guard.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_guest.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_heinrich.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_host.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_orders.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_roll.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_voice.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_wake.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::server {

namespace {

using Host = RtcwScriptHost;

sh::Vec3f to_vec(const float v[3]) { return {v[0], v[1], v[2]}; }

// A script for entity `number` from its read block, at the end of the campaign's list: its
// index, or -1 when there is no block (a fault in it goes to the campaign's faults).
int32_t add_script(RtcwCampaign& c, const RtcwSpLevel* level, RtcwScriptKind kind,
                   const std::string& name, int32_t number, const RtcwScriptRead& read) {
  if (!read.fault.empty()) c.faults.push_back(read.fault);
  if (!read.found || !read.fault.empty() || number < 0) return -1;
  RtcwCampaignScript& cs = c.scripts.emplace_back();
  cs.number = number;
  cs.script.kind = kind;
  cs.script.name = name;
  cs.script.player = kind == RtcwScriptKind::kCast && name == "player";
  cs.script.tag = static_cast<int32_t>(c.scripts.size() - 1);
  cs.script.events = read.block.events;
  cs.script.shape = read.block.kit;
  if (kind == RtcwScriptKind::kEntity) {
    for (const RtcwScriptEvent& ev : cs.script.events) {
      cs.first.push_back(static_cast<int32_t>(cs.commands.size()));
      for (const RtcwScriptAction& a : ev.actions) {
        RtcwEntityCommand& command = cs.commands.emplace_back();
        std::string fault;
        if (!rtcw_entity_command_read(a, *level, command, fault)) command.op = kRtcwUnread;
      }
    }
  }
  c.script_of[static_cast<size_t>(number)] = cs.script.tag;
  return cs.script.tag;
}

// The joins due this frame: each joined character seated, its script made and sent `spawn`
// unless it waits asleep.
void join_casts(RtcwGame& game, RtcwCampaign& c, Host& host) {
  std::vector<RtcwCastJoin> joined;
  rtcw_cast_queue_frame(c.queue, game.level_time, game.ents[0].s.type == gc::kRtcwTypePlayer,
                        joined);
  for (const RtcwCastJoin& j : joined) {
    const int32_t at = c.cast_of[static_cast<size_t>(j.spawner)];
    RtcwCampaignCast& cast = c.casts[static_cast<size_t>(at)];
    if (j.slot < 0) {
      c.faults.push_back(cast.name +
                         ": no client slot is free for it (the level holds more "
                         "characters than the 63 a level can)");
      continue;
    }
    rtcw_cast_seat(game, j.slot, j.spawner, cast.setup);
    const bool guest = gc::rtcw_guest(cast.guest).health > 0;
    if (const std::string_view hum = gc::rtcw_cast_row(cast.setup.character).loop_sound;
        !hum.empty() && !guest)
      c.scene.loops.push_back({j.slot, std::string(hum)});
    cast.slot = j.slot;
    c.cast_in[static_cast<size_t>(j.slot)] = at;
    c.minds[static_cast<size_t>(j.slot)] = RtcwWatchMind{};
    c.minds[static_cast<size_t>(j.slot)].state = cast.setup.state;
    c.moods[static_cast<size_t>(j.slot)] = RtcwMood{};
    c.thinks[static_cast<size_t>(j.slot)] = RtcwCastThink{};
    c.moves[static_cast<size_t>(j.slot)] = RtcwCastMove{};
    c.idles[static_cast<size_t>(j.slot)] = RtcwIdle{};
    c.hearings[static_cast<size_t>(j.slot)] = RtcwHearing{};
    c.holds[static_cast<size_t>(j.slot)] = RtcwHold{};
    c.dangers[static_cast<size_t>(j.slot)] = RtcwDanger{};
    c.lives[static_cast<size_t>(j.slot)] = RtcwLife{};
    c.lives[static_cast<size_t>(j.slot)].last = cast.setup.no_revive;
    c.arms[static_cast<size_t>(j.slot)] = RtcwArms{};
    c.acting[static_cast<size_t>(j.slot)] = RtcwActing{};
    c.own_moves[static_cast<size_t>(j.slot)] = RtcwOwnMove{};
    c.guards[static_cast<size_t>(j.slot)] = RtcwGuard::kNone;
    c.cries[static_cast<size_t>(j.slot)] = RtcwCry{};
    c.dodged_at[static_cast<size_t>(j.slot)] = kRtcwNever;
    c.waking[static_cast<size_t>(j.slot)] = false;
    c.dismounting[static_cast<size_t>(j.slot)] = false;
    rtcw_anims_wear(game.anims, j.slot, rtcw_skin_figure(cast.setup.skin));
    // a guest has no bones a round or its own eyes could find
    rtcw_joints_wear(game, j.slot, guest ? std::string() : cast.setup.skin, cast.setup.head);
    rtcw_campaign_guest_joins(game, c, cast);
    if (!guest) cast.setup.flags |= rtcw_campaign_evasions(game.anims, j.slot);
    gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(j.slot)];
    c.arms[static_cast<size_t>(j.slot)].weapon = ps.weapon;
    c.fights[static_cast<size_t>(j.slot)] = RtcwFight{};
    c.fights[static_cast<size_t>(j.slot)].health_last = ps.stats[gc::kRtcwStatHealth];
    rtcw_cast_arms_give(ps, cast.setup);
    if ((cast.setup.flags & gc::kRtcwCastIdleTwo) != 0)
      game.clients[static_cast<size_t>(j.slot)].entity_flags |= kRtcwFlagStandIdleTwo;
    RtcwCastDrive& d = c.drives[static_cast<size_t>(j.slot)];
    d = RtcwCastDrive{};
    d.view = d.ideal = to_vec(game.clients[static_cast<size_t>(j.slot)].view_angles);
    d.hands.view = d.view;
    cast.script = add_script(c, nullptr, RtcwScriptKind::kCast, cast.name, j.slot, cast.read);
    if (!cast.setup.inactive) host.cast_event(j.slot, RtcwCastEvent::kSpawn, "");
  }
}

// Slot `slot` as the sight pass reads it.
RtcwWatchBody watch_body(const RtcwGame& game, const RtcwCampaign& c, int32_t slot) {
  RtcwWatchBody b;
  const RtcwEnt& e = game.ents[static_cast<size_t>(slot)];
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const int32_t at = c.cast_in[static_cast<size_t>(slot)];
  if (slot == 0) {
    b.in_use = e.s.type == gc::kRtcwTypePlayer;
    b.named = true;
    b.team = static_cast<int32_t>(gc::RtcwCastTeam::kAllies);
  } else if (at >= 0) {
    const RtcwCampaignCast& cast = c.casts[static_cast<size_t>(at)];
    using A = gc::RtcwCastAttribute;
    const auto attribute = [&](A a) { return cast.setup.attributes[static_cast<size_t>(a)]; };
    b.in_use = true;
    b.thinks = true;
    b.inactive = cast.setup.inactive;
    b.named = !cast.name.empty();
    b.team = ps.team;
    b.fov = attribute(A::kFov);
    b.alertness = attribute(A::kAlertness);
    b.inner_radius = attribute(A::kInnerDetectionRadius);
    const RtcwMood& m = c.moods[static_cast<size_t>(slot)];
    b.fought = m.last_enemy >= 0;
    b.has_enemy = m.enemy >= 0;
    b.blind_until = m.script_blind_until;
  }
  if (!b.in_use) return b;
  b.health = ps.stats[gc::kRtcwStatHealth];
  b.died_at = c.lives[static_cast<size_t>(slot)].died_at;
  b.body.number = slot;
  b.body.origin = e.r.origin;
  b.body.mins = e.r.mins;
  b.body.maxs = e.r.maxs;
  b.body.view_height = static_cast<float>(ps.view_height);
  b.velocity = to_vec(ps.velocity);
  if (const gc::RtcwJointAt* head = rtcw_joint(game, slot, RtcwJoint::kHead)) {
    // It looks out of its own eyes, wherever its clip turns them.
    constexpr float kEyes = 12;
    b.eye = rtcw_joint_up(*head, kEyes);
    b.view = ge::gen3::to_angles({head->axes[0][0], head->axes[0][1], head->axes[0][2]});
  } else {
    b.eye = e.r.origin + sh::Vec3f{0, 0, b.body.view_height};
    b.view = to_vec(ps.view_angles);
  }
  const RtcwMarks& marks = c.marks[static_cast<size_t>(slot)];
  b.body.not_target = marks.not_target;
  b.zooming = marks.zooming;
  return b;
}

struct MoodCalls {
  RtcwGame* game;
  RtcwCampaign* c;
  Host* host;
};

RtcwMoodHost mood_host(MoodCalls& calls) {
  RtcwMoodHost h;
  h.ctx = &calls;
  h.event = [](void* ctx, int32_t slot, RtcwCastEvent kind, std::string_view params) {
    return static_cast<MoodCalls*>(ctx)->host->cast_event(slot, kind, params);
  };
  h.name = [](void* ctx, int32_t slot) {
    return rtcw_campaign_name_of(*static_cast<MoodCalls*>(ctx)->c, slot);
  };
  h.sight_sound = [](void* ctx, int32_t slot) {
    const auto& m = *static_cast<MoodCalls*>(ctx);
    rtcw_campaign_voice(*m.game, *m.c, slot, gc::RtcwCastSound::kSight);
  };
  h.turned = [](void* ctx, int32_t slot, gc::RtcwCastState from, gc::RtcwCastState to) {
    RtcwGame& game = *static_cast<MoodCalls*>(ctx)->game;
    return rtcw_anims_turn(game.anims, game.clients[static_cast<size_t>(slot)],
                           static_cast<int32_t>(from), static_cast<int32_t>(to));
  };
  h.still = [](void* ctx, int32_t slot) {
    gc::RtcwPlayerState& ps =
        static_cast<MoodCalls*>(ctx)->game->clients[static_cast<size_t>(slot)];
    ps.legs_timer = 0;
    ps.torso_timer = 0;
  };
  return h;
}

struct WatchCalls {
  RtcwGame* game;
  RtcwCampaign* c;
  std::span<const RtcwWatchBody> bodies;
  RtcwMoodHost mood;
  int32_t time;
};

void watch_call(void* ctx, const RtcwWatchCall& call) {
  auto& w = *static_cast<WatchCalls*>(ctx);
  switch (call.kind) {
    case RtcwWatchCallKind::kSight:
      w.mood.event(w.mood.ctx, call.slot, RtcwCastEvent::kSight,
                   rtcw_campaign_name_of(*w.c, call.about));
      break;
    case RtcwWatchCallKind::kEnemySight:
      if (!w.mood
               .event(w.mood.ctx, call.slot, RtcwCastEvent::kEnemySight,
                      rtcw_campaign_name_of(*w.c, call.about))
               .denied)
        w.mood.sight_sound(w.mood.ctx, call.slot);
      break;
    case RtcwWatchCallKind::kEnemySightCorpse:
      w.mood.event(w.mood.ctx, call.slot, RtcwCastEvent::kEnemySightCorpse,
                   rtcw_campaign_name_of(*w.c, call.about));
      break;
    case RtcwWatchCallKind::kFriendSightCorpse:
      w.mood.event(w.mood.ctx, call.slot, RtcwCastEvent::kFriendlySightCorpse, "");
      break;
    case RtcwWatchCallKind::kGoAlert:
      rtcw_cast_turn(call.slot, w.c->minds[static_cast<size_t>(call.slot)],
                     w.c->moods[static_cast<size_t>(call.slot)], gc::RtcwCastState::kAlert, w.time,
                     w.mood);
      break;
    case RtcwWatchCallKind::kTellFriend:
      rtcw_anims_tell(w.game->anims, call.slot, gc::kRtcwCondEnemyTeam,
                      w.bodies[static_cast<size_t>(call.about)].team);
      rtcw_anims_event(w.game->anims, w.game->clients[static_cast<size_t>(call.slot)],
                       gc::kRtcwEventInformFriendlyOfEnemy, false, false);
      break;
  }
}

// The sight pass over the joined characters and the player.
void watch(RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies,
           const RtcwMoodHost& mood) {
  if (game.space == nullptr) return;
  WatchCalls calls{&game, &c, bodies, mood, game.level_time};
  RtcwWatchFrame f;
  f.time = game.level_time;
  f.elapsed_ms = game.level_time - game.previous_time;
  rtcw_watch_frame(rtcw_campaign_sight(game), bodies, c.minds, c.watch, c.rng, f,
                   RtcwWatchHost{&calls, &watch_call});
}

// The think's ear: the scripts through the host, a sighting out of the pass through the sight
// pass's own handling.
struct ThinkCalls {
  RtcwGame* game;
  RtcwCampaign* c;
  Host* host;
  RtcwMoodHost mood;
  std::span<const RtcwWatchBody> bodies;  // as the frame began
};

RtcwCastEar think_ear(ThinkCalls& calls) {
  RtcwCastEar e;
  e.ctx = &calls;
  e.bodies = calls.bodies;
  e.event = [](void* ctx, int32_t slot, RtcwCastEvent kind, std::string_view params) {
    return static_cast<ThinkCalls*>(ctx)->host->cast_event(slot, kind, params);
  };
  e.sees = [](void* ctx, int32_t viewer, int32_t seen) {
    auto& t = *static_cast<ThinkCalls*>(ctx);
    std::array<RtcwWatchBody, kRtcwWatchSlots> bodies;
    for (int32_t s = 0; s < kRtcwWatchSlots; ++s)
      bodies[static_cast<size_t>(s)] = watch_body(*t.game, *t.c, s);
    WatchCalls w{t.game, t.c, bodies, t.mood, t.game->level_time};
    RtcwWatchFrame f;
    f.time = t.game->level_time;
    rtcw_watch_sees(bodies, t.c->minds, viewer, seen, t.c->rng, f, RtcwWatchHost{&w, &watch_call});
  };
  e.turn = [](void* ctx, int32_t slot, gc::RtcwCastState to) {
    auto& t = *static_cast<ThinkCalls*>(ctx);
    const auto at = static_cast<size_t>(slot);
    return rtcw_cast_turn(slot, t.c->minds[at], t.c->moods[at], to, t.game->level_time, t.mood);
  };
  e.wake = [](void* ctx, int32_t slot) { static_cast<ThinkCalls*>(ctx)->host->wake(slot); };
  e.look = [](void* ctx, int32_t slot) {
    auto& t = *static_cast<ThinkCalls*>(ctx);
    const auto at = static_cast<size_t>(slot);
    const RtcwCampaignCast& cast = t.c->casts[static_cast<size_t>(t.c->cast_in[at])];
    RtcwLookFrom from;
    from.slot = slot;
    from.reaction_s =
        cast.setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kReactionTime)];
    return rtcw_cast_look(from, t.bodies, t.c->minds, t.c->moods[at], t.game->level_time, t.mood);
  };
  return e;
}

// A character in query for a frame: it looks at its enemy, never ducking, and takes up the fight
// when the query ends in combat.
void query(const RtcwThinker& t, const RtcwMoodHost& host) {
  RtcwQueryNow q;
  t.fight().crouch_until = 0;
  if (const int32_t enemy = t.mood().enemy; enemy >= 0) {
    const RtcwSeen& seen = t.seen(enemy);
    q.in_sight = seen.direct_at != 0 && seen.direct_at == seen.direct_checked_at;
    q.enemy_fired = t.c.arms[static_cast<size_t>(enemy)].last_fired_at > t.mood().query_began;
    rtcw_campaign_aim(t);
  }
  q.legs_timer = t.ps().legs_timer;
  // taking up the fight at once, its body shows it short
  const int32_t lock = t.mood().query_lock_at;
  const bool sure = lock < 0 || (lock < t.now() && q.in_sight);
  RtcwBodyAnims& anims = t.game.anims;
  rtcw_anims_tell(anims, t.slot, gc::kRtcwCondShortReaction,
                  (sure ? lock == 0 : q.enemy_fired) ? 1 : 0);
  const bool fights = rtcw_cast_query(t.slot, t.mind(), t.mood(), q, t.now(), host);
  rtcw_anims_forget(anims, t.slot, gc::kRtcwCondShortReaction);
  if (fights) rtcw_campaign_battle_start(t);
}

// A character its script holds sent back to its place, this frame's own way set aside.
void go_back(const RtcwThinker& t) {
  RtcwHold& h = t.c.holds[t.at()];
  if (!h.goes_back) return;
  h.goes_back = false;
  const RtcwBotWorld& w = t.bots();
  if (w.lib == nullptr) return;
  RtcwMoveGoal goal;
  goal.at = h.at;
  goal.area = rtcw_cast_goal_area(*w.aas, nullptr, t.now(), goal.at);
  rtcw_campaign_move_over_map(t, goal);
}

// Script `at` runs on for the frame.
void go_on(const RtcwGame& game, RtcwCampaign& c, Host& host, int32_t at) {
  RtcwScript& script = c.scripts[static_cast<size_t>(at)].script;
  rtcw_script_frame_begins(script);
  rtcw_script_run(script, game.level_time, host);
}

// What befell the map's things since the last frame, told to their scripts.
void things_told(const RtcwGame& game, RtcwCampaign& c, Host& host) {
  for (const RtcwThingCall& call : std::exchange(c.things, {}))
    if (const int32_t at = c.script_of[static_cast<size_t>(call.entity)]; at >= 0)
      rtcw_script_event(c.scripts[static_cast<size_t>(at)].script, static_cast<uint8_t>(call.event),
                        call.params, game.level_time, host);
}

// The character's box reaches a hand's breadth over its head, wherever its pose has that, unless
// it would grow into something.
void fit_box(RtcwGame& game, const RtcwCastSetup& setup, int32_t slot) {
  constexpr float kOver = 11, kMostOver = 30;
  const gc::RtcwJointAt* head = rtcw_joint(game, slot, RtcwJoint::kHead);
  if (head == nullptr || game.space == nullptr) return;
  RtcwEnt& e = game.ents[static_cast<size_t>(slot)];
  gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const sh::Vec3f at = to_vec(ps.origin), mins = to_vec(setup.mins);
  sh::Vec3f maxs = to_vec(setup.maxs);
  maxs.z = std::clamp(head->at[2] - at.z + kOver, 0.0f, maxs.z + kMostOver);
  if (maxs.z > ps.maxs[2]) {
    const RtcwTrace room = ge::gen3::space_trace_capsule(*game.space, game.ents.data(), at, mins,
                                                         maxs, at, slot, gc::kRtcwMaskPlayerSolid);
    if (room.start_solid || room.all_solid) return;
  }
  for (int i = 0; i < 3; ++i) ps.mins[i] = mins[i], ps.maxs[i] = maxs[i];
  e.r.mins = mins, e.r.maxs = maxs;
  if (e.r.linked) ge::gen3::space_link(*game.space, e);
}

// The player's script runs on; then each joined, awake, living character thinks: a query runs on
// alone; else, unless it is paused, what it does runs, then its script.
void think_casts(RtcwGame& game, RtcwCampaign& c, Host& host, const RtcwCastEar& ear,
                 const RtcwMoodHost& mood) {
  rtcw_campaign_mark_pain(game, c, 0);
  if (const int32_t player = c.script_of[0]; player >= 0) go_on(game, c, host, player);
  for (int32_t s = 1; s < kRtcwWatchSlots; ++s) {
    const int32_t at = c.cast_in[static_cast<size_t>(s)];
    if (at < 0) continue;
    const RtcwCampaignCast& cast = c.casts[static_cast<size_t>(at)];
    if (cast.setup.inactive) continue;
    fit_box(game, cast.setup, s);
    if (rtcw_campaign_down(game, c, s)) continue;
    const RtcwThinker t{game, c, cast, s, ear};
    rtcw_campaign_think_begins(t);
    rtcw_campaign_body_begins(t);
    if (t.mind().state == gc::RtcwCastState::kQuery) {
      query(t, mood);
      continue;
    }
    if (t.mood().pause_until >= game.level_time) continue;
    rtcw_campaign_think(game, c, cast, s, ear);
    if (cast.script >= 0) go_on(game, c, host, cast.script);
    rtcw_campaign_carries_on(t);
    go_back(t);
  }
}

// Each awake living character turns its view and makes its command for the frame.
void drive_casts(const RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies) {
  using A = gc::RtcwCastAttribute;
  c.cast_fresh.fill(false);
  const float think_s = static_cast<float>(game.level_time - game.previous_time) / 1000;
  for (int32_t s = 1; s < kRtcwWatchSlots; ++s) {
    const RtcwWatchBody& b = bodies[static_cast<size_t>(s)];
    if (!b.in_use || b.inactive || b.health <= 0 || c.lives[static_cast<size_t>(s)].down())
      continue;
    const RtcwCampaignCast& cast = c.casts[static_cast<size_t>(c.cast_in[static_cast<size_t>(s)])];
    const auto attribute = [&](A a) { return cast.setup.attributes[static_cast<size_t>(a)]; };
    const RtcwWatchMind& mind = c.minds[static_cast<size_t>(s)];
    RtcwCastDrive& d = c.drives[static_cast<size_t>(s)];
    const RtcwCastThink& t = c.thinks[static_cast<size_t>(s)];
    const bool combat = mind.state >= gc::RtcwCastState::kCombat;
    RtcwActing& acting = c.acting[static_cast<size_t>(s)];
    if (t.view_locked)
      d.ideal = t.lock;
    else
      rtcw_campaign_clip_view(acting, game.clients[static_cast<size_t>(s)], game.level_time,
                              d.ideal);
    const bool held = acting.view_held_until >= game.level_time;
    rtcw_cast_turn_view(d.view, d.ideal, {attribute(A::kYawSpeed), combat, think_s, held});
    ge::gen3::BotLib* lib = c.worlds[static_cast<size_t>(cast.world)].lib.get();
    if (lib != nullptr) {
      d.hands = lib->hands[static_cast<size_t>(s)];
      ge::gen3::bot_hands_reset(lib->hands[static_cast<size_t>(s)]);
    } else {
      ge::gen3::bot_hands_reset(d.hands);
    }
    d.hands.view = d.view;
    if (t.stride == RtcwStride::kCrouch || c.fights[static_cast<size_t>(s)].crouched)
      d.hands.actions |= ge::gen3::botact::kCrouch;
    d.pace.scale = t.pace;
    d.pace.walk = t.stride == RtcwStride::kWalk || rtcw_campaign_heinrich_walks(game, c, s);
    rtcw_cast_pace(d.pace, d.hands.speed, (d.hands.actions & ge::gen3::botact::kCrouch) != 0,
                   attribute(A::kRunningSpeed), attribute(A::kWalkingSpeed));
    d.hands.speed = d.pace.speed;
    RtcwHandsOf of = rtcw_campaign_hands_of(game, c, cast, s);
    of.walk = d.pace.walk;
    rtcw_campaign_fight_hands(game, c, cast, s, d.hands, of);
    c.cast_commands[static_cast<size_t>(s)] = rtcw_cast_command(d.hands, of);
    c.cast_fresh[static_cast<size_t>(s)] = true;
  }
}

}  // namespace

void rtcw_campaign_start(RtcwGame& game, RtcwCampaign& campaign, const RtcwSpLevel& level,
                         const RtcwScriptFile& entity_file, const RtcwScriptFile& cast_file,
                         const RtcwBotMaps& maps, const RtcwRouteCaches& routes,
                         std::string_view guests, bool guests_match) {
  RtcwCampaign& c = campaign;
  c = RtcwCampaign{};
  const std::array<std::span<const uint8_t>, 2> bytes{maps.small, maps.large};
  const std::array<std::span<const uint8_t>, 2> caches{routes.small, routes.large};
  for (size_t i = 0; i < bytes.size(); ++i) {
    if (bytes[i].empty()) continue;
    auto aas = std::make_unique<ge::gen3::Aas>();
    std::string error;
    if (!ge::gen3::aas_read(bytes[i], *aas, error)) {
      c.faults.push_back("the level's bot map " + std::to_string(i) + " cannot be read: " + error);
      continue;
    }
    c.worlds[i].lib =
        std::make_unique<ge::gen3::BotLib>(ge::gen3::bot_lib(*aas, ge::gen3::bot_settings()));
    if (!caches[i].empty()) {
      auto cache = std::make_unique<ge::gen3::AasCache>();
      if (!ge::gen3::aas_cache_read(caches[i], *cache, error) ||
          !ge::gen3::aas_cache_fits(*cache, *aas, true, error))
        c.faults.push_back("the level's route cache " + std::to_string(i) +
                           " is not taken: " + error);
      else
        c.worlds[i].routes = std::move(cache);
    }
    c.worlds[i].aas = std::move(aas);
  }
  c.script_of.assign(game.ents.size(), -1);
  c.cast_of.assign(game.ents.size(), -1);
  c.cast_in.fill(-1);
  c.number_of.reserve(level.entities.size());
  for (const RtcwSpEntity& e : level.entities) c.number_of.push_back(e.number);
  int32_t block_secrets = 0;
  for (const RtcwSpEntity& e : level.entities) {
    if (!e.scripted) continue;
    const RtcwScriptRead read = entity_file.read(e.script_name);
    if (add_script(c, &level, RtcwScriptKind::kEntity, e.script_name, e.number, read) >= 0)
      block_secrets += read.block.secrets;
  }
  c.entity_scripts = static_cast<int32_t>(c.scripts.size());
  const RtcwScriptRead player = cast_file.read("player");
  if (add_script(c, &level, RtcwScriptKind::kCast, "player", 0, player) >= 0)
    block_secrets += player.block.secrets;
  for (const RtcwSpEntity& e : level.entities) {
    if (gc::rtcw_cast_for_class(e.class_name) == gc::RtcwCastCharacter::kNone) continue;
    RtcwCampaignCast& cast = c.casts.emplace_back();
    cast.spawner = e.number;
    cast.name = e.ai_name;
    cast.target_name = e.target_name;
    cast.target = e.target;
    cast.read = cast_file.read(e.ai_name);
    const bool readable = cast.read.found && cast.read.fault.empty();
    if (readable) block_secrets += cast.read.block.secrets;
    cast.setup = rtcw_cast_setup(e, readable ? &cast.read.block : nullptr);
    rtcw_campaign_takes_guest(cast, guests, guests_match);
    cast.world = gc::rtcw_cast_row(cast.setup.character).large ? 1 : 0;
    c.cast_of[static_cast<size_t>(e.number)] = static_cast<int32_t>(c.casts.size() - 1);
    rtcw_cast_queue_add(c.queue, e.number, game.level_time);
  }
  rtcw_mission_count(c.mission, level, block_secrets);
  constexpr std::string_view kPlayerFigure = "bj2";
  if (game.single()) rtcw_anims_wear(game.anims, 0, kPlayerFigure);
  Host host(game, c);
  for (int32_t i = 0; i < c.entity_scripts; ++i) {
    rtcw_script_event(c.scripts[static_cast<size_t>(i)].script,
                      static_cast<uint8_t>(RtcwEntityEvent::kSpawn), "", game.level_time, host);
  }
}

void rtcw_campaign_player_spawns(RtcwGame& game, RtcwCampaign& campaign) {
  Host(game, campaign).cast_event(0, RtcwCastEvent::kSpawn, "");
}

void rtcw_campaign_player_starts(const RtcwGame& game, RtcwCampaign& campaign) {
  const int32_t at = campaign.script_of[0];
  if (at < 0) return;
  rtcw_script_enter(campaign.scripts[static_cast<size_t>(at)].script,
                    static_cast<uint8_t>(RtcwCastEvent::kPlayerStart), "", game.level_time);
}

void rtcw_campaign_frame(RtcwGame& game, RtcwCampaign& campaign, std::string* steps) {
  RtcwCampaign& c = campaign;
  if (!game.single()) {
    // A match has no characters and no mission: the map's things follow their scripts.
    Host host(game, c);
    host.tell_steps(steps);
    things_told(game, c, host);
    for (int32_t i = 0; i < c.entity_scripts; ++i) go_on(game, c, host, i);
    return;
  }
  if (c.gathering) {
    Host host(game, c);
    if (const int32_t at = c.script_of[0]; at >= 0) {
      const RtcwScript& s = c.scripts[static_cast<size_t>(at)].script;
      const int32_t event = s.status.run.event;
      if (event >= 0 &&
          s.events[static_cast<size_t>(event)].kind == static_cast<uint8_t>(RtcwCastEvent::kSpawn))
        go_on(game, c, host, at);
    }
    join_casts(game, c, host);
    rtcw_campaign_guests_shown(game, c);
    return;
  }
  rtcw_mission_age(c.mission, game.level_time);
  c.leave = rtcw_mission_tick(c.mission, game.level_time);
  for (RtcwBotWorld& w : c.worlds) {
    w.hide.capped = false;
    if (w.lib != nullptr)
      ge::gen3::bot_start_frame(*w.lib, static_cast<float>(game.level_time) / 1000);
  }
  Host host(game, c);
  MoodCalls calls{&game, &c, &host};
  const RtcwMoodHost mood = mood_host(calls);
  std::array<RtcwWatchBody, kRtcwWatchSlots> bodies;
  for (int32_t s = 0; s < kRtcwWatchSlots; ++s)
    bodies[static_cast<size_t>(s)] = watch_body(game, c, s);
  watch(game, c, bodies, mood);
  ThinkCalls think{&game, &c, &host, mood, bodies};
  const RtcwCastEar ear = think_ear(think);
  host.listen(&ear);
  rtcw_campaign_dangers(game, c, ear);
  for (const RtcwCastCall& call : std::exchange(c.calls, {}))
    if (const int32_t slot = rtcw_campaign_slot_named(c, call.name); slot >= 0)
      host.cast_event(slot, RtcwCastEvent::kTrigger, call.event);
  things_told(game, c, host);
  think_casts(game, c, host, ear, mood);
  for (int32_t i = 0; i < c.entity_scripts; ++i) go_on(game, c, host, i);
  for (int32_t s = 1; s < kRtcwWatchSlots; ++s)
    if (c.waking[static_cast<size_t>(s)]) host.wake(s);
  join_casts(game, c, host);
  for (int32_t s = 0; s < kRtcwWatchSlots; ++s)
    bodies[static_cast<size_t>(s)] = watch_body(game, c, s);
  drive_casts(game, c, bodies);
  rtcw_campaign_guests_shown(game, c);
}

namespace {

// The mover in `slot` touched the client `other`: when it is aware of it, the other sees it, and
// a character of its side standing still makes way.
void touched_client(RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies,
                    int32_t slot, int32_t other, const RtcwWatchHost& host) {
  const RtcwWatchBody& me = bodies[static_cast<size_t>(slot)];
  const RtcwWatchBody& it = bodies[static_cast<size_t>(other)];
  if (!it.in_use) return;
  RtcwMood& mood = c.moods[static_cast<size_t>(slot)];
  const RtcwSeen& seen = c.minds[static_cast<size_t>(slot)].seen[static_cast<size_t>(other)];
  float reaction = 0;
  if (me.thinks) {
    const RtcwCampaignCast& cast =
        c.casts[static_cast<size_t>(c.cast_in[static_cast<size_t>(slot)])];
    reaction = cast.setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kReactionTime)];
  }
  const sh::Vec3f to = other == mood.enemy ? it.body.origin : seen.seen_pos;
  const float apart = sh::length(to - me.body.origin);
  if (!rtcw_cast_aware(seen, reaction, mood.attack_count, apart, game.level_time, true)) return;
  if (me.thinks && mood.enemy >= 0 && bodies[static_cast<size_t>(mood.enemy)].health <= 0)
    mood.enemy = -1;  // touching anything ends looking over a body
  RtcwWatchFrame f;
  f.time = game.level_time;
  rtcw_watch_sees(bodies, c.minds, other, slot, c.rng, f, host);
  const bool held = (c.minds[static_cast<size_t>(slot)].seen[static_cast<size_t>(other)].marks &
                     kRtcwSeenEnemy) != 0;
  if (!it.thinks || !rtcw_cast_same_side(me.team, it.team, held)) return;
  // a follower its leader walks into makes way on the move too, unless it is on its way off
  constexpr float kWalking = 10;
  const bool leads = c.company[static_cast<size_t>(other)].leader == slot;
  const float speed = sh::length(it.velocity);
  if (leads && speed > kWalking && sh::dot(it.velocity, it.body.origin - me.body.origin) > 0)
    return;
  if (rtcw_cast_makes_way(c.blocks[static_cast<size_t>(other)], true, leads ? 0 : speed,
                          game.level_time))
    rtcw_campaign_ask_aside(game, c, bodies, other, RtcwAside::kOnWay);
}

}  // namespace

void rtcw_campaign_moved(RtcwGame& game, RtcwCampaign& campaign, int32_t slot,
                         std::span<const int32_t> touched) {
  if (!game.single() || slot < 0 || slot >= kRtcwWatchSlots || touched.empty()) return;
  RtcwCampaign& c = campaign;
  Host host(game, c);
  MoodCalls calls{&game, &c, &host};
  std::array<RtcwWatchBody, kRtcwWatchSlots> bodies;
  WatchCalls watch{&game, &c, bodies, mood_host(calls), game.level_time};
  const RtcwWatchHost seen_host{&watch, &watch_call};
  for (int32_t s = 0; s < kRtcwWatchSlots; ++s)
    bodies[static_cast<size_t>(s)] = watch_body(game, c, s);
  const int32_t ground = game.clients[static_cast<size_t>(slot)].ground_entity;
  const bool character = bodies[static_cast<size_t>(slot)].thinks;
  for (const int32_t e : touched) {
    if (e == ground || e < 0 || e == gc::kRtcwEntityWorld) continue;
    if (e < kRtcwWatchSlots) {
      touched_client(game, c, bodies, slot, e, seen_host);
    } else if (character && e >= kRtcwGameClients && e < static_cast<int32_t>(game.sp.size()) &&
               rtcw_cast_uses(rtcw_campaign_touched_mover(game, e))) {
      c.uses.push_back({e, slot});
    }
  }
}

namespace {

// `does` run between frames with an ear over everyone as they stand now.
template <class Does>
void with_ear(RtcwGame& game, RtcwCampaign& c, const Does& does) {
  Host host(game, c);
  MoodCalls calls{&game, &c, &host};
  std::array<RtcwWatchBody, kRtcwWatchSlots> bodies;
  for (int32_t s = 0; s < kRtcwWatchSlots; ++s)
    bodies[static_cast<size_t>(s)] = watch_body(game, c, s);
  ThinkCalls think{&game, &c, &host, mood_host(calls), bodies};
  does(think_ear(think));
}

// The side the client in `slot` is on: the player the allies'.
int32_t team_of(const RtcwGame& game, int32_t slot) {
  return slot == 0 ? static_cast<int32_t>(gc::RtcwCastTeam::kAllies)
                   : game.clients[static_cast<size_t>(slot)].team;
}

// Whether two places are joined by sight (every place is, with no map).
bool sight_joined(const RtcwGame& game, sh::Vec3f a, sh::Vec3f b) {
  return rtcw_sees(game.sight, a, b);
}

// The joined living character in `slot`: its cast, else null.
const RtcwCampaignCast* seated(const RtcwGame& game, const RtcwCampaign& c, int32_t slot) {
  const int32_t at = c.cast_in[static_cast<size_t>(slot)];
  if (at < 0 || game.clients[static_cast<size_t>(slot)].stats[gc::kRtcwStatHealth] <= 0)
    return nullptr;
  return &c.casts[static_cast<size_t>(at)];
}

// The same, unless its script blinds it.
const RtcwCampaignCast* listener(const RtcwGame& game, const RtcwCampaign& c, int32_t slot) {
  const bool blind = c.moods[static_cast<size_t>(slot)].script_blind_until > game.level_time;
  return blind ? nullptr : seated(game, c, slot);
}

}  // namespace

void rtcw_campaign_used(RtcwGame& game, RtcwCampaign& campaign, int32_t slot, int32_t by) {
  if (!game.single() || slot <= 0 || slot >= kRtcwWatchSlots || by < 0 || by >= kRtcwWatchSlots)
    return;
  const RtcwCampaignCast* cast = seated(game, campaign, slot);
  if (cast == nullptr || cast->setup.inactive) return;
  with_ear(game, campaign, [&](const RtcwCastEar& ear) {
    rtcw_campaign_order({game, campaign, *cast, slot, ear}, by);
  });
}

void rtcw_campaign_missile(RtcwGame& game, RtcwCampaign& campaign, const RtcwMissile& missile) {
  if (!game.single()) return;
  with_ear(game, campaign, [&](const RtcwCastEar& ear) {
    rtcw_campaign_missile_seen(game, campaign, missile, ear);
  });
}

void rtcw_campaign_hurt(RtcwGame& game, RtcwCampaign& campaign, const RtcwHurt& hurt) {
  if (!game.single()) return;
  with_ear(game, campaign,
           [&](const RtcwCastEar& ear) { rtcw_campaign_feels(game, campaign, hurt, ear); });
}

RtcwFall rtcw_campaign_died(RtcwGame& game, RtcwCampaign& campaign, const RtcwHurt& hurt) {
  RtcwFall fall = RtcwFall::kNothing;
  if (!game.single()) return fall;
  with_ear(game, campaign,
           [&](const RtcwCastEar& ear) { fall = rtcw_campaign_falls(game, campaign, hurt, ear); });
  return fall;
}

void rtcw_campaign_bullet(RtcwGame& game, RtcwCampaign& campaign, const RtcwShot& shot) {
  if (!game.single()) return;
  RtcwCampaign& c = campaign;
  Host host(game, c);
  for (int32_t s = 1; s < kRtcwWatchSlots; ++s) {
    const RtcwCampaignCast* cast = listener(game, c, s);
    if (s == shot.from || cast == nullptr || cast->setup.inactive ||
        c.minds[static_cast<size_t>(s)].state >= gc::RtcwCastState::kCombat)
      continue;
    RtcwHearing& h = c.hearings[static_cast<size_t>(s)];
    if (h.impact_ignore_until > game.level_time) continue;
    RtcwBulletEar ear;
    ear.origin = to_vec(game.clients[static_cast<size_t>(s)].origin);
    ear.inner =
        cast->setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kInnerDetectionRadius)];
    const bool near = sh::length(shot.end - ear.origin) <= ear.inner;
    if (!rtcw_cast_hears_bullet(ear, shot.start, shot.end,
                                near && sight_joined(game, ear.origin, shot.end)))
      continue;
    if (host.cast_event(s, RtcwCastEvent::kBulletImpact, "").denied) continue;
    c.moods[static_cast<size_t>(s)].impact_at =
        game.level_time + rtcw_cast_hear_delay(RtcwHeard::kBullet, c.rng);
    h.impact_start = shot.start;
    h.impact_end = shot.end;
    h.impact_from = shot.from;
  }
}

void rtcw_campaign_noise(RtcwGame& game, RtcwCampaign& campaign, const RtcwNoise& noise) {
  if (!game.single() || noise.not_target) return;
  RtcwCampaign& c = campaign;
  const bool client = noise.from >= 0 && noise.from < kRtcwWatchSlots;
  if (client && c.marks[static_cast<size_t>(noise.from)].not_target) return;
  for (int32_t s = 1; s < kRtcwWatchSlots; ++s) {
    const RtcwCampaignCast* cast = listener(game, c, s);
    if (s == noise.from || cast == nullptr) continue;
    if (client && c.minds[static_cast<size_t>(noise.from)].state < gc::RtcwCastState::kCombat &&
        !rtcw_cast_may_turn(team_of(game, s), team_of(game, noise.from)))
      continue;
    using A = gc::RtcwCastAttribute;
    RtcwNoiseEar ear;
    ear.origin = game.ents[static_cast<size_t>(s)].r.origin;
    ear.scale = cast->setup.attributes[static_cast<size_t>(A::kHearingScale)];
    ear.unseen_scale = cast->setup.attributes[static_cast<size_t>(A::kHearingScaleNotPvs)];
    if (!rtcw_cast_hears_noise(ear, noise.at, noise.range,
                               sight_joined(game, noise.at, ear.origin)))
      continue;
    c.moods[static_cast<size_t>(s)].heard_at =
        game.level_time + rtcw_cast_hear_delay(RtcwHeard::kNoise, c.rng);
    c.hearings[static_cast<size_t>(s)].noise_at = noise.at;
  }
}

}  // namespace shooters_edge::server
