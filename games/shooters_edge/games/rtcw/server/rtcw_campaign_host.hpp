// The scripts' host: what each script action of the campaign does to the game
// (rtcw_campaign_frame.hpp steps them). Only the campaign's own files include it.
//
// **The commands it does**: `gotomarker` (rtcw_script_mover.hpp: a brush mover or any
// other entity; beside the script, or held until it arrives), `trigger` (the named cast, the
// player, or the scripted entity gets the event; the trigger holds when it changed its own
// run), `alertentity` (below), `missionsuccess`,
// `missionfailed` and the run's own actions. A cast's `trigger`, `objectivemet`, `missionfailed`,
// `changelevel`, `deny` (the event that asked is denied), `gotomarker`, `walktomarker`,
// `crouchtomarker`, `gotocast` (`runtocast`), `walktocast`, `crouchtocast`, `followcast`,
// `noavoid`, `avoid` and `headlook` too, and the orders about its weapons, its fight and its
// waiting (rtcw_campaign_orders.hpp), its body's clips (rtcw_campaign_anims.hpp) and what makes up
// a scene (rtcw_campaign_scene.hpp, entities' too). Every other command finishes at once and is
// counted in `waiting` until the step that does it lands (cameras, saves).
//
// **`alertentity`** wakes a character that waits asleep: unlinked and unseen until then, it appears
// where it was placed and hears `spawn`, once no one's body stands there (tried again each frame).
// Anything else it names goes into `RtcwCampaign::alerts` for the game to use, with nobody using
// it.
//
// ge:summary Return to Castle Wolfenstein's script host: each level script action over the game
// ge:keywords rtcw script-host gotomarker trigger mission alertentity wake asleep trigger-spawn
// ge:skill shooter
// ge:test tests/rtcw_campaign_frame_test.cpp tests/rtcw_campaign_wake_test.cpp
#pragma once

#include <array>
#include <string>
#include <string_view>
#include <utility>

#include "gen3/space.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_blows.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_frame.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_orders.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_scene.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_think.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_way.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::server {

// Triggers that set off triggers: past this depth the chain is a fault, not a hang.
inline constexpr int kRtcwTriggerDepth = 64;
// A command that did not read at the start (it names what the map lacks).
inline constexpr uint8_t kRtcwUnread = 0xff;

// The scripts' host: the game's half of each action, over the game's state.
class RtcwScriptHost {
 public:
  RtcwScriptHost(RtcwGame& game, RtcwCampaign& campaign) : game_(game), c_(campaign) {}

  // The think's ear, for the orders that ask it.
  void listen(const RtcwCastEar* ear) { ear_ = ear; }

  // Each step a script comes to, a line of `to` each (null: nobody asks).
  void tell_steps(std::string* to) { steps_ = to; }
  void comes_to(const RtcwScript& s, const RtcwScriptAction& a, int32_t time) {
    if (steps_ == nullptr) return;
    steps_->append(std::to_string(time))
        .append(" : (")
        .append(s.name)
        .append(") GScript command: ");
    steps_->append(a.name).append(" ").append(a.text).append("\n");
  }

  // Only till the player is in: the moment a level starts with, and the one it ends with, are
  // played.
  bool held() const { return c_.gathering; }
  bool loading() const { return false; }
  ge::core::Rng& rng() { return c_.rng; }
  void fault(std::string f) { c_.faults.push_back(std::move(f)); }

  bool act(RtcwScript& s, const RtcwScriptAction& a) {
    RtcwCampaignScript& cs = owner(s);
    if (s.kind == RtcwScriptKind::kCast) return cast_act(s, a);
    const int32_t at = cs.first[static_cast<size_t>(s.status.run.event)] + s.status.run.action;
    const RtcwEntityCommand& command = cs.commands[static_cast<size_t>(at)];
    if (command.op == kRtcwUnread) {
      fault(s.name + ": " + a.name + " " + a.text + " cannot run (it names what the map lacks)");
      return true;
    }
    switch (static_cast<RtcwEntityAction>(a.op)) {
      case RtcwEntityAction::kGotoMarker:
        return goto_marker(cs, command);
      case RtcwEntityAction::kTrigger:
        return trigger(s, reached(command.reaches, command.target), command.name);
      case RtcwEntityAction::kAlertEntity:
        alert(c_.number_of[static_cast<size_t>(command.target)]);
        return true;
      case RtcwEntityAction::kMissionSuccess:
        return objective(s, a);
      case RtcwEntityAction::kMissionFailed:
        rtcw_tell_failed(c_.scene, rtcw_mission_failed(c_.mission, a.text, game_.level_time));
        return true;
      default: {
        if (!game_.single() && is_match_order(static_cast<RtcwEntityAction>(a.op))) {
          c_.orders.push_back({static_cast<RtcwEntityAction>(a.op), cs.number, a.words});
          return true;
        }
        bool done = true;
        if (!rtcw_campaign_scene_command(game_, c_, cs, command, done)) ++c_.waiting;
        return done;
      }
    }
  }

  // A move under way goes on: once it arrives its flag clears; a clip beside the script plays.
  void carry_on(RtcwScript& s) {
    if (s.status.flags & kRtcwScriptAnimating) rtcw_campaign_scene_plays_on(game_, owner(s));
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
    send(s, k, params);
    return {found, denied};
  }

  // The character asleep in `slot` woken, its `spawn` sent; while another body stands where it is
  // to appear it is tried again each frame.
  void wake(int32_t slot) {
    const auto at = static_cast<size_t>(slot);
    const int32_t cast = c_.cast_in[at];
    if (cast < 0 || !c_.casts[static_cast<size_t>(cast)].setup.inactive) return;
    c_.waking[at] = !room_for(slot);
    if (c_.waking[at]) return;
    c_.casts[static_cast<size_t>(cast)].setup.inactive = false;
    if (game_.space != nullptr) ge::gen3::space_link(*game_.space, game_.ents[at]);
    cast_event(slot, RtcwCastEvent::kSpawn, "");
  }

  // A backup while moving: the entity stops where it is now.
  void stop_moving(RtcwScript& s) {
    RtcwEnt& e = game_.ents[static_cast<size_t>(owner(s).number)];
    e.s.pos.duration = 0;
    e.s.apos.duration = 0;
    arrive(owner(s).number);
  }

 private:
  static bool is_match_order(RtcwEntityAction op) {
    using Act = RtcwEntityAction;
    return (op >= Act::kMapDescription && op <= Act::kSetRoundTimeLimit) ||
           (op >= Act::kObjectiveShortAxisText && op <= Act::kRemove);
  }
  // An event sent to a script. While the level gathers, the player's runs nothing but its `spawn`:
  // any other event waits at its first action for the level to begin.
  void send(RtcwScript& s, uint8_t kind, std::string_view params) {
    if (c_.gathering && s.player && kind != static_cast<uint8_t>(RtcwCastEvent::kSpawn))
      rtcw_script_enter(s, kind, params, game_.level_time);
    else
      rtcw_script_event(s, kind, params, game_.level_time, *this);
  }

  static sh::Vec3f to_vec(const float v[3]) { return {v[0], v[1], v[2]}; }
  static void to_floats(const sh::Vec3f& v, float out[3]) {
    out[0] = v.x;
    out[1] = v.y;
    out[2] = v.z;
  }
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
    if (depth_ >= kRtcwTriggerDepth) {
      fault(s.name + ": triggers set off triggers more than 64 deep");
      return true;
    }
    const uint8_t kind = t.kind == RtcwScriptKind::kCast
                             ? static_cast<uint8_t>(RtcwCastEvent::kTrigger)
                             : static_cast<uint8_t>(RtcwEntityEvent::kTrigger);
    const int32_t id_before = s.status.run.run_id;
    ++depth_;
    send(t, kind, event);
    --depth_;
    return rtcw_script_trigger_done(s, id_before, &t == &s, t.kind == RtcwScriptKind::kCast);
  }

  bool objective(RtcwScript& s, const RtcwScriptAction& a) {
    bool notice = false;
    std::string bad;
    const bool done = rtcw_mission_objective(c_.mission, a.text, player_alive(), notice, bad);
    if (!bad.empty()) fault(s.name + ": " + a.name + " " + a.text + ": " + bad);
    // The notebook has something new to read: an objective met.
    if (notice) c_.scene.settings.push_back({"cg_yougotmail", "2"});
    return done;
  }

  void change_level(const RtcwChangeLevel& to) {
    RtcwFade fade;
    const RtcwLeave came =
        rtcw_mission_change_level(c_.mission, to, player_alive(), game_.level_time, fade);
    if (came == RtcwLeave::kObjectivesMissing) rtcw_tell_unfinished(c_.scene);
    if (came != RtcwLeave::kLeaving) return;
    if (to.persistent && !to.credits) c_.carried = rtcw_carry(game_.clients[0], to.map);
    rtcw_tell_left(c_.scene, fade);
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
      case RtcwCastAction::kAlertEntity:
        return cast_alert(s, a);
      case RtcwCastAction::kObjectiveMet:
        return objective(s, a);
      case RtcwCastAction::kMissionFailed:
        rtcw_tell_failed(c_.scene, rtcw_mission_failed(c_.mission, a.text, game_.level_time));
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
      case RtcwCastAction::kChangeLevel:
        change_level(rtcw_change_level_read(a.text));
        return true;
      default:
        return order(s, a);
    }
  }

  // Whether no one's body is in the box `slot` is to appear in.
  bool room_for(int32_t slot) const {
    constexpr int kMost = 10;
    if (game_.space == nullptr) return true;
    const RtcwEnt& e = game_.ents[static_cast<size_t>(slot)];
    std::array<int32_t, kMost> met{};
    const int n =
        ge::gen3::space_entities_in_box(*game_.space, game_.ents.data(), e.r.origin + e.r.mins,
                                        e.r.origin + e.r.maxs, met.data(), kMost);
    for (int i = 0; i < n; ++i) {
      const int32_t other = met[static_cast<size_t>(i)];
      if (other != slot && other < kRtcwGameClients &&
          game_.ents[static_cast<size_t>(other)].r.contents == gc::kRtcwBody)
        return false;
    }
    return true;
  }

  // `alertentity`: a character wakes (one that has not joined yet, as it joins); anything else is
  // the game's to use.
  void alert(int32_t number, bool by_cast = false) {
    const int32_t cast = c_.cast_of[static_cast<size_t>(number)];
    if (cast < 0) {
      c_.alerts.push_back({number, by_cast});
      return;
    }
    RtcwCampaignCast& woken = c_.casts[static_cast<size_t>(cast)];
    if (woken.slot >= 0)
      wake(woken.slot);
    else
      woken.setup.inactive = false;
  }

  // A character's: a thing by its target name, else a character by its own.
  bool cast_alert(const RtcwScript& s, const RtcwScriptAction& a) {
    const auto called = [&](std::string_view name) { return ge::gen3::same_text(name, a.text); };
    for (const RtcwCampaignCast& cast : c_.casts) {
      if (!called(cast.target_name)) continue;
      alert(cast.spawner, true);
      return true;
    }
    for (size_t n = 0; n < game_.sp.size(); ++n) {
      if (a.text.empty() || !called(game_.sp[n].target_name)) continue;
      alert(static_cast<int32_t>(n), true);
      return true;
    }
    for (const RtcwCampaignCast& cast : c_.casts) {
      if (a.text.empty() || !called(cast.name)) continue;
      alert(cast.spawner, true);
      return true;
    }
    fault(s.name + ": " + a.name + ": nothing is named " + a.text);
    return true;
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
  std::string* steps_ = nullptr;
  const RtcwCastEar* ear_ = nullptr;
  int depth_ = 0;
};

}  // namespace shooters_edge::server
