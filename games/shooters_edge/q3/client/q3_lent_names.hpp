// QUAKE III ARENA'S THINGS BY THEIR MODELS' NAMES: rules of another game wearing them (`cr_items
// q3`) list Quake III Arena's models among their own, and nothing else tells their client what a
// thing is. The item table's row, the missile's weapon and the weapon a name stands for.
//
// ge:summary Quake III Arena's items, missiles and weapons known by the names in a model list
// ge:keywords q3 lent-things q3_lent_table q3_lends q3_lent_weapon cr_items remix model-names
// ge:skill classic shooter
// ge:test tests/shooters_edge_q3_lent_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace shooters_edge::client {

// What the rules' models are, by their number in the list.
struct Q3LentTable {
  struct Row {
    int32_t item = 0;  // the item table's row; 0 none
    int32_t shot = 0;  // the weapon that throws it; 0 none
  };
  std::vector<Row> rows;
  bool any = false;
};
Q3LentTable q3_lent_table(std::span<const std::string> names);
// Whether any of the names is a thing of Quake III Arena's.
bool q3_lends(std::span<const std::string> names);
// The weapon whose model lying on the floor is `model`; 0 none.
int32_t q3_lent_weapon(std::string_view model);

}  // namespace shooters_edge::client
