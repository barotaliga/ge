// A character set up from its entity, its row and its level script (rtcw_cast.hpp).
//
// ge:summary Return to Castle Wolfenstein's character setup:
// ge:summary attributes, health, side, weapons, marks
// ge:keywords rtcw cast-setup aiattributes
// ge:skill shooter
// ge:test tests/rtcw_cast_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_cast.hpp"

#include "gen3/text.hpp"
#include "gen3/words.hpp"

#include <cstddef>
#include <cstdlib>

namespace shooters_edge::server {

using ge::classic::RtcwCastRow;
using ge::classic::RtcwCastTeam;

namespace {

constexpr int32_t kGrenades = 6;     // stick grenades a character starts with
constexpr int32_t kRounds = 999;     // any other weapon's rounds
constexpr float kFrictionRun = 300;  // the run speed that gives the ground's whole friction

float number_of(const std::string& w) {
  return static_cast<float>(std::strtod(w.c_str(), nullptr));
}

int32_t health_of(const RtcwSpEntity& e, const RtcwCastAttributes& a) {
  if (e.health != 0) return e.health;
  return static_cast<int32_t>(a[static_cast<size_t>(RtcwCastAttribute::kStartingHealth)]);
}

void take_block(const RtcwScriptBlock& b, RtcwCastAttributes& a) {
  for (size_t i = 0; i < a.size(); ++i) {
    if (b.attribute_set[i]) a[i] = b.attribute[i];
  }
}

}  // namespace

void rtcw_cast_apply_attributes(std::string_view text, RtcwCastAttributes& attributes) {
  ge::gen3::WordReader words(text);
  std::string w;
  while (words.next(w) && !w.empty() && w != "}") {
    const int a = rtcw_cast_attribute_of(w);
    if (a < 0) continue;
    if (!words.next(w) || w.empty()) return;
    attributes[static_cast<size_t>(a)] = number_of(w);
  }
}

RtcwCastSetup rtcw_cast_setup(const RtcwSpEntity& entity, const RtcwScriptBlock* block) {
  RtcwCastSetup out;
  out.character = ge::classic::rtcw_cast_for_class(entity.class_name);
  if (out.character == RtcwCastCharacter::kNone) return out;
  const RtcwCastRow& row = ge::classic::rtcw_cast_row(out.character);

  out.attributes = row.attributes;
  rtcw_cast_apply_attributes(entity.ai_attributes, out.attributes);
  if (block != nullptr) take_block(*block, out.attributes);
  out.health = health_of(entity, out.attributes);

  out.team = std::atoi(std::string(rtcw_sp_spawn_value(entity.pairs, "aiteam", "-1")).c_str());
  if (out.team < 0) out.team = static_cast<int32_t>(row.team);
  out.usable = out.team == static_cast<int32_t>(RtcwCastTeam::kAllies) ||
               out.team == static_cast<int32_t>(RtcwCastTeam::kNeutral);
  out.skin = entity.ai_skin.empty() ? std::string(row.skin) : entity.ai_skin;
  out.head = rtcw_sp_spawn_value(entity.pairs, "head", "default");

  for (ge::classic::RtcwWeapon w : row.weapons) {
    if (w == ge::classic::kRtcwWeaponNone) break;
    out.weapons.push_back({w, w == ge::classic::kRtcwWeaponGrenadeLauncher ? kGrenades : kRounds});
  }

  out.flags = row.flags;
  if (block == nullptr || !block->corpse_sharing_off)
    out.flags |= ge::classic::kRtcwCastCorpseSharing;
  if (ge::gen3::same_text(entity.ai_name, "deathshead"))
    out.flags |= ge::classic::kRtcwCastFlameProof;
  out.state = row.state;
  out.inactive = (entity.spawnflags & kRtcwCastTriggerSpawn) != 0;
  out.no_revive = (entity.spawnflags & kRtcwCastNoRevive) != 0;
  out.quiet_feet = ge::classic::rtcw_cast_quiet_feet(out.character);

  const float run = out.attributes[static_cast<size_t>(RtcwCastAttribute::kRunningSpeed)];
  const float crouch = out.attributes[static_cast<size_t>(RtcwCastAttribute::kCrouchingSpeed)];
  out.crouch_scale = crouch / run;
  out.friction = run / kFrictionRun;
  ge::classic::rtcw_cast_box(out.character, out.mins, out.maxs);
  out.crouch_z = row.crouch_z;
  return out;
}

}  // namespace shooters_edge::server
