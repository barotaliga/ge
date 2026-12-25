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
    {"escape1", 0, 0x6ec85473ff218188},   {"escape1", 1, 0xd83b68721b716a18},
    {"escape1", 2, 0xb2cdb7f446e184b9},   {"escape1", 3, 0xbdfb2c9575b65f65},
    {"escape2", 0, 0x20cf126b0688e146},   {"escape2", 1, 0x5c087d511aebb007},
    {"escape2", 2, 0xf441c01df75911fc},   {"escape2", 3, 0xa0ae9334e66e63fd},
    {"tram", 0, 0xc787e2f89f140629},      {"tram", 1, 0x4b0e8d6d2317777b},
    {"tram", 2, 0xd9bfdb3fb0677744},      {"tram", 3, 0x57912975400a30fa},
    {"village1", 0, 0xf300a316c65d7d9a},  {"village1", 1, 0xb12753a381ace7d9},
    {"village1", 2, 0xd8fa44f4f8057e98},  {"village1", 3, 0x1777c1e62bf3a512},
    {"crypt1", 0, 0x49b3961db7c59a36},    {"crypt1", 1, 0x9e192e1131492401},
    {"crypt1", 2, 0x837b0fde182e0666},    {"crypt1", 3, 0x469b55242da237d7},
    {"crypt2", 0, 0xb4b798380e38dacb},    {"crypt2", 1, 0xc918b63718ec7ab7},
    {"crypt2", 2, 0x525fb2859843120e},    {"crypt2", 3, 0x988f6199afe40937},
    {"church", 0, 0x4fbc4ee205e54b09},    {"church", 1, 0x7932e923dcb36540},
    {"church", 2, 0x621fd67d5c469a15},    {"church", 3, 0x6cfead3df3da24b8},
    {"boss1", 0, 0xf89141492df081d1},     {"boss1", 1, 0x6c04af0b6aaa8d31},
    {"boss1", 2, 0x3540ab7eb928d6dd},     {"boss1", 3, 0x4fb4f1441d358322},
    {"forest", 0, 0xc9e0e54daa5f2371},    {"forest", 1, 0xc9e0e54daa5f2371},
    {"forest", 2, 0xc9e0e54daa5f2371},    {"forest", 3, 0xc9e0e54daa5f2371},
    {"rocket", 0, 0x442b3bb6440b75a2},    {"rocket", 1, 0x093c0464474f6126},
    {"rocket", 2, 0x3b041b681468dd13},    {"rocket", 3, 0x0a16152f32699f30},
    {"baseout", 0, 0x8791fe8dc0800a63},   {"baseout", 1, 0x2af393788df5546d},
    {"baseout", 2, 0x120e80e3fb38a8ac},   {"baseout", 3, 0x7a9e208831f3e33d},
    {"assault", 0, 0x4603552215074ada},   {"assault", 1, 0x09310eae8c04d4f0},
    {"assault", 2, 0x6c7cce09208121bc},   {"assault", 3, 0xa0cba5d30de2a983},
    {"sfm", 0, 0x48d14d653119f075},       {"sfm", 1, 0x0b15e3ee2d0af6d1},
    {"sfm", 2, 0xdef5becc7ed48f1c},       {"sfm", 3, 0x376c4c99f7bf6d58},
    {"factory", 0, 0x4a316c4e56f4bc30},   {"factory", 1, 0x42a830ab58fc0ba4},
    {"factory", 2, 0x24d10e74c2dccd36},   {"factory", 3, 0x6fa3997db7840349},
    {"trainyard", 0, 0x331fe05dd6458d58}, {"trainyard", 1, 0xe29062f0289f70cd},
    {"trainyard", 2, 0xbf28ff9c362c8870}, {"trainyard", 3, 0xaa54e1f27ddee694},
    {"swf", 0, 0x6479b4f777eda25b},       {"swf", 1, 0x3b61e582618060b1},
    {"swf", 2, 0xfb824e2db84ce413},       {"swf", 3, 0xcd21c4cfa2ab3952},
    {"norway", 0, 0x8c2b5e948158a1a7},    {"norway", 1, 0xb9c5c552164387a9},
    {"norway", 2, 0x0fb73ac84090d68b},    {"norway", 3, 0xcfcf76aec247a57c},
    {"xlabs", 0, 0x7e8527ac8758f82c},     {"xlabs", 1, 0xc339c8148c60efe0},
    {"xlabs", 2, 0x61be9ec5f0aee3a2},     {"xlabs", 3, 0x2ae4a42921ba76fd},
    {"boss2", 0, 0x3b9c0f5b9acac00c},     {"boss2", 1, 0xfaff514538275c2c},
    {"boss2", 2, 0xe2dbac9c446fed05},     {"boss2", 3, 0x96fe78217ff5b07a},
    {"dam", 0, 0x21c171eef85c6b50},       {"dam", 1, 0xf5d8beb3629cdc53},
    {"dam", 2, 0xec7ff42ee5532e05},       {"dam", 3, 0xf2ad86d7fb975db9},
    {"village2", 0, 0x9d5f4d78966a79aa},  {"village2", 1, 0x550740522eedba21},
    {"village2", 2, 0xb158eaede88aadd1},  {"village2", 3, 0xb2a09993557a8148},
    {"chateau", 0, 0xeac0fda82e1468b8},   {"chateau", 1, 0x5bfeb02e3e7b35e1},
    {"chateau", 2, 0x7072283a7d2ff902},   {"chateau", 3, 0x16ebed7947471ebb},
    {"dark", 0, 0x6014ef0f48b581d0},      {"dark", 1, 0x8181a558fe1f7a23},
    {"dark", 2, 0xd137abdc0846361d},      {"dark", 3, 0xa5e7fd98474b0151},
    {"dig", 0, 0x6343264c5e0ff812},       {"dig", 1, 0xe327dfab2f1fa92c},
    {"dig", 2, 0xb4ddf08a5651ad06},       {"dig", 3, 0x799058d8059e4814},
    {"castle", 0, 0xe626456a8510810a},    {"castle", 1, 0x57120226fad62d2a},
    {"castle", 2, 0x200a0bcf26245de9},    {"castle", 3, 0xef86d20bf113844d},
    {"end", 0, 0x680fda40cadad45c},       {"end", 1, 0x821ae7ef0a54df2a},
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
