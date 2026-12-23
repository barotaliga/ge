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
#include "save/xxh64.hpp"
#include "shooters_edge/rtcw/defs/rtcw_camera_path.hpp"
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
constexpr std::array<Golden, 88> kGoldens = {{
    {"escape1", 0, 0x9466834a8372b4be},   {"escape1", 1, 0xa31618d538b8912d},
    {"escape1", 2, 0x6ef515cd80d9cac2},   {"escape1", 3, 0x00960126339e5413},
    {"escape2", 0, 0x977767293a863e2a},   {"escape2", 1, 0x45334037fc55c62a},
    {"escape2", 2, 0x0e27586a34368dec},   {"escape2", 3, 0x22a96349f46b45ee},
    {"tram", 0, 0x27cdb9c9a0cb0592},      {"tram", 1, 0x6a382dfba363186a},
    {"tram", 2, 0xb56d8ef1379894e9},      {"tram", 3, 0x1ec28e4e989e9b05},
    {"village1", 0, 0xdef5abfe551b0526},  {"village1", 1, 0xd0aacf6c468d5d77},
    {"village1", 2, 0xeac17637a9ff3f6a},  {"village1", 3, 0x412a1025e131d9ec},
    {"crypt1", 0, 0x2415417785570b4f},    {"crypt1", 1, 0x97d067a92fc3ca49},
    {"crypt1", 2, 0xf3d994084b557f5c},    {"crypt1", 3, 0x2e19f2eca9f59a2e},
    {"crypt2", 0, 0x6dd9f6d5cf27f49d},    {"crypt2", 1, 0x45825695e3daea77},
    {"crypt2", 2, 0xc2901b5a9305f488},    {"crypt2", 3, 0x19ee32a7079cde68},
    {"church", 0, 0x3d18f7d02d9e03f5},    {"church", 1, 0xd682741832c69942},
    {"church", 2, 0x9ce32771cbcef4aa},    {"church", 3, 0xd60392ecfdc217b7},
    {"boss1", 0, 0x93708e14fe6e5157},     {"boss1", 1, 0x7c3b132932a2cb39},
    {"boss1", 2, 0x7c59b917abadcc4c},     {"boss1", 3, 0x088e6ef66ed47151},
    {"sfm", 0, 0x2e1e197a64e8245e},       {"sfm", 1, 0x1984cb623a8e32b6},
    {"sfm", 2, 0x3a7574d4d00829d3},       {"sfm", 3, 0xd3c409db17bdbab0},
    {"factory", 0, 0x761719caf84d1479},   {"factory", 1, 0x8ccb28fbbc380621},
    {"factory", 2, 0x30c36be93c0ece88},   {"factory", 3, 0xa00ef974a0f5f09a},
    {"trainyard", 0, 0xcf8e3fabd1da6f4b}, {"trainyard", 1, 0x72941aa946f6cfc4},
    {"trainyard", 2, 0x016f4a578c80befa}, {"trainyard", 3, 0x64a432cf2258e984},
    {"swf", 0, 0x2b3adc58e052cb16},       {"swf", 1, 0x6061ce153c53d577},
    {"swf", 2, 0xa250a27d38b08b2c},       {"swf", 3, 0xb571f388c00e3fb1},
    {"norway", 0, 0x4e06b078341198a2},    {"norway", 1, 0xad3bf5a186580ce8},
    {"norway", 2, 0xfa15d89c77a95707},    {"norway", 3, 0x59b75686db98120d},
    {"xlabs", 0, 0x5f50220416b7b891},     {"xlabs", 1, 0xb7e02744200b0920},
    {"xlabs", 2, 0xc4bb442f4c47221b},     {"xlabs", 3, 0x06fc3c79713a66fa},
    {"boss2", 0, 0xe7a41a47e49fdc23},     {"boss2", 1, 0x24e5b500224dd094},
    {"boss2", 2, 0xc35024a751631010},     {"boss2", 3, 0xd0d66aceccae6fa8},
    {"dam", 0, 0x1adf72619f7891a3},       {"dam", 1, 0xc085d1b0cda18f67},
    {"dam", 2, 0x907bbde5a84be93f},       {"dam", 3, 0x7e6c64ea5165be7f},
    {"village2", 0, 0xb3862c4e2e1e58b3},  {"village2", 1, 0x19c3b499ecd3f69e},
    {"village2", 2, 0xd5fe9282843eb7cd},  {"village2", 3, 0x2acc5365c888c8a5},
    {"chateau", 0, 0x8869deeea27bb61f},   {"chateau", 1, 0x3e3a2c2460cd602b},
    {"chateau", 2, 0xb392230b08bb39ad},   {"chateau", 3, 0x8bf6a5dde7052e90},
    {"dark", 0, 0x3ac17df9e76bf119},      {"dark", 1, 0x99511b51e2e8592b},
    {"dark", 2, 0xba14b6926e8a44e8},      {"dark", 3, 0x00185c1b7a498838},
    {"dig", 0, 0xf291dc4e80472c8e},       {"dig", 1, 0xa72bf962e2a975ec},
    {"dig", 2, 0xd0ed9ff2d0ff6c97},       {"dig", 3, 0x0063cd0b8f3b5302},
    {"castle", 0, 0xfef4f2f1223ba7af},    {"castle", 1, 0xda67f88d5c614729},
    {"castle", 2, 0x79c76ddf70353b0f},    {"castle", 3, 0xe3b9d151841fd1cd},
    {"end", 0, 0x5c60c7da9da49cb9},       {"end", 1, 0xf393653091a7db2b},
    {"end", 2, 0xc2c508bb3136d61d},       {"end", 3, 0x70b2b9ff2b6e790c},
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

// What stands shut on the way to a place, the first he comes to first.
void say_bars(const sv::RtcwGameRules& r, sv::RtcwWays& ways, sv::sh::Vec3f lo, sv::sh::Vec3f hi) {
  for (const int32_t entity : sv::rtcw_way_bars(r, ways, 0, lo, hi)) {
    const sv::RtcwSpEntity& e = r.game.sp[size_t(entity)];
    std::printf("       shut off by %d %s %s\n", entity, e.class_name.c_str(),
                e.target_name.c_str());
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
    std::printf("%s %5.1f s %4d %-20s name %s target %s at %.0f %.0f %.0f\n",
                way.found ? "way   " : "no way", way.seconds, e.number, e.class_name.c_str(),
                e.target_name.c_str(), e.target.c_str(), double(box.absmin.x + box.absmax.x) / 2,
                double(box.absmin.y + box.absmax.y) / 2, double(box.absmin.z));
    if (!way.found) say_bars(r, ways, box.absmin - beside, box.absmax + beside);
  }
  for (int32_t i = 1; i < sv::kRtcwGameClients; ++i) {
    const int32_t cast = r.campaign.cast_in[size_t(i)];
    if (cast < 0 || r.game.clients[size_t(i)].stats[gc::kRtcwStatHealth] <= 0) continue;
    const sv::RtcwShared& box = r.game.ents[size_t(i)].r;
    const auto way = sv::rtcw_way_find(r, ways, 0, box.absmin, box.absmax);
    const sv::RtcwCampaignCast& c = r.campaign.casts[size_t(cast)];
    std::printf("%s %5.1f s %4d %s %s team %d at %.0f %.0f %.0f\n", way.found ? "way   " : "no way",
                way.seconds, i, c.name.c_str(), box.linked ? "awake" : "asleep", c.setup.team,
                double(box.origin.x), double(box.origin.y), double(box.origin.z));
  }
  std::printf("%zu places felt out\n", ways.known->memory.looks());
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
  int loads = 0, strands = 0;

  void keep(const Play& p) {
    const sv::RtcwGameRules& r = *p.rules;
    const int32_t now = r.game.level_time;
    const int32_t health = r.game.clients[0].stats[gc::kRtcwStatHealth];
    // The game saves by itself as a level begins.
    const bool first = kept_.empty() && loads == 0;
    if (!first && (now - last_ < kSaveEveryMs || now - p.tester.quiet_since < kSaveQuietMs)) return;
    if (!first && health < kSaveLeast) return;  // one at death's door is no place to go on from
    if (health < kSaveHealth && now - last_ < kSaveHurtMs) return;
    if (r.game.clients[0].velocity[2] < -kSaveFalling) return;  // nor is one on his way down a pit
    Kept kept;
    std::string why;
    if (!sv::rtcw_save(r, 1, kept.bytes, why)) return;
    if (p.tester.step > furthest_) setbacks_ = 0;
    furthest_ = std::max(furthest_, p.tester.step);
    kept.tester = p.tester;
    kept_.push_back(std::move(kept));
    last_ = now;
  }

  // Stuck for good, he gives up on what he saved since he began the step he is at, as a person
  // does who can get no further. False when he has done so too often: the level itself is at fault.
  bool strand(const Play& p) {
    if (strands == kMostStrands) return false;
    ++strands;
    while (kept_.size() > 1 && kept_.back().tester.step_since == p.tester.step_since)
      kept_.pop_back();
    return true;
  }

  // The last save he can still go on from, in `p`: at the last the level's start, however often he
  // has been back there. False when there is none, or `error`.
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
  static constexpr float kSaveFalling = 300;  // units a second
  static constexpr int kTriesOfOne = 4, kMostStrands = 2;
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
      t.feet.next(), t.way.steps.size(), double(to.x), double(to.y), double(to.z));
  if (t.hunted < 0) return;
  const sv::sh::Vec3f prey = r.game.ents[size_t(t.hunted)].r.origin;
  std::printf("%6d hunts %d at %.0f %.0f %.0f\n", now, t.hunted, double(prey.x), double(prey.y),
              double(prey.z));
}

void say_command(const Play& p, const gc::RtcwCommand& cmd) {
  const sv::RtcwTester& t = p.tester;
  const gc::RtcwPlayerState& ps = p.rules->game.clients[0];
  const sv::sb::WayPace to =
      t.feet.next() < t.way.steps.size() ? t.way.steps[t.feet.next()] : sv::sb::WayPace{};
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
    // Dead, or the mission lost, or stuck.
    const bool failed = r.campaign.leave == sv::RtcwLeaveNow::kRestart;
    const bool stuck = now - p.tester.step_since > kStuckMs;
    if (failed || ps.stats[gc::kRtcwStatHealth] <= 0 || (stuck && saves.strand(p))) {
      if (saves.loads == most_loads || !saves.load(level, p, error)) break;
      now = p.rules->game.level_time;
      const char* why = failed ? "failed" : "dead";
      if (stuck) why = "stuck";
      if (talks > 0) std::printf("%6d %s, and back at his save\n", now, why);
      continue;
    }
    saves.keep(p);
    if (stuck) {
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
  lab.metric("stuck", saves.strands, "count");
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
