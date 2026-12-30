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

namespace {

struct Part {
  std::string_view setting;
  std::string RemixSettings::*value;
};
constexpr Part kFromFiles[] = {
    {"cr_items", &RemixSettings::items},         {"cr_player", &RemixSettings::player},
    {"cr_sounds", &RemixSettings::sounds},       {"cr_monsters", &RemixSettings::monsters},
    {"cr_menu", &RemixSettings::menu},           {"cr_crosshair", &RemixSettings::crosshair},
    {"cr_announcer", &RemixSettings::announcer}, {"cr_awards", &RemixSettings::awards},
    {"cr_bots", &RemixSettings::bots},           {"cr_hurt", &RemixSettings::hurt},
    {"cr_hitsound", &RemixSettings::hitsound}};

// The game `id` names when its files are not there; null: they are, or it is no game's id.
const ge::classic::content::Profile* missing(std::string_view id, const RemixState& state,
                                             std::string_view played) {
  // A state that names no other game says nothing of what is there.
  if (!state.on || state.other.empty() || id == played || id == state.other) return nullptr;
  for (const KnownGame& g : state.more)
    if (g.id == id) return nullptr;
  return ge::classic::content::find_profile(id);
}

}  // namespace

RemixSettings remix_there(const RemixSettings& s, const RemixState& state,
                          std::string_view played) {
  RemixSettings out = s;
  for (const Part& p : kFromFiles)
    if (missing(s.*p.value, state, played) != nullptr) (out.*p.value).clear();
  return out;
}

std::string missing_games_line(const RemixSettings& s, const RemixState& state,
                               std::string_view played, MissingFor who) {
  std::string out;
  for (const ge::classic::content::Profile& g : ge::classic::content::kProfiles) {
    std::string named;
    int n = 0;
    for (const Part& p : kFromFiles)
      if (const auto* m = missing(s.*p.value, state, played); m != nullptr && m->id == g.id)
        named.append(n++ > 0 ? ", " : "").append(p.setting);
    if (n == 0) continue;
    if (!out.empty()) out += "\n";
    if (who == MissingFor::joined) {
      out.append("This server plays with things of ").append(g.what);
      out.append(" (").append(named).append(
          "), and its full game is not loaded here, so you can't ");
      out.append("see or hear them. Load it in SELECT GAME.");
      continue;
    }
    const bool server = who == MissingFor::server;
    out.append(g.what)
        .append(server ? " is not here" : " is not loaded")
        .append(" as a full game, so ");
    out.append(named).append(" ").append(g.id).append(n > 1 ? " change" : " changes");
    out.append(" nothing. ");
    if (server)
      out.append("Set ").append(basedir_setting(g.id)).append(" to its folder.");
    else
      out.append("Load it in SELECT GAME.");
  }
  return out;
}

}  // namespace shooters_edge::client
