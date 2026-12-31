// The campaign's declaration put together: the X-lists of common_decl.hpp and campaign_decl.hpp
// as the native program's globals, fields, strings and functions on the single-player form, each
// function a C++ rule run by the VM; and the rules called by name with arguments, reading them as
// the bytecode passes them.
//
// ge:summary The campaign's native program declaration assembled from its lists
// ge:keywords campaign native-campaign native_campaign declaration native-program
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_rules_test.cpp
#include "shooters_edge/games/q1/server/rules_campaign.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string_view>

#include "shooters_edge/games/q1/server/rules_campaign_decl.hpp"
#include "shooters_edge/games/q1/server/rules_campaign_lent.hpp"
#include "shooters_edge/games/q1/server/rules_campaign_q2.hpp"

namespace shooters_edge::server {

namespace rules::campaign {

// void(entity targ, entity inflictor, entity attacker, float damage) damage
void damage_call(A& q) { damage(q, q.arg_i(0), q.arg_i(1), q.arg_i(2), q.arg_f(3)); }

// void(entity inflictor, entity attacker, float damage, entity ignore, string how) radius_damage
void radius_damage_call(A& q) {
  radius_damage(q, q.arg_i(0), q.arg_i(1), q.arg_f(2), q.arg_i(3), q.arg_i(4));
}

// void(entity who) teleport_arrived
void teleport_arrived_call(A& q) { teleport_arrived(q, q.arg_i(0)); }

}  // namespace rules::campaign

namespace {

namespace cp = rules::campaign;

constexpr uint8_t kDamageParms[] = {1, 1, 1, 1};
constexpr uint8_t kRadiusParms[] = {1, 1, 1, 1, 1};
constexpr uint8_t kOneParm[] = {1};

#define SE_X(name, type) {#name, static_cast<uint32_t>(pg::type)},
constexpr se_rules_def_v1 kGlobals[] = {SE_COMMON_GLOBALS(SE_X) SE_CAMPAIGN_GLOBALS(SE_X)};
constexpr se_rules_def_v1 kFields[] = {SE_COMMON_FIELDS(SE_X) SE_CAMPAIGN_FIELDS(SE_X)};
#undef SE_X
#define SE_X(name, text) text,
// Every entry is its own literal (the list is long and alike, which the comma check misreads).
// NOLINTNEXTLINE(bugprone-suspicious-missing-comma)
constexpr const char* kOwnStrings[] = {SE_RULES_STRINGS(SE_X)};
#undef SE_X
// The rules' strings, then Quake II's monsters' (campaign_q2.hpp), then Quake II's weapons'
// (q2_arm_strings.hpp) and Quake III Arena's (q3_arm_strings.hpp).
constexpr auto kStrings = [] {
  std::array<const char*,
             cp::kStringCount + cp::kSqStringCount + rules::kQ2Strings + rules::kQ3Strings>
      a{};
  size_t n = 0;
  for (const char* s : kOwnStrings) a[n++] = s;
#if SE_BUILT_Q2
  for (int k = 0; k < cp::kSqRunCount; k++)
    for (const char* s : cp::sq_words(k)) a[n++] = s;
  for (const char* s : cp::kSqShared) a[n++] = s;
#endif
#if SE_BUILT_Q2
  for (const char* s : ge::classic::kQ2ArmStrings) a[n++] = s;
#endif
#if SE_BUILT_Q3
  for (const char* s : ge::classic::kQ3ArmStrings) a[n++] = s;
#endif
  return a;
}();
#define SE_X(name, qc_name) {qc_name, &run_rule<cp::A, &cp::name>, 0, nullptr},
const se_rules_function_v1 kFunctions[] = {
    SE_COMMON_FUNCTIONS(SE_X)
        SE_CAMPAIGN_FUNCTIONS(SE_X){"damage", &run_rule<cp::A, &cp::damage_call>, 4, kDamageParms},
    {"radius_damage", &run_rule<cp::A, &cp::radius_damage_call>, 5, kRadiusParms},
    {"teleport_arrived", &run_rule<cp::A, &cp::teleport_arrived_call>, 1, kOneParm}};
#undef SE_X

static_assert(std::size(kGlobals) == cp::kGlobalCount && std::size(kFields) == cp::kFieldCount &&
              std::size(kOwnStrings) == cp::kStringCount &&
              std::size(kFunctions) == cp::kFunctionCount);

}  // namespace

namespace rules::campaign {

int function_named(std::string_view name) {
  for (size_t i = 0; i < std::size(kFunctions); i++)
    if (name == kFunctions[i].name) return static_cast<int>(i);
  return -1;
}

}  // namespace rules::campaign

const se_rules_v1& campaign_rules(const ge::classic::LentMonsters* lent) {
  static const se_rules_v1 own = {sizeof(se_rules_v1),
                                  SE_RULES_API,
                                  SE_RULES_FORM_SINGLE_PLAYER,
                                  "campaign",
                                  kGlobals,
                                  static_cast<uint32_t>(std::size(kGlobals)),
                                  kFields,
                                  static_cast<uint32_t>(std::size(kFields)),
                                  kStrings.data(),
                                  static_cast<uint32_t>(std::size(kStrings)),
                                  kFunctions,
                                  static_cast<uint32_t>(std::size(kFunctions))};
  if (lent == nullptr || lent->kinds.empty()) return own;
  // The same rules with the lent rows' texts after their own; kept, as a program points at it.
  const cp::LentTable& t = cp::lent_table_of(*lent, kStrings);
  static se_rules_v1 with;
  with = own;
  with.strings = t.strings.data();
  with.string_count = static_cast<uint32_t>(t.strings.size());
  return with;
}

}  // namespace shooters_edge::server
