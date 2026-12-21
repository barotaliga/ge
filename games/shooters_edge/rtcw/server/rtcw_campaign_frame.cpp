// Return to Castle Wolfenstein's campaign step over the game (rtcw_campaign_frame.hpp).
//
// ge:summary Return to Castle Wolfenstein's campaign step: the scripts' host over the game state
// ge:keywords rtcw campaign-frame script-host gotomarker trigger mission
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp
#include "shooters_edge/rtcw/server/rtcw_campaign_frame.hpp"

#include "gen3/text.hpp"
#include "shooters_edge/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"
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
    return c_.script_of[static_cast<size_t>(c_.number_of[static_cast<size_t>(target)])];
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

 private:
  RtcwGame& game_;
  RtcwCampaign& c_;
  int depth_ = 0;
};

}  // namespace

void rtcw_campaign_start(RtcwGame& game, RtcwCampaign& campaign, const RtcwSpLevel& level,
                         const RtcwScriptFile& entity_file, const RtcwScriptFile& cast_file) {
  RtcwCampaign& c = campaign;
  c = RtcwCampaign{};
  c.script_of.assign(game.ents.size(), -1);
  c.number_of.reserve(level.entities.size());
  for (const RtcwSpEntity& e : level.entities) c.number_of.push_back(e.number);
  int32_t block_secrets = 0;
  const auto add = [&](RtcwScriptKind kind, const std::string& name, int32_t number,
                       const RtcwScriptRead& read) {
    if (!read.fault.empty()) c.faults.push_back(read.fault);
    if (!read.found || !read.fault.empty() || number < 0) return;
    block_secrets += read.block.secrets;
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
          if (!rtcw_entity_command_read(a, level, command, fault)) command.op = kUnread;
        }
      }
    }
    c.script_of[static_cast<size_t>(number)] = static_cast<int32_t>(c.scripts.size() - 1);
  };
  for (const RtcwSpEntity& e : level.entities) {
    if (e.scripted)
      add(RtcwScriptKind::kEntity, e.script_name, e.number, entity_file.read(e.script_name));
  }
  c.entity_scripts = static_cast<int32_t>(c.scripts.size());
  add(RtcwScriptKind::kCast, "player", 0, cast_file.read("player"));
  for (const RtcwSpEntity& e : level.entities) {
    if (gc::rtcw_cast_for_class(e.class_name) == gc::RtcwCastCharacter::kNone) continue;
    add(RtcwScriptKind::kCast, e.ai_name, e.number, cast_file.read(e.ai_name));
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
  Host host(game, c);
  for (int32_t i = 0; i < c.entity_scripts; ++i) {
    RtcwScript& s = c.scripts[static_cast<size_t>(i)].script;
    rtcw_script_frame_begins(s);
    rtcw_script_run(s, game.level_time, host);
  }
}

}  // namespace shooters_edge::server
