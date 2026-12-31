// A RETURN TO CASTLE WOLFENSTEIN HEAVY CAST'S ARMOUR: the plates a protosoldier, a supersoldier or
// Heinrich wears over its body, each whole, cracked or broken by the cast's damage bits, as
// models hung on the body's tags (rtcw_figure_pose.hpp draws them).
//
//   classic::RtcwArmour armour;
//   classic::load_rtcw_armour(find, classic::RtcwArmourSet::kSuper, "supersoldier", &armour);
//   pose.armour = &armour;
//   pose.damage = entity_damage_bits;
//
// - **The sets.** A protosoldier wears 9 plates, a supersoldier 16 and Heinrich 22, each on a tag
//   of the body (`tag_chest`, `tag_calfleft`, ...; the two shoulder plates share `tag_back`, and
//   Heinrich's knees hang on the thighs' tags where the supersoldier's hang on the calves'). Each
//   plate has three models: whole (`nodam_<part>`), cracked (`dam_<part>1`) and broken
//   (`dam_<part>2`), in `models/players/<folder>/armor/`. The supersoldier's folder is the
//   character's own (the set is filled from whichever model registered it last).
// - **Damage.** Only the first plates can break: all 9 of a protosoldier's, 14 of a
//   supersoldier's (its knee plates stay whole), 16 of Heinrich's (the damage word has 16 bits
//   for plates). Plate `i` is whole while damage bit `i` is clear; once set, the bit
//   `(i + plates) mod 32` picks cracked when set, broken when clear (the word is 32 bits, and the
//   shift wraps as the game's machine code wraps it).
// - **Plates the game never filled.** The game's own table loses some damaged forms: a
//   supersoldier's broken chest shows the broken right foot, its broken left calf the broken left
//   upper arm, and its broken right thigh, both feet and left upper arm have no model, so that
//   plate vanishes; Heinrich's broken left foot vanishes too. Kept as the game shows them.
// - A model the packs lack is not drawn; nothing fails the load.
//
// ge:summary A Return to Castle Wolfenstein heavy cast's armour plates by damage, and their tags
// ge:keywords rtcw armour armor plates protosoldier supersoldier heinrich damage dmgflags nodam
// ge:keywords dam1 dam2 cracked broken tag_chest heavy-cast
// ge:skill classic morph
// ge:test tests/rtcw_figure_armour_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/lod_model.hpp"

namespace ge::classic {

enum class RtcwArmourSet : uint8_t { kNone, kProto, kSuper, kHeinrich };

// The plates of `set` (0 for none).
int rtcw_armour_plates(RtcwArmourSet set);

// The tag plate `plate` of `set` hangs on.
std::string_view rtcw_armour_tag(RtcwArmourSet set, int plate);

// The model slot (0 .. 3 * plates - 1: whole, cracked, broken in thirds) plate `plate` shows
// under `damage` (above).
int rtcw_armour_slot(RtcwArmourSet set, int plate, int32_t damage);

// The model path of every slot of `set` for a character folder (empty: the game left it unset).
std::vector<std::string> rtcw_armour_paths(RtcwArmourSet set, std::string_view folder);

struct RtcwArmour {
  RtcwArmourSet set = RtcwArmourSet::kNone;
  std::vector<gen3::LodModel> slots;  // a slot with no levels is not drawn
};

// Every slot's model of `set` read through `find`; the count of slots that read.
int load_rtcw_armour(const gen3::LodFind& find, RtcwArmourSet set, std::string_view folder,
                     RtcwArmour* out);

}  // namespace ge::classic
