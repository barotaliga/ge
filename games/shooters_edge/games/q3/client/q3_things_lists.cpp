// Quake III Arena's things listed for `modellist` and `skinlist` (q3_things.hpp): the figures,
// the items and the weapons read for the map, each with its size, and each figure's skins.
//
// ge:summary Quake III's things listed: the models and skins read, for modellist and skinlist
// ge:keywords q3 modellist skinlist list_models list_skins asset-rows
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/games/q3/client/q3_things_internal.hpp"

namespace shooters_edge::client {

namespace detail::q3_things {

namespace {

std::string size_note(const Size& size) {
  return std::to_string(size.vertices) + " vertices, " + std::to_string(size.indices / 3) +
         " triangles";
}

}  // namespace

void Q3Things::list_models(std::vector<ThingRow>& out) const {
  for (const Figure& f : figures_) {
    Size whole = q3_size_of(f.files.legs);
    whole += q3_size_of(f.files.torso);
    whole += q3_size_of(f.files.head);
    out.push_back({"figure " + f.key, 0, size_note(whole)});
  }
  const std::span<const gc::Q3Item> table = gc::q3_items(true);
  for (size_t row = 0; row < items_.size() && row < table.size(); ++row) {
    for (size_t m = 0; m < 2; ++m) {
      if (!item_read_[row][m]) continue;
      out.push_back(
          {std::string(table[row].models[m]), 0, size_note(q3_size_of(items_[row][m].model))});
    }
  }
}

void Q3Things::list_skins(std::vector<ThingRow>& out) const {
  for (const Figure& f : figures_) {
    const size_t pairs = f.files.legs_skin.pairs.size() + f.files.torso_skin.pairs.size() +
                         f.files.head_skin.pairs.size();
    out.push_back({f.key, 0, std::to_string(pairs) + " surfaces"});
  }
}

}  // namespace detail::q3_things

}  // namespace shooters_edge::client
