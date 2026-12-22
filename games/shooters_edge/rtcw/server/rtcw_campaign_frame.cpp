// Return to Castle Wolfenstein's campaign step over the game (rtcw_campaign_frame.hpp).
//
// ge:summary Return to Castle Wolfenstein's campaign step: the scripts' host over the game state
// ge:keywords rtcw campaign-frame script-host gotomarker trigger mission
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp
#include "shooters_edge/rtcw/server/rtcw_campaign_frame.hpp"

#include "gen3/angles.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_anims.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_blows.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_danger.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_guard.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_orders.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_think.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign_way.hpp"
#include "shooters_edge/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::server {

namespace {

// Triggers that set off triggers: past this depth the chain is a fault, not a hang.
constexpr int kTriggerDepth = 64;
// A command that did not read at the start (it names what the map lacks).
constexpr uint8_t kUnread = 0xff;

void to_floats(const sh::Vec3f& v, float out[3]) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}

sh::Vec3f to_vec(const float v[3]) { return {v[0], v[1], v[2]}; }

// The scripts' host: the game's half of each action, over the game's state.
class Host {
 public:
  Host(RtcwGame& game, RtcwCampaign& campaign) : game_(game), c_(campaign) {}

  // The think's ear, for the orders that ask it.
  void listen(const RtcwCastEar* ear) { ear_ = ear; }

  bool held() const { return c_.mission.leaving != RtcwLeaving::kNone; }
  bool loading() const { return false; }
  ge::core::Rng& rng() { return c_.rng; }
  void fault(std::string f) { c_.faults.push_back(std::move(f)); }

  bool act(RtcwScript& s, const RtcwScriptAction& a) {
    RtcwCampaignScript& cs = owner(s);
    if (s.kind == RtcwScriptKind::kCast) return cast_act(s, a);
    const int32_t at = cs.first[static_cast<size_t>(s.status.run.event)] + s.status.run.action;
    const RtcwEntityCommand& command = cs.commands[static_cast<size_t>(at)];
    if (command.op == kUnread) {
      fault(s.name + ": " + a.name + " " + a.text + " cannot run (it names what the map lacks)");
      return true;
    }
    switch (static_cast<RtcwEntityAction>(a.op)) {
      case RtcwEntityAction::kGotoMarker:
        return goto_marker(cs, command);
      case RtcwEntityAction::kTrigger:
        return trigger(s, reached(command.reaches, command.target), command.name);
      case RtcwEntityAction::kMissionSuccess:
        return objective(s, a);
      case RtcwEntityAction::kMissionFailed:
        rtcw_mission_failed(c_.mission, a.text, game_.level_time);
        return true;
      default:
        ++c_.waiting;
        return true;
    }
  }

  // A move under way goes on: once it arrives its flag clears.
  void carry_on(RtcwScript& s) {
    if (!(s.status.flags & kRtcwScriptMoving)) return;
    if (arrive(owner(s).number)) s.status.flags &= ~kRtcwScriptMoving;
  }

  // Script event `kind` with `params` to the script of client slot `slot`, when it has one:
  // whether the script answers it, and whether it denied the action that asked.
  RtcwMoodAnswer cast_event(int32_t slot, RtcwCastEvent kind, std::string_view params) {
    const int32_t at = c_.script_of[static_cast<size_t>(slot)];
    bool& denied = c_.denied[static_cast<size_t>(slot)];
    denied = false;
    if (at < 0) return {};
    RtcwScript& s = c_.scripts[static_cast<size_t>(at)].script;
    const auto k = static_cast<uint8_t>(kind);
    const bool found = rtcw_script_answer(s, k, params) >= 0;
    rtcw_script_event(s, k, params, game_.level_time, *this);
    return {found, denied};
  }

  // A backup while moving: the entity stops where it is now.
  void stop_moving(RtcwScript& s) {
    RtcwEnt& e = game_.ents[static_cast<size_t>(owner(s).number)];
    e.s.pos.duration = 0;
    e.s.apos.duration = 0;
    arrive(owner(s).number);
  }

 private:
  RtcwCampaignScript& owner(const RtcwScript& s) { return c_.scripts[static_cast<size_t>(s.tag)]; }

  // The script an entity command's trigger reaches (the player when a cast has no index), -1.
  int32_t reached(RtcwTriggerTarget reaches, int32_t target) const {
    if (reaches == RtcwTriggerTarget::kCast && target < 0) return c_.script_of[0];
    if (reaches == RtcwTriggerTarget::kNone || target < 0) return -1;
    const int32_t number = c_.number_of[static_cast<size_t>(target)];
    const int32_t cast = c_.cast_of[static_cast<size_t>(number)];
    if (cast >= 0) return c_.casts[static_cast<size_t>(cast)].script;  // -1 until it joins
    return c_.script_of[static_cast<size_t>(number)];
  }

  // The script a cast's trigger names: a cast by its exact name, else a scripted entity by its
  // script name in any case; -1.
  int32_t named(const std::string& name) const {
    if (name == "player") return c_.script_of[0];
    for (size_t i = 0; i < c_.scripts.size(); ++i) {
      const RtcwScript& t = c_.scripts[i].script;
      if (t.kind == RtcwScriptKind::kCast && !t.player && t.name == name)
        return static_cast<int32_t>(i);
    }
    for (int32_t i = 0; i < c_.entity_scripts; ++i) {
      if (ge::gen3::same_text(c_.scripts[static_cast<size_t>(i)].script.name, name)) return i;
    }
    return -1;
  }

  bool player_alive() const { return game_.clients[0].stats[gc::kRtcwStatHealth] > 0; }

  bool arrive(int32_t number) {
    RtcwEnt& e = game_.ents[static_cast<size_t>(number)];
    float origin[3], angles[3];
    const bool there = rtcw_goto_arrive(e.s.pos, e.s.apos, game_.level_time, origin, angles);
    e.r.origin = to_vec(origin);
    e.r.angles = to_vec(angles);
    return there;
  }

  bool goto_marker(RtcwCampaignScript& cs, const RtcwEntityCommand& command) {
    RtcwScript& s = cs.script;
    const bool starting = s.status.run.changed_ms == game_.level_time;
    if (starting && (s.status.flags & kRtcwScriptMoving)) return false;  // the last move first
    if (!starting) return arrive(cs.number);
    RtcwEnt& e = game_.ents[static_cast<size_t>(cs.number)];
    const int32_t marker = c_.number_of[static_cast<size_t>(command.target)];
    const RtcwEnt& m = game_.ents[static_cast<size_t>(marker)];
    float origin[3], angles[3], to[3], to_angles[3];
    to_floats(e.r.origin, origin);
    to_floats(e.r.angles, angles);
    to_floats(m.r.origin, to);
    to_floats(m.r.angles, to_angles);
    RtcwGotoFrom from;
    from.origin = origin;
    from.angles = angles;
    from.target_origin = to;
    from.target_angles = to_angles;
    from.speed = command.speed;
    from.flags = command.flags;
    const RtcwSpEntity& sp = game_.sp[static_cast<size_t>(cs.number)];
    from.mover = sp.spawn == kRtcwSpawnScriptMover || sp.class_name.rfind("func_", 0) == 0;
    const RtcwGoto g = rtcw_goto_start(from, game_.level_time);
    e.s.pos = g.pos;
    if (g.turns) e.s.apos = g.apos;
    if (!g.beside) return false;  // held until it arrives
    s.status.flags |= kRtcwScriptMoving;
    return true;
  }

  // Script `to` (a cast, the player or a scripted entity) gets a `trigger` event.
  bool trigger(RtcwScript& s, int32_t to, std::string_view event) {
    if (to < 0) return true;
    RtcwScript& t = c_.scripts[static_cast<size_t>(to)].script;
    if (depth_ >= kTriggerDepth) {
      fault(s.name + ": triggers set off triggers more than 64 deep");
      return true;
    }
    const uint8_t kind = t.kind == RtcwScriptKind::kCast
                             ? static_cast<uint8_t>(RtcwCastEvent::kTrigger)
                             : static_cast<uint8_t>(RtcwEntityEvent::kTrigger);
    const int32_t id_before = s.status.run.run_id;
    ++depth_;
    rtcw_script_event(t, kind, event, game_.level_time, *this);
    --depth_;
    return rtcw_script_trigger_done(s, id_before, &t == &s, t.kind == RtcwScriptKind::kCast);
  }

  bool objective(RtcwScript& s, const RtcwScriptAction& a) {
    bool notice = false;
    std::string bad;
    const bool done = rtcw_mission_objective(c_.mission, a.text, player_alive(), notice, bad);
    if (!bad.empty()) fault(s.name + ": " + a.name + " " + a.text + ": " + bad);
    return done;
  }

  bool cast_act(RtcwScript& s, const RtcwScriptAction& a) {
    switch (static_cast<RtcwCastAction>(a.op)) {
      case RtcwCastAction::kTrigger: {
        if (a.words.size() < 2) {
          fault(s.name + ": trigger must name a thing and an event");
          return true;
        }
        return trigger(s, named(a.words[0]), a.words[1]);
      }
      case RtcwCastAction::kObjectiveMet:
        return objective(s, a);
      case RtcwCastAction::kMissionFailed:
        rtcw_mission_failed(c_.mission, a.text, game_.level_time);
        return true;
      case RtcwCastAction::kGotoMarker:
        return cast_goto(s, a, RtcwStride::kOwn);
      case RtcwCastAction::kWalkToMarker:
        return cast_goto(s, a, RtcwStride::kWalk);
      case RtcwCastAction::kCrouchToMarker:
        return cast_goto(s, a, RtcwStride::kCrouch);
      case RtcwCastAction::kGotoCast:
        return cast_goto(s, a, RtcwStride::kOwn, true);
      case RtcwCastAction::kWalkToCast:
        return cast_goto(s, a, RtcwStride::kWalk, true);
      case RtcwCastAction::kCrouchToCast:
        return cast_goto(s, a, RtcwStride::kCrouch, true);
      case RtcwCastAction::kFollowCast:
        return follow_cast(s, a);
      case RtcwCastAction::kNoAvoid:
      case RtcwCastAction::kAvoid:
        c_.blocks[static_cast<size_t>(owner(s).number)].keeps_place =
            static_cast<RtcwCastAction>(a.op) == RtcwCastAction::kNoAvoid;
        return true;
      case RtcwCastAction::kDeny:
        c_.denied[static_cast<size_t>(owner(s).number)] = true;
        return true;
      case RtcwCastAction::kHeadLook:
        return head_look(s, a);
      case RtcwCastAction::kNoAiDamage:
        return unharmed(s, a);
      case RtcwCastAction::kChangeLevel: {
        RtcwFade fade;
        rtcw_mission_change_level(c_.mission, rtcw_change_level_read(a.text), player_alive(),
                                  game_.level_time, fade);
        return true;
      }
      default:
        return order(s, a);
    }
  }

  bool order(const RtcwScript& s, const RtcwScriptAction& a) {
    bool done = true;
    std::string bad;
    if (!rtcw_campaign_order({game_, c_, s, a, owner(s).number, ear_}, done, bad)) ++c_.waiting;
    if (!bad.empty()) fault(s.name + ": " + a.name + ": " + bad);
    return done;
  }

  // The marker named `name` (any case), -1.
  int32_t marker_named(std::string_view name) const {
    for (size_t n = 0; n < game_.sp.size(); ++n) {
      const RtcwSpEntity& e = game_.sp[n];
      if (e.spawn == kRtcwSpawnAiMarker && ge::gen3::same_text(e.target_name, name))
        return static_cast<int32_t>(n);
    }
    return -1;
  }

  // `gotomarker`, `walktomarker`, `crouchtomarker`: the character sent to a marker; with `to_cast`,
  // `gotocast`, `walktocast`, `crouchtocast`: to another character.
  bool cast_goto(RtcwScript& s, const RtcwScriptAction& a, RtcwStride stride,
                 bool to_cast = false) {
    if (a.words.empty()) {
      fault(s.name + ": " + a.name + (to_cast ? " must name a character" : " must name a marker"));
      return true;
    }
    const int32_t slot = owner(s).number;
    // one running from a danger goes on once it is over
    if (s.status.goto_id < 0 && c_.dangers[static_cast<size_t>(slot)].until > game_.level_time)
      return false;
    if (rtcw_campaign_own_move_holds(c_, slot)) return false;
    const gc::RtcwPlayerState& ps = game_.clients[static_cast<size_t>(slot)];
    const sh::Vec3f at = to_vec(ps.origin);
    const std::string& name = a.words[0];
    RtcwGotoNow now;
    now.now = game_.level_time;
    now.cast = to_cast;
    now.nostop = !to_cast && a.text.find(" nostop") != std::string::npos;
    const int32_t chased = s.status.goto_entity;
    if (chased >= 0) {
      now.chasing_named = ge::gen3::same_text(rtcw_campaign_target_name(game_, c_, chased), name);
      now.to_chased = sh::length(game_.ents[static_cast<size_t>(chased)].r.origin - at);
    }
    now.marker = to_cast ? rtcw_campaign_cast_named(game_, c_, name) : marker_named(name);
    if (now.marker >= 0)
      now.to_marker = sh::length(game_.ents[static_cast<size_t>(now.marker)].r.origin - at);
    RtcwCastThink& t = c_.thinks[static_cast<size_t>(slot)];
    const RtcwGotoOut out = rtcw_cast_goto(t, c_.moves[static_cast<size_t>(slot)], s.status, now);
    if (out == RtcwGotoOut::kNoMarker)
      fault(s.name + ": " + a.name +
            (to_cast ? ": no character is named " : ": no marker is named ") + name);
    if (stride == RtcwStride::kOwn)
      return out == RtcwGotoOut::kDone || out == RtcwGotoOut::kNoMarker;
    if (to_cast) return rtcw_cast_goto_stride(t, out, stride, true, false);
    return rtcw_cast_goto_stride(t, out, stride, now.nostop, sh::length(to_vec(ps.velocity)) != 0);
  }

  // An action's `on` or `off` into `on`; neither is a fault, and leaves it.
  bool read_switch(const RtcwScript& s, const RtcwScriptAction& a, bool& on) {
    const bool said_on = !a.words.empty() && ge::gen3::same_text(a.words[0], "on");
    if (!said_on && (a.words.empty() || !ge::gen3::same_text(a.words[0], "off"))) {
      fault(s.name + ": " + a.name + " must be on or off");
      return false;
    }
    on = said_on;
    return true;
  }

  // `headlook on|off`: whether the character's head may look round.
  bool head_look(RtcwScript& s, const RtcwScriptAction& a) {
    bool on = false;
    if (read_switch(s, a, on)) c_.idles[static_cast<size_t>(owner(s).number)].no_head_look = !on;
    return true;
  }

  // `noaidamage on|off`: whether other characters can harm this one.
  bool unharmed(RtcwScript& s, const RtcwScriptAction& a) {
    constexpr uint32_t kMark = kRtcwScriptUnharmed;
    bool on = false;
    if (read_switch(s, a, on))
      s.status.flags = on ? s.status.flags | kMark : s.status.flags & ~kMark;
    return true;
  }

  // `followcast`: the character chases another, standing by it within reach; done at once.
  bool follow_cast(RtcwScript& s, const RtcwScriptAction& a) {
    const int32_t followed = rtcw_campaign_cast_named(game_, c_, a.text);
    if (followed < 0) {
      fault(s.name + ": " + a.name + ": no character is named " + a.text);
      return true;
    }
    rtcw_cast_chase_start(c_.thinks[static_cast<size_t>(owner(s).number)], followed, kRtcwReachCast,
                          true);
    return true;
  }

 private:
  RtcwGame& game_;
  RtcwCampaign& c_;
  const RtcwCastEar* ear_ = nullptr;
  int depth_ = 0;
};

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
        if (!rtcw_entity_command_read(a, *level, command, fault)) command.op = kUnread;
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
                         "characters than the 31 a level can)");
      continue;
    }
    rtcw_cast_seat(game, j.slot, j.spawner, cast.setup);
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
    rtcw_anims_wear(game.anims, j.slot, rtcw_skin_figure(cast.setup.skin));
    if (rtcw_anims_knows(game.anims, j.slot, gc::kRtcwEventRoll))
      cast.setup.flags |= gc::kRtcwCastRolls;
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
  b.eye = e.r.origin + sh::Vec3f{0, 0, b.body.view_height};
  b.view = to_vec(ps.view_angles);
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
  h.sight_sound = [](void* ctx, int32_t) { ++static_cast<MoodCalls*>(ctx)->c->waiting; };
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
      w.mood.event(w.mood.ctx, call.slot, RtcwCastEvent::kEnemySight,
                   rtcw_campaign_name_of(*w.c, call.about));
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
    if (cast.setup.inactive || rtcw_campaign_down(game, c, s)) continue;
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
    d.pace.walk = t.stride == RtcwStride::kWalk;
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
                         const RtcwBotMaps& maps, const RtcwRouteCaches& routes) {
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
    cast.world = gc::rtcw_cast_row(cast.setup.character).large ? 1 : 0;
    c.cast_of[static_cast<size_t>(e.number)] = static_cast<int32_t>(c.casts.size() - 1);
    rtcw_cast_queue_add(c.queue, e.number, game.level_time);
  }
  rtcw_mission_count(c.mission, level, block_secrets);
  constexpr std::string_view kPlayerFigure = "bj2";
  rtcw_anims_wear(game.anims, 0, kPlayerFigure);
  Host host(game, c);
  for (int32_t i = 0; i < c.entity_scripts; ++i) {
    rtcw_script_event(c.scripts[static_cast<size_t>(i)].script,
                      static_cast<uint8_t>(RtcwEntityEvent::kSpawn), "", game.level_time, host);
  }
}

void rtcw_campaign_frame(RtcwGame& game, RtcwCampaign& campaign) {
  if (!game.single()) return;
  RtcwCampaign& c = campaign;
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
  think_casts(game, c, host, ear, mood);
  for (int32_t i = 0; i < c.entity_scripts; ++i) go_on(game, c, host, i);
  join_casts(game, c, host);
  for (int32_t s = 0; s < kRtcwWatchSlots; ++s)
    bodies[static_cast<size_t>(s)] = watch_body(game, c, s);
  drive_casts(game, c, bodies);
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
  if (rtcw_cast_makes_way(c.blocks[static_cast<size_t>(other)], true, sh::length(it.velocity),
                          game.level_time))
    rtcw_campaign_ask_aside(game, c, other);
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

// Whether two places are joined by sight (every place is, with no space).
bool sight_joined(const RtcwGame& game, sh::Vec3f a, sh::Vec3f b) {
  return game.space == nullptr || ge::gen3::space_sees(*game.space, a, b);
}

// The joined living character in `slot`, unless its script blinds it: its cast, else null.
const RtcwCampaignCast* listener(const RtcwGame& game, const RtcwCampaign& c, int32_t slot) {
  const int32_t at = c.cast_in[static_cast<size_t>(slot)];
  if (at < 0 || game.clients[static_cast<size_t>(slot)].stats[gc::kRtcwStatHealth] <= 0 ||
      c.moods[static_cast<size_t>(slot)].script_blind_until > game.level_time)
    return nullptr;
  return &c.casts[static_cast<size_t>(at)];
}

}  // namespace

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
