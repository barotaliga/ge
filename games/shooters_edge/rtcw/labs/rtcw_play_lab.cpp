// A campaign level played through by the tester (rtcw/server/rtcw_tester.hpp): in the player's
// slot, by commands alone, from the level's start to the exit its script leads to, its scene cut
// short as a person would. He saves in quiet moments and goes on from a save when he dies, or,
// twice at most, when he is stuck. The same level and skill play the same way every time, and
// `kGoldens` holds him to it.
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
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/trace.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/rtcw/defs/rtcw_camera_path.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/rtcw/server/rtcw_passage.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester.hpp"
#include "shooters_edge/rtcw/server/rtcw_tester_plans.hpp"

namespace {

namespace br = ge::brush;
namespace content = ge::classic::content;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sb = ge::shooterbots;
namespace sv = shooters_edge::server;

constexpr int32_t kStart = 1000, kSettle = 100, kSettleFrames = 3;

// The levels played through, each by the number its trail comes to: the packs are the player's own,
// so no committed digest can hold them.
struct Golden {
  std::string_view map;
  int32_t skill;
  uint64_t trail;
};
constexpr std::array<Golden, 88> kGoldens = {{
    {"escape1", 0, 0x4f7e393643b16780},   {"escape1", 1, 0xd353bcbee0b83183},
    {"escape1", 2, 0x77c2685904425831},   {"escape1", 3, 0xba9ad398a8f546a2},
    {"escape2", 0, 0x7da41db7af5e8ac5},   {"escape2", 1, 0xeeb93849b6f679a9},
    {"escape2", 2, 0x9df3150554f5275b},   {"escape2", 3, 0xd097c1f9f473a708},
    {"tram", 0, 0x3e4f243f920cfac3},      {"tram", 1, 0x711332ecabed67b4},
    {"tram", 2, 0xfb67d85cc2b0bafc},      {"tram", 3, 0x2a0f81fed305d91a},
    {"village1", 0, 0xfbb138622471d395},  {"village1", 1, 0x437f623343cf9e7b},
    {"village1", 2, 0xaac73e972d8a3f6e},  {"village1", 3, 0x7ada3edf1663c000},
    {"crypt1", 0, 0xd799efbd8ff7f73e},    {"crypt1", 1, 0x017f67a096bbf1e1},
    {"crypt1", 2, 0x38ba19e0a2afba75},    {"crypt1", 3, 0x4126e6012f81a964},
    {"crypt2", 0, 0xa47f29957d435788},    {"crypt2", 1, 0x4dada956704fd53f},
    {"crypt2", 2, 0x7b55241747fd4abe},    {"crypt2", 3, 0xc2ee81123cbf00f5},
    {"church", 0, 0x3959ae4318edb7c2},    {"church", 1, 0x0fb94bfa32f0a0ea},
    {"church", 2, 0x8b88db5f979b84f3},    {"church", 3, 0x2d172f243c966e23},
    {"boss1", 0, 0x4be8d525abc9d7e2},     {"boss1", 1, 0x1ed23fec224d17e8},
    {"boss1", 2, 0x2d8863afd3ca22c6},     {"boss1", 3, 0x1ce7f5f647cb5cc3},
    {"sfm", 0, 0xfdbae2dc6da8df0d},       {"sfm", 1, 0x561bb3cc8d1d4a35},
    {"sfm", 2, 0xa2516213c4e475a2},       {"sfm", 3, 0xee08ebfce51fb0e3},
    {"factory", 0, 0xcc38eb75b778a427},   {"factory", 1, 0xd5ba0313a07e610e},
    {"factory", 2, 0x81ade49a6236234e},   {"factory", 3, 0xbebb9fc0678667f5},
    {"trainyard", 0, 0x655245d0ecd61231}, {"trainyard", 1, 0x1218118bbcafe62f},
    {"trainyard", 2, 0x4857beaa8ccc993c}, {"trainyard", 3, 0x8e4e649ac5c38d72},
    {"swf", 0, 0xc437d0187bca1a95},       {"swf", 1, 0x0904fdfd51645d70},
    {"swf", 2, 0x261025266aeb408c},       {"swf", 3, 0x75358461d357bbf3},
    {"norway", 0, 0xac22c3342ba9d732},    {"norway", 1, 0x53fecce4ee1cdec2},
    {"norway", 2, 0x0c39f9d9ecd9d3d2},    {"norway", 3, 0xd9d2e6dfa7c478de},
    {"xlabs", 0, 0x05a374959c0407b3},     {"xlabs", 1, 0x77c9824d2b158e26},
    {"xlabs", 2, 0x7bfe58c80457212c},     {"xlabs", 3, 0x03257a04ee822606},
    {"boss2", 0, 0x1370c6498cf97aa2},     {"boss2", 1, 0xd29ac6118df7e336},
    {"boss2", 2, 0x1052639de14af426},     {"boss2", 3, 0x89e372c1ee445863},
    {"dam", 0, 0xb609dadf22b1843c},       {"dam", 1, 0x0dfbdd89d938891e},
    {"dam", 2, 0x28c900bafa163f14},       {"dam", 3, 0x4f023256da67cb75},
    {"village2", 0, 0x5abfd92cb47fae61},  {"village2", 1, 0xfd383e009e8f040f},
    {"village2", 2, 0xd72e281c62a8d51a},  {"village2", 3, 0xf693f63d949a8507},
    {"chateau", 0, 0xf0439cd61d04c81b},   {"chateau", 1, 0x85f3a71868f43ba8},
    {"chateau", 2, 0x9e5fdac9197c30e2},   {"chateau", 3, 0x18e48e8dd874c47b},
    {"dark", 0, 0xb87f538f0f28157b},      {"dark", 1, 0x648a3adccf558501},
    {"dark", 2, 0xf994d85432573448},      {"dark", 3, 0xa9f09b46eedf8cea},
    {"dig", 0, 0xe5acc2d2b5154f35},       {"dig", 1, 0xaa287857a87d7338},
    {"dig", 2, 0x17ec696878395d1f},       {"dig", 3, 0xe5c340596aef3bed},
    {"castle", 0, 0x595404a1326344b5},    {"castle", 1, 0xc605df29d3c38889},
    {"castle", 2, 0x6d4a8875a1757733},    {"castle", 3, 0x251262397c0df181},
    {"end", 0, 0xa309c31b007f85fc},       {"end", 1, 0x2405891b07f91c16},
    {"end", 2, 0x04fd62a0c6246b94},       {"end", 3, 0xf3274a6b1834d98e},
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

sv::RtcwLuggage armed(gc::RtcwPlayerState ps, const std::string& map, const Comes& with) {
  for (const Arm& arm : with.arms) {
    ps.weapons[size_t(arm.weapon / 32)] |= 1 << (arm.weapon % 32);
    ps.ammo[size_t(gc::rtcw_sp_ammo_slot(arm.weapon))] = arm.shots;
    ps.ammo_clip[size_t(gc::rtcw_sp_clip_slot(arm.weapon))] = arm.clip;
  }
  ps.weapon = gc::kRtcwWeaponThompson;
  ps.stats[gc::kRtcwStatHealth] = ps.stats[gc::kRtcwStatMaxHealth] = 100;
  ps.stats[gc::kRtcwStatArmor] = with.armor;
  return sv::rtcw_carry(ps, map);
}

sv::RtcwLuggage brought(const gc::RtcwPlayerState& ps, const std::string& map) {
  for (const Comes& c : kComesArmed)
    if (c.map == map) return armed(ps, map, c);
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

// What a level is started from.
struct Level {
  content::SearchPath files;  // the rules read from it as they go
  std::string name;
  br::Map map;
  std::unique_ptr<br::BrushTracer> tracer;
  sv::RtcwRulesSettings set;
};

std::unique_ptr<sv::RtcwGameRules> start(const Level& level, std::string& error) {
  auto rules = std::make_unique<sv::RtcwGameRules>();
  rules->set = level.set;
  if (sv::rtcw_rules_start(*rules, level.map.entity_text, sv::rtcw_brush_collide(*level.tracer),
                           kStart, 1))
    return rules;
  error = rules->fault;
  return nullptr;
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
  level.set.wear = lab.arg("wear");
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

// What he can get to from where he is, and what shuts off the rest: for writing a level's steps.
void say_ways(sv::RtcwTester& tester) {
  sb::SoloView view;
  tester.look(view);
  sb::SoloGround ground(view.body);
  for (const sb::SoloReached& at : sb::solo_reach(view, ground)) {
    std::printf("%s %5.1f s %5d %s\n", at.found ? "way   " : "no way", double(at.seconds), at.thing,
                at.what.c_str());
    for (const std::string& shut : at.shut_by) std::printf("       shut off by %s\n", shut.c_str());
  }
}

void run(gl::Lab& lab) {
  if (lab.arg("content").empty()) {
    lab.note("rtcw-play: no --content, so there is no level to play");
    return;
  }
  Level level;
  std::string error;
  if (!read_level(lab, level)) return;
  std::unique_ptr<sv::RtcwGameRules> rules = start(level, error);
  if (rules == nullptr) {
    lab.fail("rtcw-play: " + error, "next: ge test rtcw_serve_test");
    return;
  }
  // The level settles before anyone is in it, as on a server: what goes off then is not his doing.
  int32_t now = kStart;
  for (int i = 0; i < kSettleFrames; ++i) sv::rtcw_rules_frame(*rules, now += kSettle);
  sv::rtcw_rules_connect(*rules, 0, "\\name\\BJ\\cg_autoactivate\\1", true);
  sv::rtcw_rules_begin(*rules, 0);
  rules->set.carried = brought(rules->game.clients[0], level.name);
  sv::RtcwTester tester(std::move(rules), [&level](std::string& why) { return start(level, why); });
  tester.hale = std::stoi(lab.arg("hale")) != 0;
  tester.scene_ms = [&level](std::string_view name) {
    gc::RtcwCameraPath path;
    std::string why;
    const std::string text = shooters_edge::labs::rtcw_lab_camera(level.files, std::string(name));
    return rtcw_camera_read(text, path, why) ? path.ends_ms : 0;
  };
  tester.settle();
  const std::string from = lab.arg("from");
  const bool part = !from.empty();
  if (part && !put(from, tester.rules())) {
    lab.fail("rtcw-play: --from=" + from + " is no place", "next: --from=\"x y z\"");
    return;
  }
  if (std::stoi(lab.arg("ways")) != 0) {
    say_ways(tester);
    return;
  }
  sb::SoloPlan plan;
  const std::string steps = lab.arg("plan");
  if (!sb::solo_plan(steps.empty() ? sv::rtcw_tester_steps(level.name) : steps, &plan, &error)) {
    lab.fail("rtcw-play: the steps of " + level.name + ", " + error,
             "next: mend them in rtcw_tester_plans.hpp");
    return;
  }
  sb::SoloRules by = sv::rtcw_tester_rules();
  by.played_s = std::stof(lab.arg("seconds"));
  by.loads = std::stoi(lab.arg("loads"));
  by.from_step = size_t(std::stoi(lab.arg("step")));
  if (std::stoi(lab.arg("trace")) != 0)
    by.say = [](void*, const std::string& line) { std::printf("%s\n", line.c_str()); };
  const sb::SoloReport report = sb::solo_run(tester.host(), plan, by, sv::rtcw_tester_habits());
  const sv::RtcwGameRules& r = tester.rules();
  lab.metric("steps", double(report.steps), "count");
  lab.metric("time", double(report.level_s), "s");
  lab.metric("played", double(report.played_s), "s");
  lab.metric("loads", report.loads, "count");
  lab.metric("stuck", report.stuck, "count");
  lab.metric("health", double(report.health), "points");
  lab.metric("objectives", std::popcount(r.campaign.mission.met), "count");
  lab.metric("left", report.out ? 1 : 0, "count");
  std::array<char, 17> text{};
  std::snprintf(text.data(), text.size(), "%016llx",
                static_cast<unsigned long long>(report.trail_hash));
  lab.note("trail " + std::string(text.data()));
  for (size_t i = 0; i < std::min<size_t>(report.deaths.size(), 5); ++i) {
    const sb::SoloDeaths& d = report.deaths[i];
    lab.note("died " + std::to_string(d.times) + " times at step " + std::to_string(d.step) +
             " by " + d.by + " at " + std::to_string(int(d.at.x)) + " " +
             std::to_string(int(d.at.y)) + " " + std::to_string(int(d.at.z)));
  }
  if (!report.out)
    lab.fail("rtcw-play: " + level.name + " was not played to its end: " + report.why_not,
             "next: --trace=1 says what he is at, --ways=1 --from= what he can get to");
  for (const Golden& g : kGoldens)
    if (!tester.hale && !part && steps.empty() && level.set.wear.empty() && g.map == level.name &&
        g.skill == level.set.skill && report.out && g.trail != report.trail_hash)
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
        {"seconds", "36000", "the longest he may play, what a load takes back with it"},
        {"loads", "600", "how many times he may die and go on from a save of his"},
        {"from", "", "\"x y z\": where he is put as the level begins, to look at one part of it"},
        {"step", "0", "the step of the plan he begins with"},
        {"plan", "", "other steps than the level's own, a line each (solo_plan.hpp)"},
        {"trace", "0", "1: a line a second of where he is and what he is at"},
        {"hale", "0", "1: he cannot be hurt, to write a level's plan by; proves nothing"},
        {"wear", "", "whose weapons the players' fire as: q1, q2 or q3; empty: their own"},
        {"ways", "0", "1: which triggers, doors and switches he can get to, and no play"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
