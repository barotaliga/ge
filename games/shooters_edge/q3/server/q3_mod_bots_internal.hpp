// Quake III Arena's bot library for a hosted game module, the parts its files share: the error
// numbers, the records' layouts in the module's memory, reading and writing them, the slots and
// the settings. Not part of the public API (q3_mod_bots.hpp).
//
// ge:summary Quake III Arena's bot library for a hosted module: records, slots, settings
// ge:summary q3_mod_bots*.cpp share
// ge:keywords q3 botlib bot-records record-layout
// ge:skill bots progs shooter
// ge:test tests/shooters_edge_q3_mod_host_test.cpp
#pragma once

#include "shooters_edge/q3/server/q3_mod_bots.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "brush/read.hpp"
#include "shooters_edge/q3/server/q3_aas_move.hpp"
#include "shooters_edge/q3/server/q3_aas_route.hpp"
#include "shooters_edge/q3/server/q3_aas_sample.hpp"
#include "shooters_edge/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/q3/server/q3_bot_world.hpp"
#include "shooters_edge/q3/server/q3_botmap.hpp"
#include "shooters_edge/q3/server/q3_botmap_ways.hpp"

namespace shooters_edge::server {
namespace gp = ge::progs;

namespace detail::q3_mod_bots {
// THE LIBRARY'S ERROR NUMBERS, as a module reads them: 0 is none, then the library's own faults
// from 1 and the faults of what a bot reads from 8.
constexpr int32_t kOk = 0;
enum Err : uint8_t { kNotSetUp = 1, kBadEntity, kNoMap, kCannotOpenMap };
enum ReadErr : uint8_t {
  kNoChat = 8,
  kNoItemWeights,
  kNoItemList,
  kNoWeaponWeights,
  kNoWeaponList
};

// THE RECORDS, field by field in the module's layout (four-byte words, a name 80 bytes).
constexpr int32_t kWord = 4, kHalf = 2, kVec = 3 * kWord, kNameField = 80;
constexpr int32_t kMessage = 256;  // a chat line's bytes, its end included
struct GoalAt {
  static constexpr int32_t kOrigin = 0, kArea = kOrigin + kVec, kMins = kArea + kWord,
                           kMaxs = kMins + kVec, kEntity = kMaxs + kVec, kNumber = kEntity + kWord,
                           kFlags = kNumber + kWord, kItem = kFlags + kWord, kSize = kItem + kWord;
};
struct InitMoveAt {
  static constexpr int32_t kOrigin = 0, kVelocity = kOrigin + kVec, kViewOffset = kVelocity + kVec,
                           kEntity = kViewOffset + kVec, kClient = kEntity + kWord,
                           kThinkTime = kClient + kWord, kPresence = kThinkTime + kWord,
                           kView = kPresence + kWord, kFlags = kView + kVec, kSize = kFlags + kWord;
};
struct MoveResultAt {
  static constexpr int32_t kFailure = 0, kWhy = kFailure + kWord, kBlocked = kWhy + kWord,
                           kBlocker = kBlocked + kWord, kTravel = kBlocker + kWord,
                           kFlags = kTravel + kWord, kWeapon = kFlags + kWord,
                           kDir = kWeapon + kWord, kView = kDir + kVec, kSize = kView + kVec;
};
struct InputAt {
  static constexpr int32_t kThinkTime = 0, kDir = kThinkTime + kWord, kSpeed = kDir + kVec,
                           kView = kSpeed + kWord, kActions = kView + kVec,
                           kWeapon = kActions + kWord, kSize = kWeapon + kWord;
};
struct HandOverAt {  // what the module hands over of one entity
  static constexpr int32_t kKind = 0, kFlags = kKind + kWord, kOrigin = kFlags + kWord,
                           kAngles = kOrigin + kVec, kOldOrigin = kAngles + kVec,
                           kMins = kOldOrigin + kVec, kMaxs = kMins + kVec, kGround = kMaxs + kVec,
                           kSolid = kGround + kWord, kModel = kSolid + kWord,
                           kModel2 = kModel + kWord, kFrame = kModel2 + kWord,
                           kEvent = kFrame + kWord, kEventParm = kEvent + kWord,
                           kPowerups = kEventParm + kWord, kWeapon = kPowerups + kWord,
                           kLegs = kWeapon + kWord, kTorso = kLegs + kWord, kSize = kTorso + kWord;
};
struct EntityInfoAt {  // what the library knows of one entity
  static constexpr int32_t kValid = 0, kKind = kValid + kWord, kFlags = kKind + kWord,
                           kAt = kFlags + kWord, kSince = kAt + kWord, kNumber = kSince + kWord,
                           kOrigin = kNumber + kWord, kAngles = kOrigin + kVec,
                           kOldOrigin = kAngles + kVec, kBefore = kOldOrigin + kVec,
                           kMins = kBefore + kVec, kMaxs = kMins + kVec, kGround = kMaxs + kVec,
                           kSolid = kGround + kWord, kModel = kSolid + kWord,
                           kModel2 = kModel + kWord, kFrame = kModel2 + kWord,
                           kEvent = kFrame + kWord, kEventParm = kEvent + kWord,
                           kPowerups = kEventParm + kWord, kWeapon = kPowerups + kWord,
                           kLegs = kWeapon + kWord, kTorso = kLegs + kWord, kSize = kTorso + kWord;
};
struct AreaInfoAt {
  static constexpr int32_t kContents = 0, kFlags = kContents + kWord, kPresence = kFlags + kWord,
                           kCluster = kPresence + kWord, kMins = kCluster + kWord,
                           kMaxs = kMins + kVec, kCenter = kMaxs + kVec, kSize = kCenter + kVec;
};
struct ForesightAt {  // a body's move foreseen, its last line's stop inside it
  static constexpr int32_t kEnd = 0, kEndArea = kEnd + kVec, kVelocity = kEndArea + kWord,
                           kLineStartSolid = kVelocity + kVec,
                           kLineFraction = kLineStartSolid + kWord,
                           kLineEnd = kLineFraction + kWord, kLineEntity = kLineEnd + kVec,
                           kLineLastArea = kLineEntity + kWord, kLineArea = kLineLastArea + kWord,
                           kLinePlane = kLineArea + kWord, kPresence = kLinePlane + kWord,
                           kStoppedBy = kPresence + kWord, kEndContents = kStoppedBy + kWord,
                           kTime = kEndContents + kWord, kFrames = kTime + kWord,
                           kSize = kFrames + kWord;
};
struct RouteAt {  // a route foreseen
  static constexpr int32_t kEnd = 0, kEndArea = kEnd + kVec, kStoppedBy = kEndArea + kWord,
                           kEndContents = kStoppedBy + kWord, kEndTravel = kEndContents + kWord,
                           kAreas = kEndTravel + kWord, kTime = kAreas + kWord,
                           kSize = kTime + kWord;
};
struct DetourAt {  // a goal for another way round, 24 bytes each
  static constexpr int32_t kOrigin = 0, kArea = kOrigin + kVec, kStartTime = kArea + kWord,
                           kGoalTime = kStartTime + kHalf, kExtraTime = kGoalTime + kHalf,
                           kSize = kExtraTime + kWord;
};
struct ConsoleAt {  // a console line as the module reads it (its list links left as they are)
  static constexpr int32_t kHandle = 0, kTime = kHandle + kWord, kType = kTime + kWord,
                           kText = kType + kWord, kSize = kText + kMessage;
};
struct MatchAt {  // a matched line: the text, the kinds, each variable's place (one byte) and size
  static constexpr int32_t kVariableSize = 2 * kWord, kVariableCount = 8;
  static constexpr int32_t kText = 0, kType = kText + kMessage, kSubtype = kType + kWord,
                           kVariables = kSubtype + kWord,
                           kSize = kVariables + kVariableCount * kVariableSize;
};
struct ProjectileAt {
  static constexpr int32_t kName = 0, kModel = kName + kNameField, kFlags = kModel + kNameField,
                           kGravity = kFlags + kWord, kDamage = kGravity + kWord,
                           kRadius = kDamage + kWord, kSightDamage = kRadius + kWord,
                           kDamageKind = kSightDamage + kWord, kHealthGain = kDamageKind + kWord,
                           kPush = kHealthGain + kWord, kFuse = kPush + kWord,
                           kBounce = kFuse + kWord, kBounceLoss = kBounce + kWord,
                           kBounceStop = kBounceLoss + kWord, kSize = kBounceStop + kWord;
};
struct WeaponAt {
  static constexpr int32_t kValid = 0, kNumber = kValid + kWord, kName = kNumber + kWord,
                           kModel = kName + kNameField, kLevel = kModel + kNameField,
                           kSlot = kLevel + kWord, kFlags = kSlot + kWord,
                           kProjectile = kFlags + kWord, kShots = kProjectile + kNameField,
                           kSpreadAcross = kShots + kWord, kSpreadUp = kSpreadAcross + kWord,
                           kSpeed = kSpreadUp + kWord, kAcceleration = kSpeed + kWord,
                           kRecoil = kAcceleration + kWord, kOffset = kRecoil + kVec,
                           kAngleOffset = kOffset + kVec, kExtraUp = kAngleOffset + kVec,
                           kAmmoPerShot = kExtraUp + kWord, kAmmoSlot = kAmmoPerShot + kWord,
                           kRaise = kAmmoSlot + kWord, kReload = kRaise + kWord,
                           kSpinUp = kReload + kWord, kSpinDown = kSpinUp + kWord,
                           kFired = kSpinDown + kWord, kSize = kFired + ProjectileAt::kSize;
};
struct TokenAt {  // a script token: kind, its sub kind, whole and fraction values, its text
  static constexpr int32_t kTextSize = 1024;
  static constexpr int32_t kKind = 0, kSubkind = kKind + kWord, kWhole = kSubkind + kWord,
                           kFraction = kWhole + kWord, kText = kFraction + kWord,
                           kSize = kText + kTextSize;
};
constexpr int32_t kInventory = 256;  // an inventory's slots

// A token's kinds and a number's sub kinds as a module reads them.
constexpr int32_t kTokenText = 1, kTokenLetter = 2, kTokenNumber = 3, kTokenName = 4,
                  kTokenMark = 5;
constexpr int32_t kNumberDecimal = 0x8, kNumberFraction = 0x800, kNumberWhole = 0x1000;

// How a route foresight stops (bits).
constexpr int32_t kRouteNone = 0, kRouteNoWay = 1, kRouteUseKind = 2, kRouteEnterContents = 4,
                  kRouteEnterArea = 8;
// Which areas a detour may go round (bits).
constexpr int32_t kDetourAll = 1, kDetourClusterPortals = 2, kDetourViewPortals = 4;

using q3vm_bytes = uint8_t*;

template <typename T>
inline void put(uint8_t* p, T v) {
  std::memcpy(p, &v, sizeof v);
}
template <typename T>
inline T take(const uint8_t* p) {
  T v;
  std::memcpy(&v, p, sizeof v);
  return v;
}
inline void put_vec(uint8_t* p, sh::Vec3f v) {
  put(p, v.x);
  put(p + 4, v.y);
  put(p + 8, v.z);
}
inline sh::Vec3f take_vec(const uint8_t* p) {
  return {take<float>(p), take<float>(p + 4), take<float>(p + 8)};
}

// A byte the module stores signed, read back as its value (-128 to 127).
inline int32_t signed_byte(uint8_t b) { return b > 127 ? static_cast<int32_t>(b) - 256 : b; }

inline float as_float(int32_t bits) {
  float f;
  std::memcpy(&f, &bits, sizeof f);
  return f;
}
inline int32_t float_bits(float f) {
  int32_t bits;
  std::memcpy(&bits, &f, sizeof bits);
  return bits;
}

// The module's memory at `addr` for `size` bytes, null for address 0 (and on a fault).
inline uint8_t* at(gp::Qvm& vm, int32_t addr, int32_t size, const char* what) {
  if (addr == 0) return nullptr;
  return gp::qvm_ptr(vm, addr, static_cast<uint32_t>(size), what);
}
inline sh::Vec3f vec_arg(gp::Qvm& vm, int32_t addr) {
  const uint8_t* p = at(vm, addr, 12, "a vector");
  return p != nullptr ? take_vec(p) : sh::Vec3f{};
}
inline std::string text_arg(gp::Qvm& vm, int32_t addr) {
  if (addr == 0) return {};
  return std::string(gp::qvm_string(vm, addr, "a text"));
}
// `text` into the module's buffer of `size` bytes, cut to fit and ended.
inline void hand_text(gp::Qvm& vm, int32_t to, int32_t size, std::string_view text) {
  if (size <= 0) return;
  uint8_t* p = at(vm, to, size, "a text buffer");
  if (p == nullptr) return;
  const size_t n = std::min(text.size(), static_cast<size_t>(size - 1));
  std::memcpy(p, text.data(), n);
  p[n] = 0;
}
// A fixed text field of `size` bytes: the text cut to fit and the rest zeroed.
inline void put_field(uint8_t* p, int32_t size, std::string_view text) {
  std::memset(p, 0, static_cast<size_t>(size));
  std::memcpy(p, text.data(), std::min(text.size(), static_cast<size_t>(size - 1)));
}

inline Q3BotGoal take_goal(const uint8_t* p) {
  Q3BotGoal g;
  g.origin = take_vec(p + GoalAt::kOrigin);
  g.area = take<int32_t>(p + GoalAt::kArea);
  g.mins = take_vec(p + GoalAt::kMins);
  g.maxs = take_vec(p + GoalAt::kMaxs);
  g.entity = take<int32_t>(p + GoalAt::kEntity);
  g.number = take<int32_t>(p + GoalAt::kNumber);
  g.flags = take<int32_t>(p + GoalAt::kFlags);
  g.item = take<int32_t>(p + GoalAt::kItem);
  return g;
}
inline void put_goal(uint8_t* p, const Q3BotGoal& g) {
  put_vec(p + GoalAt::kOrigin, g.origin);
  put(p + GoalAt::kArea, g.area);
  put_vec(p + GoalAt::kMins, g.mins);
  put_vec(p + GoalAt::kMaxs, g.maxs);
  put(p + GoalAt::kEntity, g.entity);
  put(p + GoalAt::kNumber, g.number);
  put(p + GoalAt::kFlags, g.flags);
  put(p + GoalAt::kItem, g.item);
}
inline std::optional<Q3BotGoal> goal_arg(gp::Qvm& vm, int32_t addr) {
  const uint8_t* p = at(vm, addr, GoalAt::kSize, "a goal");
  if (p == nullptr) return std::nullopt;
  return take_goal(p);
}
inline bool goal_out(gp::Qvm& vm, int32_t addr, const Q3BotGoal& g) {
  uint8_t* p = at(vm, addr, GoalAt::kSize, "a goal");
  if (p != nullptr) put_goal(p, g);
  return p != nullptr;
}
// A bot's inventory: its 256 slots.
inline std::vector<int32_t> inventory_arg(gp::Qvm& vm, int32_t addr) {
  std::vector<int32_t> inv(kInventory);
  if (const uint8_t* p = at(vm, addr, kInventory * kWord, "an inventory"))
    std::memcpy(inv.data(), p, inv.size() * sizeof(int32_t));
  return inv;
}

// THE SLOTS: a number 1 to kQ3BotSlots that holds a state, or null.
template <typename T>
inline T* slot(std::vector<std::optional<T>>& v, int32_t n) {
  if (n <= 0 || n >= static_cast<int32_t>(v.size())) return nullptr;
  std::optional<T>& held = v[static_cast<size_t>(n)];
  return held.has_value() ? &held.value() : nullptr;
}
// The first free number, 0 when none is.
template <typename T>
inline int32_t take_slot(std::vector<std::optional<T>>& v, T state) {
  for (size_t n = 1; n < v.size(); ++n)
    if (!v[n]) {
      v[n] = std::move(state);
      return static_cast<int32_t>(n);
    }
  return 0;
}
template <typename T>
inline void free_slot(std::vector<std::optional<T>>& v, int32_t n) {
  if (n > 0 && n < static_cast<int32_t>(v.size())) v[static_cast<size_t>(n)].reset();
}

inline void say(Q3ModBots& b, const std::string& line) {
  if (b.print) b.print(line + "\n");
}
// What the library's readers noted, printed once.
inline void print_notes(Q3ModBots& b, std::vector<std::string>& notes) {
  for (const std::string& n : notes) say(b, n);
  notes.clear();
}
inline void print_all_notes(Q3ModBots& b) {
  print_notes(b, b.characters.notes);
  print_notes(b, b.weights.notes);
  print_notes(b, b.items.notes);
  print_notes(b, b.chat.notes);
}

inline float setting(const Q3ModBots& b, std::string_view name, float fallback) {
  const std::string text = q3_bot_setting(b.settings, name);
  return text.empty() ? fallback : static_cast<float>(std::atof(text.c_str()));
}
inline std::string setting_text(const Q3ModBots& b, std::string_view name,
                                std::string_view fallback) {
  std::string text = q3_bot_setting(b.settings, name);
  return text.empty() ? std::string(fallback) : text;
}

// A library file by its name in the bot folder, the global defines before its first line.
inline ge::gen3::ScriptOpen bot_files(Q3ModBots& b) {
  return [&b](const std::string& path, std::string& text) {
    if (!b.read || !b.read("botfiles/" + path, text)) return false;
    std::string head;
    for (const std::string& d : b.defines) head += "#define " + d + "\n";
    text.insert(0, head);
    return true;
  };
}

inline Q3BotHands* hands_of(Q3ModBots& b, int32_t client) {
  if (!b.lib || client < 0 || client >= static_cast<int32_t>(b.lib->hands.size())) return nullptr;
  return &b.lib->hands[static_cast<size_t>(client)];
}

int32_t set_up(Q3ModBots& b);
void shut_down(Q3ModBots& b);
int32_t load_map(Q3ModBots& b, const std::string& name);
int32_t update_entity(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr);
const ge::brush::Entity* map_entity(const Q3ModBots& b, int32_t n);
bool map_key(const Q3ModBots& b, int32_t n, const std::string& key, std::string& value);
bool area_ok(const Q3ModBots& b, int32_t area);
int32_t travel_time(Q3ModBots& b, int32_t area, const sh::Vec3f* origin, int32_t goal,
                    int32_t allowed);
int32_t predict_route(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
int32_t detours(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
int32_t foresee(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
void entity_info(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr);
int32_t area_info(Q3ModBots& b, gp::Qvm& vm, int32_t area, int32_t addr);
int32_t open_area(Q3ModBots& b, int32_t area, int32_t open);
int32_t box_areas(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
int32_t line_areas(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
void hands_in(Q3ModBots& b, gp::Qvm& vm, int32_t client, float think_time, int32_t addr);
void act(Q3ModBots& b, int32_t client, int32_t bit);
void bot_command(Q3ModBots& b, int32_t client, const std::string& line);
Q3BotMoveInit move_init(const uint8_t* p);
void move_to_goal(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
void weapon_info(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr);
int32_t load_source(Q3ModBots& b, const std::string& path);
int32_t read_token(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr);
int32_t source_place(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
int32_t setup_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
int32_t area_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
int32_t hand_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
int32_t character_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);
int32_t chat_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a);

}  // namespace detail::q3_mod_bots

}  // namespace shooters_edge::server
