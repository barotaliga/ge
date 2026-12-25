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
constexpr std::array<Golden, 104> kGoldens = {{
    {"escape1", 0, 0x9767ba2fe7a5b1d9},   {"escape1", 1, 0xc7124dd3b377876c},
    {"escape1", 2, 0xcfd578bf8eec5d30},   {"escape1", 3, 0x36a830f97f586aa2},
    {"escape2", 0, 0xfb48ec492d446fe5},   {"escape2", 1, 0xed41075a620d71d5},
    {"escape2", 2, 0x2f45feeb99bbcfde},   {"escape2", 3, 0x658b9fb6e55f1eff},
    {"tram", 0, 0x512be0c47aec3106},      {"tram", 1, 0x422cac6b2a9fb51f},
    {"tram", 2, 0xd9bfdb3fb0677744},      {"tram", 3, 0x8c0304d8c470e3a4},
    {"village1", 0, 0xc8e4a7d17e81cf64},  {"village1", 1, 0x0d40f5a2aab76d34},
    {"village1", 2, 0xd8fa44f4f8057e98},  {"village1", 3, 0x84a2b722cbc3bda5},
    {"crypt1", 0, 0x8406a3adab6bd6ff},    {"crypt1", 1, 0x38c4b9c8cea2d079},
    {"crypt1", 2, 0x3ac5e6721941d713},    {"crypt1", 3, 0xafa6d576b8559cdf},
    {"crypt2", 0, 0xcc997b2cea2910fa},    {"crypt2", 1, 0x07336803811a66f8},
    {"crypt2", 2, 0x1fe6420709671aa9},    {"crypt2", 3, 0x3d4d8100c6f5c6f1},
    {"church", 0, 0xc52dfb2bef4ed089},    {"church", 1, 0x9f3eae5c39d6387f},
    {"church", 2, 0x3131181eb05dc84a},    {"church", 3, 0xbf849a6483474c8f},
    {"boss1", 0, 0x76f70e0208809eac},     {"boss1", 1, 0x6c04af0b6aaa8d31},
    {"boss1", 2, 0x3540ab7eb928d6dd},     {"boss1", 3, 0x4fb4f1441d358322},
    {"forest", 0, 0xc9e0e54daa5f2371},    {"forest", 1, 0xc9e0e54daa5f2371},
    {"forest", 2, 0xc9e0e54daa5f2371},    {"forest", 3, 0xc9e0e54daa5f2371},
    {"rocket", 0, 0x2c77a654c5905ff4},    {"rocket", 1, 0xb07fa66d12b9afa0},
    {"rocket", 2, 0xb3e6cd18dbd3db9a},    {"rocket", 3, 0xcb8faf0af1a9a5fb},
    {"baseout", 0, 0xcb39169b2139f4b4},   {"baseout", 1, 0x4300b7026b23fcc2},
    {"baseout", 2, 0x1ea89e668d72bda6},   {"baseout", 3, 0x1a0e8c1b0e465ccb},
    {"assault", 0, 0xedb73c1afbfd5eef},   {"assault", 1, 0x096a5e1d4054f9fb},
    {"assault", 2, 0xdf54dca622d30ad6},   {"assault", 3, 0x62d4a682cfdd8209},
    {"sfm", 0, 0x43ad8fba19151c6d},       {"sfm", 1, 0xccdc22ec9a6fc3c1},
    {"sfm", 2, 0xdef5becc7ed48f1c},       {"sfm", 3, 0x376c4c99f7bf6d58},
    {"factory", 0, 0x4a316c4e56f4bc30},   {"factory", 1, 0x42a830ab58fc0ba4},
    {"factory", 2, 0xf149ccd4495582fe},   {"factory", 3, 0x6fa3997db7840349},
    {"trainyard", 0, 0x2d742f1dc210d06a}, {"trainyard", 1, 0x1a39251870f92e2e},
    {"trainyard", 2, 0xd62772de446783b9}, {"trainyard", 3, 0xaa54e1f27ddee694},
    {"swf", 0, 0x89cfe7ab797b1a1a},       {"swf", 1, 0x08262a4880b81351},
    {"swf", 2, 0x44bf864160003f0f},       {"swf", 3, 0xd3b2f291f8d9e2a6},
    {"norway", 0, 0xf645c0ff27ec90c2},    {"norway", 1, 0xc04a4ffc860193d3},
    {"norway", 2, 0xbe21f1c668c51abb},    {"norway", 3, 0xe3f622a19e6e937f},
    {"xlabs", 0, 0x6d43f7b5b01a694c},     {"xlabs", 1, 0x744fd7579919da08},
    {"xlabs", 2, 0x8aed4a50cb1c4531},     {"xlabs", 3, 0x9756d529b98b1e94},
    {"boss2", 0, 0x296fa6b26aa050b8},     {"boss2", 1, 0x3fa3b2f77844f739},
    {"boss2", 2, 0x7d45590682b0917b},     {"boss2", 3, 0x005dbd3e7f6cf6e5},
    {"dam", 0, 0xc8062a9ddad4c486},       {"dam", 1, 0xd17e6e77fda4da25},
    {"dam", 2, 0x2106715dcaa23a3b},       {"dam", 3, 0x8f06145640e10806},
    {"village2", 0, 0x1a905668e5cfa53c},  {"village2", 1, 0x1838c3d25d1661fe},
    {"village2", 2, 0xaac72cf75035d495},  {"village2", 3, 0x83602fc3c8ee8b52},
    {"chateau", 0, 0xeb869d3029794794},   {"chateau", 1, 0x47145435ae0db9e3},
    {"chateau", 2, 0x1d45bf8aca6d488c},   {"chateau", 3, 0xfd2bb8952bf6bb48},
    {"dark", 0, 0x4f99b07ec340e63b},      {"dark", 1, 0xee4c06c0f5132b14},
    {"dark", 2, 0x30e9034f405593fa},      {"dark", 3, 0x180175a676f95968},
    {"dig", 0, 0x5eb0d8ae8b6fd518},       {"dig", 1, 0x51fc37842a36b7e1},
    {"dig", 2, 0xde309c0dd2220542},       {"dig", 3, 0xe47d8636047ea25a},
    {"castle", 0, 0xb94a39374817c600},    {"castle", 1, 0x720ac64116f6910f},
    {"castle", 2, 0x2676658718313892},    {"castle", 3, 0xa4b574064689f06b},
    {"end", 0, 0xc1f73f9f9f705110},       {"end", 1, 0x821ae7ef0a54df2a},
    {"end", 2, 0x7cbf4a42b33d7183},       {"end", 3, 0x5536a5564e99869c},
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
  level.set.physics = lab.arg("physics");
  level.set.body = lab.arg("body");
  level.set.monsters = lab.arg("monsters");
  return true;
}

// He is put at `--from`, to look at a part of a level by itself; what comes before is not played.
bool put(const std::string& from, sv::RtcwGameRules& r) {
  std::istringstream words(from);
  std::array<float, 3> at{};
  if (!(words >> at[0] >> at[1] >> at[2])) return false;
  std::ranges::copy(at, r.game.clients[0].origin);
  if (int32_t health = 0; words >> health && health > 0)
    r.game.clients[0].stats[gc::kRtcwStatHealth] = health;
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
  const sv::RtcwTesterLevel told = sv::rtcw_tester_level(level.name);
  tester.unseen = told.unseen;
  tester.scene_ms = [&level](std::string_view name) {
    gc::RtcwCameraPath path;
    std::string why;
    const std::string text = shooters_edge::labs::rtcw_lab_camera(level.files, std::string(name));
    return rtcw_camera_read(text, path, why) ? path.ends_ms : 0;
  };
  tester.settle();
  const std::string from = lab.arg("from");
  const bool part = !from.empty();
  if (!part && !told.from.empty()) put(std::string(told.from), tester.rules());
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
  if (!sb::solo_plan(steps.empty() ? std::string(told.steps) : steps, &plan, &error)) {
    lab.fail("rtcw-play: the steps of " + level.name + ", " + error,
             "next: mend them in rtcw_tester_plans.hpp");
    return;
  }
  if (told.unseen) lab.note(level.name + " is a level to sneak through: nobody sees him here");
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
    if (!tester.hale && !part && steps.empty() && level.set.wear.empty() &&
        level.set.physics.empty() && level.set.body.empty() && level.set.monsters.empty() &&
        g.map == level.name && g.skill == level.set.skill && report.out &&
        g.trail != report.trail_hash)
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
        {"from", "",
         "\"x y z\", or with his health after it: where he is put as the level begins, for one "
         "part"},
        {"step", "0", "the step of the plan he begins with"},
        {"plan", "", "other steps than the level's own, a line each (solo_plan.hpp)"},
        {"trace", "0", "1: a line a second of where he is and what he is at"},
        {"hale", "0", "1: he cannot be hurt, to write a level's plan by; proves nothing"},
        {"wear", "", "whose weapons the players' fire as: q1, q2 or q3; empty: their own"},
        {"physics", "", "whose movement he has: q1, q2 or q3; empty: his own"},
        {"body", "", "whose box he has: q1, q2 or q3; empty: his own"},
        {"monsters", "", "whose monsters stand for the enemies: q1 or q2; empty: its own"},
        {"ways", "0", "1: which triggers, doors and switches he can get to, and no play"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
