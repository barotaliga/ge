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
      case RtcwCastAction::kChangeLevel: {
        RtcwFade fade;
        rtcw_mission_change_level(c_.mission, rtcw_change_level_read(a.text), player_alive(),
                                  game_.level_time, fade);
        return true;
      }
      default:
        ++c_.waiting;
        return true;
    }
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

  // The character of exactly that name in the level (`player` the player): its slot, -1.
  int32_t cast_named(std::string_view name) const {
    if (name == "player") return game_.ents[0].s.type == gc::kRtcwTypePlayer ? 0 : -1;
    for (int32_t slot = 1; slot < kRtcwWatchSlots; ++slot) {
      const int32_t at = c_.cast_in[static_cast<size_t>(slot)];
      if (at >= 0 && c_.casts[static_cast<size_t>(at)].name == name) return slot;
    }
    return -1;
  }

  // An entity's target name; a character's is its spawner's (the player has none).
  std::string_view target_name_of(int32_t number) const {
    if (number >= kRtcwWatchSlots) return game_.sp[static_cast<size_t>(number)].target_name;
    const int32_t at = number > 0 ? c_.cast_in[static_cast<size_t>(number)] : -1;
    return at >= 0 ? std::string_view(c_.casts[static_cast<size_t>(at)].target_name) : "";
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
    const gc::RtcwPlayerState& ps = game_.clients[static_cast<size_t>(slot)];
    const sh::Vec3f at = to_vec(ps.origin);
    const std::string& name = a.words[0];
    RtcwGotoNow now;
    now.now = game_.level_time;
    now.cast = to_cast;
    now.nostop = !to_cast && a.text.find(" nostop") != std::string::npos;
    const int32_t chased = s.status.goto_entity;
    if (chased >= 0) {
      now.chasing_named = ge::gen3::same_text(target_name_of(chased), name);
      now.to_chased = sh::length(game_.ents[static_cast<size_t>(chased)].r.origin - at);
    }
    now.marker = to_cast ? cast_named(name) : marker_named(name);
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

  // `followcast`: the character chases another, standing by it within reach; done at once.
  bool follow_cast(RtcwScript& s, const RtcwScriptAction& a) {
    const int32_t followed = cast_named(a.text);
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
    RtcwCastDrive& d = c.drives[static_cast<size_t>(j.slot)];
    d = RtcwCastDrive{};
    d.view = d.ideal = to_vec(game.clients[static_cast<size_t>(j.slot)].view_angles);
    d.hands.view = d.view;
    cast.script = add_script(c, nullptr, RtcwScriptKind::kCast, cast.name, j.slot, cast.read);
    if (!cast.setup.inactive) host.cast_event(j.slot, RtcwCastEvent::kSpawn, "");
  }
}

// What the sight pass asks of the entity space.
struct SightOver {
  const RtcwSpace* space;
  const RtcwEnt* ents;
};

RtcwSightWorld sight_world(const SightOver& over) {
  RtcwSightWorld w;
  w.ctx = &over;
  w.trace = [](const void* ctx, sh::Vec3f a, sh::Vec3f b, int32_t pass, int32_t mask) {
    const auto& o = *static_cast<const SightOver*>(ctx);
    return ge::gen3::space_trace(*o.space, o.ents, a, {}, {}, b, pass, mask);
  };
  w.contents = [](const void* ctx, sh::Vec3f p, int32_t pass) {
    const auto& o = *static_cast<const SightOver*>(ctx);
    return ge::gen3::space_point_contents(*o.space, o.ents, p, pass);
  };
  w.joined = [](const void* ctx, sh::Vec3f a, sh::Vec3f b) {
    return ge::gen3::space_sees(*static_cast<const SightOver*>(ctx)->space, a, b);
  };
  return w;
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

// The name a script event about slot `slot` gives.
std::string_view name_of(const RtcwCampaign& c, int32_t slot) {
  if (slot == 0) return "player";
  const int32_t at = c.cast_in[static_cast<size_t>(slot)];
  return at < 0 ? std::string_view{} : std::string_view{c.casts[static_cast<size_t>(at)].name};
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
  h.name = [](void* ctx, int32_t slot) { return name_of(*static_cast<MoodCalls*>(ctx)->c, slot); };
  h.sight_sound = [](void* ctx, int32_t) { ++static_cast<MoodCalls*>(ctx)->c->waiting; };
  h.turned = [](void* ctx, int32_t, gc::RtcwCastState, gc::RtcwCastState) {
    ++static_cast<MoodCalls*>(ctx)->c->waiting;  // the change's animation
    return 0;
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
  RtcwCampaign* c;
  RtcwMoodHost mood;
  int32_t time;
};

void watch_call(void* ctx, const RtcwWatchCall& call) {
  auto& w = *static_cast<WatchCalls*>(ctx);
  switch (call.kind) {
    case RtcwWatchCallKind::kSight:
      w.mood.event(w.mood.ctx, call.slot, RtcwCastEvent::kSight, name_of(*w.c, call.about));
      break;
    case RtcwWatchCallKind::kEnemySight:
      w.mood.event(w.mood.ctx, call.slot, RtcwCastEvent::kEnemySight, name_of(*w.c, call.about));
      break;
    case RtcwWatchCallKind::kEnemySightCorpse:
      w.mood.event(w.mood.ctx, call.slot, RtcwCastEvent::kEnemySightCorpse,
                   name_of(*w.c, call.about));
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
      ++w.c->waiting;  // an animation
      break;
  }
}

// The sight pass over the joined characters and the player.
void watch(RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies,
           const RtcwMoodHost& mood) {
  if (game.space == nullptr) return;
  const SightOver over{game.space, game.ents.data()};
  WatchCalls calls{&c, mood, game.level_time};
  RtcwWatchFrame f;
  f.time = game.level_time;
  f.elapsed_ms = game.level_time - game.previous_time;
  rtcw_watch_frame(sight_world(over), bodies, c.minds, c.watch, c.rng, f,
                   RtcwWatchHost{&calls, &watch_call});
}

// Each awake living character looks out: a query runs on; otherwise what it is aware of may change
// its mood, it holds the nearest enemy, and in combat with none it goes alert. Looking into a
// friend, a sound or an impact waits on the characters' moves.
void look_out(const RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies,
              const RtcwMoodHost& host) {
  using S = gc::RtcwCastState;
  for (int32_t s = 1; s < kRtcwWatchSlots; ++s) {
    const RtcwWatchBody& b = bodies[static_cast<size_t>(s)];
    if (!b.in_use || b.inactive || b.health <= 0) continue;
    const RtcwCampaignCast& cast = c.casts[static_cast<size_t>(c.cast_in[static_cast<size_t>(s)])];
    RtcwWatchMind& mind = c.minds[static_cast<size_t>(s)];
    RtcwMood& mood = c.moods[static_cast<size_t>(s)];
    if (mind.state == S::kQuery) {
      RtcwQueryNow q;
      if (mood.enemy >= 0) {
        const RtcwSeen& seen = mind.seen[static_cast<size_t>(mood.enemy)];
        q.in_sight = seen.direct_at != 0 && seen.direct_at == seen.direct_checked_at;
      }
      q.legs_timer = game.clients[static_cast<size_t>(s)].legs_timer;
      rtcw_cast_query(s, mind, mood, q, game.level_time, host);
      continue;
    }
    RtcwLookFrom from;
    from.slot = s;
    from.reaction_s =
        cast.setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kReactionTime)];
    const RtcwLook look = rtcw_cast_look(from, bodies, c.minds, mood, game.level_time, host);
    switch (look.out) {
      case RtcwLookOut::kEnemies:
        mood.enemy = look.who[0];
        mood.last_enemy = mood.enemy;
        continue;
      case RtcwLookOut::kQuery:
        continue;
      case RtcwLookOut::kInspect:
      case RtcwLookOut::kHeard:
      case RtcwLookOut::kImpact:
        ++c.waiting;
        break;
      case RtcwLookOut::kNothing:
        break;
    }
    if (mind.state >= S::kCombat) rtcw_cast_turn(s, mind, mood, S::kAlert, game.level_time, host);
  }
}

// What a character's body gives its move.
RtcwMoveBody move_body(const RtcwGame& game, const RtcwCampaignCast& cast, int32_t slot) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  RtcwMoveBody b;
  b.slot = slot;
  b.origin = to_vec(ps.origin);
  b.velocity = to_vec(ps.velocity);
  b.view = to_vec(ps.view_angles);
  b.view_height = static_cast<float>(ps.view_height);
  b.think_s = static_cast<float>(game.level_time - game.previous_time) / 1000;
  b.running_speed =
      cast.setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kRunningSpeed)];
  b.on_ground = ps.ground_entity != gc::kRtcwEntityNone;
  b.ducked = (ps.move_flags & gc::kRtcwFlagDucked) != 0;
  b.knocked = (ps.move_flags & gc::kRtcwFlagTimeKnockback) != 0 && ps.move_time > 0;
  b.water_jump = (ps.move_flags & gc::kRtcwFlagTimeWaterJump) != 0 && ps.move_time > 0;
  return b;
}

// Whether a client slot holds the player or a joined character.
bool slot_in(const RtcwGame& game, const RtcwCampaign& c, int32_t slot) {
  if (slot == 0) return game.ents[0].s.type == gc::kRtcwTypePlayer;
  return c.cast_in[static_cast<size_t>(slot)] >= 0;
}

// The entity a character's script goes to, -1.
int32_t goto_entity_of(const RtcwCampaign& c, const RtcwCampaignCast& cast) {
  return cast.script >= 0 ? c.scripts[static_cast<size_t>(cast.script)].script.status.goto_entity
                          : -1;
}

// What a character's hands are made from this frame (its walk apart).
RtcwHandsOf hands_of(const RtcwGame& game, const RtcwCampaign& c, const RtcwCampaignCast& cast,
                     int32_t slot) {
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const RtcwCastDrive& d = c.drives[static_cast<size_t>(slot)];
  const RtcwMood& mood = c.moods[static_cast<size_t>(slot)];
  RtcwHandsOf of;
  of.now = game.level_time;
  of.view = d.view;
  of.ideal = d.ideal;
  for (int i = 0; i < 3; ++i) of.delta_angles[i] = ps.delta_angles[i];
  of.state = c.minds[static_cast<size_t>(slot)].state;
  of.can_crouch =
      cast.setup.attributes[static_cast<size_t>(gc::RtcwCastAttribute::kAttackCrouch)] != 0;
  of.on_ground = ps.ground_entity != gc::kRtcwEntityNone;
  of.view_held = c.thinks[static_cast<size_t>(slot)].view_locked;
  of.has_enemy = mood.enemy >= 0;
  of.pause_until = mood.pause_until;
  return of;
}

// A character standing by what it chased: idle, waiting, chasing it again, or facing.
void chase_idle(RtcwGame& game, RtcwCampaign& c, int32_t slot) {
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  RtcwCastMove& m = c.moves[static_cast<size_t>(slot)];
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const sh::Vec3f origin = to_vec(ps.origin);
  const int32_t follow = t.follow;
  RtcwChaseNow now;
  now.now = game.level_time;
  if (follow >= 0) {
    now.ready = follow >= kRtcwGameClients || slot_in(game, c, follow);
    now.distance = sh::length(game.ents[static_cast<size_t>(follow)].r.origin - origin);
  }
  RtcwMood& mood = c.moods[static_cast<size_t>(slot)];
  switch (rtcw_cast_chase_idle_step(t, now)) {
    case RtcwChaseIdleStep::kIdle:
      rtcw_cast_idle(t, m, game.level_time, true);
      mood.enemy = -1;
      return;
    case RtcwChaseIdleStep::kWait:
      return;
    case RtcwChaseIdleStep::kChase:
      rtcw_cast_chase_start(t, follow, t.reach, true);
      rtcw_cast_turned(t, m, game.level_time);
      return;
    case RtcwChaseIdleStep::kStay:
      break;
  }
  if (mood.enemy >= 0) return;  // its fight takes its view
  sh::Vec3f& ideal = c.drives[static_cast<size_t>(slot)].ideal;
  if (mood.last_enemy >= 0) {
    const RtcwSeen& seen =
        c.minds[static_cast<size_t>(slot)].seen[static_cast<size_t>(mood.last_enemy)];
    const sh::Vec3f dir = seen.seen_pos - origin;
    if (sh::length(dir) < 1)
      ideal.x = 0;
    else
      ideal = ge::gen3::to_angles(dir);
  } else if (follow < kRtcwGameClients) {
    sh::Vec3f dir = game.ents[static_cast<size_t>(follow)].r.origin - origin;
    dir.z +=
        static_cast<float>(game.clients[static_cast<size_t>(follow)].view_height - ps.view_height);
    ideal = ge::gen3::to_angles(dir);
  }
}

// The script of the character in `slot` hearing `blocked` naming `entity`.
struct Ear {
  Host* host;
  const RtcwCampaign* c;
};

bool blocked_heard(void* ctx, int32_t slot, int32_t entity) {
  const auto& e = *static_cast<const Ear*>(ctx);
  const RtcwMoodAnswer a = e.host->cast_event(slot, RtcwCastEvent::kBlocked, name_of(*e.c, entity));
  return a.found || a.denied;
}

// A move of the character in `slot` over its bot map towards `goal`, then its look for what
// blocks it.
void move_over_map(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
                   const RtcwMoveGoal& goal, Ear& ear) {
  RtcwBotWorld& w = c.worlds[static_cast<size_t>(cast.world)];
  RtcwCastMove& m = c.moves[static_cast<size_t>(slot)];
  const RtcwMoveOut out = rtcw_cast_move_to(*w.lib, c.thinks[static_cast<size_t>(slot)], m,
                                            move_body(game, cast, slot), goal);
  if (out.view_set) c.drives[static_cast<size_t>(slot)].ideal = out.ideal;
  rtcw_campaign_look_blocked(game, c, cast, slot, hands_of(game, c, cast, slot), goal,
                             out.on_obstacle, {&ear, blocked_heard});
  if (out.failure || goal.entity <= 0 || goal.entity >= kRtcwWatchSlots || goal.area == 0) return;
  RtcwCastMove& of = c.moves[static_cast<size_t>(goal.entity)];
  of.area = goal.area;
  of.area_at = game.level_time;
}

// A character asked to step aside walks to where it found to go, for this frame's stride.
void step_aside(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot,
                Ear& ear) {
  const RtcwBlock& b = c.blocks[static_cast<size_t>(slot)];
  RtcwBotWorld& w = c.worlds[static_cast<size_t>(cast.world)];
  if (b.aside_until <= game.level_time || w.lib == nullptr) return;
  RtcwMoveGoal goal;
  goal.at = b.aside_at;
  goal.area = rtcw_cast_goal_area(*w.aas, nullptr, game.level_time, goal.at);
  move_over_map(game, c, cast, slot, goal, ear);
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  if (t.stride != RtcwStride::kCrouch) t.stride = RtcwStride::kWalk;
  t.stride_frame = true;
}

// A chasing character's frame: it goes idle, stands by, or moves towards what it chases over its
// bot map; then, asked to, it steps aside.
void chase(RtcwGame& game, RtcwCampaign& c, const RtcwCampaignCast& cast, int32_t slot, Ear& ear) {
  using A = gc::RtcwCastAttribute;
  RtcwCastThink& t = c.thinks[static_cast<size_t>(slot)];
  if (t.func == RtcwCastFunc::kChaseIdle) {
    chase_idle(game, c, slot);
    return step_aside(game, c, cast, slot, ear);
  }
  if (t.func == RtcwCastFunc::kIdle) return step_aside(game, c, cast, slot, ear);
  if (t.func != RtcwCastFunc::kChase) return;
  RtcwCastMove& m = c.moves[static_cast<size_t>(slot)];
  const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(slot)];
  const sh::Vec3f origin = to_vec(ps.origin);
  const int32_t follow = t.follow;
  RtcwChaseNow now;
  now.now = game.level_time;
  now.grounded = ps.ground_entity != gc::kRtcwEntityNone;
  float distance = 0;
  if (follow >= 0) {
    const bool client = follow < kRtcwGameClients;
    const sh::Vec3f dest = client ? to_vec(game.clients[static_cast<size_t>(follow)].origin)
                                  : game.ents[static_cast<size_t>(follow)].r.origin;
    distance = sh::length(dest - origin);
    now.scripted = follow == goto_entity_of(c, cast);
    now.ready = !client || slot_in(game, c, follow);
    now.waits = client;
  }
  now.distance = distance;
  switch (rtcw_cast_chase_step(t, now)) {
    case RtcwChaseStep::kIdle:
      rtcw_cast_idle(t, m, game.level_time, true);
      c.moods[static_cast<size_t>(slot)].enemy = -1;
      return;
    case RtcwChaseStep::kHold:
      rtcw_cast_chase_idle_start(t, m, follow, t.reach);
      rtcw_cast_turned(t, m, game.level_time);
      return;
    case RtcwChaseStep::kMove:
      break;
  }
  RtcwBotWorld& w = c.worlds[static_cast<size_t>(cast.world)];
  if (w.lib != nullptr &&
      !rtcw_campaign_run_straight(game, c, cast, slot, hands_of(game, c, cast, slot),
                                  w.lib->hands[static_cast<size_t>(slot)])) {
    RtcwMoveGoal goal;
    goal.at = game.ents[static_cast<size_t>(follow)].r.origin;
    goal.entity = follow;
    goal.marker = game.sp[static_cast<size_t>(follow)].spawn == kRtcwSpawnAiMarker;
    const RtcwCastMove* of =
        follow > 0 && follow < kRtcwWatchSlots ? &c.moves[static_cast<size_t>(follow)] : nullptr;
    goal.area = rtcw_cast_goal_area(*w.aas, of, game.level_time, goal.at);
    move_over_map(game, c, cast, slot, goal, ear);
  }
  const auto attribute = [&](A a) { return cast.setup.attributes[static_cast<size_t>(a)]; };
  rtcw_cast_chase_slows(
      t, distance, false,
      {attribute(A::kRunningSpeed), attribute(A::kWalkingSpeed), attribute(A::kCrouchingSpeed)});
  step_aside(game, c, cast, slot, ear);
}

// Each joined, awake, living character thinks: unless it queries or is paused, what it does runs
// (a chase), then its script.
void think_casts(RtcwGame& game, RtcwCampaign& c, Host& host) {
  for (int32_t s = 1; s < kRtcwWatchSlots; ++s) {
    const int32_t at = c.cast_in[static_cast<size_t>(s)];
    if (at < 0) continue;
    const RtcwCampaignCast& cast = c.casts[static_cast<size_t>(at)];
    if (cast.setup.inactive || game.clients[static_cast<size_t>(s)].stats[gc::kRtcwStatHealth] <= 0)
      continue;
    rtcw_cast_think_begins(c.thinks[static_cast<size_t>(s)]);
    if (c.minds[static_cast<size_t>(s)].state == gc::RtcwCastState::kQuery ||
        c.moods[static_cast<size_t>(s)].pause_until >= game.level_time)
      continue;
    Ear ear{&host, &c};
    chase(game, c, cast, s, ear);
    if (cast.script < 0) continue;
    RtcwScript& script = c.scripts[static_cast<size_t>(cast.script)].script;
    rtcw_script_frame_begins(script);
    rtcw_script_run(script, game.level_time, host);
  }
}

// Each awake living character turns its view and makes its command for the frame.
void drive_casts(const RtcwGame& game, RtcwCampaign& c, std::span<const RtcwWatchBody> bodies) {
  using A = gc::RtcwCastAttribute;
  c.cast_fresh.fill(false);
  const float think_s = static_cast<float>(game.level_time - game.previous_time) / 1000;
  for (int32_t s = 1; s < kRtcwWatchSlots; ++s) {
    const RtcwWatchBody& b = bodies[static_cast<size_t>(s)];
    if (!b.in_use || b.inactive || b.health <= 0) continue;
    const RtcwCampaignCast& cast = c.casts[static_cast<size_t>(c.cast_in[static_cast<size_t>(s)])];
    const auto attribute = [&](A a) { return cast.setup.attributes[static_cast<size_t>(a)]; };
    const gc::RtcwPlayerState& ps = game.clients[static_cast<size_t>(s)];
    const RtcwWatchMind& mind = c.minds[static_cast<size_t>(s)];
    RtcwCastDrive& d = c.drives[static_cast<size_t>(s)];
    const RtcwCastThink& t = c.thinks[static_cast<size_t>(s)];
    const bool combat = mind.state >= gc::RtcwCastState::kCombat;
    if (t.view_locked) d.ideal = t.lock;
    rtcw_cast_turn_view(d.view, d.ideal, {attribute(A::kYawSpeed), combat, think_s, false});
    ge::gen3::BotLib* lib = c.worlds[static_cast<size_t>(cast.world)].lib.get();
    if (lib != nullptr) {
      d.hands = lib->hands[static_cast<size_t>(s)];
      ge::gen3::bot_hands_reset(lib->hands[static_cast<size_t>(s)]);
    } else {
      ge::gen3::bot_hands_reset(d.hands);
    }
    d.hands.view = d.view;
    d.hands.weapon = ps.weapon;
    if (t.stride == RtcwStride::kCrouch) d.hands.actions |= ge::gen3::botact::kCrouch;
    d.pace.scale = t.pace;
    d.pace.walk = t.stride == RtcwStride::kWalk;
    rtcw_cast_pace(d.pace, d.hands.speed, (d.hands.actions & ge::gen3::botact::kCrouch) != 0,
                   attribute(A::kRunningSpeed), attribute(A::kWalkingSpeed));
    d.hands.speed = d.pace.speed;
    RtcwHandsOf of = hands_of(game, c, cast, s);
    of.walk = d.pace.walk;
    c.cast_commands[static_cast<size_t>(s)] = rtcw_cast_command(d.hands, of);
    c.cast_fresh[static_cast<size_t>(s)] = true;
  }
}

}  // namespace

void rtcw_campaign_start(RtcwGame& game, RtcwCampaign& campaign, const RtcwSpLevel& level,
                         const RtcwScriptFile& entity_file, const RtcwScriptFile& cast_file,
                         const RtcwBotMaps& maps) {
  RtcwCampaign& c = campaign;
  c = RtcwCampaign{};
  const std::array<std::span<const uint8_t>, 2> bytes{maps.small, maps.large};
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
    cast.read = cast_file.read(e.ai_name);
    const bool readable = cast.read.found && cast.read.fault.empty();
    if (readable) block_secrets += cast.read.block.secrets;
    cast.setup = rtcw_cast_setup(e, readable ? &cast.read.block : nullptr);
    cast.world = gc::rtcw_cast_row(cast.setup.character).large ? 1 : 0;
    c.cast_of[static_cast<size_t>(e.number)] = static_cast<int32_t>(c.casts.size() - 1);
    rtcw_cast_queue_add(c.queue, e.number, game.level_time);
  }
  rtcw_mission_count(c.mission, level, block_secrets);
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
  for (RtcwBotWorld& w : c.worlds)
    if (w.lib != nullptr)
      ge::gen3::bot_start_frame(*w.lib, static_cast<float>(game.level_time) / 1000);
  Host host(game, c);
  MoodCalls calls{&game, &c, &host};
  const RtcwMoodHost mood = mood_host(calls);
  std::array<RtcwWatchBody, kRtcwWatchSlots> bodies;
  for (int32_t s = 0; s < kRtcwWatchSlots; ++s)
    bodies[static_cast<size_t>(s)] = watch_body(game, c, s);
  watch(game, c, bodies, mood);
  look_out(game, c, bodies, mood);
  think_casts(game, c, host);
  for (int32_t i = 0; i < c.entity_scripts; ++i) {
    RtcwScript& s = c.scripts[static_cast<size_t>(i)].script;
    rtcw_script_frame_begins(s);
    rtcw_script_run(s, game.level_time, host);
  }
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
  WatchCalls watch{&c, mood_host(calls), game.level_time};
  const RtcwWatchHost seen_host{&watch, &watch_call};
  std::array<RtcwWatchBody, kRtcwWatchSlots> bodies;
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

}  // namespace shooters_edge::server
