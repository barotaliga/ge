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
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "lab/lab.hpp"
#include "save/xxh64.hpp"
#include "shooters_edge/rtcw/defs/rtcw_camera_path.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_camera.hpp"
#include "shooters_edge/rtcw/server/rtcw_save.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"

namespace {

namespace br = ge::brush;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sv = shooters_edge::server;

constexpr int32_t kStep = 50, kStart = 1000, kWaysMs = 1000, kSayMs = 1000;
constexpr int32_t kSettle = 100, kSettleFrames = 3, kHale = 100;
constexpr float kBeside = 40;
constexpr int32_t kStuckMs = 240'000;  // at one step: he is not getting on

// The levels played through, each by the number its trail comes to: the packs are the player's own,
// so no committed digest can hold them.
struct Golden {
  std::string_view map;
  int32_t skill;
  uint64_t trail;
};
constexpr std::array<Golden, 59> kGoldens = {{
    {"escape1", 0, 0x5deaa427da7e2a47},  {"escape1", 1, 0x8b6dbba1c9a9885d},
    {"escape1", 2, 0x2653ec9964a25ee8},  {"escape1", 3, 0xb35be99889db3184},
    {"escape2", 0, 0x364570ae2ea84430},  {"escape2", 1, 0x3f3ec4fc8265f7eb},
    {"escape2", 2, 0x8bb6a61888c41927},  {"escape2", 3, 0x82c9ff32ed1d41a9},
    {"tram", 0, 0xd94dc6cf3dbd3eae},     {"tram", 1, 0x725b98f4896ba9eb},
    {"tram", 2, 0x296e666616d61aaa},     {"tram", 3, 0x58c120b338dd5d89},
    {"village1", 0, 0xfb6a3984ab4b4cd0}, {"village1", 1, 0x0a3f8b9fc03be78f},
    {"village1", 2, 0x9920e814aab6c521}, {"village1", 3, 0xb51e5d3a2d9a59e0},
    {"crypt1", 0, 0x028161244d455f28},   {"crypt1", 1, 0x8733f195ab7ae463},
    {"crypt1", 2, 0x335af92b1d0688ee},   {"crypt1", 3, 0xcbca085dd99f459a},
    {"crypt2", 0, 0xba92c05329469bf0},   {"crypt2", 1, 0x3f6f07e2d98ad21e},
    {"crypt2", 2, 0x4a2ece1f22ede3f6},   {"crypt2", 3, 0x1f2e043d721fc4ea},
    {"church", 0, 0x8f469a5e2866c8c9},   {"church", 1, 0x738a890ef63a6fde},
    {"church", 2, 0x948a1074293fb5c6},   {"church", 3, 0x9985765455c06d5f},
    {"boss1", 0, 0x08fa586e8d1ac36e},    {"boss1", 1, 0x50a7d46b5e3034c6},
    {"boss1", 2, 0x35d277bbdcba3828},    {"boss1", 3, 0xf49760e147226cc8},
    {"dam", 0, 0x4c7bd9f3015a2448},      {"dam", 1, 0x497741193abde64b},
    {"dam", 2, 0xd390510a5a6ec058},      {"dam", 3, 0x4ff14df28031a19f},
    {"village2", 0, 0x86223235f57b799d}, {"village2", 1, 0x4200535d10c117d5},
    {"village2", 2, 0xa9b02f8533e8c6bb}, {"village2", 3, 0xa01b2242c7711331},
    {"chateau", 0, 0x5f21981fd29e293a},  {"chateau", 1, 0x2838f7edc659ef25},
    {"chateau", 2, 0xd855b01a2ecf29de},  {"chateau", 3, 0x2d85749b8ba9def7},
    {"dark", 0, 0xf622ccac876e0002},     {"dark", 1, 0x190ad9efe13867d7},
    {"dark", 2, 0x940bbfce98f76aff},     {"dark", 3, 0xc909628cf0ac9459},
    {"dig", 0, 0x5702d2d8f4880f7a},      {"dig", 1, 0xa00ba4e6d51351e4},
    {"dig", 3, 0x8bceedfd1fb47068},      {"castle", 0, 0xd0ac6aa96c40a3ed},
    {"castle", 1, 0x947d60d645ceb59b},   {"castle", 2, 0x59341cfd099d7a10},
    {"castle", 3, 0x5617b6df868d325f},   {"end", 0, 0x3b9b4e42ebb7b147},
    {"end", 1, 0x00be98e46110065c},      {"end", 2, 0x297f598e22d82cc9},
    {"end", 3, 0x2e44e031efa2d921},
}};

// What a player has found by the time he comes to the sixth mission: a run that begins there, or
// later, begins with it, half his pockets' worth of rounds for each.
constexpr std::array<std::string_view, 7> kLate = {"dam", "village2", "chateau", "dark",
                                                   "dig", "castle",   "end"};
constexpr std::array<int32_t, 16> kFound = {
    gc::kRtcwWeaponKnife,        gc::kRtcwWeaponLuger,       gc::kRtcwWeaponSilencer,
    gc::kRtcwWeaponMp40,         gc::kRtcwWeaponSten,        gc::kRtcwWeaponThompson,
    gc::kRtcwWeaponMauser,       gc::kRtcwWeaponSniperrifle, gc::kRtcwWeaponGarand,
    gc::kRtcwWeaponSnooperscope, gc::kRtcwWeaponFg42,        gc::kRtcwWeaponFg42scope,
    gc::kRtcwWeaponVenom,        gc::kRtcwWeaponPanzerfaust, gc::kRtcwWeaponGrenadeLauncher,
    gc::kRtcwWeaponColt};

sv::RtcwLuggage brought(const gc::RtcwPlayerState& ps, const std::string& map) {
  if (std::ranges::find(kLate, map) == kLate.end()) return {};
  sv::RtcwLuggage had = sv::rtcw_carry(ps, map);
  for (const int32_t gun : kFound) {
    const gc::RtcwSpWeapon& row = gc::rtcw_sp_weapon(gun);
    had.weapons[size_t(gun / 32)] |= 1 << (gun % 32);
    had.ammo[size_t(gc::rtcw_sp_ammo_slot(gun))] = row.ammo_most / 2;
    had.clips[size_t(gc::rtcw_sp_clip_slot(gun))] = row.clip_most;
  }
  had.weapon = gc::kRtcwWeaponMp40;
  return had;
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
// when he dies. One that he dies from `kTriesOfOne` times is behind him, and he goes further back:
// by two saves the next time, till he gets a step further than he ever was.
class Saves {
 public:
  int loads = 0;

  void keep(const Play& p) {
    const sv::RtcwGameRules& r = *p.rules;
    const int32_t now = r.game.level_time;
    const int32_t health = r.game.clients[0].stats[gc::kRtcwStatHealth];
    // The game saves by itself as a level begins.
    const bool first = kept_.empty() && loads == 0;
    if (!first && (now - last_ < kSaveEveryMs || now - p.tester.quiet_since < kSaveQuietMs)) return;
    if (!first && health < kSaveLeast) return;  // one at death's door is no place to go on from
    if (health < kSaveHealth && now - last_ < kSaveHurtMs) return;
    Kept kept;
    std::string why;
    if (!sv::rtcw_save(r, 1, kept.bytes, why)) return;
    if (p.tester.step > furthest_) setbacks_ = 0;
    furthest_ = std::max(furthest_, p.tester.step);
    kept.tester = p.tester;
    kept_.push_back(std::move(kept));
    last_ = now;
  }

  // The last save he can still go on from, in `p`; false when there is none, or `error`.
  bool load(const Level& level, Play& p, std::string& error) {
    if (kept_.empty()) return false;
    const auto spent = [&] { return kept_.size() > 1 && kept_.back().tries >= kTriesOfOne; };
    if (spent()) {
      ++setbacks_;
      const int far = std::min(setbacks_, kMostBack) + setbacks_ / kFurtherAfter;
      for (int back = 0; back < far && kept_.size() > 1; ++back) kept_.pop_back();
    }
    while (spent()) kept_.pop_back();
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
  static constexpr int32_t kSaveHealth = 50, kSaveLeast = 30, kSecondThoughtMs = 900;
  static constexpr int kTriesOfOne = 4;
  // More, and a hard level's end sends him to its start; one that stays lost takes a longer run-up.
  static constexpr int kMostBack = 2, kFurtherAfter = 8;
  struct Kept {
    std::vector<uint8_t> bytes;
    sv::RtcwTester tester;
    int tries = 0;
  };
  std::vector<Kept> kept_;
  size_t furthest_ = 0;
  int setbacks_ = 0;
  int32_t last_ = 0;
};

// A line on where he is and what he is about; `step` the last said.
void say_place(const Play& p, size_t& step) {
  const sv::RtcwGameRules& r = *p.rules;
  const sv::RtcwTester& t = p.tester;
  const int32_t now = r.game.level_time;
  if (now % kSayMs != 0 && step == t.step) return;
  step = t.step;
  const gc::RtcwPlayerState& ps = r.game.clients[0];
  const sv::sh::Vec3f to = (t.way_lo + t.way_hi) * 0.5f;
  std::printf(
      "%6d step %zu %s at %.0f %.0f %.0f health %d gun %d enemy %d hunted %d tries %d wants %d "
      "barred %d way %zu/%zu to %.0f %.0f %.0f\n",
      now, t.step, t.step < t.plan.size() ? std::string(t.plan[t.step].name).c_str() : "-",
      double(ps.origin[0]), double(ps.origin[1]), double(ps.origin[2]),
      ps.stats[gc::kRtcwStatHealth], ps.weapon, t.enemy, t.hunted, t.tries, t.wants, t.barred,
      t.way_at, t.way.size(), double(to.x), double(to.y), double(to.z));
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
      "speed %.0f %.0f %.0f flags %x for %d fires %d gun %d spread %d health %d\n",
      p.rules->game.level_time, double(ps.origin[0]), double(ps.origin[1]), double(ps.origin[2]),
      double(to.at.x), double(to.at.y), double(to.at.z), int(to.gait), int(cmd.forward_move),
      int(cmd.right_move), int(cmd.up_move), ps.ground_entity, double(t.view.y),
      double(ps.velocity[0]), double(ps.velocity[1]), double(ps.velocity[2]),
      static_cast<unsigned>(ps.move_flags), ps.move_time, int(cmd.buttons & gc::kRtcwButtonAttack),
      ps.weapon, ps.aim_spread, ps.stats[gc::kRtcwStatHealth]);
  if (t.enemy < 0) return;
  const gc::RtcwPlayerState& foe = p.rules->game.clients[size_t(t.enemy)];
  std::printf("%6d foe %d at %.0f %.0f %.0f health %d gun %d\n", p.rules->game.level_time, t.enemy,
              double(foe.origin[0]), double(foe.origin[1]), double(foe.origin[2]),
              foe.stats[gc::kRtcwStatHealth], foe.weapon);
}

// Whether the level has let him go, to the next or to the game's end.
bool left(const sv::RtcwGameRules& r) {
  return r.campaign.leave == sv::RtcwLeaveNow::kNextMap ||
         r.campaign.leave == sv::RtcwLeaveNow::kCredits;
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
  return true;
}

// He is put at `--from`, to look at a part of a level by itself; what comes before is not played.
bool put(const std::string& from, sv::RtcwGameRules& r) {
  std::istringstream words(from);
  std::array<float, 3> at{};
  if (!(words >> at[0] >> at[1] >> at[2])) return false;
  std::ranges::copy(at, r.game.clients[0].origin);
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
  // The level settles before anyone is in it, as on a server: what goes off then is not his doing.
  int32_t now = kStart;
  for (int i = 0; i < kSettleFrames; ++i) sv::rtcw_rules_frame(*p.rules, now += kSettle);
  const int32_t since = now;
  sv::rtcw_rules_connect(*p.rules, 0, "\\name\\BJ\\cg_autoactivate\\1", true);
  sv::rtcw_rules_begin(*p.rules, 0);
  p.rules->set.carried = brought(p.rules->game.clients[0], level.name);
  const std::string from = lab.arg("from");
  const bool part = !from.empty();
  if (part) {
    while (p.rules->campaign.gathering) sv::rtcw_rules_frame(*p.rules, now += kStep);
    if (!put(from, *p.rules)) {
      lab.fail("rtcw-play: --from=" + from + " is no place", "next: --from=\"x y z\"");
      return;
    }
  }
  if (std::stoi(lab.arg("ways")) != 0) {
    while (now < since + kWaysMs) sv::rtcw_rules_frame(*p.rules, now += kStep);
    say_ways(*p.rules);
    return;
  }
  p.tester.plan = sv::rtcw_tester_plan(level.name);
  p.tester.step = size_t(std::stoi(lab.arg("step")));
  p.tester.scene_ms = [&level](std::string_view name) {
    gc::RtcwCameraPath path;
    std::string why;
    const std::string text = shooters_edge::labs::rtcw_lab_camera(level.files, std::string(name));
    return rtcw_camera_read(text, path, why) ? path.ends_ms : 0;
  };
  const int32_t talks = std::stoi(lab.arg("trace"));
  const bool hale = std::stoi(lab.arg("hale")) != 0;
  const int32_t end = since + std::stoi(lab.arg("seconds")) * 1000;
  const int most_loads = std::stoi(lab.arg("loads"));
  Saves saves;
  size_t said = 0;
  uint64_t trail = 0;  // every place he was at, in one number
  std::vector<sv::RtcwDoorState> doors;
  while (now < end && !left(*p.rules) && p.tester.fault.empty()) {
    sv::RtcwGameRules& r = *p.rules;
    sv::rtcw_rules_frame(r, now += kStep);
    sv::rtcw_tester_hears(r, p.tester, 0);
    if (talks > 0) say_doors(r, doors);
    const gc::RtcwPlayerState& ps = r.game.clients[0];
    if (hale && ps.stats[gc::kRtcwStatHealth] > 0)
      r.game.clients[0].stats[gc::kRtcwStatHealth] = kHale;
    const gc::RtcwCommand cmd = sv::rtcw_tester_think(r, p.tester, 0);
    if (talks > 0) say_place(p, said);
    if (talks > 1) say_command(p, cmd);
    sv::rtcw_rules_move(r, 0, cmd);
    trail = ge::save::xxh64(ps.origin, sizeof ps.origin, trail);
    // Dead, or the mission lost.
    if (ps.stats[gc::kRtcwStatHealth] <= 0 || r.campaign.leave == sv::RtcwLeaveNow::kRestart) {
      if (saves.loads == most_loads || !saves.load(level, p, error)) break;
      now = p.rules->game.level_time;
      if (talks > 0) std::printf("%6d dead, and back at his save\n", now);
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
  lab.metric("time", now - since, "ms");
  lab.metric("loads", saves.loads, "count");
  lab.metric("health", r.game.clients[0].stats[gc::kRtcwStatHealth], "points");
  lab.metric("objectives", std::popcount(r.campaign.mission.met), "count");
  lab.metric("left", left(r) ? 1 : 0, "count");
  std::array<char, 17> text{};
  std::snprintf(text.data(), text.size(), "%016llx", static_cast<unsigned long long>(trail));
  lab.note("trail " + std::string(text.data()));
  if (!error.empty()) lab.fail("rtcw-play: " + error, "next: ge test rtcw_save_test");
  if (!p.tester.fault.empty())
    lab.fail("rtcw-play: " + p.tester.fault,
             "next: mend the level's plan in its rtcw_tester_plans_*.cpp");
  for (const Golden& g : kGoldens)
    if (!hale && !part && g.map == level.name && g.skill == level.set.skill && now < end &&
        g.trail != trail)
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
        {"seconds", "1800", "the longest it may take, in level time"},
        {"loads", "600", "how many times he may die and go on from a save of his"},
        {"from", "", "\"x y z\": where he is put as the level begins, to look at one part of it"},
        {"step", "0", "the step of the plan he begins with"},
        {"trace", "0",
         "1: a line a second of where he is, and each door as it moves; 2: each command"},
        {"hale", "0", "1: he cannot be hurt, to write a level's plan by; proves nothing"},
        {"ways", "0", "1: which triggers, doors and switches he can get to, and no play"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
