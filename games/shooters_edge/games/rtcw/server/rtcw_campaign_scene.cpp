// The campaign's scenes: sounds, marks, manner, gear and entities played (rtcw_campaign_scene.hpp).
//
// ge:summary Return to Castle Wolfenstein's scene orders carried out over the campaign's state
// ge:keywords rtcw level-script playsound music godmode zoom movetype attrib fireattarget teleport
// ge:keywords faceangles playanim halt foundsecret
// ge:skill shooter
// ge:test tests/rtcw_campaign_scene_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_scene.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string_view>

#include "gen3/angles.hpp"
#include "gen3/space.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::server {

namespace {

namespace sh = ge::shooter;
using Act = RtcwCastAction;
using Command = RtcwEntityAction;
using ge::gen3::same_text;
using rtcw_script_detail::read_whole;

sh::Vec3f to_vec(const float v[3]) { return {v[0], v[1], v[2]}; }
void to_floats(sh::Vec3f v, float out[3]) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}

// ---- heard ----

// A music command as a client reads it.
std::string start_track(std::string_view track, int32_t fade_ms) {
  return "mu_start " + std::string(track) + " " + std::to_string(fade_ms);
}
std::string play_track(std::string_view track) { return "mu_play " + std::string(track) + " 0"; }
std::string stop_music(int32_t fade_ms) { return "mu_stop " + std::to_string(fade_ms); }
std::string fade_music(float volume, int32_t fade_ms) {
  std::array<char, 64> text{};
  std::snprintf(text.data(), text.size(), "mu_fade %f %d", static_cast<double>(volume), fade_ms);
  return text.data();
}

void music(const RtcwOrder& o, std::string& fault) {
  const std::vector<std::string>& w = o.action.words;
  const auto act = static_cast<Act>(o.action.op);
  RtcwScene& scene = o.c.scene;
  const size_t needs = act == Act::kMusicStop ? 0 : act == Act::kMusicFade ? 2 : 1;
  if (w.size() < needs) {
    fault = needs == 2 ? "must have a volume and a time" : "must name a track";
    return;
  }
  const auto ms = [&](size_t at) { return at < w.size() ? read_whole(w[at]) : 0; };
  if (act == Act::kMusicStart) scene.words.push_back(start_track(w[0], ms(1)));
  if (act == Act::kMusicPlay) scene.words.push_back(play_track(w[0]));
  if (act == Act::kMusicStop) scene.words.push_back(stop_music(ms(0)));
  if (act == Act::kMusicFade) scene.words.push_back(fade_music(ge::gen3::read_float(w[0]), ms(1)));
  if (act == Act::kMusicQueue) scene.music.push_back(w[0]);
}

// ---- a character ----

struct Body {
  explicit Body(const RtcwOrder& o)
      : at(static_cast<size_t>(o.slot)), ps(o.game.clients[at]), marks(o.c.marks[at]) {}
  size_t at;
  gc::RtcwPlayerState& ps;
  RtcwMarks& marks;
};

RtcwCampaignCast* cast_of(const RtcwOrder& o) {
  const int32_t at = o.c.cast_in[static_cast<size_t>(o.slot)];
  return at < 0 ? nullptr : &o.c.casts[static_cast<size_t>(at)];
}

void speaks(const RtcwOrder& o) {
  o.game.anims.sounds.push_back({o.slot, o.action.text});
  const RtcwCampaignCast* cast = cast_of(o);
  if (cast == nullptr || (cast->setup.flags & gc::kRtcwCastIdleTwo) == 0) return;
  const Body b(o);
  if (o.c.moods[b.at].last_enemy < 0)
    b.ps.entity_flags |= kRtcwFlagStandIdleTwo;
  else
    b.ps.entity_flags &= ~kRtcwFlagStandIdleTwo;
}

// The orders that switch something of a body on or off: true when it was one.
bool switches(const RtcwOrder& o, std::string& fault) {
  const Body b(o);
  bool* mark = nullptr;
  int32_t* bits = nullptr;
  int32_t bit = 0;
  bool inverted = false;
  switch (static_cast<Act>(o.action.op)) {
    case Act::kGodMode:
      mark = &b.marks.unharmed;
      break;
    case Act::kNoTarget:
      mark = &b.marks.not_target;
      break;
    case Act::kKnockBack:
      mark = &b.marks.steady;
      inverted = true;
      break;
    case Act::kZoom:
      mark = &b.marks.zooming;
      b.ps.stats[gc::kRtcwStatKeys] |= 1 << gc::kRtcwKeyBinocs;
      break;
    case Act::kExplicitRouting:
      mark = &b.marks.routed;
      break;
    case Act::kParachute:
      mark = &b.marks.parachute;
      break;
    case Act::kCigarette:
      bits = &b.ps.entity_flags;
      bit = kRtcwFlagSmokes;
      break;
    case Act::kLockPlayer:
      bits = &b.ps.move_flags;
      bit = gc::kRtcwFlagIgnoreInput;
      break;
    default:
      return false;
  }
  const std::string_view said = o.action.words.empty() ? "" : std::string_view(o.action.words[0]);
  const bool on = same_text(said, "on");
  if (!on && !same_text(said, "off")) {
    fault = "must be on or off";
    return true;
  }
  if (mark != nullptr) *mark = on != inverted;
  if (bits != nullptr) *bits = on ? *bits | bit : *bits & ~bit;
  return true;
}

void manner(const RtcwOrder& o, std::string& fault) {
  struct Row {
    std::string_view word;
    RtcwStride stride;
  };
  constexpr std::array<Row, 4> kStrides{{{"walk", RtcwStride::kWalk},
                                         {"crouch", RtcwStride::kCrouch},
                                         {"run", RtcwStride::kOwn},
                                         {"default", RtcwStride::kOwn}}};
  RtcwCastThink& t = o.c.thinks[static_cast<size_t>(o.slot)];
  for (const Row& row : kStrides) {
    if (!same_text(row.word, o.action.text)) continue;
    t.stride = row.stride;
    t.stride_frame = false;
    return;
  }
  fault = "must be walk, run, crouch or default";
}

void mood(const RtcwOrder& o) {
  gc::RtcwCastState& state = o.c.minds[static_cast<size_t>(o.slot)].state;
  if (same_text(o.action.text, "alert")) state = gc::RtcwCastState::kAlert;
  if (same_text(o.action.text, "relaxed")) state = gc::RtcwCastState::kRelaxed;
}

void attribute(const RtcwOrder& o, std::string& fault) {
  const std::vector<std::string>& w = o.action.words;
  if (w.size() < 2) {
    fault = "must name an attribute and its value";
    return;
  }
  RtcwCampaignCast* cast = cast_of(o);
  const int which = rtcw_cast_attribute_of(w[0]);
  if (cast != nullptr && which >= 0)
    cast->setup.attributes[static_cast<size_t>(which)] = ge::gen3::read_float(w[1]);
}

// The entity a thing's target name (a character's, or its own name) is: -1 with `fault`.
int32_t thing(const RtcwOrder& o, std::string_view name, std::string& fault) {
  const int32_t n = name.empty() ? -1 : rtcw_campaign_named(o.game, o.c, name);
  if (n < 0) fault = name.empty() ? "must name something" : "nothing is named " + std::string(name);
  return n;
}

void faces_as(const RtcwOrder& o, std::string& fault) {
  const int32_t n = thing(o, o.action.text, fault);
  if (n >= 0)
    o.c.drives[static_cast<size_t>(o.slot)].ideal = o.game.ents[static_cast<size_t>(n)].r.angles;
}

// Whether its look is on `want`, to whole degrees, `slack` of them let by.
bool looks_along(const gc::RtcwPlayerState& ps, sh::Vec3f want, int32_t slack) {
  constexpr float kHalfTurn = 180, kTurn = 360;
  const auto on = [&](float is, float wanted) {
    float off = is - wanted;
    while (off > kHalfTurn) off -= kTurn;
    while (off < -kHalfTurn) off += kTurn;
    return std::abs(static_cast<int32_t>(off)) <= slack;
  };
  return on(ps.view_angles[0], want.x) && on(ps.view_angles[1], want.y);
}

bool fires_at(const RtcwOrder& o, std::string& fault) {
  constexpr int32_t kStillMs = 500, kNoReloadMs = 1000, kMovingSlack = 25;
  const std::vector<std::string>& w = o.action.words;
  const int32_t n = thing(o, w.empty() ? std::string_view{} : w[0], fault);
  if (n < 0 || cast_of(o) == nullptr) return true;
  const Body b(o);
  const int32_t now = o.game.level_time;
  RtcwArms& arms = o.c.arms[b.at];
  RtcwMood& m = o.c.moods[b.at];
  RtcwFight& f = o.c.fights[b.at];
  if ((o.script.status.flags & kRtcwScriptFirstCall) != 0) arms.last_fired_at = 0;
  if (m.script_hold_fire_until < now) m.script_hold_fire_until = now + kStillMs;
  o.c.holds[b.at].still_until = now + kStillMs;
  o.c.acting[b.at].view_until = 0;
  f.no_reload_until = now + kNoReloadMs;
  const RtcwEnt& e = o.game.ents[static_cast<size_t>(n)];
  const bool moves = sh::length(to_vec(e.s.pos.delta)) != 0;
  sh::Vec3f to = e.r.origin;
  if (moves) {
    float then[3];
    rtcw_path_at(e.s.pos, now, then);
    to = to_vec(then);
  }
  sh::Vec3f way = to - to_vec(b.ps.origin);
  way.z -= static_cast<float>(b.ps.view_height);
  sh::normalize(way);
  const sh::Vec3f want = o.c.drives[b.at].ideal = ge::gen3::to_angles(way);
  if (!looks_along(b.ps, want, moves ? kMovingSlack : 0)) return false;
  f.attacks = true;
  if (arms.last_fired_at == 0) return false;
  return w.size() < 2 || o.script.status.run.changed_ms + read_whole(w[1]) < now;
}

// `sethealth`, `setarmor`, `givearmor`, `giveinventory`, `suggestweapon`, `catchfire`.
void gear(const RtcwOrder& o, std::string& fault) {
  constexpr int32_t kArmourMost = 100, kBurnsMs = 99999, kSuggestEvent = 45;
  const Body b(o);
  const auto act = static_cast<Act>(o.action.op);
  if (act == Act::kCatchFire) {
    o.game.ents[b.at].s.fire_end = o.game.level_time + kBurnsMs;
    b.ps.fire_start = o.game.level_time;
    return;
  }
  if (o.action.text.empty()) {
    fault = "must be told what";
    return;
  }
  if (act == Act::kSetHealth) b.ps.stats[gc::kRtcwStatHealth] = read_whole(o.action.text);
  if (act == Act::kSetArmor) b.ps.stats[gc::kRtcwStatArmor] += read_whole(o.action.text);
  if (act == Act::kSetHealth || act == Act::kSetArmor) return;
  const int32_t row = gc::rtcw_sp_find_item_by_name(o.action.text);
  if (row <= 0) {
    fault = "no item is named " + o.action.text;
    return;
  }
  const gc::RtcwSpItem& item = gc::rtcw_sp_items()[static_cast<size_t>(row)];
  int32_t& armour = b.ps.stats[gc::kRtcwStatArmor];
  if (act == Act::kGiveArmor && item.kind == gc::kRtcwItemArmor)
    armour = std::min(armour + item.quantity, kArmourMost);
  if (act == Act::kGiveInventory && item.kind == gc::kRtcwItemKey)
    b.ps.stats[gc::kRtcwStatKeys] |= 1 << item.tag;
  if (act == Act::kSuggestWeapon) gc::rtcw_add_event(b.ps, kSuggestEvent, item.tag);
}

// Whoever stands where the body in `slot` now is, killed.
void crushes(const RtcwOrder& o) {
  constexpr int32_t kAll = 100000;
  constexpr size_t kMost = 16;
  if (o.game.space == nullptr) return;
  const RtcwEnt& e = o.game.ents[static_cast<size_t>(o.slot)];
  std::array<int32_t, kMost> met{};
  const int n =
      ge::gen3::space_entities_in_box(*o.game.space, o.game.ents.data(), e.r.origin + e.r.mins,
                                      e.r.origin + e.r.maxs, met.data(), static_cast<int>(kMost));
  for (int i = 0; i < n; ++i) {
    const int32_t other = met[static_cast<size_t>(i)];
    if (other == o.slot || other >= kRtcwGameClients) continue;
    RtcwStrike s;
    s.slot = o.slot;
    s.target = other;
    s.damage = kAll;
    s.cause = gc::kRtcwDeathTelefrag;
    s.at = e.r.origin;
    o.c.strikes.push_back(s);
  }
}

void teleports(const RtcwOrder& o, std::string& fault) {
  constexpr int32_t kJumped = 0x4;  // the entity flag that says: do not draw it on its way
  int32_t to = -1;
  for (size_t n = kRtcwGameClients; n < o.game.sp.size() && to < 0; ++n)
    if (!o.action.text.empty() && same_text(o.game.sp[n].target_name, o.action.text))
      to = static_cast<int32_t>(n);
  if (to < 0) {
    fault = "no place is named " + o.action.text;
    return;
  }
  const Body b(o);
  const RtcwEnt& place = o.game.ents[static_cast<size_t>(to)];
  RtcwEnt& e = o.game.ents[b.at];
  e.r.origin = place.r.origin + sh::Vec3f{0, 0, 1};
  to_floats(e.r.origin, b.ps.origin);
  b.ps.entity_flags ^= kJumped;
  to_floats(place.r.angles, b.ps.view_angles);
  for (int i = 0; i < 3; ++i)
    b.ps.delta_angles[i] =
        (gc::rtcw_angle_to_short(b.ps.view_angles[i]) - o.c.cast_commands[b.at].angles[i]) & 0xffff;
  o.c.drives[b.at].view = place.r.angles;
  crushes(o);
  if (o.game.space != nullptr && e.r.linked) ge::gen3::space_link(*o.game.space, e);
}

void pushes(const RtcwOrder& o, std::string& fault) {
  constexpr float kPush = 200;
  const int32_t other = rtcw_campaign_cast_named(o.game, o.c, o.action.text);
  if (other < 0) {
    fault = "no character is named " + o.action.text;
    return;
  }
  gc::RtcwPlayerState& ps = o.game.clients[static_cast<size_t>(other)];
  sh::Vec3f way = o.game.ents[static_cast<size_t>(other)].r.origin - to_vec(Body(o).ps.origin);
  sh::normalize(way);
  const auto axes = sh::angle_vectors(ge::gen3::to_angles(way));
  to_floats(to_vec(ps.velocity) + (axes.forward + axes.right) * kPush, ps.velocity);
}

// ---- the level ----

void setting(const RtcwOrder& o, std::string& fault) {
  const std::vector<std::string>& w = o.action.words;
  if (w.size() < 2) fault = "must name a setting and its value";
  // the objectives' own is the mission's to set
  if (w.size() < 2 || w[0] == "objective") return;
  o.c.scene.settings.push_back({w[0], w[1]});
}

void secret(RtcwCampaign& c) {
  ++c.mission.secrets_found;
  c.scene.words.emplace_back("cp secretarea");
  c.scene.stats = true;
}

// A camera sent to the player's client, or called back (rtcw_game_camera.hpp).
std::string start_camera(std::string_view name, bool black) {
  return "startCam " + std::string(name) + (black ? " 1" : " 0");
}

void camera(const RtcwOrder& o, std::string& fault) {
  if (o.action.words.empty()) {
    fault = "must name a camera";
    return;
  }
  const bool black = static_cast<Act>(o.action.op) == Act::kStartCamBlack;
  o.c.scene.words.push_back(start_camera(o.action.words[0], black));
}

// ---- an entity ----

// The first frame of the command the script stands at.
bool starts(const RtcwGame& game, const RtcwCampaignScript& cs) {
  return cs.script.status.run.changed_ms == game.level_time;
}

void rests(gc::RtcwTrajectory& path, const float at[3], int32_t now) {
  path = {};
  path.kind = gc::kRtcwTrStationary;
  path.time = now;
  std::copy_n(at, 3, path.base);
}

bool turns(RtcwGame& game, const RtcwCampaignScript& cs, const RtcwEntityCommand& command) {
  RtcwEnt& e = game.ents[static_cast<size_t>(cs.number)];
  gc::RtcwTrajectory& path = e.s.apos;
  const int32_t now = game.level_time;
  float at[3];
  if (starts(game, cs)) {
    const bool as_move = (command.flags & kRtcwCommandMoveTime) != 0;
    to_floats(e.r.angles, at);
    path = rtcw_entity_turn(at, command.angles, as_move ? e.s.pos.duration : command.ms, now,
                            command.flags);
    return false;
  }
  const int32_t over = path.time + path.duration;
  rtcw_path_at(path, std::min(now, over), at);
  e.r.angles = to_vec(at);
  if (over > now) return false;
  rests(path, at, now);
  return true;
}

bool halts(RtcwGame& game, RtcwCampaignScript& cs) {
  if (!starts(game, cs)) return true;
  RtcwEnt& e = game.ents[static_cast<size_t>(cs.number)];
  cs.script.status.flags &= ~kRtcwScriptMoving;
  const auto stop = [&](gc::RtcwTrajectory& path, sh::Vec3f& place) {
    float at[3];
    to_floats(place, at);
    if (path.kind != gc::kRtcwTrStationary) rtcw_path_at(path, game.level_time, at);
    place = to_vec(at);
    rests(path, at, game.level_time);
  };
  stop(e.s.apos, e.r.angles);
  stop(e.s.pos, e.r.origin);
  return false;
}

// The clip of `command` for the frame: whether the command is over.
bool plays(RtcwGame& game, const RtcwCampaignScript& cs, const RtcwEntityCommand& command) {
  constexpr int32_t kAnimates = 0x20000000;  // the entity flag that has a client blend its frames
  gc::RtcwEntityState& s = game.ents[static_cast<size_t>(cs.number)].s;
  const bool moving = game.level_time < s.pos.time + s.pos.duration;
  const RtcwEntityAnim a =
      rtcw_entity_anim(command, game.level_time - cs.script.status.run.changed_ms, moving);
  if (a.frame < 0) return true;
  s.frame = a.frame;
  s.flags = a.animate ? s.flags | kAnimates : s.flags & ~kAnimates;
  return a.over;
}

bool entity_plays(RtcwGame& game, RtcwCampaignScript& cs, const RtcwEntityCommand& command) {
  uint32_t& flags = cs.script.status.flags;
  if (starts(game, cs)) flags &= ~kRtcwScriptAnimating;
  if ((command.flags & kRtcwCommandForever) != 0) {
    flags |= kRtcwScriptAnimating;
    cs.plays_on = static_cast<int32_t>(&command - cs.commands.data());
  }
  return plays(game, cs, command);
}

void entity_music(RtcwScene& scene, const RtcwEntityCommand& c) {
  const auto op = static_cast<Command>(c.op);
  if (op == Command::kMusicStart) scene.words.push_back(start_track(c.name, c.ms));
  if (op == Command::kMusicPlay) scene.words.push_back(play_track(c.name));
  if (op == Command::kMusicStop) scene.words.push_back(stop_music(c.ms));
  if (op == Command::kMusicFade) scene.words.push_back(fade_music(c.speed, c.ms));
  if (op == Command::kMusicQueue) scene.music.push_back(c.name);
}

// The orders that are done as soon as they are given, each with who does it.
using Does = void (*)(const RtcwOrder& o, std::string& fault);
struct AtOnce {
  Does does;
  Act act;
};

void nothing(const RtcwOrder&, std::string&) {}

constexpr AtOnce kAtOnce[] = {
    {[](const RtcwOrder& o, std::string&) { speaks(o); }, Act::kPlaySound},
    {[](const RtcwOrder& o, std::string&) { mood(o); }, Act::kStateType},
    {[](const RtcwOrder& o, std::string&) { secret(o.c); }, Act::kFoundSecret},
    {[](const RtcwOrder& o, std::string&) { o.c.mission.needed = read_whole(o.action.text); },
     Act::kObjectivesNeeded},
    {music, Act::kMusicStart},
    {music, Act::kMusicPlay},
    {music, Act::kMusicStop},
    {music, Act::kMusicFade},
    {music, Act::kMusicQueue},
    {manner, Act::kMoveType},
    {attribute, Act::kAttrib},
    {faces_as, Act::kFaceTargetAngles},
    {gear, Act::kSetHealth},
    {gear, Act::kSetArmor},
    {gear, Act::kGiveArmor},
    {gear, Act::kGiveInventory},
    {gear, Act::kSuggestWeapon},
    {gear, Act::kCatchFire},
    {teleports, Act::kTeleport},
    {pushes, Act::kPushAway},
    {setting, Act::kCvar},
    {camera, Act::kStartCam},
    {camera, Act::kStartCamBlack},
    {[](const RtcwOrder& o, std::string&) { o.c.scene.words.emplace_back("stopCam"); },
     Act::kStopCam},
    {nothing, Act::kPrint},
    {nothing, Act::kAbortIfLoadGame},
};

}  // namespace

bool rtcw_campaign_scene_order(const RtcwOrder& o, bool& done, std::string& fault) {
  done = true;
  if (switches(o, fault)) return true;
  const auto act = static_cast<Act>(o.action.op);
  if (act == Act::kFireAtTarget) {
    done = fires_at(o, fault);
    return true;
  }
  for (const AtOnce& row : kAtOnce) {
    if (row.act != act) continue;
    row.does(o, fault);
    return true;
  }
  return false;
}

bool rtcw_campaign_scene_command(RtcwGame& game, RtcwCampaign& c, RtcwCampaignScript& cs,
                                 const RtcwEntityCommand& command, bool& done) {
  done = true;
  switch (static_cast<Command>(command.op)) {
    case Command::kPlaySound:
      if ((command.flags & kRtcwCommandLooping) != 0)
        c.scene.loops.push_back({cs.number, command.name});
      else
        game.anims.sounds.push_back({cs.number, command.name});
      return true;
    case Command::kStopSound:
      c.scene.loops.push_back({cs.number, ""});
      return true;
    case Command::kMusicStart:
    case Command::kMusicPlay:
    case Command::kMusicStop:
    case Command::kMusicFade:
    case Command::kMusicQueue:
      entity_music(c.scene, command);
      return true;
    case Command::kFaceAngles:
      done = turns(game, cs, command);
      return true;
    case Command::kPlayAnim:
      done = entity_plays(game, cs, command);
      return true;
    case Command::kHalt:
      done = halts(game, cs);
      return true;
    case Command::kSetHealth:
      game.sp[static_cast<size_t>(cs.number)].health = command.health;
      return true;
    case Command::kStartCam:
      c.scene.words.push_back(start_camera(command.name, false));
      return true;
    case Command::kAttachToTag:
      c.scene.hangings.push_back(
          {cs.number, c.number_of[static_cast<size_t>(command.target)], command.name});
      return true;
    case Command::kPrint:
      return true;
    default:
      return false;
  }
}

void rtcw_campaign_scene_plays_on(RtcwGame& game, const RtcwCampaignScript& cs) {
  if (cs.plays_on >= 0) plays(game, cs, cs.commands[static_cast<size_t>(cs.plays_on)]);
}

}  // namespace shooters_edge::server
