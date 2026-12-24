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
    {"escape1", 0, 0x27d11f55186661e2},   {"escape1", 1, 0xa2c15f13cf59f4d0},
    {"escape1", 2, 0x4fe90598ca5e7bd4},   {"escape1", 3, 0x36a830f97f586aa2},
    {"escape2", 0, 0x4725b40e51ff879e},   {"escape2", 1, 0xb8514079f37c56eb},
    {"escape2", 2, 0x679ee82fe29eaf5e},   {"escape2", 3, 0xb8985a76702d0ac6},
    {"tram", 0, 0x5336e956b92b6225},      {"tram", 1, 0xc10edef1a8c7874a},
    {"tram", 2, 0x41d504fdbb42dc66},      {"tram", 3, 0x778a118d77ee575f},
    {"village1", 0, 0x1a8b08a74abbbb95},  {"village1", 1, 0x69a78bb0528df51c},
    {"village1", 2, 0x6102f632d86e3d66},  {"village1", 3, 0xe55455bb65ae2310},
    {"crypt1", 0, 0x1e9fceda86f4f7d7},    {"crypt1", 1, 0x9072a0f6e506fa89},
    {"crypt1", 2, 0x9c8d2281455ab740},    {"crypt1", 3, 0x34f46a3e9da0613c},
    {"crypt2", 0, 0xe8e724c6d54a3721},    {"crypt2", 1, 0x7a5b5bd5faf22f70},
    {"crypt2", 2, 0x2f15e814649a29bf},    {"crypt2", 3, 0x267f0d1a18b43f3f},
    {"church", 0, 0x69e2e5fa94d08019},    {"church", 1, 0xa8137c6b7c2a355c},
    {"church", 2, 0x964923b0c6dad766},    {"church", 3, 0xf31a12104831ac1e},
    {"boss1", 0, 0x92b56668f8e43e8d},     {"boss1", 1, 0x27a2beb5dfc0e083},
    {"boss1", 2, 0x61a5f0defe5bebaf},     {"boss1", 3, 0xa2225fc77e833867},
    {"sfm", 0, 0xfdbf67403486fc4a},       {"sfm", 1, 0x97d758c42247f01b},
    {"sfm", 2, 0x4efb27526f3bd4cd},       {"sfm", 3, 0x6c3659d78d9b3455},
    {"factory", 0, 0x25b8e75d7a5fc741},   {"factory", 1, 0x793a9dda71ab4114},
    {"factory", 2, 0xff084940b313770a},   {"factory", 3, 0xef62606d64fc7de3},
    {"trainyard", 0, 0x02f03f0848877836}, {"trainyard", 1, 0xcd30f8293e6521d0},
    {"trainyard", 2, 0x9ee82a443eae77b5}, {"trainyard", 3, 0x09f07b4b7733b722},
    {"swf", 0, 0xfbcc7d12c44e21eb},       {"swf", 1, 0xf7963bd3c3b42f37},
    {"swf", 2, 0x4f0415614933bcde},       {"swf", 3, 0x74945f23904750dd},
    {"norway", 0, 0x594cb030521a7846},    {"norway", 1, 0x53f720910911ac70},
    {"norway", 2, 0xfa53802b8b81965f},    {"norway", 3, 0xbcf3b13ed8e00a55},
    {"xlabs", 0, 0xdaf35378b0bd2117},     {"xlabs", 1, 0x11c28b9547320d5b},
    {"xlabs", 2, 0xaa12d2bc0da37f0a},     {"xlabs", 3, 0x29283e3db5f92508},
    {"boss2", 0, 0xbbaa716cf6f0919f},     {"boss2", 1, 0xb8d878e30c00f944},
    {"boss2", 2, 0xafd9b1550b469770},     {"boss2", 3, 0x1fd8cc13d6b4fb5e},
    {"dam", 0, 0xe9da8ee7756d36c4},       {"dam", 1, 0xe44e3078482675cc},
    {"dam", 2, 0x1c0061a52eafd42b},       {"dam", 3, 0x6f875af1ebc29a5c},
    {"village2", 0, 0x30f23bd8265924d3},  {"village2", 1, 0x963ac3d525594d7e},
    {"village2", 2, 0xf37f76f37fe50113},  {"village2", 3, 0x670ed06bec7c611a},
    {"chateau", 0, 0xab8865c111ebef54},   {"chateau", 1, 0x18289cb378a7fbc2},
    {"chateau", 2, 0x1c7ebecaa6b8fbc5},   {"chateau", 3, 0x1b944edf3ef380d7},
    {"dark", 0, 0x1a5f0b740b0bffbe},      {"dark", 1, 0x6ca78e4642554c2b},
    {"dark", 2, 0x4dc073beb7965ce0},      {"dark", 3, 0x88278033591a5edc},
    {"dig", 0, 0x11e0d78022f61a80},       {"dig", 1, 0x30324fca70f51393},
    {"dig", 2, 0x19fd5f9de83b64e7},       {"dig", 3, 0x0d95418b9e8aa00c},
    {"castle", 0, 0xb17ba5698b385a26},    {"castle", 1, 0x03918c67b2af6193},
    {"castle", 2, 0xfaa0b1a8a0085401},    {"castle", 3, 0x905185e4fe61cb8c},
    {"end", 0, 0x51cfd53a8efd1498},       {"end", 1, 0x35ba13f9fe889a48},
    {"end", 2, 0x1948c21e906a0ca9},       {"end", 3, 0xa43ed7333f3ccb51},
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
    if (!tester.hale && !part && steps.empty() && level.set.wear.empty() &&
        level.set.physics.empty() && level.set.body.empty() && g.map == level.name &&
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
        {"ways", "0", "1: which triggers, doors and switches he can get to, and no play"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
