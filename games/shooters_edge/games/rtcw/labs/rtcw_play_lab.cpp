// A campaign level played through by the tester (games/rtcw/server/rtcw_tester.hpp): in the
// player's slot, by commands alone, from the level's start to the exit its script leads to, its
// scene cut short as a person would. He saves in quiet moments and goes on from a save when he
// dies, or, twice at most, when he is stuck. The same level and skill play the same way every time,
// and `kGoldens` holds him to it.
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

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_camera_path.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_passage.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_tester_plans.hpp"

namespace {

namespace br = ge::bsp;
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
    {"escape1", 0, 0x9269445016c9e1a6},   {"escape1", 1, 0x54f74ea0f1c1958c},
    {"escape1", 2, 0xed8219e0aeeb960d},   {"escape1", 3, 0x06599ce1a10fe095},
    {"escape2", 0, 0x36f37b086e659e86},   {"escape2", 1, 0x12553f8b1b0df4c0},
    {"escape2", 2, 0x6aa560e5ba2d3afa},   {"escape2", 3, 0x2be1eef67e8a3083},
    {"tram", 0, 0x0e3785b1fde4c08d},      {"tram", 1, 0xd9ab0028e8410294},
    {"tram", 2, 0x39238628ee3c3fa8},      {"tram", 3, 0x3607216232f85dfb},
    {"village1", 0, 0x3d63bb466f783ed7},  {"village1", 1, 0x3987783800463d9d},
    {"village1", 2, 0x386c4de2d265ad2f},  {"village1", 3, 0xa92d31d840ceb1d6},
    {"crypt1", 0, 0xe1baae34003cb2ab},    {"crypt1", 1, 0x43640507dd7bbb5e},
    {"crypt1", 2, 0xf073c384185068cb},    {"crypt1", 3, 0xbd92a366a1119269},
    {"crypt2", 0, 0x36bf419ba990d2b2},    {"crypt2", 1, 0x576fe327ea4ee8f5},
    {"crypt2", 2, 0xe81f3422b66086e5},    {"crypt2", 3, 0x827e9fb9bfb3f006},
    {"church", 0, 0x3d445c11bbbb8495},    {"church", 1, 0x2d75fcaa0ebe6dc4},
    {"church", 2, 0x484795518aa1e178},    {"church", 3, 0x3b0071d8efecb4e6},
    {"boss1", 0, 0x24f13e4cdbc5d087},     {"boss1", 1, 0xff31cb818f2a2b09},
    {"boss1", 2, 0xaa29b44a98e9164b},     {"boss1", 3, 0xc0cc16dd6faf2ed5},
    {"forest", 0, 0x911a6110b02d68bd},    {"forest", 1, 0x911a6110b02d68bd},
    {"forest", 2, 0x911a6110b02d68bd},    {"forest", 3, 0x911a6110b02d68bd},
    {"rocket", 0, 0xeb40b4eb016c7d1a},    {"rocket", 1, 0xc012b4012cc443e6},
    {"rocket", 2, 0xe953bdd4fbb9ca7f},    {"rocket", 3, 0x35f38f03becac46f},
    {"baseout", 0, 0x01ecca5e270990cc},   {"baseout", 1, 0xfea080d89946d181},
    {"baseout", 2, 0xcf70aa9bdb5b35d7},   {"baseout", 3, 0x51a9341471bad60b},
    {"assault", 0, 0xa9447a94f721291c},   {"assault", 1, 0x4f7135ad14f19203},
    {"assault", 2, 0x4ec842c36a8b3144},   {"assault", 3, 0x576b4e1eae705553},
    {"sfm", 0, 0xe78ff8935836ca51},       {"sfm", 1, 0x26825115edec5348},
    {"sfm", 2, 0x46fe592f7e872d37},       {"sfm", 3, 0x9a8b3d5355b4db33},
    {"factory", 0, 0x2f2648baffc9e45b},   {"factory", 1, 0xc2eb30f853bfedd5},
    {"factory", 2, 0x764b7cf0b2e63132},   {"factory", 3, 0xb7ad487a6fb20c32},
    {"trainyard", 0, 0xbc01efc63cca2543}, {"trainyard", 1, 0x26207104fe6c1120},
    {"trainyard", 2, 0x68b1168612acd2d8}, {"trainyard", 3, 0x29f80b06d5a9f8b6},
    {"swf", 0, 0x1dcec0a27c874ed7},       {"swf", 1, 0xe8478c6927eecf10},
    {"swf", 2, 0xd3ac35cddbb63f13},       {"swf", 3, 0x89b7cff7d7b82a78},
    {"norway", 0, 0x97e6f497c86d342b},    {"norway", 1, 0x5231d08723ad75c4},
    {"norway", 2, 0x5526d0adacb61f01},    {"norway", 3, 0x8abb1e700f38a03e},
    {"xlabs", 0, 0xd9918090a54b6ffa},     {"xlabs", 1, 0xbef1e83dff6ac0fd},
    {"xlabs", 2, 0xa4287caf755d128b},     {"xlabs", 3, 0x815064a18a17c174},
    {"boss2", 0, 0xa2d514eb33f2522c},     {"boss2", 1, 0xad4568d62c4f0920},
    {"boss2", 2, 0x905302db712ac793},     {"boss2", 3, 0x21e1108c48102050},
    {"dam", 0, 0x6a33681c4a2b1abf},       {"dam", 1, 0xfae9f9b244effc06},
    {"dam", 2, 0xb8e2389283e378af},       {"dam", 3, 0xfe7e2f7522521563},
    {"village2", 0, 0x0e8ed76f91cda72c},  {"village2", 1, 0x530e88cd8265faee},
    {"village2", 2, 0x7b8c5b50be97051b},  {"village2", 3, 0x218d1e3b86dbb2a2},
    {"chateau", 0, 0xde355a64f3f0ce02},   {"chateau", 1, 0x18c9371b525d1fc8},
    {"chateau", 2, 0x2dc566b94c92de5c},   {"chateau", 3, 0x607b3c6020ced4ce},
    {"dark", 0, 0xbc0c2750b572abce},      {"dark", 1, 0x826ea35b7edbfa3f},
    {"dark", 2, 0xf49b7845e77e344f},      {"dark", 3, 0x003f17e690a5d8a0},
    {"dig", 0, 0x10b8759d112aa2cc},       {"dig", 1, 0x9d2a3d9669394e31},
    {"dig", 2, 0x79b777a9f5e53876},       {"dig", 3, 0x3750972717121b5a},
    {"castle", 0, 0x7840efa362b97c06},    {"castle", 1, 0x605c9565843d4f88},
    {"castle", 2, 0x2e9ea8149214c1af},    {"castle", 3, 0xdcf56f9fd613503a},
    {"end", 0, 0x8e7dd44063574352},       {"end", 1, 0x7f316ac381def2bf},
    {"end", 2, 0x6bfabf09c52bfaaf},       {"end", 3, 0xbdeae3f39f711285},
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
  level.set.monsters_match = lab.arg("match") != "0";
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
    "games/shooters_edge/games/rtcw/server/rtcw_tester.hpp (a campaign level played through by a "
    "bot)",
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
        {"match", "1", "whether those are as hard as the enemies they stand for"},
        {"ways", "0", "1: which triggers, doors and switches he can get to, and no play"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
