// Return to Castle Wolfenstein's heavy-cast armour: which form each plate shows under the damage
// bits, the plates that stay whole, the game's own lost and swapped damaged forms, and a plate
// read from fixture files.
//
// ge:summary Tests the armour plates of Return to Castle Wolfenstein's heavy casts by damage
// ge:keywords rtcw armour plates damage slots protosoldier supersoldier heinrich
// ge:skill classic testing
// test-links: ge_classic
#include <map>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "morph/write.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_armour.hpp"

namespace {

namespace cl = ge::classic;
using Set = cl::RtcwArmourSet;

}  // namespace

TEST(each_cast_has_its_plates_and_tags) {
  CHECK(cl::rtcw_armour_plates(Set::kProto) == 9);
  CHECK(cl::rtcw_armour_plates(Set::kSuper) == 16);
  CHECK(cl::rtcw_armour_plates(Set::kHeinrich) == 22);
  CHECK(cl::rtcw_armour_plates(Set::kNone) == 0);
  CHECK(cl::rtcw_armour_tag(Set::kProto, 0) == "tag_chest");
  CHECK(cl::rtcw_armour_tag(Set::kProto, 3) == "tag_back" &&
        cl::rtcw_armour_tag(Set::kProto, 7) == "tag_back");
  CHECK(cl::rtcw_armour_tag(Set::kSuper, 14) == "tag_calfleft");
  CHECK(cl::rtcw_armour_tag(Set::kHeinrich, 14) == "tag_legleft");
  CHECK(cl::rtcw_armour_tag(Set::kHeinrich, 21) == "tag_legright");
  CHECK(cl::rtcw_armour_tag(Set::kProto, 9).empty());
}

TEST(a_plate_is_whole_until_its_bit_then_cracked_or_broken) {
  // Protosoldier: 9 plates; bit 2 damages the left forearm, bit 11 (2 + 9) cracks it.
  CHECK(cl::rtcw_armour_slot(Set::kProto, 2, 0) == 2);
  CHECK(cl::rtcw_armour_slot(Set::kProto, 2, 1 << 2) == 2 + 18);
  CHECK(cl::rtcw_armour_slot(Set::kProto, 2, (1 << 2) | (1 << 11)) == 2 + 9);
  // A supersoldier's knees never break.
  CHECK(cl::rtcw_armour_slot(Set::kSuper, 14, -1) == 14);
  // Heinrich: plates past 16 stay whole; plate 12's crack bit is 34, which wraps to bit 2.
  CHECK(cl::rtcw_armour_slot(Set::kHeinrich, 16, -1) == 16);
  CHECK(cl::rtcw_armour_slot(Set::kHeinrich, 12, 1 << 12) == 12 + 44);
  CHECK(cl::rtcw_armour_slot(Set::kHeinrich, 12, (1 << 12) | (1 << 2)) == 12 + 22);
}

TEST(the_games_lost_and_swapped_forms_are_kept) {
  const std::vector<std::string> ss = cl::rtcw_armour_paths(Set::kSuper, "supersoldier");
  CHECK(ss.size() == 48);
  CHECK(ss[0] == "models/players/supersoldier/armor/nodam_chest.md3");
  CHECK(ss[16] == "models/players/supersoldier/armor/dam_chest1.md3");
  CHECK(ss[32] == "models/players/supersoldier/armor/dam_rtfoot2.md3");    // the broken chest
  CHECK(ss[33] == "models/players/supersoldier/armor/dam_lftuparm2.md3");  // the broken left calf
  CHECK(ss[40].empty() && ss[43].empty());  // a broken right thigh or left upper arm: gone
  CHECK(ss[45] == "models/players/supersoldier/armor/dam_waist2.md3");
  const std::vector<std::string> hh = cl::rtcw_armour_paths(Set::kHeinrich, "heinrich");
  CHECK(hh.size() == 66);
  CHECK(hh[9 + 44].empty());  // a broken left foot: gone
  CHECK(hh[20] == "models/players/heinrich/armor/nodam_lftshin.md3");
  CHECK(hh[15 + 22] == "models/players/heinrich/armor/dam_rtknee1.md3");
  const std::vector<std::string> pp = cl::rtcw_armour_paths(Set::kProto, "protosoldier");
  CHECK(pp.size() == 27 && pp[26] == "models/players/protosoldier/armor/dam_rtthigh2.md3");
}

TEST(plates_read_from_the_files_and_the_rest_are_left_off) {
  ge::morph::Model plate;
  plate.st = {0, 0, 1, 0, 0, 1};
  plate.indices = {0, 1, 2};
  plate.source_vertex = {0, 1, 2};
  ge::morph::Frame f;
  f.positions = {0, 0, 0, 1, 0, 0, 0, 1, 0};
  plate.frames = {f};
  ge::morph::Surface s;
  s.name = "plate";
  s.vertex_count = s.index_count = 3;
  plate.surfaces = {s};
  std::map<std::string, std::vector<uint8_t>> files;
  files["models/players/protosoldier/armor/nodam_chest.mdc"] = ge::morph::write_model3(plate);
  const ge::gen3::LodFind find = [&files](const std::string& name,
                                          std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(name);
    return it == files.end() ? std::span<const uint8_t>() : std::span<const uint8_t>(it->second);
  };
  cl::RtcwArmour armour;
  CHECK(cl::load_rtcw_armour(find, Set::kProto, "protosoldier", &armour) == 1);
  CHECK(armour.slots.size() == 27);
  CHECK(!armour.slots[0].levels.empty() && armour.slots[1].levels.empty());
}
