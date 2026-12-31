// A heavy cast's armour plates by damage (rtcw_figure_armour.hpp).
//
// ge:summary The armour plates of Return to Castle Wolfenstein's heavy casts: names, tags, damage
// ge:keywords rtcw armour plates damage slots tags paths
// ge:skill classic morph
// ge:test tests/rtcw_figure_armour_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_figure_armour.hpp"

#include <array>
#include <span>

namespace ge::classic {

namespace {

// The plates in the order the damage bits count them: each one's part name and its tag.
struct Plate {
  std::string_view part, tag;
};

constexpr std::array<Plate, 22> kPlates{{
    {"chest", "tag_chest"},       {"lftcalf", "tag_calfleft"}, {"lftforarm", "tag_armleft"},
    {"lftshoulder", "tag_back"},  {"lftthigh", "tag_legleft"}, {"rtcalf", "tag_calfright"},
    {"rtforarm", "tag_armright"}, {"rtshoulder", "tag_back"},  {"rtthigh", "tag_legright"},
    {"lftfoot", "tag_footleft"},  {"rtfoot", "tag_footright"}, {"lftuparm", "tag_sholeft"},
    {"rtuparm", "tag_shoright"},  {"waist", "tag_torso"},      {"lftknee", "tag_calfleft"},
    {"rtknee", "tag_calfright"},  {"lftelbow", "tag_sholeft"}, {"rtelbow", "tag_shoright"},
    {"lfthip", "tag_legleft"},    {"rthip", "tag_legright"},   {"lftshin", "tag_legleft"},
    {"rtshin", "tag_legright"},
}};

// Heinrich's knees hang lower than the supersoldier's: on the thighs' tags.
constexpr std::array<std::string_view, 2> kHeinrichKnees{"tag_legleft", "tag_legright"};

// How many plates break (the rest stay whole); never more than the damage word's 16.
int breakable(RtcwArmourSet set) {
  switch (set) {
    case RtcwArmourSet::kProto:
      return 9;
    case RtcwArmourSet::kSuper:
      return 14;
    case RtcwArmourSet::kHeinrich:
      return 16;
    case RtcwArmourSet::kNone:
      break;
  }
  return 0;
}

// A damaged form the game's table holds in another plate's place: the plate and its form
// (1 cracked, 2 broken), and the model it shows instead (empty: none).
struct Swap {
  int plate, form;
  std::string_view model;
};

constexpr std::array<Swap, 10> kSuperSwaps{{
    {14, 1, "dam_rtthigh2"},
    {15, 1, "dam_lftfoot2"},
    {0, 2, "dam_rtfoot2"},
    {1, 2, "dam_lftuparm2"},
    {8, 2, ""},
    {9, 2, ""},
    {10, 2, ""},
    {11, 2, ""},
    {14, 2, ""},
    {15, 2, ""},
}};

constexpr std::array<Swap, 5> kHeinrichSwaps{{
    {20, 1, ""},
    {21, 1, "dam_lftfoot2"},
    {9, 2, ""},
    {20, 2, ""},
    {21, 2, ""},
}};

std::span<const Swap> swaps(RtcwArmourSet set) {
  if (set == RtcwArmourSet::kSuper) return kSuperSwaps;
  if (set == RtcwArmourSet::kHeinrich) return kHeinrichSwaps;
  return {};
}

}  // namespace

int rtcw_armour_plates(RtcwArmourSet set) {
  switch (set) {
    case RtcwArmourSet::kProto:
      return 9;
    case RtcwArmourSet::kSuper:
      return 16;
    case RtcwArmourSet::kHeinrich:
      return 22;
    case RtcwArmourSet::kNone:
      break;
  }
  return 0;
}

std::string_view rtcw_armour_tag(RtcwArmourSet set, int plate) {
  if (plate < 0 || plate >= rtcw_armour_plates(set)) return {};
  if (set == RtcwArmourSet::kHeinrich && (plate == 14 || plate == 15))
    return kHeinrichKnees[size_t(plate - 14)];
  return kPlates[size_t(plate)].tag;
}

int rtcw_armour_slot(RtcwArmourSet set, int plate, int32_t damage) {
  const int plates = rtcw_armour_plates(set);
  const uint32_t bits = uint32_t(damage);
  if (plate < 0 || plate >= breakable(set) || (bits & (1u << uint32_t(plate))) == 0) return plate;
  const uint32_t which = uint32_t(plate + plates) & 31u;
  return (bits & (1u << which)) != 0 ? plate + plates : plate + 2 * plates;
}

std::vector<std::string> rtcw_armour_paths(RtcwArmourSet set, std::string_view folder) {
  const int plates = rtcw_armour_plates(set);
  const size_t n = size_t(plates);
  std::vector<std::string> out(3 * n);
  const std::string dir = "models/players/" + std::string(folder) + "/armor/";
  for (int i = 0; i < plates; ++i) {
    const std::string_view part = kPlates[size_t(i)].part;
    const auto name = [&](std::string_view head, std::string_view tail) {
      std::string path = dir;
      path.append(head).append(part).append(tail);
      return path;
    };
    out[size_t(i)] = name("nodam_", ".md3");
    out[size_t(i) + n] = name("dam_", "1.md3");
    out[size_t(i) + 2 * n] = name("dam_", "2.md3");
  }
  for (const Swap& s : swaps(set))
    out[size_t(s.plate) + size_t(s.form) * n] =
        s.model.empty() ? std::string() : dir + std::string(s.model) + ".md3";
  return out;
}

int load_rtcw_armour(const gen3::LodFind& find, RtcwArmourSet set, std::string_view folder,
                     RtcwArmour* out) {
  *out = RtcwArmour{};
  out->set = set;
  int read = 0;
  for (const std::string& path : rtcw_armour_paths(set, folder)) {
    gen3::LodModel model;
    std::string error;
    if (!path.empty() &&
        gen3::open_lod_model(find, path, model, error, {.compressed_first = true})) {
      ++read;
    } else {
      model = gen3::LodModel{};
    }
    out->slots.push_back(std::move(model));
  }
  return read;
}

}  // namespace ge::classic
