// The figures of lent monsters opened (lent_figures.hpp).
//
// ge:summary Finds the lender's row for `lent/<game>/<monster>` and bakes its figure's runs
// ge:keywords lent-monsters cr_monsters figure_bones open_lent bake
// ge:skill classic morph
// ge:test tests/shooters_edge_lent_monsters_test.cpp
#include "shooters_edge/client/remix/lent_figures.hpp"

#include <vector>

#include "shooters_edge/classic/figure_bones.hpp"
#include "shooters_edge/classic/lent_monsters.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client {

bool open_lent(const ge::classic::content::SearchPath& files, std::string_view name,
               ge::classic::content::OpenedModel& out, std::string& error) {
  out = {};
  error.clear();
  if (!names_lent(name)) return false;
  name.remove_prefix(kLentModels.size());
  const size_t slash = name.find('/');
  if (slash == std::string_view::npos) return false;
  const ge::classic::LentMonsters* lent = server::lent_monsters(name.substr(0, slash));
  if (lent == nullptr) return false;
  const ge::classic::LentMonster* row = ge::classic::lent_monster(*lent, name.substr(slash + 1));
  if (row == nullptr) return false;
  std::vector<ge::classic::FigureRun> runs;
  runs.reserve(row->runs.size());
  for (const ge::classic::LentRun& r : row->runs)
    runs.push_back({.name = r.name,
                    .legs = r.legs,
                    .torso = r.torso,
                    .frames = r.frames,
                    .once = r.once,
                    .armed = r.armed});
  const bool read = ge::classic::figure_bones(files,
                                              {.folder = row->folder,
                                               .skin = row->skin,
                                               .head = row->head,
                                               .weapon = row->weapon,
                                               .runs = runs},
                                              out, error);
  if (!read && error.empty())
    error = "no game loaded here holds its figure, " + std::string(row->folder) +
            "body.mds; load its full game in SELECT GAME";
  return read;
}

}  // namespace shooters_edge::client
