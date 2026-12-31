// Tests: Return to Castle Wolfenstein's characters
// (games/shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp,
// games/shooters_edge/games/rtcw/server/rtcw_cast.hpp). Every class finds its character and back;
// rows hold their numbers; attributes come from the row, the entity's key and the cast's block, the
// block winning; health, side, skin, weapons, marks, spawn flags and the move follow.
//
// ge:summary Tests of Return to Castle Wolfenstein's character rows and character setup
// ge:keywords rtcw cast-table cast-setup aiattributes aiteam
// ge:skill shooter testing
#include <cstddef>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_cast.hpp"

namespace {

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using gc::RtcwCastAttribute;
using gc::RtcwCastCharacter;

constexpr size_t at(RtcwCastAttribute a) { return static_cast<size_t>(a); }

sv::RtcwSpEntity cast(const sv::RtcwSpawnPairs& pairs) { return sv::rtcw_sp_read_entity(pairs); }

}  // namespace

TEST(rtcw_cast_classes_find_their_characters_and_back) {
  int found = 0;
  for (int c = 1; c < static_cast<int>(RtcwCastCharacter::kCount); ++c) {
    const auto ch = static_cast<RtcwCastCharacter>(c);
    const std::string_view cls = gc::rtcw_cast_class(ch);
    found += !cls.empty() && gc::rtcw_cast_for_class(cls) == ch ? 1 : 0;
  }
  CHECK(found == 18);
  CHECK(gc::rtcw_cast_for_class("ai_boss_helga") == RtcwCastCharacter::kHelga);
  CHECK(gc::rtcw_cast_for_class("ai_trooper") == RtcwCastCharacter::kNone);
  CHECK(gc::rtcw_cast_quiet_feet(RtcwCastCharacter::kLoper));
  CHECK(!gc::rtcw_cast_quiet_feet(RtcwCastCharacter::kSoldier));
  CHECK(gc::rtcw_cast_row(static_cast<RtcwCastCharacter>(40)).name.empty());
}

TEST(rtcw_cast_rows_hold_their_numbers) {
  const gc::RtcwCastRow& soldier = gc::rtcw_cast_row(RtcwCastCharacter::kSoldier);
  CHECK(soldier.name == "Soldier" && soldier.skin == "infantryss/default");
  CHECK(soldier.attributes[at(RtcwCastAttribute::kRunningSpeed)] == 220.0f);
  CHECK(soldier.attributes[at(RtcwCastAttribute::kAttackCrouch)] == 0.4f);
  CHECK(soldier.attributes[at(RtcwCastAttribute::kInnerDetectionRadius)] == 512.0f);
  CHECK(soldier.sounds[static_cast<size_t>(gc::RtcwCastSound::kPain)] == "infantryPain");
  CHECK(soldier.weapons[0] == gc::kRtcwWeaponMp40 &&
        soldier.weapons[1] == gc::kRtcwWeaponGrenadeLauncher);
  const gc::RtcwCastRow& heinrich = gc::rtcw_cast_row(RtcwCastCharacter::kHeinrich);
  CHECK(heinrich.attributes[at(RtcwCastAttribute::kStartingHealth)] == 2000.0f);
  CHECK(heinrich.large && heinrich.stand_z == 72.0f);
  CHECK(heinrich.attacks[2] == gc::RtcwCastAttack::kHeinrichSpirits);
  const gc::RtcwCastRow& loper = gc::rtcw_cast_row(RtcwCastCharacter::kLoper);
  CHECK(loper.loop_sound == "sound/world/electloop.wav" &&
        loper.state == gc::RtcwCastState::kAlert);
  CHECK(gc::rtcw_cast_row(RtcwCastCharacter::kCivilian).team == gc::RtcwCastTeam::kNeutral);
  CHECK(gc::rtcw_cast_row(RtcwCastCharacter::kFrogman).weapons[0] == gc::kRtcwWeaponNone);
  float mins[3];
  float maxs[3];
  gc::rtcw_cast_box(RtcwCastCharacter::kLoper, mins, maxs);
  CHECK(mins[0] == -32.0f && maxs[1] == 32.0f && mins[2] == -24.0f && maxs[2] == 32.0f);
}

TEST(rtcw_cast_attributes_take_the_key_then_the_block) {
  gc::RtcwCastAttributes a{};
  sv::rtcw_cast_apply_attributes("fov 120 bogus aim_skill .25 } camper 1", a);
  CHECK(a[at(RtcwCastAttribute::kFov)] == 120.0f);
  CHECK(a[at(RtcwCastAttribute::kAimSkill)] == 0.25f);
  CHECK(a[at(RtcwCastAttribute::kCamper)] == 0.0f);  // past the closing brace

  const char* text = "nazi1\n{\n\tattributes\n\t{\n\t\tFOV 200\n\t\tSTARTING_HEALTH 40\n\t}\n}\n";
  const sv::RtcwScriptFile f(sv::RtcwScriptKind::kCast, "maps/t.ai", text);
  const auto r = f.read("nazi1");
  CHECK(r.fault.empty());
  const sv::RtcwCastSetup s =
      sv::rtcw_cast_setup(cast({{"classname", "ai_soldier"},
                                {"ainame", "nazi1"},
                                {"aiattributes", "fov 120 running_speed 300"}}),
                          &r.block);
  CHECK(s.attributes[at(RtcwCastAttribute::kFov)] == 200.0f);  // the block wins
  CHECK(s.attributes[at(RtcwCastAttribute::kRunningSpeed)] == 300.0f);
  CHECK(s.health == 40);
  CHECK(s.friction == 1.0f);
  CHECK(s.crouch_scale == 80.0f / 300.0f);
  CHECK((s.flags & gc::kRtcwCastCorpseSharing) != 0);
}

TEST(rtcw_cast_setup_takes_side_skin_weapons_and_flags) {
  const sv::RtcwCastSetup soldier =
      sv::rtcw_cast_setup(cast({{"classname", "ai_soldier"}}), nullptr);
  CHECK(soldier.character == RtcwCastCharacter::kSoldier);
  CHECK(soldier.team == 0 && !soldier.usable);
  CHECK(soldier.skin == "infantryss/default" && soldier.head == "default");
  CHECK(soldier.health == 100);
  CHECK(soldier.weapons.size() == size_t{2});
  CHECK(soldier.weapons[0].ammo == 999 && soldier.weapons[1].ammo == 6);
  CHECK(soldier.maxs[2] == 48.0f && soldier.crouch_z == 32.0f && soldier.mins[0] == -18.0f);
  CHECK(!soldier.inactive && !soldier.no_revive);

  const sv::RtcwCastSetup turned = sv::rtcw_cast_setup(cast({{"classname", "ai_soldier"},
                                                             {"aiteam", "1"},
                                                             {"skin", "infantryss/wehrmacht"},
                                                             {"head", "officer"},
                                                             {"health", "35"},
                                                             {"spawnflags", "3"}}),
                                                       nullptr);
  CHECK(turned.team == 1 && turned.usable);
  CHECK(turned.skin == "infantryss/wehrmacht" && turned.head == "officer");
  CHECK(turned.health == 35);
  CHECK(turned.inactive && turned.no_revive);

  const sv::RtcwCastSetup boss = sv::rtcw_cast_setup(
      cast({{"classname", "ai_boss_heinrich"}, {"ainame", "DeathsHead"}}), nullptr);
  CHECK((boss.flags & gc::kRtcwCastFlameProof) != 0);
  CHECK(boss.health == 2000);

  const char* text = "nazi1\n{\n\tfriendlysightcorpse\n\t{\n\t}\n}\n";
  const sv::RtcwScriptFile f(sv::RtcwScriptKind::kCast, "maps/t.ai", text);
  const auto r = f.read("nazi1");
  const sv::RtcwCastSetup quiet =
      sv::rtcw_cast_setup(cast({{"classname", "ai_zombie"}, {"ainame", "nazi1"}}), &r.block);
  CHECK((quiet.flags & gc::kRtcwCastCorpseSharing) == 0);
  CHECK(quiet.quiet_feet && quiet.state == gc::RtcwCastState::kAlert);

  CHECK(sv::rtcw_cast_setup(cast({{"classname", "func_door"}}), nullptr).character ==
        RtcwCastCharacter::kNone);
}
