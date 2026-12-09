// Quake III Arena's bot library as a hosted game module calls it (q3_mod_bots.hpp): the records
// in the module's memory, the library's state, and the answers by subject.
//
// ge:summary Quake III Arena's bot library for a hosted game module: records and answers
// ge:keywords q3 botlib bot-library hosted-module qagame trap-calls bot-records
// ge:skill bots progs shooter
// ge:test tests/shooters_edge_q3_mod_host_test.cpp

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

namespace {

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
void put(uint8_t* p, T v) {
  std::memcpy(p, &v, sizeof v);
}
template <typename T>
T take(const uint8_t* p) {
  T v;
  std::memcpy(&v, p, sizeof v);
  return v;
}
void put_vec(uint8_t* p, sh::Vec3f v) {
  put(p, v.x);
  put(p + 4, v.y);
  put(p + 8, v.z);
}
sh::Vec3f take_vec(const uint8_t* p) {
  return {take<float>(p), take<float>(p + 4), take<float>(p + 8)};
}

// A byte the module stores signed, read back as its value (-128 to 127).
int32_t signed_byte(uint8_t b) { return b > 127 ? static_cast<int32_t>(b) - 256 : b; }

float as_float(int32_t bits) {
  float f;
  std::memcpy(&f, &bits, sizeof f);
  return f;
}
int32_t float_bits(float f) {
  int32_t bits;
  std::memcpy(&bits, &f, sizeof bits);
  return bits;
}

// The module's memory at `addr` for `size` bytes, null for address 0 (and on a fault).
uint8_t* at(gp::Qvm& vm, int32_t addr, int32_t size, const char* what) {
  if (addr == 0) return nullptr;
  return gp::qvm_ptr(vm, addr, static_cast<uint32_t>(size), what);
}
sh::Vec3f vec_arg(gp::Qvm& vm, int32_t addr) {
  const uint8_t* p = at(vm, addr, 12, "a vector");
  return p != nullptr ? take_vec(p) : sh::Vec3f{};
}
std::string text_arg(gp::Qvm& vm, int32_t addr) {
  if (addr == 0) return {};
  return std::string(gp::qvm_string(vm, addr, "a text"));
}
// `text` into the module's buffer of `size` bytes, cut to fit and ended.
void hand_text(gp::Qvm& vm, int32_t to, int32_t size, std::string_view text) {
  if (size <= 0) return;
  uint8_t* p = at(vm, to, size, "a text buffer");
  if (p == nullptr) return;
  const size_t n = std::min(text.size(), static_cast<size_t>(size - 1));
  std::memcpy(p, text.data(), n);
  p[n] = 0;
}
// A fixed text field of `size` bytes: the text cut to fit and the rest zeroed.
void put_field(uint8_t* p, int32_t size, std::string_view text) {
  std::memset(p, 0, static_cast<size_t>(size));
  std::memcpy(p, text.data(), std::min(text.size(), static_cast<size_t>(size - 1)));
}

Q3BotGoal take_goal(const uint8_t* p) {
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
void put_goal(uint8_t* p, const Q3BotGoal& g) {
  put_vec(p + GoalAt::kOrigin, g.origin);
  put(p + GoalAt::kArea, g.area);
  put_vec(p + GoalAt::kMins, g.mins);
  put_vec(p + GoalAt::kMaxs, g.maxs);
  put(p + GoalAt::kEntity, g.entity);
  put(p + GoalAt::kNumber, g.number);
  put(p + GoalAt::kFlags, g.flags);
  put(p + GoalAt::kItem, g.item);
}
std::optional<Q3BotGoal> goal_arg(gp::Qvm& vm, int32_t addr) {
  const uint8_t* p = at(vm, addr, GoalAt::kSize, "a goal");
  if (p == nullptr) return std::nullopt;
  return take_goal(p);
}
bool goal_out(gp::Qvm& vm, int32_t addr, const Q3BotGoal& g) {
  uint8_t* p = at(vm, addr, GoalAt::kSize, "a goal");
  if (p != nullptr) put_goal(p, g);
  return p != nullptr;
}
// A bot's inventory: its 256 slots.
std::vector<int32_t> inventory_arg(gp::Qvm& vm, int32_t addr) {
  std::vector<int32_t> inv(kInventory);
  if (const uint8_t* p = at(vm, addr, kInventory * kWord, "an inventory"))
    std::memcpy(inv.data(), p, inv.size() * sizeof(int32_t));
  return inv;
}

// THE SLOTS: a number 1 to kQ3BotSlots that holds a state, or null.
template <typename T>
T* slot(std::vector<std::optional<T>>& v, int32_t n) {
  if (n <= 0 || n >= static_cast<int32_t>(v.size())) return nullptr;
  std::optional<T>& held = v[static_cast<size_t>(n)];
  return held.has_value() ? &held.value() : nullptr;
}
// The first free number, 0 when none is.
template <typename T>
int32_t take_slot(std::vector<std::optional<T>>& v, T state) {
  for (size_t n = 1; n < v.size(); ++n)
    if (!v[n]) {
      v[n] = std::move(state);
      return static_cast<int32_t>(n);
    }
  return 0;
}
template <typename T>
void free_slot(std::vector<std::optional<T>>& v, int32_t n) {
  if (n > 0 && n < static_cast<int32_t>(v.size())) v[static_cast<size_t>(n)].reset();
}

void say(Q3ModBots& b, const std::string& line) {
  if (b.print) b.print(line + "\n");
}
// What the library's readers noted, printed once.
void print_notes(Q3ModBots& b, std::vector<std::string>& notes) {
  for (const std::string& n : notes) say(b, n);
  notes.clear();
}
void print_all_notes(Q3ModBots& b) {
  print_notes(b, b.characters.notes);
  print_notes(b, b.weights.notes);
  print_notes(b, b.items.notes);
  print_notes(b, b.chat.notes);
}

float setting(const Q3ModBots& b, std::string_view name, float fallback) {
  const std::string text = q3_bot_setting(b.settings, name);
  return text.empty() ? fallback : static_cast<float>(std::atof(text.c_str()));
}
std::string setting_text(const Q3ModBots& b, std::string_view name, std::string_view fallback) {
  std::string text = q3_bot_setting(b.settings, name);
  return text.empty() ? std::string(fallback) : text;
}

// A library file by its name in the bot folder, the global defines before its first line.
Q3ScriptOpen bot_files(Q3ModBots& b) {
  return [&b](const std::string& path, std::string& text) {
    if (!b.read || !b.read("botfiles/" + path, text)) return false;
    std::string head;
    for (const std::string& d : b.defines) head += "#define " + d + "\n";
    text.insert(0, head);
    return true;
  };
}

Q3BotHands* hands_of(Q3ModBots& b, int32_t client) {
  if (!b.lib || client < 0 || client >= static_cast<int32_t>(b.lib->hands.size())) return nullptr;
  return &b.lib->hands[static_cast<size_t>(client)];
}

// SETUP, SETTINGS, THE MAP.

int32_t set_up(Q3ModBots& b) {
  const bool again = setting(b, "bot_reloadcharacters", 0) != 0;
  const Q3ScriptOpen open = bot_files(b);
  b.characters = q3_bot_characters(open);
  b.characters.read_again = again;
  b.weights = Q3BotWeightBook{};
  b.weights.open = open;
  b.weights.read_again = again;
  b.lib = std::make_unique<Q3BotLib>(q3_bot_lib(*b.aas, b.settings));
  b.lib->world = b.world;
  b.lib->links.clip = b.clip;
  b.lib->links.world = b.clip_world;
  b.weapons = Q3BotWeaponList{};
  if (!q3_bot_read_weapons(open, setting_text(b, "weaponconfig", "weapons.c"), b.weapons,
                           b.items.notes, static_cast<int32_t>(setting(b, "max_weaponinfo", 32)),
                           static_cast<int32_t>(setting(b, "max_projectileinfo", 32)))) {
    print_all_notes(b);
    return kNoWeaponList;
  }
  b.items = Q3BotItems{};
  b.items.game_type = static_cast<int32_t>(setting(b, "g_gametype", 0));
  b.items.dropped_weight = setting(b, "droppedweight", 1000);
  b.items.most_level = static_cast<int32_t>(setting(b, "max_levelitems", 256));
  if (!q3_bot_read_item_kinds(open, setting_text(b, "itemconfig", "items.c"), b.items.kinds,
                              b.items.notes,
                              static_cast<int32_t>(setting(b, "max_iteminfo", 256)))) {
    print_all_notes(b);
    return kNoItemList;
  }
  b.chat = Q3BotChatBook{};
  b.chat.open = open;
  b.chat.read_again = again;
  b.chat.most_console = static_cast<int32_t>(setting(b, "max_messages", 1024));
  Q3ChatFiles files;
  files.synonyms = setting_text(b, "synfile", "syn.c");
  files.randoms = setting_text(b, "rndfile", "rnd.c");
  files.matches = setting_text(b, "matchfile", "match.c");
  files.replies = setting_text(b, "rchatfile", "rchat.c");
  files.no_replies = setting(b, "nochat", 0) != 0;
  q3_bot_setup_chat(b.chat, files);
  print_all_notes(b);
  b.set_up = true;
  return kOk;
}

void shut_down(Q3ModBots& b) {
  Q3ModBots fresh;
  fresh.read = std::move(b.read);
  fresh.world = b.world;
  fresh.clip = b.clip;
  fresh.clip_world = b.clip_world;
  fresh.model_box = std::move(b.model_box);
  fresh.command = std::move(b.command);
  fresh.print = std::move(b.print);
  fresh.entities = std::move(b.entities);
  b = std::move(fresh);
}

// The brush models of the map: each one's box from the match's world, its kind from the class of
// the entity that names it.
std::vector<Q3BotModel> models_of(const Q3ModBots& b) {
  int32_t count = 1;
  for (const ge::brush::Entity& e : b.map_entities) {
    const std::string& model = e.get("model");
    if (model.size() > 1 && model[0] == '*')
      count = std::max(count, std::atoi(model.c_str() + 1) + 1);
  }
  std::vector<Q3BotModel> models(static_cast<size_t>(count));
  for (int32_t n = 0; n < count && b.model_box; ++n)
    b.model_box(n, models[static_cast<size_t>(n)].mins, models[static_cast<size_t>(n)].maxs);
  for (const ge::brush::Entity& e : b.map_entities) {
    const std::string& model = e.get("model");
    if (model.size() < 2 || model[0] != '*') continue;
    const int32_t n = std::atoi(model.c_str() + 1);
    if (n > 0 && n < count)
      models[static_cast<size_t>(n)].kind = q3_bot_model_kind(e.get("classname").c_str());
  }
  return models;
}

int32_t load_map(Q3ModBots& b, const std::string& name) {
  if (!b.set_up) return kNotSetUp;
  b.loaded = b.ready = false;
  std::vector<ge::brush::Entity> entities;
  std::string error;
  if (!ge::brush::parse_entities(b.entities, &entities, &error)) {
    say(b, "The bots could not read the map's entities: " + error);
    entities.clear();
  }
  b.map_entities = std::move(entities);
  std::vector<Q3BotHands> hands = b.lib ? std::move(b.lib->hands) : std::vector<Q3BotHands>{};
  auto aas = std::make_unique<Q3Aas>();
  std::vector<std::string> said;
  const Q3BotMapFiles files = q3_botmap_files(b.read, b.keep_folder);
  const bool valid = q3_botmap_for(name, files, b.settings, q3_bot_blast_gear(), *aas, said,
                                   error) != Q3BotMapFrom::none;
  for (const std::string& line : said) say(b, line);
  if (!valid) {
    say(b, "The bots cannot play this map: " + error + ".");
    aas = std::make_unique<Q3Aas>();
  }
  // The library over the new map; the hands it had carry on.
  b.lib.reset();
  b.aas = std::move(aas);
  b.lib = std::make_unique<Q3BotLib>(q3_bot_lib(*b.aas, b.settings, models_of(b)));
  b.lib->world = b.world;
  b.lib->links.clip = b.clip;
  b.lib->links.world = b.clip_world;
  if (hands.size() == b.lib->hands.size()) b.lib->hands = std::move(hands);
  if (!valid) return kNoMap;
  b.loaded = true;
  q3_bot_items_for_level(b.items, *b.lib, b.map_entities);
  print_all_notes(b);
  return kOk;
}

int32_t update_entity(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr) {
  if (!b.set_up) return kNotSetUp;
  if (!b.loaded) return kNoMap;
  if (n < 0 || n > static_cast<int32_t>(setting(b, "maxentities", 1024))) return kBadEntity;
  if (addr == 0) {
    q3_bot_world_update(b.lib->entities, *b.aas, b.lib->links, n, nullptr, b.lib->time);
    return kOk;
  }
  const uint8_t* p = at(vm, addr, HandOverAt::kSize, "an entity's state");
  if (p == nullptr) return kOk;
  Q3BotEntityState s;
  s.kind = take<int32_t>(p + HandOverAt::kKind);
  s.flags = take<int32_t>(p + HandOverAt::kFlags);
  s.origin = take_vec(p + HandOverAt::kOrigin);
  s.angles = take_vec(p + HandOverAt::kAngles);
  s.old_origin = take_vec(p + HandOverAt::kOldOrigin);
  s.mins = take_vec(p + HandOverAt::kMins);
  s.maxs = take_vec(p + HandOverAt::kMaxs);
  s.ground = take<int32_t>(p + HandOverAt::kGround);
  s.solid = take<int32_t>(p + HandOverAt::kSolid);
  s.model = take<int32_t>(p + HandOverAt::kModel);
  s.model2 = take<int32_t>(p + HandOverAt::kModel2);
  s.frame = take<int32_t>(p + HandOverAt::kFrame);
  s.event = take<int32_t>(p + HandOverAt::kEvent);
  s.event_parm = take<int32_t>(p + HandOverAt::kEventParm);
  s.powerups = take<int32_t>(p + HandOverAt::kPowerups);
  s.weapon = take<int32_t>(p + HandOverAt::kWeapon);
  s.legs = take<int32_t>(p + HandOverAt::kLegs);
  s.torso = take<int32_t>(p + HandOverAt::kTorso);
  if (!q3_bot_world_update(b.lib->entities, *b.aas, b.lib->links, n, &s, b.lib->time))
    return kBadEntity;
  return kOk;
}

// THE MAP'S OWN ENTITIES by number (1 the first after the world's), and their keys; the last of
// a key written twice counts.
const ge::brush::Entity* map_entity(const Q3ModBots& b, int32_t n) {
  if (n <= 0 || n >= static_cast<int32_t>(b.map_entities.size())) return nullptr;
  return &b.map_entities[static_cast<size_t>(n)];
}
bool map_key(const Q3ModBots& b, int32_t n, const std::string& key, std::string& value) {
  value.clear();
  const ge::brush::Entity* e = map_entity(b, n);
  if (e == nullptr) return false;
  for (auto pair = e->pairs.rbegin(); pair != e->pairs.rend(); ++pair)
    if (pair->first == key) {
      value = pair->second;
      return true;
    }
  return false;
}

// THE BOT MAP'S ANSWERS.

bool area_ok(const Q3ModBots& b, int32_t area) {
  return b.ready && area > 0 && area < static_cast<int32_t>(b.aas->areas.size());
}

int32_t travel_time(Q3ModBots& b, int32_t area, const sh::Vec3f* origin, int32_t goal,
                    int32_t allowed) {
  if (!b.ready || !area_ok(b, area) || !area_ok(b, goal)) return 0;
  int32_t time = 0, way = 0;
  return q3_aas_route(b.lib->routes, area, origin, goal, allowed, time, way) ? time : 0;
}

// The bits a way's kind needs, its team bars with it.
int32_t way_bits(const Q3AasWay& way) {
  int32_t bits = q3_tfl_of(q3_travel_of(way));
  if (way.kind & kQ3TravelNotRed) bits |= q3tfl::kNotRed;
  if (way.kind & kQ3TravelNotBlue) bits |= q3tfl::kNotBlue;
  return bits;
}
int32_t area_bits(const Q3ModBots& b, int32_t area) {
  return area >= 0 && area < static_cast<int32_t>(b.lib->routes.area_tfl.size())
             ? b.lib->routes.area_tfl[static_cast<size_t>(area)]
             : 0;
}
int32_t contents_of(const Q3ModBots& b, int32_t area) {
  return area > 0 && area < static_cast<int32_t>(b.aas->settings.size())
             ? b.aas->settings[static_cast<size_t>(area)].contents
             : 0;
}

// The areas a way crosses between its own two, for the kinds of way that cross any: a barrier
// or water jump straight up, a walk off a ledge straight down, a grapple's line.
std::vector<int32_t> way_crossed(const Q3Aas& aas, const Q3AasWay& way) {
  sh::Vec3f from = way.start, to = way.end;
  switch (q3_travel_of(way)) {
    case Q3Travel::barrier_jump:
    case Q3Travel::water_jump:
      to = {way.start.x, way.start.y, way.end.z};
      break;
    case Q3Travel::walk_off_ledge:
      from = {way.end.x, way.end.y, way.start.z};
      break;
    case Q3Travel::grapple:
      break;
    default:
      return {};
  }
  std::vector<int32_t> out;
  for (const Q3AasCrossing& c : q3_aas_trace_areas(aas, from, to, 32)) out.push_back(c.area);
  return out;
}

int32_t predict_route(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  uint8_t* out = at(vm, a[1], RouteAt::kSize, "a route");
  if (out == nullptr) return 0;
  const int32_t start_area = a[2], goal = a[4], allowed = a[5], most_areas = a[6], most_time = a[7],
                stop = a[8], stop_contents = a[9], stop_kinds = a[10], stop_area = a[11];
  const sh::Vec3f origin = vec_arg(vm, a[3]);
  int32_t stopped = kRouteNone, end_area = goal, end_contents = 0, end_travel = 0, time = 0;
  sh::Vec3f end = origin;
  bool reached = false;
  const auto write = [&](bool r) {
    put_vec(out + RouteAt::kEnd, end);
    put(out + RouteAt::kEndArea, end_area);
    put(out + RouteAt::kStoppedBy, stopped);
    put(out + RouteAt::kEndContents, end_contents);
    put(out + RouteAt::kEndTravel, end_travel);
    put(out + RouteAt::kTime, time);
    return r ? 1 : 0;
  };
  if (!b.ready) return write(false);
  int32_t area = start_area;
  sh::Vec3f here = origin;
  const auto areas = static_cast<int32_t>(b.aas->areas.size());
  // Each leg's time from the start counts the run across the first area to the leg's start (the
  // library's own way of adding it up).
  const auto leg = [&](const Q3AasWay& way) {
    return static_cast<int32_t>(q3_aas_area_time(*b.aas, start_area, origin, way.start)) + way.time;
  };
  int32_t i = 0;
  for (; area != goal && (most_areas == 0 || i < most_areas) && i < areas; ++i) {
    int32_t leg_time = 0, way_index = 0;
    if (!q3_aas_route(b.lib->routes, area, &here, goal, allowed, leg_time, way_index) ||
        way_index <= 0) {
      stopped = kRouteNoWay;
      return write(false);
    }
    const Q3AasWay& way = b.aas->ways[static_cast<size_t>(way_index)];
    if (stop & kRouteUseKind) {
      if (way_bits(way) & stop_kinds) {
        stopped = kRouteUseKind;
        end_area = area;
        end_contents = contents_of(b, area);
        end_travel = way_bits(way);
        end = way.start;
        return write(true);
      }
      if (area_bits(b, way.area) & stop_kinds) {
        stopped = kRouteUseKind;
        end_area = way.area;
        end_contents = contents_of(b, way.area);
        end_travel = area_bits(b, way.area);
        end = way.end;
        time += leg(way);
        return write(true);
      }
    }
    std::vector<int32_t> crossed = way_crossed(*b.aas, way);
    crossed.push_back(way.area);
    for (const int32_t test : crossed) {
      if ((stop & kRouteEnterContents) && (contents_of(b, test) & stop_contents)) {
        stopped = kRouteEnterContents;
        end_area = test;
        end_contents = contents_of(b, test);
        end = way.end;
        time += leg(way);
        return write(true);
      }
      if ((stop & kRouteEnterArea) && test == stop_area) {
        stopped = kRouteEnterArea;
        end_area = test;
        end_contents = contents_of(b, test);
        end = way.start;
        return write(true);
      }
    }
    time += leg(way);
    end_area = way.area;
    end_contents = contents_of(b, way.area);
    end_travel = way_bits(way);
    end = way.end;
    area = way.area;
    here = way.end;
    if (most_time != 0 && time > most_time) break;
  }
  reached = area == goal;
  return write(reached);
}

// Goals for another way round to `goal`: areas (of the kinds asked) on the way neither much
// longer from the start nor too near the goal, joined where they touch, each group's most
// central area.
int32_t detours(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  const sh::Vec3f start = vec_arg(vm, a[1]);
  const int32_t start_area = a[2], goal_area = a[4], allowed = a[5], most = a[7], kinds = a[8];
  if (!b.ready || start_area == 0 || goal_area == 0 || most <= 0) return 0;
  const Q3Aas& aas = *b.aas;
  const int32_t goal_time = travel_time(b, start_area, &start, goal_area, allowed);
  const auto count = static_cast<int32_t>(aas.areas.size());
  struct Mid {
    bool valid = false;
    int32_t start_time = 0, goal_time = 0;
  };
  std::vector<Mid> mid(static_cast<size_t>(count));
  for (int32_t i = 1; i < count; ++i) {
    const int32_t contents = aas.settings[static_cast<size_t>(i)].contents;
    if (!(kinds & kDetourAll) &&
        !((kinds & kDetourClusterPortals) && (contents & kQ3AasClusterPortal)) &&
        !((kinds & kDetourViewPortals) && (contents & kQ3AasViewPortal)))
      continue;
    if (aas.settings[static_cast<size_t>(i)].way_count == 0) continue;
    const int32_t to_area = travel_time(b, start_area, &start, i, allowed);
    if (to_area == 0 || static_cast<float>(to_area) > 1.1f * static_cast<float>(goal_time))
      continue;
    const int32_t to_goal = travel_time(b, i, nullptr, goal_area, allowed);
    if (to_goal == 0 || static_cast<float>(to_goal) > 0.8f * static_cast<float>(goal_time))
      continue;
    mid[static_cast<size_t>(i)] = {true, to_area, to_goal};
  }
  int32_t found = 0;
  for (int32_t i = 1; i < count && found < most; ++i) {
    if (!mid[static_cast<size_t>(i)].valid) continue;
    // The group: the mid areas that touch it through their faces, and those that touch them.
    std::vector<int32_t> group, open{i};
    mid[static_cast<size_t>(i)].valid = false;
    while (!open.empty()) {
      const int32_t area = open.back();
      open.pop_back();
      group.push_back(area);
      const Q3AasArea& ar = aas.areas[static_cast<size_t>(area)];
      for (int32_t f = 0; f < ar.face_count; ++f) {
        const int32_t listed = ar.first_face + f;
        const int32_t face_at = std::abs(aas.face_index[static_cast<size_t>(listed)]);
        const Q3AasFace& face = aas.faces[static_cast<size_t>(face_at)];
        const int32_t other = face.front == area ? face.back : face.front;
        if (other <= 0 || !mid[static_cast<size_t>(other)].valid) continue;
        mid[static_cast<size_t>(other)].valid = false;
        open.push_back(other);
      }
    }
    sh::Vec3f centre{};
    for (const int32_t g : group) centre = centre + aas.areas[static_cast<size_t>(g)].center;
    centre = centre * (1.0f / static_cast<float>(group.size()));
    int32_t best = 0;
    float best_dist = 999999;
    for (const int32_t g : group) {
      const float d = sh::length(centre - aas.areas[static_cast<size_t>(g)].center);
      if (d < best_dist) {
        best_dist = d;
        best = g;
      }
    }
    uint8_t* out = at(vm, a[6] + found * DetourAt::kSize, DetourAt::kSize, "a detour");
    if (out == nullptr) break;
    const Mid& m = mid[static_cast<size_t>(best)];
    put_vec(out + DetourAt::kOrigin, aas.areas[static_cast<size_t>(best)].center);
    put(out + DetourAt::kArea, best);
    put(out + DetourAt::kStartTime, static_cast<uint16_t>(m.start_time));
    put(out + DetourAt::kGoalTime, static_cast<uint16_t>(m.goal_time));
    put(out + DetourAt::kExtraTime, static_cast<uint16_t>(m.start_time + m.goal_time - goal_time));
    ++found;
  }
  return found;
}

int32_t foresee(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  uint8_t* out = at(vm, a[1], ForesightAt::kSize, "a foresight");
  if (out == nullptr || !b.ready) return 0;
  Q3AasMoveAsk ask;
  ask.entity = a[2];
  ask.origin = vec_arg(vm, a[3]);
  ask.presence = a[4];
  ask.on_ground = a[5] != 0;
  ask.velocity = vec_arg(vm, a[6]);
  ask.wish = vec_arg(vm, a[7]);
  ask.wish_frames = a[8];
  ask.frames = a[9];
  ask.frame_time = as_float(a[10]);
  ask.stop = a[11];
  ask.stop_area = a[12];
  Q3AasMove move;
  const bool ok = q3_aas_predict(*b.aas, &b.lib->links, b.world, b.lib->physics, ask, move);
  put_vec(out + ForesightAt::kEnd, move.end);
  put(out + ForesightAt::kEndArea, move.end_area);
  put_vec(out + ForesightAt::kVelocity, move.velocity);
  put<int32_t>(out + ForesightAt::kLineStartSolid, move.hit.start_solid ? 1 : 0);
  put(out + ForesightAt::kLineFraction, move.hit.fraction);
  put_vec(out + ForesightAt::kLineEnd, move.hit.end);
  put(out + ForesightAt::kLineEntity, move.hit.entity);
  put(out + ForesightAt::kLineLastArea, move.hit.last_area);
  put(out + ForesightAt::kLineArea, move.hit.area);
  put(out + ForesightAt::kLinePlane, move.hit.plane);
  put(out + ForesightAt::kPresence, move.presence);
  put(out + ForesightAt::kStoppedBy, move.stopped_by);
  put(out + ForesightAt::kEndContents, move.end_contents);
  put(out + ForesightAt::kTime, move.time);
  put(out + ForesightAt::kFrames, move.frames);
  return ok ? 1 : 0;
}

void entity_info(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr) {
  uint8_t* p = at(vm, addr, EntityInfoAt::kSize, "an entity's record");
  if (p == nullptr) return;
  std::memset(p, 0, EntityInfoAt::kSize);
  if (!b.ready || n < 0 || n >= static_cast<int32_t>(b.lib->entities.entities.size())) return;
  const Q3BotEntity& e = b.lib->entities.entities[static_cast<size_t>(n)];
  const Q3BotEntityState& s = e.state;
  put<int32_t>(p + EntityInfoAt::kValid, e.seen ? 1 : 0);
  put(p + EntityInfoAt::kKind, s.kind);
  put(p + EntityInfoAt::kFlags, s.flags);
  put(p + EntityInfoAt::kAt, e.at);
  put(p + EntityInfoAt::kSince, e.since);
  put(p + EntityInfoAt::kNumber, e.number);
  put_vec(p + EntityInfoAt::kOrigin, s.origin);
  put_vec(p + EntityInfoAt::kAngles, s.angles);
  put_vec(p + EntityInfoAt::kOldOrigin, s.old_origin);
  put_vec(p + EntityInfoAt::kBefore, e.before);
  put_vec(p + EntityInfoAt::kMins, s.mins);
  put_vec(p + EntityInfoAt::kMaxs, s.maxs);
  put(p + EntityInfoAt::kGround, s.ground);
  put(p + EntityInfoAt::kSolid, s.solid);
  put(p + EntityInfoAt::kModel, s.model);
  put(p + EntityInfoAt::kModel2, s.model2);
  put(p + EntityInfoAt::kFrame, s.frame);
  put(p + EntityInfoAt::kEvent, s.event);
  put(p + EntityInfoAt::kEventParm, s.event_parm);
  put(p + EntityInfoAt::kPowerups, s.powerups);
  put(p + EntityInfoAt::kWeapon, s.weapon);
  put(p + EntityInfoAt::kLegs, s.legs);
  put(p + EntityInfoAt::kTorso, s.torso);
}

int32_t area_info(Q3ModBots& b, gp::Qvm& vm, int32_t area, int32_t addr) {
  uint8_t* p = at(vm, addr, AreaInfoAt::kSize, "an area's record");
  if (p == nullptr || !area_ok(b, area)) return 0;
  const Q3AasAreaSettings& s = b.aas->settings[static_cast<size_t>(area)];
  const Q3AasArea& ar = b.aas->areas[static_cast<size_t>(area)];
  put(p + AreaInfoAt::kContents, s.contents);
  int32_t flags = s.flags;
  if (static_cast<size_t>(area) < b.lib->routes.disabled.size() &&
      b.lib->routes.disabled[static_cast<size_t>(area)])
    flags |= kQ3AasDisabled;
  put(p + AreaInfoAt::kFlags, flags);
  put(p + AreaInfoAt::kPresence, s.presence);
  put(p + AreaInfoAt::kCluster, s.cluster);
  put_vec(p + AreaInfoAt::kMins, ar.mins);
  put_vec(p + AreaInfoAt::kMaxs, ar.maxs);
  put_vec(p + AreaInfoAt::kCenter, ar.center);
  return AreaInfoAt::kSize;
}

int32_t open_area(Q3ModBots& b, int32_t area, int32_t open) {
  if (!b.ready || area <= 0 || area >= static_cast<int32_t>(b.lib->routes.disabled.size()))
    return 0;
  if (open < 0) return b.lib->routes.disabled[static_cast<size_t>(area)] ? 0 : 1;
  return q3_aas_open_area(b.lib->routes, area, open != 0) ? 1 : 0;
}

int32_t box_areas(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  if (!b.ready || a[4] <= 0) return 0;
  const std::vector<int32_t> areas =
      q3_aas_box_areas(*b.aas, vec_arg(vm, a[1]), vec_arg(vm, a[2]), static_cast<size_t>(a[4]));
  if (uint8_t* p = at(vm, a[3], static_cast<int32_t>(areas.size()) * 4, "an area list"))
    std::memcpy(p, areas.data(), areas.size() * 4);
  return static_cast<int32_t>(areas.size());
}

int32_t line_areas(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  if (!b.ready || a[5] <= 0) return 0;
  const std::vector<Q3AasCrossing> crossed =
      q3_aas_trace_areas(*b.aas, vec_arg(vm, a[1]), vec_arg(vm, a[2]), static_cast<size_t>(a[5]));
  const auto n = static_cast<int32_t>(crossed.size());
  uint8_t* areas = at(vm, a[3], n * 4, "an area list");
  uint8_t* points = at(vm, a[4], n * 12, "a point list");
  for (int32_t i = 0; i < n; ++i) {
    const ptrdiff_t k = i;
    if (areas != nullptr) put(areas + k * kWord, crossed[static_cast<size_t>(i)].area);
    if (points != nullptr) put_vec(points + k * kVec, crossed[static_cast<size_t>(i)].at);
  }
  return n;
}

// THE HANDS.

void hands_in(Q3ModBots& b, gp::Qvm& vm, int32_t client, float think_time, int32_t addr) {
  Q3BotHands* h = hands_of(b, client);
  uint8_t* p = at(vm, addr, InputAt::kSize, "a bot's input");
  if (h == nullptr || p == nullptr) return;
  h->think_time = think_time;
  put(p + InputAt::kThinkTime, h->think_time);
  put_vec(p + InputAt::kDir, h->dir);
  put(p + InputAt::kSpeed, h->speed);
  put_vec(p + InputAt::kView, h->view);
  put(p + InputAt::kActions, h->actions);
  put(p + InputAt::kWeapon, h->weapon);
}

void act(Q3ModBots& b, int32_t client, int32_t bit) {
  if (Q3BotHands* h = hands_of(b, client)) q3_bot_act(*h, bit);
}

void bot_command(Q3ModBots& b, int32_t client, const std::string& line) {
  if (b.command && hands_of(b, client) != nullptr) b.command(client, line);
}

// THE MOVING.

Q3BotMoveInit move_init(const uint8_t* p) {
  Q3BotMoveInit init;
  init.origin = take_vec(p + InitMoveAt::kOrigin);
  init.velocity = take_vec(p + InitMoveAt::kVelocity);
  init.view_offset = take_vec(p + InitMoveAt::kViewOffset);
  init.entity = take<int32_t>(p + InitMoveAt::kEntity);
  init.client = take<int32_t>(p + InitMoveAt::kClient);
  init.think_time = take<float>(p + InitMoveAt::kThinkTime);
  init.presence = take<int32_t>(p + InitMoveAt::kPresence);
  init.view = take_vec(p + InitMoveAt::kView);
  init.flags = take<int32_t>(p + InitMoveAt::kFlags);
  return init;
}

void move_to_goal(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  uint8_t* out = at(vm, a[1], MoveResultAt::kSize, "a move's result");
  if (out == nullptr) return;
  std::memset(out, 0, MoveResultAt::kSize);
  Q3BotMoveState* ms = slot(b.moves, a[2]);
  const std::optional<Q3BotGoal> goal = goal_arg(vm, a[3]);
  Q3BotMoveResult r;
  if (ms == nullptr || !b.ready) {
    r.failure = true;
  } else {
    r = q3_bot_move_to_goal(*b.lib, *ms, goal ? &*goal : nullptr, a[4]);
  }
  put<int32_t>(out + MoveResultAt::kFailure, r.failure ? 1 : 0);
  put(out + MoveResultAt::kWhy, r.why);
  put<int32_t>(out + MoveResultAt::kBlocked, r.blocked ? 1 : 0);
  put(out + MoveResultAt::kBlocker, r.blocker);
  put(out + MoveResultAt::kTravel, r.travel);
  put(out + MoveResultAt::kFlags, r.flags);
  put(out + MoveResultAt::kWeapon, r.weapon);
  put_vec(out + MoveResultAt::kDir, r.dir);
  put_vec(out + MoveResultAt::kView, r.view);
}

// THE WEAPON LIST.

void put_projectile(uint8_t* p, const Q3BotProjectile& f) {
  put_field(p + ProjectileAt::kName, kNameField, f.name);
  put_field(p + ProjectileAt::kModel, kNameField, f.model);
  put(p + ProjectileAt::kFlags, f.flags);
  put(p + ProjectileAt::kGravity, f.gravity);
  put(p + ProjectileAt::kDamage, f.damage);
  put(p + ProjectileAt::kRadius, f.radius);
  put(p + ProjectileAt::kSightDamage, f.sight_damage);
  put(p + ProjectileAt::kDamageKind, f.damage_kind);
  put(p + ProjectileAt::kHealthGain, f.health_gain);
  put(p + ProjectileAt::kPush, f.push);
  put(p + ProjectileAt::kFuse, f.fuse);
  put(p + ProjectileAt::kBounce, f.bounce);
  put(p + ProjectileAt::kBounceLoss, f.bounce_loss);
  put(p + ProjectileAt::kBounceStop, f.bounce_stop);
}

void weapon_info(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr) {
  if (n < 0 || n >= static_cast<int32_t>(setting(b, "max_weaponinfo", 32))) return;
  uint8_t* p = at(vm, addr, WeaponAt::kSize, "a weapon's record");
  if (p == nullptr) return;
  std::memset(p, 0, WeaponAt::kSize);
  const Q3BotWeapon* w = q3_bot_weapon(b.weapons, n);
  if (w == nullptr) return;
  put<int32_t>(p + WeaponAt::kValid, w->valid ? 1 : 0);
  put(p + WeaponAt::kNumber, w->number);
  put_field(p + WeaponAt::kName, kNameField, w->name);
  put_field(p + WeaponAt::kModel, kNameField, w->model);
  put(p + WeaponAt::kLevel, w->level);
  put(p + WeaponAt::kSlot, w->slot);
  put(p + WeaponAt::kFlags, w->flags);
  put_field(p + WeaponAt::kProjectile, kNameField, w->projectile);
  put(p + WeaponAt::kShots, w->shots);
  put(p + WeaponAt::kSpreadAcross, w->spread_across);
  put(p + WeaponAt::kSpreadUp, w->spread_up);
  put(p + WeaponAt::kSpeed, w->speed);
  put(p + WeaponAt::kAcceleration, w->acceleration);
  put_vec(p + WeaponAt::kRecoil, w->recoil);
  put_vec(p + WeaponAt::kOffset, w->offset);
  put_vec(p + WeaponAt::kAngleOffset, w->angle_offset);
  put(p + WeaponAt::kExtraUp, w->extra_up);
  put(p + WeaponAt::kAmmoPerShot, w->ammo_per_shot);
  put(p + WeaponAt::kAmmoSlot, w->ammo_slot);
  put(p + WeaponAt::kRaise, w->raise);
  put(p + WeaponAt::kReload, w->reload);
  put(p + WeaponAt::kSpinUp, w->spin_up);
  put(p + WeaponAt::kSpinDown, w->spin_down);
  put_projectile(p + WeaponAt::kFired, w->fired);
}

// CHAT.

std::array<std::string, kQ3ChatVariables> chat_vars(gp::Qvm& vm, const int32_t* a, int first) {
  std::array<std::string, kQ3ChatVariables> vars;
  for (int i = 0; i < kQ3ChatVariables; ++i)
    vars[static_cast<size_t>(i)] = text_arg(vm, a[first + i]);
  return vars;
}
std::array<std::string_view, kQ3ChatVariables> views(
    const std::array<std::string, kQ3ChatVariables>& vars) {
  std::array<std::string_view, kQ3ChatVariables> out;
  for (size_t i = 0; i < vars.size(); ++i) out[i] = vars[i];
  return out;
}

int32_t next_console(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr) {
  Q3BotChatState* cs = slot(b.chats, n);
  if (cs == nullptr || cs->console.empty()) return 0;
  const Q3ConsoleLine& line = cs->console.front();
  if (uint8_t* p = at(vm, addr, ConsoleAt::kSize, "a console line")) {
    put(p + ConsoleAt::kHandle, line.handle);
    put(p + ConsoleAt::kTime, line.time);
    put(p + ConsoleAt::kType, line.type);
    put_field(p + ConsoleAt::kText, kMessage, line.text);
  }
  return line.handle;
}

int32_t find_match(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  uint8_t* p = at(vm, a[2], MatchAt::kSize, "a matched line");
  if (p == nullptr) return 0;
  Q3ChatMatch m;
  const bool found = q3_bot_find_match(b.chat, text_arg(vm, a[1]), static_cast<uint32_t>(a[3]), m);
  put_field(p + MatchAt::kText, kMessage, m.text);
  if (found) {
    put(p + MatchAt::kType, m.type);
    put(p + MatchAt::kSubtype, m.subtype);
  }
  for (int i = 0; i < kQ3ChatVariables; ++i) {
    uint8_t* v = p + MatchAt::kVariables + static_cast<ptrdiff_t>(i) * MatchAt::kVariableSize;
    // The place is one signed byte: a place past 127 reads as no place, as the module reads it.
    put(v, static_cast<int8_t>(m.at[static_cast<size_t>(i)]));
    put(v + 4, m.length[static_cast<size_t>(i)]);
  }
  return found ? 1 : 0;
}

// A variable of a matched line, read back from the module's own record of it.
void match_variable(gp::Qvm& vm, const int32_t* a) {
  const int32_t n = a[2], size = a[4];
  const uint8_t* p = at(vm, a[1], MatchAt::kSize, "a matched line");
  if (p == nullptr || size <= 0) return;
  if (n < 0 || n >= kQ3ChatVariables) {
    hand_text(vm, a[3], size, "");
    return;
  }
  const uint8_t* v = p + MatchAt::kVariables + static_cast<ptrdiff_t>(n) * MatchAt::kVariableSize;
  const int32_t place = signed_byte(take<uint8_t>(v)), length = take<int32_t>(v + 4);
  if (place < 0) {
    hand_text(vm, a[3], size, "");
    return;
  }
  const auto* text = reinterpret_cast<const char*>(p + MatchAt::kText);
  const std::string_view whole(text, strnlen(text, kMessage));
  const std::string_view from = whole.substr(std::min(static_cast<size_t>(place), whole.size()));
  const int32_t room = length < size ? length + 1 : size;
  hand_text(vm, a[3], room, from);
}

// Rewrites a module's text in place, at most a chat line long.
template <typename F>
void rewrite(gp::Qvm& vm, int32_t addr, F f) {
  if (addr == 0) return;
  std::string text = std::string(gp::qvm_string(vm, addr, "a chat line"));
  const size_t had = text.size();
  f(text);
  hand_text(vm, addr, static_cast<int32_t>(std::max(had, std::min(text.size(), size_t{255})) + 1),
            text);
}

// SCRIPT SOURCES.

int32_t load_source(Q3ModBots& b, const std::string& path) {
  auto reader = std::make_unique<Q3ScriptReader>(
      [&b](const std::string& p, std::string& text) { return b.read && b.read(p, text); });
  for (const std::string& d : b.defines) reader->define(d);
  if (!reader->start(path)) return 0;
  for (size_t n = 1; n < b.sources.size(); ++n)
    if (!b.sources[n]) {
      b.sources[n] = std::move(reader);
      return static_cast<int32_t>(n);
    }
  return 0;
}

Q3ScriptReader* source(Q3ModBots& b, int32_t n) {
  if (n <= 0 || n >= static_cast<int32_t>(b.sources.size())) return nullptr;
  return b.sources[static_cast<size_t>(n)].get();
}

int32_t read_token(Q3ModBots& b, gp::Qvm& vm, int32_t n, int32_t addr) {
  Q3ScriptReader* r = source(b, n);
  uint8_t* p = at(vm, addr, TokenAt::kSize, "a script token");
  if (r == nullptr || p == nullptr) return 0;
  std::memset(p, 0, TokenAt::kSize);
  Q3ScriptToken t;
  if (!r->next(t)) {
    if (!r->fault().empty()) say(b, r->fault());
    return 0;
  }
  int32_t kind = kTokenMark, sub = 0;
  switch (t.kind) {
    case Q3ScriptKind::text:
      kind = kTokenText;
      sub = static_cast<int32_t>(t.text.size());
      break;
    case Q3ScriptKind::letter:
      kind = kTokenLetter;
      break;
    case Q3ScriptKind::number:
      kind = kTokenNumber;
      sub = kNumberDecimal | (t.fraction ? kNumberFraction : kNumberWhole);
      put(p + TokenAt::kWhole, static_cast<int32_t>(t.whole));
      put(p + TokenAt::kFraction, static_cast<float>(t.value));
      break;
    case Q3ScriptKind::name:
      kind = kTokenName;
      sub = static_cast<int32_t>(t.text.size());
      break;
    case Q3ScriptKind::mark:
      break;
  }
  put(p + TokenAt::kKind, kind);
  put(p + TokenAt::kSubkind, sub);
  put_field(p + TokenAt::kText, TokenAt::kTextSize, t.text);
  return 1;
}

int32_t source_place(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  Q3ScriptReader* r = source(b, a[1]);
  if (r == nullptr) return 0;
  const std::string where = r->where();  // "file:line"
  const size_t colon = where.rfind(':');
  hand_text(vm, a[2], 128, where.substr(0, colon));
  if (uint8_t* line = at(vm, a[3], 4, "a line number"))
    put<int32_t>(line, colon == std::string::npos ? 0 : std::atoi(where.c_str() + colon + 1));
  return 1;
}

// THE CALLS.

int32_t setup_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  switch (a[0]) {
    case 200:
      return set_up(b);
    case 201:
      if (!b.set_up) return kNotSetUp;
      shut_down(b);
      return kOk;
    case 202:
      q3_bot_setting_set(b.settings, text_arg(vm, a[1]), text_arg(vm, a[2]));
      return kOk;
    case 203:
      hand_text(vm, a[2], a[3], q3_bot_setting(b.settings, text_arg(vm, a[1])));
      return kOk;
    case 204:
      b.defines.push_back(text_arg(vm, a[1]));
      return 1;
    case 205:
      if (!b.set_up) return kNotSetUp;
      q3_bot_start_frame(*b.lib, as_float(a[1]));
      b.ready = b.loaded;
      return kOk;
    case 206:
      return a[1] == 0 ? kOk : load_map(b, text_arg(vm, a[1]));
    case 207:
      return update_entity(b, vm, a[1], a[2]);
    default:  // 208: the library's test call
      return 0;
  }
}

int32_t area_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  switch (a[0]) {
    case 300:
      return open_area(b, a[1], a[2]);
    case 301:
      return box_areas(b, vm, a);
    case 302:
      return area_info(b, vm, a[1], a[2]);
    case 303:
      entity_info(b, vm, a[1], a[2]);
      return 0;
    case 304:
      return b.ready ? 1 : 0;
    case 305: {
      sh::Vec3f mins, maxs;
      q3_aas_presence_box(a[1], mins, maxs);
      if (uint8_t* p = at(vm, a[2], 12, "a box corner")) put_vec(p, mins);
      if (uint8_t* p = at(vm, a[3], 12, "a box corner")) put_vec(p, maxs);
      return 0;
    }
    case 306:
      return float_bits(b.lib ? b.lib->time : 0);
    case 307:
      return b.ready ? q3_aas_area_at(*b.aas, vec_arg(vm, a[1])) : 0;
    case 308:
      return line_areas(b, vm, a);
    case 309:
      return b.world.contents ? b.world.contents(b.world.context, vec_arg(vm, a[1])) : 0;
    case 310: {
      const int32_t next = a[1] + 1;
      return map_entity(b, next) != nullptr ? next : 0;
    }
    case 311: {
      std::string value;
      const bool found = map_key(b, a[1], text_arg(vm, a[2]), value);
      hand_text(vm, a[3], a[4], value);
      return found ? 1 : 0;
    }
    case 312: {
      std::string value;
      const bool found = map_key(b, a[1], text_arg(vm, a[2]), value);
      double v[3] = {0, 0, 0};
      if (found) std::sscanf(value.c_str(), "%lf %lf %lf", &v[0], &v[1], &v[2]);
      if (uint8_t* p = at(vm, a[3], 12, "a vector"))
        put_vec(p, {static_cast<float>(v[0]), static_cast<float>(v[1]), static_cast<float>(v[2])});
      return found ? 1 : 0;
    }
    case 313: {
      std::string value;
      const bool found = map_key(b, a[1], text_arg(vm, a[2]), value);
      if (uint8_t* p = at(vm, a[3], 4, "a number"))
        put(p, found ? static_cast<float>(std::atof(value.c_str())) : 0.0f);
      return found ? 1 : 0;
    }
    case 314: {
      std::string value;
      const bool found = map_key(b, a[1], text_arg(vm, a[2]), value);
      if (uint8_t* p = at(vm, a[3], 4, "a number"))
        put<int32_t>(p, found ? std::atoi(value.c_str()) : 0);
      return found ? 1 : 0;
    }
    case 315:
      return area_ok(b, a[1]) ? b.aas->settings[static_cast<size_t>(a[1])].way_count : 0;
    case 316: {
      const sh::Vec3f origin = vec_arg(vm, a[2]);
      return travel_time(b, a[1], a[2] != 0 ? &origin : nullptr, a[3], a[4]);
    }
    case 317:
      return q3_aas_swimming(b.world, vec_arg(vm, a[1])) ? 1 : 0;
    default:  // 318
      return foresee(b, vm, a);
  }
}

int32_t hand_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  const int32_t client = a[1];
  switch (a[0]) {
    case 400:
      bot_command(b, client, q3_bot_say(text_arg(vm, a[2])));
      return 0;
    case 401:
      bot_command(b, client, q3_bot_say_team(text_arg(vm, a[2])));
      return 0;
    case 402:
      bot_command(b, client, text_arg(vm, a[2]));
      return 0;
    case 403:
      if (Q3BotHands* h = hands_of(b, client)) h->actions |= a[2];
      return 0;
    case 404:
      act(b, client, q3act::kGesture);
      return 0;
    case 405:
      act(b, client, q3act::kTalk);
      return 0;
    case 406:
      act(b, client, q3act::kAttack);
      return 0;
    case 407:
      act(b, client, q3act::kUse);
      return 0;
    case 408:
      act(b, client, q3act::kRespawn);
      return 0;
    case 409:
      act(b, client, q3act::kCrouch);
      return 0;
    case 410:
      act(b, client, q3act::kUp);
      return 0;
    case 411:
      act(b, client, q3act::kDown);
      return 0;
    case 412:
      act(b, client, q3act::kForward);
      return 0;
    case 413:
      act(b, client, q3act::kBack);
      return 0;
    case 414:
      act(b, client, q3act::kLeft);
      return 0;
    case 415:
      act(b, client, q3act::kRight);
      return 0;
    case 416:
      if (Q3BotHands* h = hands_of(b, client)) h->weapon = a[2];
      return 0;
    case 417:
      act(b, client, q3act::kJump);
      return 0;
    case 418:
      act(b, client, q3act::kDelayedJump);
      return 0;
    case 419:
      if (Q3BotHands* h = hands_of(b, client)) q3_bot_move(*h, vec_arg(vm, a[2]), as_float(a[3]));
      return 0;
    case 420:
      if (Q3BotHands* h = hands_of(b, client)) h->view = vec_arg(vm, a[2]);
      return 0;
    case 421:
      return 0;
    case 422:
      hands_in(b, vm, client, as_float(a[2]), a[3]);
      return 0;
    default:  // 423
      if (Q3BotHands* h = hands_of(b, client)) q3_bot_hands_reset(*h);
      return 0;
  }
}

int32_t character_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  Q3BotCharacters& c = b.characters;
  int32_t answer = 0;
  switch (a[0]) {
    case 500:
      answer = q3_bot_load_character(c, text_arg(vm, a[1]), as_float(a[2]));
      break;
    case 501:
      q3_bot_free_character(c, a[1]);
      break;
    case 502:
      answer = float_bits(q3_bot_trait_fraction(c, a[1], a[2]));
      break;
    case 503:
      answer = float_bits(q3_bot_trait_fraction(c, a[1], a[2], as_float(a[3]), as_float(a[4])));
      break;
    case 504:
      answer = q3_bot_trait_whole(c, a[1], a[2]);
      break;
    case 505:
      answer = q3_bot_trait_whole(c, a[1], a[2], a[3], a[4]);
      break;
    default: {  // 506: only a text trait is handed over
      const Q3BotCharacter* ch = q3_bot_character(c, a[1]);
      if (ch != nullptr && a[2] >= 0 && a[2] < kQ3BotTraits &&
          ch->traits[static_cast<size_t>(a[2])].kind == Q3BotTrait::Kind::text)
        hand_text(vm, a[3], a[4], ch->traits[static_cast<size_t>(a[2])].text);
      else
        say(b, "A bot's character has no text trait " + std::to_string(a[2]) + ".");
      break;
    }
  }
  print_notes(b, c.notes);
  return answer;
}

// The chat calls, counted from the first; the last two came later, past the goal calls.
constexpr int32_t kChatFirst = 507;
enum ChatCall : uint8_t {
  kChatNew,
  kChatGone,
  kHear,
  kForget,
  kNextHeard,
  kHeardCount,
  kSay,
  kAnswer,
  kSaidLength,
  kSayOut,
  kContains,
  kMatch,
  kMatchVariable,
  kUnify,
  kSynonyms,
  kLoadChat,
  kGender,
  kName,
  kSayCount = kName + 45,
  kTakeSaid,
};

int32_t chat_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  const float now = b.lib ? b.lib->time : 0;
  ge::core::Rng& rng = b.lib->rng;
  const int32_t call = a[0] - kChatFirst;
  Q3BotChatState* cs = call >= kChatGone && call <= kSayOut ? slot(b.chats, a[1]) : nullptr;
  switch (call) {
    case kChatNew:
      return take_slot(b.chats, Q3BotChatState{});
    case kChatGone:
      if (cs != nullptr) q3_bot_clear_console(b.chat, *cs);
      free_slot(b.chats, a[1]);
      return 0;
    case kHear:
      if (cs != nullptr) q3_bot_queue_console(b.chat, *cs, a[2], text_arg(vm, a[3]), now);
      return 0;
    case kForget:
      if (cs != nullptr) q3_bot_remove_console(b.chat, *cs, a[2]);
      return 0;
    case kNextHeard:
      return next_console(b, vm, a[1], a[2]);
    case kHeardCount:
      return cs != nullptr ? static_cast<int32_t>(cs->console.size()) : 0;
    case kSay:
      if (cs != nullptr) {
        const auto vars = chat_vars(vm, a, 4);
        const auto v = views(vars);
        q3_bot_initial_chat(b.chat, *cs, text_arg(vm, a[2]), static_cast<uint32_t>(a[3]), v, now,
                            rng);
      }
      break;
    case kAnswer: {
      if (cs == nullptr) return 0;
      const auto vars = chat_vars(vm, a, 5);
      const auto v = views(vars);
      const bool replied =
          q3_bot_reply_chat(b.chat, *cs, text_arg(vm, a[2]), static_cast<uint32_t>(a[3]),
                            static_cast<uint32_t>(a[4]), v, now, rng);
      print_notes(b, b.chat.notes);
      return replied ? 1 : 0;
    }
    case kSaidLength:
      return cs != nullptr ? static_cast<int32_t>(cs->said.size()) : 0;
    case kSayOut:
      if (cs != nullptr) {
        const std::string line = q3_bot_enter_chat(*cs, a[2], a[3]);
        if (!line.empty()) bot_command(b, cs->client, line);
      }
      return 0;
    case kContains:
      return q3_bot_text_contains(text_arg(vm, a[1]), text_arg(vm, a[2]), a[3] != 0);
    case kMatch:
      return find_match(b, vm, a);
    case kMatchVariable:
      match_variable(vm, a);
      return 0;
    case kUnify:
      rewrite(vm, a[1], [](std::string& t) { q3_bot_unify_spaces(t); });
      return 0;
    case kSynonyms:
      rewrite(vm, a[1], [&](std::string& t) {
        q3_bot_replace_synonyms(b.chat, t, static_cast<uint32_t>(a[2]));
      });
      return 0;
    case kLoadChat: {
      Q3BotChatState* state = slot(b.chats, a[1]);
      if (state == nullptr) return kNoChat;
      const bool loaded = q3_bot_load_chat(b.chat, *state, text_arg(vm, a[2]), text_arg(vm, a[3]));
      print_notes(b, b.chat.notes);
      return loaded ? kOk : kNoChat;
    }
    case kGender:
      if (Q3BotChatState* state = slot(b.chats, a[1])) state->gender = a[2];
      return 0;
    case kName:
      if (Q3BotChatState* state = slot(b.chats, a[1])) {
        state->name = text_arg(vm, a[2]);
        state->client = a[3];
      }
      return 0;
    case kSayCount:
      if (Q3BotChatState* state = slot(b.chats, a[1]))
        return q3_bot_initial_chat_count(*state, text_arg(vm, a[2]));
      return 0;
    default:  // kTakeSaid
      if (Q3BotChatState* state = slot(b.chats, a[1]))
        hand_text(vm, a[2], a[3], q3_bot_take_chat(*state));
      return 0;
  }
  print_notes(b, b.chat.notes);
  return 0;
}

int32_t goal_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  const float now = b.lib ? b.lib->time : 0;
  Q3BotGoalState* gs = slot(b.goals, a[1]);
  switch (a[0]) {
    case 525:
      if (gs != nullptr) q3_bot_reset_goals(*gs);
      return 0;
    case 526:
      if (gs != nullptr) q3_bot_reset_avoid_goals(*gs);
      return 0;
    case 527:
      if (gs != nullptr)
        if (const std::optional<Q3BotGoal> g = goal_arg(vm, a[2])) {
          std::vector<std::string> notes;
          q3_bot_push_goal(*gs, *g, notes);
          print_notes(b, notes);
        }
      return 0;
    case 528:
      if (gs != nullptr) q3_bot_pop_goal(*gs);
      return 0;
    case 529:
      if (gs != nullptr) gs->stack.clear();
      return 0;
    case 530:
      if (gs != nullptr)
        for (size_t i = 0; i < gs->avoid.size(); ++i)
          if (gs->avoid_until[i] > now)
            say(b, "avoid goal " + q3_bot_goal_name(b.items, gs->avoid[i]) + ", number " +
                       std::to_string(gs->avoid[i]) + ", for " +
                       std::to_string(gs->avoid_until[i] - now) + " seconds");
      return 0;
    case 531:
      if (gs != nullptr)
        for (auto g = gs->stack.rbegin(); g != gs->stack.rend(); ++g)
          say(b, "goal " + q3_bot_goal_name(b.items, g->number) + ", number " +
                     std::to_string(g->number));
      return 0;
    case 532:
      hand_text(vm, a[2], a[3], q3_bot_goal_name(b.items, a[1]));
      return 0;
    case 533:
    case 534: {
      Q3BotGoal g;
      const bool held =
          gs != nullptr && (a[0] == 533 ? q3_bot_top_goal(*gs, g) : q3_bot_second_goal(*gs, g));
      if (held) goal_out(vm, a[2], g);
      return held ? 1 : 0;
    }
    case 535: {
      if (gs == nullptr || !b.ready) return 0;
      const std::vector<int32_t> inv = inventory_arg(vm, a[3]);
      return q3_bot_choose_long_goal(*gs, b.items, *b.lib, vec_arg(vm, a[2]), inv, a[4]) ? 1 : 0;
    }
    case 536: {
      if (gs == nullptr || !b.ready) return 0;
      const std::vector<int32_t> inv = inventory_arg(vm, a[3]);
      const std::optional<Q3BotGoal> ltg = goal_arg(vm, a[5]);
      return q3_bot_choose_near_goal(*gs, b.items, *b.lib, vec_arg(vm, a[2]), inv, a[4],
                                     ltg ? &*ltg : nullptr, as_float(a[6]))
                 ? 1
                 : 0;
    }
    case 537: {
      const std::optional<Q3BotGoal> g = goal_arg(vm, a[2]);
      return g && q3_bot_touching_goal(vec_arg(vm, a[1]), *g) ? 1 : 0;
    }
    case 538: {
      const std::optional<Q3BotGoal> g = goal_arg(vm, a[4]);
      return g && b.ready && q3_bot_goal_seen_gone(*b.lib, a[1], vec_arg(vm, a[2]), *g) ? 1 : 0;
    }
    case 539: {
      Q3BotGoal g;
      const int32_t n = q3_bot_level_item_goal(b.items, a[1], text_arg(vm, a[2]), g);
      if (n >= 0) goal_out(vm, a[3], g);
      return n;
    }
    case 540:
      return float_bits(gs != nullptr ? q3_bot_avoid_goal_time(*gs, a[2], now) : 0.0f);
    case 541:
      if (b.lib) q3_bot_items_for_level(b.items, *b.lib, b.map_entities);
      print_notes(b, b.items.notes);
      return 0;
    case 542:
      if (b.ready) q3_bot_update_items(b.items, *b.lib);
      return 0;
    case 543: {
      if (gs == nullptr) return kNoItemWeights;
      const bool read = q3_bot_goal_weights(*gs, b.weights, b.items, text_arg(vm, a[2]));
      print_notes(b, b.weights.notes);
      return read ? kOk : kNoItemWeights;
    }
    case 544:
      if (gs != nullptr) {
        gs->weights.reset();
        gs->weight_of_kind.clear();
      }
      return 0;
    case 545:  // saving item weights to a file: not taken
      return 0;
    case 546: {
      Q3BotGoalState fresh;
      fresh.client = a[1];
      return take_slot(b.goals, std::move(fresh));
    }
    case 547:
      free_slot(b.goals, a[1]);
      return 0;
    case 565: {  // the child's balances the mean of its parents'
      Q3BotGoalState* p1 = slot(b.goals, a[1]);
      Q3BotGoalState* p2 = slot(b.goals, a[2]);
      Q3BotGoalState* child = slot(b.goals, a[3]);
      if (p1 && p2 && child && p1->weights && p2->weights && child->weights)
        q3_bot_weights_interbreed(*p1->weights, *p2->weights, *child->weights);
      return 0;
    }
    case 566:
      if (gs != nullptr && gs->weights && b.lib) q3_bot_weights_evolve(*gs->weights, b.lib->rng);
      return 0;
    case 567: {
      Q3BotGoal g;
      const int32_t n = q3_bot_camp_goal(b.items, a[1], g);
      if (n != 0) goal_out(vm, a[2], g);
      return n;
    }
    case 568: {
      Q3BotGoal g;
      const bool found = q3_bot_place_goal(b.items, text_arg(vm, a[1]), g);
      if (found) goal_out(vm, a[2], g);
      return found ? 1 : 0;
    }
    case 571:
      if (gs != nullptr) q3_bot_forget_avoid_goal(*gs, a[2], now);
      return 0;
    default:  // 573
      if (gs != nullptr) q3_bot_avoid_goal(*gs, b.items, a[2], as_float(a[3]), now);
      return 0;
  }
}

int32_t move_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  switch (a[0]) {
    case 548:
      if (Q3BotMoveState* ms = slot(b.moves, a[1])) *ms = Q3BotMoveState{};
      return 0;
    case 549:
      move_to_goal(b, vm, a);
      return 0;
    case 550: {
      Q3BotMoveState* ms = slot(b.moves, a[1]);
      return ms != nullptr && b.ready &&
                     q3_bot_move_in_direction(*b.lib, *ms, vec_arg(vm, a[2]), as_float(a[3]), a[4])
                 ? 1
                 : 0;
    }
    case 551:
      if (Q3BotMoveState* ms = slot(b.moves, a[1])) q3_bot_reset_avoid_ways(*ms);
      return 0;
    case 552:
      if (Q3BotMoveState* ms = slot(b.moves, a[1])) q3_bot_reset_last_avoid_way(*ms);
      return 0;
    case 553:
      return b.ready ? q3_bot_standing_area(*b.lib, vec_arg(vm, a[1]), a[2]) : 0;
    case 554: {
      Q3BotMoveState* ms = slot(b.moves, a[1]);
      const std::optional<Q3BotGoal> g = goal_arg(vm, a[2]);
      sh::Vec3f target;
      if (ms == nullptr || !g || !b.ready ||
          !q3_bot_view_target(*b.lib, *ms, &*g, a[3], as_float(a[4]), target))
        return 0;
      if (uint8_t* p = at(vm, a[5], 12, "a target")) put_vec(p, target);
      return 1;
    }
    case 555:
      return take_slot(b.moves, Q3BotMoveState{});
    case 556:
      free_slot(b.moves, a[1]);
      return 0;
    case 557:
      if (Q3BotMoveState* ms = slot(b.moves, a[1]))
        if (const uint8_t* p = at(vm, a[2], InitMoveAt::kSize, "a bot's move"))
          q3_bot_move_begin(*ms, move_init(p));
      return 0;
    case 572: {
      const std::optional<Q3BotGoal> g = goal_arg(vm, a[3]);
      sh::Vec3f target;
      if (!g || !b.ready ||
          !q3_bot_predict_visible(*b.lib, vec_arg(vm, a[1]), a[2], &*g, a[4], target))
        return 0;
      if (uint8_t* p = at(vm, a[5], 12, "a target")) put_vec(p, target);
      return 1;
    }
    default:  // 574
      if (Q3BotMoveState* ms = slot(b.moves, a[1]))
        q3_bot_add_avoid_spot(*ms, vec_arg(vm, a[2]), as_float(a[3]), a[4]);
      return 0;
  }
}

int32_t weapon_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  switch (a[0]) {
    case 558: {
      const Q3BotWeaponState* ws = slot(b.weapon_states, a[1]);
      if (ws == nullptr) return 0;
      const std::vector<int32_t> inv = inventory_arg(vm, a[2]);
      return q3_bot_best_weapon(*ws, b.weapons, inv);
    }
    case 559:
      weapon_info(b, vm, a[2], a[3]);
      return 0;
    case 560: {
      Q3BotWeaponState* ws = slot(b.weapon_states, a[1]);
      if (ws == nullptr) return kNoWeaponWeights;
      const bool read = q3_bot_weapon_weights(*ws, b.weights, b.weapons, text_arg(vm, a[2]));
      print_notes(b, b.weights.notes);
      return read ? kOk : kNoWeaponWeights;
    }
    case 561:
      return take_slot(b.weapon_states, Q3BotWeaponState{});
    case 562:
      free_slot(b.weapon_states, a[1]);
      return 0;
    case 563:  // the weights stay; nothing else is held
    default:   // 564: breeding characters is not taken: no parents are picked
      return 0;
  }
}

int32_t script_calls(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  switch (a[0]) {
    case 578:
      return load_source(b, text_arg(vm, a[1]));
    case 579:
      if (a[1] > 0 && a[1] < static_cast<int32_t>(b.sources.size()))
        b.sources[static_cast<size_t>(a[1])].reset();
      return 0;
    case 580:
      return read_token(b, vm, a[1], a[2]);
    default:  // 581
      return source_place(b, vm, a);
  }
}

}  // namespace

int32_t q3_bots_set_up(Q3ModBots& b) { return set_up(b); }
int32_t q3_bots_load_map(Q3ModBots& b, const std::string& name) { return load_map(b, name); }
void q3_bots_start_frame(Q3ModBots& b, float time) {
  if (!b.set_up) return;
  q3_bot_start_frame(*b.lib, time);
  b.ready = b.loaded;
}
int32_t q3_bots_hand_over(Q3ModBots& b, int32_t n, const Q3BotEntityState* s) {
  if (!b.set_up) return kNotSetUp;
  if (!b.loaded) return kNoMap;
  return q3_bot_world_update(b.lib->entities, *b.aas, b.lib->links, n, s, b.lib->time) ? kOk
                                                                                       : kBadEntity;
}

bool q3_mod_bots_takes(int32_t n) {
  return (n >= 200 && n <= 208) || (n >= 300 && n <= 318) || (n >= 400 && n <= 423) ||
         (n >= 500 && n <= 581);
}

bool q3_mod_bots_traces(int32_t n) {
  switch (n) {
    case 309:  // a point's contents
    case 317:  // swimming
    case 318:  // a body's move foreseen
    case 535:  // the goals chosen look along the way
    case 536:
    case 538:  // an item seen gone
    case 549:  // moving
    case 550:
    case 553:  // what a bot stands on
    case 554:
    case 572:
      return true;
    default:
      return false;
  }
}

int32_t q3_mod_bots_call(Q3ModBots& b, gp::Qvm& vm, const int32_t* a) {
  const int32_t n = a[0];
  if (n >= 200 && n <= 208) return setup_calls(b, vm, a);
  if (!b.set_up) {  // every call but setup and the settings needs the library set up
    if (n == 507 || n == 546 || n == 555 || n == 561 || n == 500) return 0;
  }
  if (!b.lib) {
    b.lib = std::make_unique<Q3BotLib>(q3_bot_lib(*b.aas, b.settings));
    b.lib->world = b.world;
  }
  if (n >= 300 && n <= 318) return area_calls(b, vm, a);
  if (n >= 400 && n <= 423) return hand_calls(b, vm, a);
  if (n >= 500 && n <= 506) return character_calls(b, vm, a);
  if ((n >= 507 && n <= 524) || n == 569 || n == 570) return chat_calls(b, vm, a);
  if ((n >= 525 && n <= 547) || (n >= 565 && n <= 568) || n == 571 || n == 573)
    return goal_calls(b, vm, a);
  if ((n >= 548 && n <= 557) || n == 572 || n == 574) return move_calls(b, vm, a);
  if (n >= 558 && n <= 564) return weapon_calls(b, vm, a);
  if (n == 575) return detours(b, vm, a);
  if (n == 576) return predict_route(b, vm, a);
  if (n == 577) {
    if (!b.ready) return 0;
    const sh::Vec3f origin = vec_arg(vm, a[1]);
    return q3_aas_way_area_index(*b.aas, a[1] != 0 ? &origin : nullptr);
  }
  return script_calls(b, vm, a);
}

}  // namespace shooters_edge::server
