// Maps named by their place (episode_maps.hpp).
//
// ge:summary A map's place read from its name and written as it: E1M1, MAP01
// ge:keywords episode-maps map-names map_place_name map_place_named map_place_names
// ge:skill classic
// ge:test tests/classic_named_archive_test.cpp
#include "shooters_edge/classic/content/episode_maps.hpp"

namespace ge::classic::content {

namespace {

char capital(char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; }

// The digit `c` stands for, or -1.
int digit(char c) { return c >= '0' && c <= '9' ? c - '0' : -1; }

bool is_place(MapPlace at) {
  if (at.episode == 0) return at.map >= 1 && at.map <= 99;
  return at.episode >= 1 && at.episode <= 9 && at.map >= 1 && at.map <= kEpisodeMaps;
}

}  // namespace

std::string map_place_name(MapPlace at) {
  if (!is_place(at)) return {};
  const auto ones = [](int n) { return static_cast<char>('0' + n % 10); };
  if (at.episode == 0) return std::string("MAP") + ones(at.map / 10) + ones(at.map);
  return std::string("E") + ones(at.episode) + "M" + ones(at.map);
}

std::optional<MapPlace> map_place_named(std::string_view name) {
  std::string n(name);
  for (char& c : n) c = capital(c);
  MapPlace at;
  if (n.size() == 4 && n[0] == 'E' && n[2] == 'M') {
    at = {.episode = digit(n[1]), .map = digit(n[3])};
    if (at.episode < 1) return std::nullopt;  // there is no episode 0
  } else if (n.size() == 5 && n.starts_with("MAP") && digit(n[3]) >= 0 && digit(n[4]) >= 0) {
    at.map = digit(n[3]) * 10 + digit(n[4]);
  }
  if (!is_place(at)) return std::nullopt;
  return at;
}

std::vector<std::string> map_place_names(const MapSet& set) {
  std::vector<std::string> out;
  for (int e = 1; e <= set.episodes; e++)
    for (int m = 1; m <= kEpisodeMaps; m++) out.push_back(map_place_name({e, m}));
  for (int m = 1; m <= set.levels; m++) out.push_back(map_place_name({0, m}));
  return out;
}

}  // namespace ge::classic::content
