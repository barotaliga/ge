// The other games the played one wears something of (remix_borrowed.hpp).
//
// ge:summary Gathers the games the cr_ settings name, with their installs, for the enhancing
// ge:keywords remix borrowed_games enhance cr_menu cr_monsters
// ge:skill shooter classicenhance
// ge:test tests/shooters_edge_remix_borrowed_test.cpp
#include "shooters_edge/client/remix_borrowed.hpp"

#include <algorithm>
#include <string>

namespace shooters_edge::client {

std::vector<menu::BorrowedGame> borrowed_games(const RemixSettings& s, const RemixState& state,
                                               std::string_view played, std::string_view map_from) {
  std::vector<menu::BorrowedGame> out;
  if (!s.enabled || !state.on) return out;
  std::vector<std::string_view> seen;
  const auto lends = [&](std::string_view id, bool things) {
    if (id.empty() || id == played) return;
    if (const auto at = std::find(seen.begin(), seen.end(), id); at != seen.end()) {
      out[size_t(at - seen.begin())].things |= things;
      return;
    }
    std::string install = id == state.other ? state.other_basedir : std::string();
    for (const KnownGame& g : state.more)
      if (g.id == id) install = g.basedir;
    const ge::classic::content::Profile* game = ge::classic::content::find_profile(id);
    if (install.empty() || game == nullptr) return;  // ours (`se`), or a game not set up here
    seen.push_back(game->id);
    out.push_back({install, std::string(game->what), things});
  };
  const std::string menu = other_menu(s);
  for (const std::string* part : {&menu, &s.crosshair, &s.hurt, &s.awards}) lends(*part, false);
  for (const std::string* part : {&s.items, &s.player, &s.sounds, &s.monsters, &s.announcer,
                                  &s.hitsound, &s.grapple, &s.techs})
    lends(*part, true);
  lends(map_from, false);
  if (const auto at = std::find(seen.begin(), seen.end(), map_from); at != seen.end())
    out[size_t(at - seen.begin())].map = true;
  return out;
}

}  // namespace shooters_edge::client
