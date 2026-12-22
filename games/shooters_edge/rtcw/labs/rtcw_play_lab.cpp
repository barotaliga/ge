// A campaign level played through by the tester (rtcw/server/rtcw_tester.hpp): in the player's
// slot, by commands alone, from the level's start to the exit its script leads to, its scene cut
// short as a person would. He saves in quiet moments and, when he dies, goes on from a save. The
// same level and skill play the same way every time, and `kGoldens` holds him to it.
//
// ge:summary Lab: a Return to Castle Wolfenstein campaign level played through by a bot
// ge:keywords lab rtcw campaign playthrough tester escape1 changelevel objectives golden
// ge:skill shooter labs bots
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "lab/lab.hpp"
#include "save/xxh64.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/rtcw/server/rtcw_passage.hpp"
#include "shooters_edge/rtcw/server/rtcw_save.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

namespace {

namespace br = ge::brush;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sv = shooters_edge::server;

constexpr int32_t kStep = 50, kStart = 1000, kWaysMs = 1000, kSayMs = 1000;
constexpr float kBeside = 40;
constexpr int32_t kStuckMs = 240'000;  // at one step: he is not getting on

// The levels played through, each by the number its trail comes to: the packs are the player's own,
// so no committed digest can hold them.
struct Golden {
  std::string_view map;
  int32_t skill;
  uint64_t trail;
};
constexpr std::array<Golden, 8> kGoldens = {{
    {"escape1", 0, 0xabe46f7534500a3e},
    {"escape1", 1, 0xfadf1544b4ce1b97},
    {"escape1", 2, 0xf354fe055123652b},
    {"escape1", 3, 0x03a7833982d99063},
    {"escape2", 0, 0x569f982fdd555ad5},
    {"escape2", 1, 0x2254fc14d4e58d88},
    {"escape2", 2, 0x046a128ca7163085},
    {"escape2", 3, 0x01df431077edbf64},
}};

// What a person comes to a level with that arms nobody itself: what the last level before it that
// does gives its player, by that level's own script.
struct Arm {
  int32_t weapon, shots, clip;
};
constexpr std::array<Arm, 14> kFromMissionFour = {{
    {gc::kRtcwWeaponKnife, 0, 0},
    {gc::kRtcwWeaponLuger, 200, 8},
    {gc::kRtcwWeaponSilencer, 200, 8},
    {gc::kRtcwWeaponColt, 120, 8},
    {gc::kRtcwWeaponThompson, 120, 30},
    {gc::kRtcwWeaponMp40, 200, 32},
    {gc::kRtcwWeaponSten, 200, 32},
    {gc::kRtcwWeaponMauser, 60, 10},
    {gc::kRtcwWeaponSniperrifle, 60, 10},
    {gc::kRtcwWeaponGarand, 10, 5},
    {gc::kRtcwWeaponSnooperscope, 10, 5},
    {gc::kRtcwWeaponFg42, 60, 20},
    {gc::kRtcwWeaponFg42scope, 60, 20},
    {gc::kRtcwWeaponGrenadeLauncher, 5, 5},
}};
constexpr std::array<Arm, 13> kFromMissionFive = {{
    {gc::kRtcwWeaponKnife, 0, 0},
    {gc::kRtcwWeaponLuger, 200, 8},
    {gc::kRtcwWeaponColt, 200, 8},
    {gc::kRtcwWeaponThompson, 200, 30},
    {gc::kRtcwWeaponMp40, 200, 32},
    {gc::kRtcwWeaponSten, 200, 32},
    {gc::kRtcwWeaponMauser, 150, 10},
    {gc::kRtcwWeaponSniperrifle, 150, 10},
    {gc::kRtcwWeaponFg42, 150, 20},
    {gc::kRtcwWeaponFg42scope, 150, 20},
    {gc::kRtcwWeaponFlamethrower, 60, 60},
    {gc::kRtcwWeaponVenom, 200, 200},
    {gc::kRtcwWeaponGrenadeLauncher, 8, 8},
}};
struct Comes {
  std::string_view map;
  std::span<const Arm> arms;
  int32_t armor;
};
constexpr std::array<Comes, 5> kComesArmed = {{{"factory", kFromMissionFour, 100},
                                               {"trainyard", kFromMissionFour, 100},
                                               {"swf", kFromMissionFour, 100},
                                               {"xlabs", kFromMissionFive, 50},
                                               {"boss2", kFromMissionFive, 50}}};

void arm(sv::RtcwRulesSettings& set, std::string_view map) {
  for (const Comes& c : kComesArmed) {
    if (c.map != map) continue;
    gc::RtcwPlayerState ps;
    for (const Arm& arm : c.arms) {
      ps.weapons[size_t(arm.weapon / 32)] |= 1 << (arm.weapon % 32);
      ps.ammo[size_t(gc::rtcw_sp_ammo_slot(arm.weapon))] = arm.shots;
      ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(arm.weapon))] = arm.clip;
    }
    ps.weapon = gc::kRtcwWeaponThompson;
    ps.stats[gc::kRtcwStatHealth] = ps.stats[gc::kRtcwStatMaxHealth] = 100;
    ps.stats[gc::kRtcwStatArmor] = c.armor;
    set.carried = sv::rtcw_carry(ps, map);
  }
}

// Each door that has come to rest since the last call, for a trace of the run.
void say_doors(const sv::RtcwGameRules& r, std::vector<sv::RtcwDoorState>& was) {
  constexpr std::array<const char*, 4> kStates = {"shut", "opening", "open", "shutting"};
  const size_t count = r.door_parts.parts.size();
  if (was.size() != count) was.assign(count, sv::RtcwDoorState::kShut);
  for (size_t i = 0; i < count; ++i) {
    const sv::RtcwDoorPart& d = r.door_parts.parts[i];
    if (d.state == was[i]) continue;
    was[i] = d.state;
    std::printf("%6d door %d %s %s yaw %.0f\n", r.game.level_time, d.entity, d.name.c_str(),
                kStates[size_t(d.state)], double(r.game.ents[size_t(d.entity)].r.angles.y));
  }
}

// Where the player can get to from where he is, everything that opens being open: each trigger of
// his the level has, near or shut off, and what shuts off a way. For writing a level's plan.
void say_ways(sv::RtcwGameRules& r) {
  sv::RtcwWays ways;
  for (const sv::RtcwSpEntity& e : r.game.sp) {
    if (e.number < 0) continue;
    const bool trigger = e.class_name == "ai_trigger";
    const bool user = e.class_name == "func_invisible_user" || e.class_name == "func_button";
    if (!trigger && !user && !e.class_name.starts_with("func_door")) continue;
    const sv::RtcwShared& box = r.game.ents[size_t(e.number)].r;
    // A switch is pressed from beside it.
    const float by = user ? kBeside : 0;
    const sv::sh::Vec3f beside{by, by, by};
    const auto way = sv::rtcw_way_find(r, ways, 0, box.absmin - beside, box.absmax + beside);
    std::printf("%s %4zu %4d %-20s name %s target %s at %.0f %.0f %.0f\n",
                way.empty() ? "no way" : "way   ", way.size(), e.number, e.class_name.c_str(),
                e.target_name.c_str(), e.target.c_str(), double(box.absmin.x + box.absmax.x) / 2,
                double(box.absmin.y + box.absmax.y) / 2, double(box.absmin.z));
  }
  for (int32_t i = 1; i < sv::kRtcwGameClients; ++i) {
    const int32_t cast = r.campaign.cast_in[size_t(i)];
    if (cast < 0 || r.game.clients[size_t(i)].stats[gc::kRtcwStatHealth] <= 0) continue;
    const sv::RtcwShared& box = r.game.ents[size_t(i)].r;
    const auto way = sv::rtcw_way_find(r, ways, 0, box.absmin, box.absmax);
    const sv::RtcwCampaignCast& c = r.campaign.casts[size_t(cast)];
    std::printf("%s %4zu %4d %s %s team %d at %.0f %.0f %.0f\n", way.empty() ? "no way" : "way   ",
                way.size(), i, c.name.c_str(), box.linked ? "awake" : "asleep", c.setup.team,
                double(box.origin.x), double(box.origin.y), double(box.origin.z));
  }
  std::printf("%d places felt out\n", ways.felt);
  for (const auto& [entity, at] : ways.stops)
    std::printf("stopped by %d %s %s at %.0f %.0f %.0f\n", entity,
                r.game.sp[size_t(entity)].class_name.c_str(),
                r.game.sp[size_t(entity)].target_name.c_str(), double(at.x), double(at.y),
                double(at.z));
}

// The level under way, and the bot in it.
struct Play {
  std::unique_ptr<sv::RtcwGameRules> rules;
  sv::RtcwTester tester;
};

// What a level is started from.
struct Level {
  content::SearchPath files;  // the rules read from it as they go
  std::string name;
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  sv::RtcwRulesSettings set;
};

bool start(const Level& level, Play& p, std::string& error) {
  p.rules = std::make_unique<sv::RtcwGameRules>();
  p.rules->set = level.set;
  if (sv::rtcw_rules_start(*p.rules, level.map.entity_text, sv::rtcw_brush_collide(*level.tracer),
                           kStart, 1))
    return true;
  error = p.rules->fault;
  return false;
}

// The saves he makes on his way, as a person does: in a quiet moment, in fair health, and loaded
// when he dies. One that he dies from `kTriesOfOne` times is behind him, and he goes further back.
class Saves {
 public:
  int loads = 0;

  void keep(const Play& p) {
    const sv::RtcwGameRules& r = *p.rules;
    const int32_t now = r.game.level_time;
    const int32_t health = r.game.clients[0].stats[gc::kRtcwStatHealth];
    if (kept_.empty()) last_ = now - kSaveEveryMs;  // the first as soon as the level is under way
    if (now - last_ < kSaveEveryMs || now - p.tester.quiet_since < kSaveQuietMs) return;
    if (health < kSaveHealth && now - last_ < kSaveHurtMs) return;
    Kept kept;
    std::string why;
    if (!sv::rtcw_save(r, 1, kept.bytes, why)) return;
    kept.tester = p.tester;
    kept_.push_back(std::move(kept));
    last_ = now;
  }

  // The last save he can still go on from, in `p`: at the last the level's start, however often he
  // has been back there. False when there is none, or `error`.
  bool load(const Level& level, Play& p, std::string& error) {
    while (kept_.size() > 1 && kept_.back().tries >= kTriesOfOne) kept_.pop_back();
    if (kept_.empty()) return false;
    Kept& kept = kept_.back();
    if (!start(level, p, error) || !sv::rtcw_load(*p.rules, kept.bytes, "the bot's save", error))
      return false;
    sv::rtcw_rules_resume(*p.rules, 0);
    p.tester = kept.tester;
    ++loads;
    // He does not do the same again: he takes his time by another moment.
    p.tester.waits_until = p.rules->game.level_time + ++kept.tries * kSecondThoughtMs;
    last_ = p.rules->game.level_time;
    return true;
  }

 private:
  static constexpr int32_t kSaveEveryMs = 10'000, kSaveQuietMs = 1500, kSaveHurtMs = 60'000;
  static constexpr int32_t kSaveHealth = 50, kSecondThoughtMs = 350;
  static constexpr int kTriesOfOne = 4;
  struct Kept {
    std::vector<uint8_t> bytes;
    sv::RtcwTester tester;
    int tries = 0;
  };
  std::vector<Kept> kept_;
  int32_t last_ = 0;
};

// The level is behind him: on to the next, or to the game's end.
bool leaves(const sv::RtcwGameRules& r) {
  return r.campaign.leave == sv::RtcwLeaveNow::kNextMap ||
         r.campaign.leave == sv::RtcwLeaveNow::kCredits;
}

// A line on where he is and what he is about; `step` the last said.
void say_place(const Play& p, size_t& step) {
  const sv::RtcwGameRules& r = *p.rules;
  const sv::RtcwTester& t = p.tester;
  const int32_t now = r.game.level_time;
  if (now % kSayMs != 0 && step == t.step) return;
  step = t.step;
  const gc::RtcwPlayerState& ps = r.game.clients[0];
  std::printf(
      "%6d step %zu %s at %.0f %.0f %.0f health %d gun %d enemy %d hunted %d tries %d wants %d "
      "barred %d way %zu/%zu\n",
      now, t.step, t.step < t.plan.size() ? std::string(t.plan[t.step].name).c_str() : "-",
      double(ps.origin[0]), double(ps.origin[1]), double(ps.origin[2]),
      ps.stats[gc::kRtcwStatHealth], ps.weapon, t.enemy, t.hunted, t.tries, t.wants, t.barred,
      t.way_at, t.way.size());
  if (t.hunted < 0) return;
  const sv::sh::Vec3f prey = r.game.ents[size_t(t.hunted)].r.origin;
  std::printf("%6d hunts %d at %.0f %.0f %.0f\n", now, t.hunted, double(prey.x), double(prey.y),
              double(prey.z));
}

void say_command(const Play& p, const gc::RtcwCommand& cmd) {
  const sv::RtcwTester& t = p.tester;
  const gc::RtcwPlayerState& ps = p.rules->game.clients[0];
  const sv::RtcwWayPoint to = t.way_at < t.way.size() ? t.way[t.way_at] : sv::RtcwWayPoint{};
  std::printf(
      "%6d at %.0f %.0f %.0f to %.0f %.0f %.0f gait %d keys %d %d %d on %d view %.0f "
      "speed %.0f %.0f %.0f flags %x for %d\n",
      p.rules->game.level_time, double(ps.origin[0]), double(ps.origin[1]), double(ps.origin[2]),
      double(to.at.x), double(to.at.y), double(to.at.z), int(to.gait), int(cmd.forward_move),
      int(cmd.right_move), int(cmd.up_move), ps.ground_entity, double(t.view.y),
      double(ps.velocity[0]), double(ps.velocity[1]), double(ps.velocity[2]),
      static_cast<unsigned>(ps.move_flags), ps.move_time);
}

bool read_level(gl::Lab& lab, Level& level) {
  std::string error;
  if (!shooters_edge::labs::rtcw_lab_files(lab.arg("content"), false, level.files, error)) {
    lab.fail("rtcw-play: " + error, "next: point --content at the folder that holds main/");
    return false;
  }
  level.name = lab.arg("map");
  std::vector<uint8_t> store;
  const auto bytes = content::find_file(level.files, "maps/" + level.name + ".bsp", store);
  if (bytes.empty() || !br::read_bsp(bytes, &level.map, &error)) {
    lab.fail("rtcw-play: no map " + level.name + " " + error, "next: name a map of the packs");
    return false;
  }
  level.tracer = std::make_unique<br::BrushTracer>(level.map);
  level.set.max_clients = 8;
  level.set.skill = std::stoi(lab.arg("skill"));
  shooters_edge::labs::rtcw_lab_campaign(level.files, level.name, level.set);
  arm(level.set, level.name);
  return true;
}

void run(gl::Lab& lab) {
  if (lab.arg("content").empty()) {
    lab.note("rtcw-play: no --content, so there is no level to play");
    return;
  }
  Level level;
  Play p;
  std::string error;
  if (!read_level(lab, level)) return;
  if (!start(level, p, error)) {
    lab.fail("rtcw-play: " + error, "next: ge test rtcw_serve_test");
    return;
  }
  sv::rtcw_rules_connect(*p.rules, 0, "\\name\\BJ\\cg_autoactivate\\1", true);
  sv::rtcw_rules_begin(*p.rules, 0);
  int32_t now = kStart;
  if (std::stoi(lab.arg("ways")) != 0) {
    while (now < kStart + kWaysMs) sv::rtcw_rules_frame(*p.rules, now += kStep);
    say_ways(*p.rules);
    return;
  }
  p.tester.plan = sv::rtcw_tester_plan(level.name);
  const int32_t talks = std::stoi(lab.arg("trace"));
  const int32_t end = kStart + std::stoi(lab.arg("seconds")) * 1000;
  const int most_loads = std::stoi(lab.arg("loads"));
  Saves saves;
  size_t said = 0;
  uint64_t trail = 0;  // every place he was at, in one number
  std::vector<sv::RtcwDoorState> doors;
  while (now < end && !leaves(*p.rules) && p.tester.fault.empty()) {
    sv::RtcwGameRules& r = *p.rules;
    sv::rtcw_rules_frame(r, now += kStep);
    sv::rtcw_tester_hears(r, p.tester, 0);
    if (talks > 0) say_doors(r, doors);
    const gc::RtcwPlayerState& ps = r.game.clients[0];
    const gc::RtcwCommand cmd = sv::rtcw_tester_think(r, p.tester, 0);
    if (talks > 0) say_place(p, said);
    if (talks > 1) say_command(p, cmd);
    sv::rtcw_rules_move(r, 0, cmd);
    trail = ge::save::xxh64(ps.origin, sizeof ps.origin, trail);
    // A mission failed sends a player back to his save as his death does.
    const bool failed = r.campaign.leave == sv::RtcwLeaveNow::kRestart;
    if (failed || ps.stats[gc::kRtcwStatHealth] <= 0) {
      if (saves.loads == most_loads || !saves.load(level, p, error)) break;
      now = p.rules->game.level_time;
      if (talks > 0) std::printf("%6d %s, and back at his save\n", now, failed ? "failed" : "dead");
      continue;
    }
    saves.keep(p);
    if (now - p.tester.step_since > kStuckMs) {
      lab.fail("rtcw-play: he stays at step " + std::to_string(p.tester.step) + " of " + level.name,
               "next: --trace=1 says where he is and what he can get to from there");
      if (talks > 0) say_ways(r);
      break;
    }
  }
  const sv::RtcwGameRules& r = *p.rules;
  lab.metric("steps", double(p.tester.step), "count");
  lab.metric("time", now - kStart, "ms");
  lab.metric("loads", saves.loads, "count");
  lab.metric("health", r.game.clients[0].stats[gc::kRtcwStatHealth], "points");
  lab.metric("objectives", std::popcount(r.campaign.mission.met), "count");
  lab.metric("left", leaves(r) ? 1 : 0, "count");
  std::array<char, 17> text{};
  std::snprintf(text.data(), text.size(), "%016llx", static_cast<unsigned long long>(trail));
  lab.note("trail " + std::string(text.data()));
  if (!error.empty()) lab.fail("rtcw-play: " + error, "next: ge test rtcw_save_test");
  if (!p.tester.fault.empty())
    lab.fail("rtcw-play: " + p.tester.fault,
             "next: mend the level's plan in its rtcw_tester_plans_*.cpp");
  for (const Golden& g : kGoldens)
    if (g.map == level.name && g.skill == level.set.skill && now < end && g.trail != trail)
      lab.fail("rtcw-play: " + level.name + " was not played as it was recorded",
               "next: --trace=1 says where he went; a change meant to move him rewrites kGoldens");
}

const gl::LabSpec kSpec{
    "rtcw-play",
    gl::LabKind::sim,
    "plugin:classic",
    "games/shooters_edge/rtcw/server/rtcw_tester.hpp (a campaign level played through by a bot)",
    "shooter",
    "Can a campaign level of Return to Castle Wolfenstein be played from its start to its exit?",
    {
        {"content", "", "the folder that holds the game's main/ (the maps)"},
        {"map", "escape1", "the campaign's map"},
        {"skill", "1", "the skill, 0 to 3"},
        {"seconds", "900", "the longest it may take, in level time"},
        {"loads", "40", "how many times he may die and go on from a save of his"},
        {"trace", "0",
         "1: a line a second of where he is, and each door as it moves; 2: each command"},
        {"ways", "0", "1: which triggers, doors and switches he can get to, and no play"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
