// THE LENT MONSTERS THE CLASSIC CAMPAIGN MAY RUN (classic remix's `cr_monsters rtcw`): the rows a
// game's module lends (classic/lent_monsters.hpp) as the campaign's program holds them. The rules
// know no game but by its rows, so whoever makes the program hands them in (`campaign_rules`), and
// their texts (a figure's model name for each kind, every sound and missile) are added to the
// program's strings after the rules' own, each once. A program made with none has no such texts,
// and a map that names a lent monster gets the one it stood for back.
//
// The map says which: classname `monster_lent`, `lent` the monster ("rtcw/ai_soldier") and `was`
// the class name the map's own had (client/remix/remix_entities.cpp writes them).
//
// ge:summary The lent monsters' rows and texts as the classic campaign's program holds them
// ge:keywords campaign lent-monsters cr_monsters remix strings monster_lent lent-table
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_lent_test.cpp
#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/lent_monsters.hpp"

namespace shooters_edge::server::rules::campaign {

struct LentTable {
  const ge::classic::LentMonsters* from = nullptr;
  std::vector<std::string> texts;  // a model for each kind in their order, then the others by name
  std::vector<const char*> strings;  // the program's whole: the rules' own, then `texts`
};

// The rows the campaign was last made with; null for none.
const LentTable* lent_table();
// The table for `from` after the rules' own strings: made once and kept, since programs point at
// it.
const LentTable& lent_table_of(const ge::classic::LentMonsters& from,
                               std::span<const char* const> own);

// The model name a kind is known by: `lent/rtcw/ai_soldier`, which the client bakes from the
// figure's bones (client/world/world_models_read.cpp).
std::string lent_model(std::string_view name);

}  // namespace shooters_edge::server::rules::campaign
